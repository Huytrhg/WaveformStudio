#include "../../timelineexportprocess.h"
#include <QCoreApplication>
#include <QThread>
#include <QUrl>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <functional>
#include <thread>
#ifdef Q_OS_WIN
#include <fcntl.h>
#include <io.h>
#endif

struct Control { std::atomic_bool cancel{false}; };
struct Cancelled {};
using Process = WfsExportIo::Process<Control, Cancelled>;
using EncoderWorker = WfsExportIo::EncoderWorker<Control, Cancelled>;
static constexpr qint64 FrameBytes = 4099;

void require(bool ok, const QString &message)
{
    if (!ok) throw message;
}

QByteArray pattern(qint64 start, int size)
{
    QByteArray out(size, Qt::Uninitialized);
    for (int i = 0; i < size; ++i) out[i] = char((start + i) % 251);
    return out;
}

// A child fixture with known byte content. Only this mode is a producer.
int writer(const QString &endpoint, const QString &mode)
{
    if (mode == "empty") return 0;
    if (mode == "no-connect") { QThread::msleep(5000); return 0; }
    const QUrl url(endpoint);
    QTcpSocket socket;
    socket.connectToHost(url.host(), quint16(url.port()));
    if (!socket.waitForConnected(3000)) return 20;
    const qint64 total = mode == "partial" ? FrameBytes * 2 + 17
                       : mode == "failure" ? FrameBytes + 17
                       : mode == "stall" ? 17 : FrameBytes * 25;
    for (qint64 offset = 0; offset < total;) {
        const auto block = pattern(offset, int(qMin<qint64>(137, total - offset)));
        if (socket.write(block) != block.size()) return 21;
        while (socket.bytesToWrite() > 0)
            if (!socket.waitForBytesWritten(3000)) return 22;
        offset += block.size();
    }
    if (mode == "stall") QThread::msleep(5000);
    socket.disconnectFromHost();
    if (socket.state() != QAbstractSocket::UnconnectedState)
        socket.waitForDisconnected(3000);
    if (mode == "failure") {
        std::fputs("fixture-decoder-error\n", stderr);
        return 7;
    }
    return 0;
}

static constexpr int EncoderFrameBytes=256*1024+3;
static constexpr int EncoderFrameCount=12;

// Verify binary FIFO bytes even when the producer overwrites its source.
int reader(const QString &mode)
{
#ifdef Q_OS_WIN
    if(_setmode(_fileno(stdin),_O_BINARY)==-1)return 30;
#endif
    if(mode=="stall"){QThread::msleep(10000);return 31;}
    if(mode=="failure"){std::fputs("fixture-encoder-error\n",stderr);return 32;}
    if(mode=="fail-after-read"){
        char data[1024];
        std::fread(data,1,sizeof(data),stdin);
        std::fputs("fixture-encoder-error\n",stderr);return 33;
    }
    QThread::msleep(200);
    QByteArray block(16384,Qt::Uninitialized);
    const qint64 expected=qint64(EncoderFrameBytes)*EncoderFrameCount;
    qint64 offset=0;
    for(;;){
        const auto n=std::fread(block.data(),1,std::size_t(block.size()),stdin);
        if(n==0)break;
        if(offset+qint64(n)>expected ||
            QByteArray(block.constData(),qsizetype(n))!=pattern(offset,int(n)))return 34;
        offset+=qint64(n);
        QThread::msleep(1);
    }
    return std::ferror(stdin) || offset!=expected ? 35 : 0;
}

void startEncoder(EncoderWorker &worker,const QString &mode)
{
    worker.start(QCoreApplication::applicationFilePath(),{"--reader",mode});
}

void startWriter(Process &process, const QString &mode)
{
    const auto endpoint = process.rawVideoOutput();
    process.start(QCoreApplication::applicationFilePath(), {"--writer", endpoint, mode});
}

void expectError(const std::function<void()> &fn, const QString &text)
{
    try { fn(); }
    catch (const QString &error) {
        require(error.contains(text), QStringLiteral("Wrong error: ") + error);
        return;
    }
    throw QStringLiteral("Expected error containing: ") + text;
}

void encoderWorkerTests()
{
    using namespace WfsExportProfile;
    {
        Control control;
        Recorder producer;
        EncoderWorker worker(control,EncoderFrameBytes,&producer);
        startEncoder(worker,"normal");
        for(int i=0;i<EncoderFrameCount;++i){
            auto frame=pattern(qint64(i)*EncoderFrameBytes,EncoderFrameBytes);
            timed(&producer,Stage::EncoderSend,[&]{
                worker.send(reinterpret_cast<const uchar*>(frame.constData()),frame.size());
            });
            frame.fill(char(0));
        }
        worker.finish();
        const auto &stats=worker.stats();
        const auto &profile=worker.profile();
        require(stats.submittedFrames==EncoderFrameCount &&
                stats.sentFrames==stats.submittedFrames &&
                stats.submittedBytes==quint64(EncoderFrameBytes)*EncoderFrameCount &&
                stats.sentBytes==stats.submittedBytes,
                QStringLiteral("Encoder worker frame/byte conservation failed"));
        require(stats.peakOccupied==EncoderWorker::Capacity &&
                stats.atDrain<=stats.peakOccupied,QStringLiteral("Encoder slot budget mismatch"));
        require(producer.at(Stage::EncoderQueueCopy).calls==EncoderFrameCount &&
                producer.at(Stage::EncoderQueueWait).calls>0 &&
                producer.selfTotal()==producer.at(Stage::EncoderSend).total,
                QStringLiteral("Producer queue profile mismatch"));
        require(profile.at(Stage::EncoderSend).calls==EncoderFrameCount &&
                profile.at(Stage::EncoderWorker).calls==1 &&
                profile.selfTotal()==profile.at(Stage::EncoderWorker).total,
                QStringLiteral("Encoder worker profile mismatch"));
    }
    {
        Control control;
        EncoderWorker worker(control,EncoderFrameBytes);
        expectError([&]{
            worker.start(QCoreApplication::applicationFilePath()+QStringLiteral(".missing"),{});
        },"Cannot start");
        require(!control.cancel.load(),QStringLiteral("Startup failure changed UI cancellation"));
    }
    for(const QString mode:{QString("failure"),QString("fail-after-read")}){
        Control control;
        bool failed=false;
        try{
            EncoderWorker worker(control,EncoderFrameBytes);
            startEncoder(worker,mode);
            const auto frame=pattern(0,EncoderFrameBytes);
            for(int i=0;i<EncoderFrameCount;++i)
                worker.send(reinterpret_cast<const uchar*>(frame.constData()),frame.size());
            worker.finish();
        }catch(const QString &){failed=true;}
        require(failed && !control.cancel.load(),QStringLiteral("Encoder worker failure was ignored or converted to Cancel"));
    }
    for(bool cancelDuringDrain:{false,true}){
        Control control;
        bool cancelled=false;
        QElapsedTimer elapsed;elapsed.start();
        std::thread timer([&]{
            std::this_thread::sleep_for(std::chrono::milliseconds(300));
            control.cancel.store(true);
        });
        try{
            constexpr int StallFrameBytes=8*1024*1024;
            EncoderWorker worker(control,StallFrameBytes);
            startEncoder(worker,"stall");
            const QByteArray frame(StallFrameBytes,'x');
            worker.send(reinterpret_cast<const uchar*>(frame.constData()),frame.size());
            if(cancelDuringDrain)worker.finish();
            else for(int i=1;i<EncoderFrameCount;++i)
                worker.send(reinterpret_cast<const uchar*>(frame.constData()),frame.size());
        }catch(const Cancelled &){cancelled=true;}
        catch(...){timer.join();throw;}
        timer.join();
        require(cancelled,QStringLiteral("Encoder worker cancellation was not propagated"));
        require(elapsed.elapsed()<8000,QStringLiteral("Encoder worker cancellation took too long"));
    }
    // Producer failure/early scope exit must abort and join the worker
    // without mutating the caller's UI cancellation flag.
    {
        Control control;
        QElapsedTimer elapsed;elapsed.start();
        {
            constexpr int StallFrameBytes=8*1024*1024;
            EncoderWorker worker(control,StallFrameBytes);
            startEncoder(worker,"stall");
            const QByteArray frame(StallFrameBytes,'x');
            worker.send(reinterpret_cast<const uchar*>(frame.constData()),frame.size());
        }
        require(!control.cancel.load() && elapsed.elapsed()<8000,
                QStringLiteral("Encoder worker unwind did not abort/join cleanly"));
    }
    std::puts("PASS: dedicated encoder FIFO, slot ownership, accounting, startup/child failure, cancel and unwind");
}

void basicTests()
{
    // Fragmented writes, exact frame assembly, retained data after child exit.
    {
        Control control;
        WfsExportProfile::Recorder profile;
        Process process(control,60000,&profile);
        startWriter(process, "normal");
        QThread::msleep(200); // allow producer to finish before consuming
        for (int i = 0; i < 25; ++i)
            require(process.readFrame(FrameBytes) == pattern(i * FrameBytes, int(FrameBytes)),
                    QStringLiteral("Fragmented frame mismatch"));
        require(process.readFrame(FrameBytes).isEmpty(), QStringLiteral("Missing clean EOF"));
        process.finish();
        require(profile.at(WfsExportProfile::Stage::DecoderCopy).calls>=25,
                QStringLiteral("Profile did not count complete frame reads"));
        require(profile.selfTotal()==profile.at(WfsExportProfile::Stage::DecoderCopy).total+
                    profile.at(WfsExportProfile::Stage::DecoderConnect).total+
                    profile.at(WfsExportProfile::Stage::DecoderWait).total,
                QStringLiteral("Unexpected transport profile accounting"));
    }
    {
        Control control;
        Process process(control);
        startWriter(process, "empty");
        require(process.readFrame(FrameBytes).isEmpty(), QStringLiteral("Empty stream failed"));
    }
    {
        Control control;
        Process process(control);
        startWriter(process, "partial");
        for (int i = 0; i < 2; ++i) process.readFrame(FrameBytes);
        expectError([&] { process.readFrame(FrameBytes); }, "17 / 4099");
    }
    {
        Control control;
        Process process(control);
        startWriter(process, "failure");
        expectError([&] {
            while (!process.readFrame(FrameBytes).isEmpty()) {}
            process.finish();
        }, "fixture-decoder-error");
    }
    {
        Control control;
        Process process(control, 200);
        startWriter(process, "stall");
        expectError([&] { process.readFrame(FrameBytes); }, "timed out");
    }
    // Cancellation during both accept and a partially received frame.
    for (const QString mode : {QString("no-connect"), QString("stall")}) {
        Control control;
        bool cancelled = false;
        QElapsedTimer elapsed;
        elapsed.start();
        std::thread timer([&] {
            std::this_thread::sleep_for(std::chrono::milliseconds(150));
            control.cancel.store(true);
        });
        try {
            Process process(control);
            startWriter(process, mode);
            process.readFrame(FrameBytes);
        } catch (const Cancelled &) { cancelled = true; }
        catch (...) { timer.join(); throw; }
        timer.join();
        require(cancelled, QStringLiteral("Cancellation was not propagated"));
        require(elapsed.elapsed() < 4000, QStringLiteral("Cancellation took too long"));
    }
    // Match the export worker's ping-pong receive path. Retain the
    // last-good frame even when EOF arrives, and do not overwrite shared data.
    {
        Control control;
        Process process(control);
        startWriter(process, "normal");
        QByteArray lastGood, scratch, retained;
        const char *firstStorage = nullptr;
        for (int i = 0; i < 25; ++i) {
            require(process.readFrameInto(FrameBytes, scratch), QStringLiteral("Missing reusable frame"));
            require(scratch == pattern(i * FrameBytes, int(FrameBytes)), QStringLiteral("Reusable frame mismatch"));
            if (i == 0) firstStorage = scratch.constData();
            if (i == 2) require(scratch.constData() == firstStorage, QStringLiteral("Exclusive storage was not reused"));
            if (i == 3) retained = scratch;
            lastGood.swap(scratch);
            if (i >= 3) require(retained == pattern(3 * FrameBytes, int(FrameBytes)),
                                QStringLiteral("Shared retained frame was overwritten"));
        }
        require(!process.readFrameInto(FrameBytes, scratch), QStringLiteral("Missing reusable EOF"));
        require(lastGood == pattern(24 * FrameBytes, int(FrameBytes)), QStringLiteral("EOF damaged last-good frame"));
        process.finish();
    }
    {
        Control control;
        Process process(control);
        startWriter(process, "partial");
        QByteArray lastGood, scratch;
        for (int i = 0; i < 2; ++i) {
            require(process.readFrameInto(FrameBytes, scratch), QStringLiteral("Missing complete frame"));
            lastGood.swap(scratch);
        }
        expectError([&] { process.readFrameInto(FrameBytes, scratch); }, "17 / 4099");
        require(lastGood == pattern(FrameBytes, int(FrameBytes)), QStringLiteral("Partial frame damaged last-good data"));
    }
    // Reject invalid requests before allocating; still no silent frame padding.
    {
        Control control;
        Process process(control);
        expectError([&] { process.readFrame(0); }, "Invalid raw-video frame size");
    }
    std::puts("PASS: fragmented frames, post-exit drain, empty EOF, partial EOF,");
    std::puts("      failed decoder, idle timeout, two cancellation paths, invalid size,");
    std::puts("      reusable receive, shared storage protection, clean/partial EOF last-good data");
    encoderWorkerTests();
}

void ffmpegTests(const QString &ffmpeg, bool large)
{
    Control control;
    const int width = large ? 1920 : 64, height = large ? 1080 : 36;
    const int frames = large ? 855 : 60;
    const qint64 frameBytes = qint64(width) * height * 4;
    QStringList args = {"-hide_banner", "-loglevel", "error", "-nostdin",
        "-f", "lavfi", "-i", QString("testsrc2=size=%1x%2:rate=30").arg(width).arg(height),
        "-frames:v", QString::number(frames), "-pix_fmt", "rgba", "-threads:v", "1",
        "-f", "rawvideo"};
    QByteArray reference;
    if (!large) {
        Process baseline(control);
        auto referenceArgs = args;
        referenceArgs << "pipe:1";
        baseline.start(ffmpeg, referenceArgs);
        reference = baseline.finish(30000, true);
        require(reference.size() == frames * frameBytes, QStringLiteral("Reference size mismatch"));
    }
    Process process(control);
    args << process.rawVideoOutput();
    process.start(ffmpeg, args);
    QThread::msleep(200); // exercise a producer faster than its consumer
    qint64 total = 0;
    QByteArray frame;
    for (int i = 0; i < frames; ++i) {
        require(process.readFrameInto(frameBytes, frame), QStringLiteral("Missing FFmpeg frame"));
        require(frame.size() == frameBytes, QStringLiteral("FFmpeg frame size mismatch"));
        if (!large)
            require(frame == reference.mid(i * frameBytes, frameBytes), QStringLiteral("FFmpeg bytes differ"));
        if (i % 30 == 0) QThread::msleep(10);
        total += frame.size();
    }
    require(!process.readFrameInto(frameBytes, frame), QStringLiteral("Extra FFmpeg data"));
    process.finish();
    require(total == frames * frameBytes, QStringLiteral("Raw total mismatch"));
    if (large) require(total > qint64(1ULL << 32), QStringLiteral("Stress test must exceed 4 GiB"));
    std::printf("PASS: FFmpeg transport, %d frames, %lld raw bytes\n", frames, static_cast<long long>(total));
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    const auto args = app.arguments();
    try {
        if (args.size() == 4 && args[1] == "--writer") return writer(args[2], args[3]);
        if (args.size() == 3 && args[1] == "--reader") return reader(args[2]);
        if (args.size() == 3 && (args[1] == "--ffmpeg" || args[1] == "--large"))
            ffmpegTests(args[2], args[1] == "--large");
        else basicTests();
        return 0;
    } catch (const QString &error) {
        std::fprintf(stderr, "FAIL: %s\n", qPrintable(error));
        return 1;
    } catch (...) {
        std::fputs("FAIL: unexpected exception\n", stderr);
        return 2;
    }
}
