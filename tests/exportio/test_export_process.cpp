#include "../../timelineexportprocess.h"
#include "../../timelineexportendurance.h"
#include "../../processread.h"
#include <QtLogging>
#include <QSaveFile>
#include <QTemporaryDir>
#include <QDir>
#include <QFile>
#include <QCoreApplication>
#include <QThread>
#include <QUrl>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <functional>
#include <thread>

struct Control { std::atomic_bool cancel{false}; };
struct Cancelled {};
using Process = WfsExportIo::Process<Control, Cancelled>;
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

void publicationTests()
{
    QTemporaryDir temp;
    require(temp.isValid(),"Cannot create fixture directory");
    const auto path=temp.filePath("destination.mp4");
    const auto read=[&](){
        QFile f(path);require(f.open(QIODevice::ReadOnly),"Cannot read fixture output");
        return f.readAll();
    };
    {
        QFile original(path);require(original.open(QIODevice::WriteOnly),"Cannot create old output");
        require(original.write("original")==8,"Cannot write old output");
    }
    {
        WfsExportEndurance::CancelGate gate;
        QSaveFile output(path);output.setDirectWriteFallback(false);
        require(output.open(QIODevice::WriteOnly),"Cannot stage replacement");
        require(output.write("partial")==7,"Cannot write staging data");
        require(gate.request()&&!gate.beginCommit(),"Cancellation did not exclude commit");
        // Destruction without commit must discard the temporary replacement.
    }
    require(read()=="original","Cancel changed the existing output");
    {
        WfsExportEndurance::CancelGate gate;
        QSaveFile output(path);output.setDirectWriteFallback(false);
        require(output.open(QIODevice::WriteOnly),"Cannot stage verified replacement");
        require(output.write("verified")==8,"Cannot write verified replacement");
        require(gate.beginCommit()&&!gate.request(),"Commit did not exclude late cancellation");
        require(output.commit(),"Fixture commit failed");
    }
    require(read()=="verified","Verified replacement differs");
    const auto absent=temp.filePath("absent.mp4");
    {
        WfsExportEndurance::CancelGate gate;
        QSaveFile output(absent);output.setDirectWriteFallback(false);
        require(output.open(QIODevice::WriteOnly),"Cannot stage new output");
        require(output.write("partial")==7,"Cannot write new staging data");
        require(gate.request()&&!gate.beginCommit(),"Cancel did not exclude new-file commit");
    }
    require(!QFileInfo::exists(absent),"Cancelled export published a new file");
    QString workspacePath;
    {
        QTemporaryDir workspace(temp.filePath(".wfs-export-XXXXXX"));
        require(workspace.isValid(),"Workspace fixture creation failed");
        workspacePath=workspace.path();
        QFile staging(workspace.filePath("mix.pcm"));
        require(staging.open(QIODevice::WriteOnly),"Cannot create PCM fixture");
        require(staging.write("pcm")==3,"Cannot write PCM fixture");
    }
    require(!QFileInfo::exists(workspacePath),"Workspace did not auto-remove after files closed");
    std::puts("PASS: cancel preserves existing destination, no cancelled new file, verified commit and workspace cleanup");
}

namespace {
std::atomic_int closedReadWarnings{0};
QtMessageHandler previousHandler=nullptr;
void processReadMessages(QtMsgType type,const QMessageLogContext &context,const QString &message)
{
    if(type==QtWarningMsg && message.contains("QIODevice::read") && message.contains("device not open"))
        ++closedReadWarnings;
    if(previousHandler)previousHandler(type,context,message);
}
struct ProcessReadWarningGuard {
    ProcessReadWarningGuard(){
        closedReadWarnings.store(0);
        previousHandler=qInstallMessageHandler(processReadMessages);
    }
    ~ProcessReadWarningGuard(){qInstallMessageHandler(previousHandler);}
};
}

void processReadTests()
{
    ProcessReadWarningGuard warnings;
    QProcess process;
    require(!process.isReadable(),"Fresh QProcess unexpectedly readable");
    require(WfsProcessRead::standardOutput(process).isEmpty(),"Fresh stdout not empty");
    require(WfsProcessRead::standardError(process).isEmpty(),"Fresh stderr not empty");
    WfsProcessRead::discard(process);

    // Failed start must not produce a secondary closed-device read warning.
    QTemporaryDir temp;
    require(temp.isValid(),"Cannot create missing-executable fixture");
    process.start(temp.filePath("missing-program.exe"),QStringList{});
    require(!process.waitForStarted(3000),"Missing executable unexpectedly started");
    WfsProcessRead::discard(process);

    // A normal or nonzero exit still leaves both channels readable.
    // Verify exact buffered data, rather than gating on Running.
    for(const auto &mode : {QStringLiteral("success"),QStringLiteral("failure")}){
        process.start(QCoreApplication::applicationFilePath(),{"--process-output",mode});
        require(process.waitForStarted(3000),"Output fixture failed to start");
        require(process.waitForFinished(3000),"Output fixture failed to finish");
        require(process.state()==QProcess::NotRunning,"Output fixture still active");
        require(process.exitCode()==(mode=="success"?0:7),"Unexpected fixture exit code");
        require(WfsProcessRead::standardOutput(process)=="fixture-out","Lost buffered stdout");
        require(WfsProcessRead::standardError(process)=="fixture-err","Lost buffered stderr");
    }
    process.close();
    WfsProcessRead::discard(process);
    require(closedReadWarnings.load()==0,"Read attempted on closed QProcess device");
    std::puts("PASS: unopened, failed-start, completed and closed QProcess reads");
}

void basicTests()
{
    processReadTests();
    publicationTests();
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
        if (args.size() == 3 && args[1] == "--process-output"){
            std::fputs("fixture-out",stdout);std::fflush(stdout);
            std::fputs("fixture-err",stderr);std::fflush(stderr);
            return args[2]=="success"?0:7;
        }
        if (args.size() == 4 && args[1] == "--writer") return writer(args[2], args[3]);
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
