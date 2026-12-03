#ifndef WFS_TIMELINE_EXPORT_PROCESS_H
#define WFS_TIMELINE_EXPORT_PROCESS_H

#include "timelineexportprofile.h"
#include <QByteArray>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QHostAddress>
#include <QProcess>
#include <QStringList>
#include <QTcpServer>
#include <QTcpSocket>
#include <limits>
#include <memory>
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstring>
#include <exception>
#include <mutex>
#include <QThread>

namespace WfsExportIo {

// Raw video must not use QProcess stdout: on Windows its asynchronous pipe
// reader can run far ahead of a slow compositor/encoder. In Qt 6.8.3,
// bytesAvailableInChannel() narrows that buffer's size to DWORD (32 bits).
// A bounded loopback socket supplies backpressure without changing frame
// timestamps, seeking per batch, storing raw video on disk, or using Qt
// private APIs. Only the raw-video decoder uses this transport. FFprobe,
// audio decoding and the encoder's stdin retain their existing paths.
//
// The control and cancellation types are supplied by the exporter so its
// cancellation result and dialog lifecycle remain unchanged. Every QObject
// here is created, used and destroyed on the same export worker thread.
template<class Control, class Cancelled>
class Process final {
public:
    static constexpr qint64 RawReadBufferBytes = 2 * 1024 * 1024;
    static constexpr int RawChildPollMs = 10;
    static constexpr int PollMs = 100;

    explicit Process(Control &control, int rawIdleTimeoutMs = 60000,
                     WfsExportProfile::Recorder *profile=nullptr)
        : control_(control), rawIdleTimeoutMs_(qMax(1, rawIdleTimeoutMs)),profile_(profile)
    {
        p_.setProcessChannelMode(QProcess::SeparateChannels);
        p_.setReadChannel(QProcess::StandardOutput);
        QObject::connect(&p_,&QProcess::errorOccurred,&p_,[this](QProcess::ProcessError error){
            if(error==QProcess::WriteError) encoderWriteFailed_=true;
        });
    }

    ~Process()
    {
        if (p_.state() != QProcess::NotRunning) {
            p_.kill();
            p_.waitForFinished(3000);
        }
        // unique_ptrs then close the socket and listening port, including
        // exception/cancel paths. No detached reader thread is left behind.
    }

    // Call once, before start(), for a raw-video decoder only. The listener
    // binds IPv4 loopback, never an external interface. Port 0 is assigned by
    // the OS, so independent exports/decoders cannot collide on a fixed port.
    QString rawVideoOutput()
    {
        checkCancellation();
        if (rawServer_ || p_.state() != QProcess::NotRunning)
            fail(QStringLiteral("Raw-video output was already configured."));
        rawServer_ = std::make_unique<QTcpServer>();
        rawServer_->setMaxPendingConnections(1);
        if (!rawServer_->listen(QHostAddress::LocalHost, 0))
            fail(QStringLiteral("Cannot open local raw-video transport: ")
                 + rawServer_->errorString());
        p_.setStandardOutputFile(QProcess::nullDevice());
        return QStringLiteral("tcp://127.0.0.1:%1?tcp_nodelay=1")
            .arg(rawServer_->serverPort());
    }

    void start(const QString &program, const QStringList &args, bool input = false)
    {
        checkCancellation();
        p_.start(program, args);
        if (!p_.waitForStarted(5000))
            throw QStringLiteral("Cannot start ") + QFileInfo(program).fileName()
                + ": " + p_.errorString();
        if (!input) p_.closeWriteChannel();
    }

    void drainError()
    {
        error_ += p_.readAllStandardError();
        if (error_.size() > 16384) error_ = error_.right(16384);
    }

    [[noreturn]] void fail(const QString &message)
    {
        drainError();
        const auto detail = QString::fromLocal8Bit(error_).trimmed();
        throw detail.isEmpty() ? message : message + "\n" + detail;
    }

    // Compatibility API for standalone transport callers.
    QByteArray readFrame(qint64 bytes)
    {
        QByteArray out;
        if (!readFrameInto(bytes, out)) return {};
        return out;
    }

    // True publishes exactly one complete frame. False means clean socket
    // EOF AND a successful decoder exit. The caller must not consume out on
    // false or exception; retain any last-good frame in a different buffer.
    // Reuse only exclusive storage, never overwrite a shared QByteArray.
    bool readFrameInto(qint64 bytes, QByteArray &out)
    {
        checkCancellation();
        if (bytes <= 0 || quint64(bytes) > quint64((std::numeric_limits<qsizetype>::max)()))
            fail(QStringLiteral("Invalid raw-video frame size."));
        if (!rawServer_)
            fail(QStringLiteral("Raw-video transport was not configured."));
        if (rawEof_) return false;
        if (!rawSocket_ && !acceptDecoder(bytes)) return false;

        if (out.size() != qsizetype(bytes) || !out.isDetached())
            out = QByteArray(qsizetype(bytes), Qt::Uninitialized);
        char *const destination = out.data();
        qint64 received = 0;
        QElapsedTimer idle, childPoll;
        idle.start();
        childPoll.start();
        // Service QProcess at least once per frame and periodically while
        // assembling it, rather than once per tiny socket fragment.
        const auto serviceChild = [&] {
            pollChild();
            childPoll.restart();
            if (p_.state() == QProcess::NotRunning
                && (p_.exitStatus() != QProcess::NormalExit || p_.exitCode() != 0))
                failFrame(QStringLiteral("Video decoder failed."), received, bytes);
        };
        serviceChild();
        while (received < bytes) {
            checkCancellation();
            if (childPoll.elapsed() >= RawChildPollMs) serviceChild();
            const qint64 available = rawSocket_->bytesAvailable();
            if (available > 0) {
                const qint64 n = WfsExportProfile::timed(profile_,WfsExportProfile::Stage::DecoderCopy,[&]{
                    return rawSocket_->read(destination + received,qMin(bytes - received, available));
                });
                if (n <= 0)
                    failFrame(QStringLiteral("Cannot read raw-video data."), received, bytes);
                received += n;
                rawBytes_ += n;
                idle.restart();
                continue;
            }

            if (rawSocket_->state() == QAbstractSocket::UnconnectedState) {
                const auto error = rawSocket_->error();
                if (error != QAbstractSocket::RemoteHostClosedError
                    && error != QAbstractSocket::UnknownSocketError)
                    failFrame(QStringLiteral("Raw-video connection failed: ")
                              + rawSocket_->errorString(), received, bytes);
                // waitForFinished() services stderr and remains cancellable.
                // Do not permit a clean socket close to hide an FFmpeg error.
                finish(60000);
                if (received != 0)
                    failFrame(QStringLiteral("Video decoder returned a partial raw frame."),
                              received, bytes);
                rawEof_ = true;
                return false;
            }

            if (idle.elapsed() >= rawIdleTimeoutMs_)
                failFrame(QStringLiteral("Video decoder timed out (no raw-video progress)."),
                          received, bytes);
            const bool ready = WfsExportProfile::timed(profile_,WfsExportProfile::Stage::DecoderWait,[&]{
                return rawSocket_->waitForReadyRead(qMin(PollMs, rawIdleTimeoutMs_));
            });
            if (!ready || childPoll.elapsed() >= RawChildPollMs) serviceChild();
            // A successful child exit is NOT EOF: drain the socket, including
            // data still in the OS receive buffer, until remote closure.
        }
        ++rawFrames_;
        return true;
    }

    // Synchronous per-frame encoder drain: also used by the dedicated worker.
    void send(const uchar *data, qint64 bytes)
    {
        qint64 offset = 0;
        QElapsedTimer idle;
        idle.start();
        while (offset < bytes) {
            checkCancellation();
            drainError();
            if (encoderWriteFailed_ || p_.state() != QProcess::Running)
                fail(QStringLiteral("Video encoder stopped early or failed to write."));
            const auto n = WfsExportProfile::timed(profile_,WfsExportProfile::Stage::EncoderWrite,[&]{
                return p_.write(reinterpret_cast<const char *>(data) + offset, bytes - offset);
            });
            if (n <= 0) fail(QStringLiteral("Cannot send frame to encoder."));
            offset += n;
            while (p_.bytesToWrite() > 0) {
                checkCancellation();
                drainError();
                if (encoderWriteFailed_ || p_.state() != QProcess::Running)
                    fail(QStringLiteral("Video encoder stopped early or failed to write."));
                if (WfsExportProfile::timed(profile_,WfsExportProfile::Stage::EncoderWait,[&]{
                    return p_.waitForBytesWritten(PollMs);
                })) idle.restart();
                else if (idle.elapsed() > 60000)
                    fail(QStringLiteral("Video encoder timed out."));
            }
            checkCancellation();
            if (encoderWriteFailed_ || p_.state()!=QProcess::Running)
                fail(QStringLiteral("Video encoder stopped early or failed to write."));
        }
    }

    void closeInput() { p_.closeWriteChannel(); }

    QByteArray finish(int timeoutMs = 600000, bool collect = false)
    {
        QElapsedTimer clock;
        clock.start();
        QByteArray output;
        const auto drain = [&] {
            drainError();
            // Raw decoder stdout is redirected to the null device. Never
            // accumulate decoded video in a QProcess read buffer.
            if (!rawServer_) {
                auto chunk = p_.readAllStandardOutput();
                if (collect) {
                    output.append(chunk);
                    if (output.size() > 2 * 1024 * 1024)
                        fail(QStringLiteral("Unexpectedly large FFprobe response."));
                }
            }
        };
        while (p_.state() != QProcess::NotRunning) {
            checkCancellation();
            drain();
            if (clock.elapsed() > timeoutMs)
                fail(QStringLiteral("FFmpeg/FFprobe timed out."));
            p_.waitForFinished(PollMs);
        }
        checkCancellation();
        drain();
        if (p_.exitStatus() != QProcess::NormalExit || p_.exitCode() != 0)
            fail(QStringLiteral("FFmpeg/FFprobe failed (exit code %1, status %2).")
                 .arg(p_.exitCode()).arg(int(p_.exitStatus())));
        return output;
    }

private:
    void checkCancellation() const
    {
        if (control_.cancel.load()) throw Cancelled{};
    }

    void pollChild()
    {
        if (p_.state() != QProcess::NotRunning) p_.waitForFinished(0);
        drainError();
    }

    bool acceptDecoder(qint64 bytes)
    {
        QElapsedTimer idle;
        idle.start();
        for (;;) {
            checkCancellation();
            if (rawServer_->hasPendingConnections()) {
                rawSocket_.reset(rawServer_->nextPendingConnection());
                if (!rawSocket_)
                    failFrame(QStringLiteral("Cannot accept raw-video connection."), 0, bytes);
                rawSocket_->setParent(nullptr);
                rawSocket_->setReadBufferSize(RawReadBufferBytes);
                rawServer_->close();
                return true;
            }
            // No event loop is required in the QtConcurrent export worker.
            WfsExportProfile::timed(profile_,WfsExportProfile::Stage::DecoderConnect,[&]{
                rawServer_->waitForNewConnection(qMin(PollMs, rawIdleTimeoutMs_));
            });
            pollChild();
            if (rawServer_->hasPendingConnections()) continue;
            if (p_.state() == QProcess::NotRunning) {
                // The connect may have reached the listening socket just as
                // FFmpeg exited. Accept it before considering an empty stream.
                rawServer_->waitForNewConnection(0);
                if (rawServer_->hasPendingConnections()) continue;
                finish(60000);
                // A valid seek at/past EOF can emit no frames or connection;
                // preserve the existing bounded tail-recovery policy.
                rawEof_ = true;
                rawServer_->close();
                return false;
            }
            if (idle.elapsed() >= rawIdleTimeoutMs_)
                failFrame(QStringLiteral("Timed out waiting for the raw-video connection."),
                          0, bytes);
        }
    }

    [[noreturn]] void failFrame(const QString &reason, qint64 received, qint64 expected)
    {
        QString state = QStringLiteral("process state %1").arg(int(p_.state()));
        if (p_.state() == QProcess::NotRunning)
            state += QStringLiteral(", exit code %1, exit status %2")
                .arg(p_.exitCode()).arg(int(p_.exitStatus()));
        fail(QStringLiteral("%1\nRaw frame bytes: %2 / %3 | Complete frames: %4"
                            "\nTotal raw bytes: %5 | %6 | Qt %7"
                            "\nTransport: bounded loopback TCP (2 MiB Qt read buffer)")
             .arg(reason).arg(received).arg(expected).arg(rawFrames_)
             .arg(rawBytes_).arg(state).arg(QString::fromLatin1(qVersion())));
    }

    Control &control_;
    QProcess p_;
    QByteArray error_;
    std::unique_ptr<QTcpServer> rawServer_;
    std::unique_ptr<QTcpSocket> rawSocket_;
    const int rawIdleTimeoutMs_;
    WfsExportProfile::Recorder *profile_=nullptr;
    qint64 rawBytes_ = 0;
    qint64 rawFrames_ = 0;
    bool rawEof_ = false;
    bool encoderWriteFailed_ = false;
};

// Single producer / single consumer. Exactly two owned frame slots in total,
// INCLUDING the frame being sent. A slot is not released until Process::send
// returns. The producer copies before publication; a borrowed QImage/decoder
// view never crosses threads. All QProcess operations occur on the worker.
// Each Recorder is touched by only its owning thread until join.
template<class Control, class Cancelled>
class EncoderWorker final {
public:
    static constexpr int Capacity=2;
    static constexpr int QueuePollMs=20;
    struct Stats {
        quint64 submittedFrames=0,sentFrames=0,submittedBytes=0,sentBytes=0;
        int peakOccupied=0,atDrain=0;
    };

    EncoderWorker(Control &control,qint64 frameBytes,WfsExportProfile::Recorder *producerProfile=nullptr)
        :control_(control),frameBytes_(frameBytes),producerProfile_(producerProfile)
    {
        if(frameBytes<=0 || quint64(frameBytes)>quint64((std::numeric_limits<qsizetype>::max)()))
            throw QStringLiteral("Invalid encoder worker frame size.");
    }
    EncoderWorker(const EncoderWorker&)=delete;
    EncoderWorker& operator=(const EncoderWorker&)=delete;
    ~EncoderWorker()
    {
        // Internal abort is separate from the UI's Cancel flag. A producer
        // error must stay an error, not turn into a successful cancellation.
        abort_.store(true);
        changed_.notify_all();
        if(thread_)thread_->wait();
    }

    void start(const QString &program,const QStringList &args)
    {
        if(thread_)throw QStringLiteral("Encoder worker already started.");
        // Use a Qt-managed thread so QProcess has its normal thread context.
        // The worker uses blocking QProcess APIs; it does not need exec().
        thread_.reset(QThread::create([this,program,args]{run(program,args);}));
        thread_->start();
        std::unique_lock<std::mutex> lock(mutex_);
        while(!ready_){
            checkLocked();
            changed_.wait_for(lock,std::chrono::milliseconds(QueuePollMs));
        }
        checkLocked();
    }

    // Check before expensive producer work, and again on every enqueue.
    void checkHealth()
    {
        std::lock_guard<std::mutex> lock(mutex_);
        checkLocked();
    }

    void send(const uchar *data,qint64 bytes)
    {
        using namespace WfsExportProfile;
        if(!data || bytes!=frameBytes_)throw QStringLiteral("Invalid encoder worker frame.");
        std::unique_lock<std::mutex> lock(mutex_);
        checkLocked();
        if(!ready_ || closing_)throw QStringLiteral("Encoder worker is not accepting frames.");
        if(occupied_==Capacity){
            Scope wait(producerProfile_,Stage::EncoderQueueWait);
            do{
                changed_.wait_for(lock,std::chrono::milliseconds(QueuePollMs));
                checkLocked();
            }while(occupied_==Capacity);
        }
        // Only this producer can reserve the next free slot. Keep it
        // unpublished until the copy completes, so the consumer cannot see
        // an incomplete frame. Occupied includes the consumer's in-flight slot.
        const int slot=write_;
        lock.unlock();
        {
            Scope copy(producerProfile_,Stage::EncoderQueueCopy);
            auto &buffer=slots_[slot];
            if(buffer.size()!=qsizetype(bytes))
                buffer=QByteArray(qsizetype(bytes),Qt::Uninitialized);
            std::memcpy(buffer.data(),data,std::size_t(bytes));
        }
        lock.lock();
        checkLocked();
        write_=(write_+1)%Capacity;
        ++occupied_;
        ++stats_.submittedFrames;
        stats_.submittedBytes+=quint64(bytes);
        stats_.peakOccupied=qMax(stats_.peakOccupied,occupied_);
        lock.unlock();
        changed_.notify_all();
    }

    // Producer is finished. Worker consumes all published slots in FIFO
    // order, closes stdin, verifies child exit, then joins before staging
    // can be inspected or removed. UI cancellation also reaches Process.
    void finish()
    {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            checkLocked();
            if(!ready_ || closing_)throw QStringLiteral("Invalid encoder worker drain.");
            stats_.atDrain=occupied_;
            closing_=true;
        }
        changed_.notify_all();
        thread_->wait();
        std::lock_guard<std::mutex> lock(mutex_);
        checkLocked();
        if(!finished_ || occupied_!=0 || stats_.sentFrames!=stats_.submittedFrames ||
            stats_.sentBytes!=stats_.submittedBytes)
            throw QStringLiteral("Encoder worker did not drain all submitted frames.");
    }

    // Only after finish() and join; worker recorder is not thread-safe.
    const Stats &stats() const{return stats_;}
    const WfsExportProfile::Recorder &profile() const{return workerProfile_;}

private:
    struct WorkerControl {
        struct CancelFlag {
            Control &owner;
            std::atomic_bool &abort;
            bool load() const{return owner.cancel.load() || abort.load();}
        } cancel;
    };

    void checkLocked() const
    {
        if(control_.cancel.load() || abort_.load())throw Cancelled{};
        if(error_)std::rethrow_exception(error_);
    }

    void run(const QString &program,const QStringList &args)
    {
        using namespace WfsExportProfile;
        try{
            Scope lifetime(&workerProfile_,Stage::EncoderWorker);
            WorkerControl local{{control_,abort_}};
            Process<WorkerControl,Cancelled> process(local,60000,&workerProfile_);
            timed(&workerProfile_,Stage::EncoderStart,[&]{process.start(program,args,true);});
            {
                std::lock_guard<std::mutex> lock(mutex_);
                ready_=true;
            }
            changed_.notify_all();
            for(;;){
                int slot=0;
                {
                    std::unique_lock<std::mutex> lock(mutex_);
                    checkLocked();
                    if(!occupied_ && !closing_){
                        Scope idle(&workerProfile_,Stage::EncoderWorkerIdle);
                        do{
                            changed_.wait_for(lock,std::chrono::milliseconds(QueuePollMs));
                            checkLocked();
                        }while(!occupied_ && !closing_);
                    }
                    if(!occupied_ && closing_)break;
                    slot=read_;
                }
                // Keep occupied_ unchanged during send: producer cannot
                // recycle this slot until the entire synchronous write drains.
                const auto &buffer=slots_[slot];
                timed(&workerProfile_,Stage::EncoderSend,[&]{
                    process.send(reinterpret_cast<const uchar*>(buffer.constData()),buffer.size());
                });
                {
                    std::lock_guard<std::mutex> lock(mutex_);
                    read_=(read_+1)%Capacity;
                    --occupied_;
                    ++stats_.sentFrames;
                    stats_.sentBytes+=quint64(frameBytes_);
                }
                changed_.notify_all();
            }
            timed(&workerProfile_,Stage::EncoderDrain,[&]{
                process.closeInput();process.finish(1200000);
            });
            {
                std::lock_guard<std::mutex> lock(mutex_);
                finished_=true;
            }
        }catch(...){
            {
                std::lock_guard<std::mutex> lock(mutex_);
                error_=std::current_exception();
            }
        }
        changed_.notify_all();
    }

    Control &control_;
    const qint64 frameBytes_;
    WfsExportProfile::Recorder *producerProfile_;
    WfsExportProfile::Recorder workerProfile_;
    std::array<QByteArray,Capacity> slots_;
    std::atomic_bool abort_{false};
    std::mutex mutex_;
    std::condition_variable changed_;
    std::unique_ptr<QThread> thread_;
    int read_=0,write_=0,occupied_=0;
    bool ready_=false,closing_=false,finished_=false;
    std::exception_ptr error_;
    Stats stats_;
};

} // namespace WfsExportIo
#endif // WFS_TIMELINE_EXPORT_PROCESS_H
