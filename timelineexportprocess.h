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
    static constexpr qint64 EncoderQueueMaxBytes = 64 * 1024 * 1024;
    struct EncoderStats {
        qint64 limit=0,peakPending=0,pendingAtDrain=0;
        quint64 frames=0,bytes=0,returnedPending=0;
    };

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

    // Opt in before starting the encoder. The bound covers Qt pending bytes,
    // not OS pipe memory or codec buffers. Zero retains per-frame draining.
    void configureEncoderQueue(qint64 frameBytes, bool buffered)
    {
        if (p_.state()!=QProcess::NotRunning || frameBytes<=0 ||
            frameBytes>EncoderQueueMaxBytes)
            fail(QStringLiteral("Invalid encoder queue configuration."));
        encoderFrameBytes_=frameBytes;
        encoderStats_.limit=buffered?qMin(2*frameBytes,EncoderQueueMaxBytes):0;
    }

    const EncoderStats &encoderStats() const {return encoderStats_;}

    // QProcess::write copies the caller's bytes into Qt-owned storage. Once
    // send returns, borrowed decoder/compose storage may safely be reused.
    // With buffering enabled, leave at most the configured pending budget
    // across calls; never queue an extra frame outside QProcess.
    void send(const uchar *data, qint64 bytes)
    {
        if (!data || bytes<=0 || (encoderFrameBytes_ && bytes!=encoderFrameBytes_))
            fail(QStringLiteral("Invalid encoder frame size."));
        if (encoderStats_.limit>0)
            waitEncoderPendingAtMost(encoderStats_.limit-bytes);
        qint64 offset = 0;
        while (offset < bytes) {
            checkEncoder();
            const auto n = WfsExportProfile::timed(profile_,WfsExportProfile::Stage::EncoderWrite,[&]{
                return p_.write(reinterpret_cast<const char *>(data) + offset, bytes - offset);
            });
            if (n <= 0 || n > bytes-offset)
                fail(QStringLiteral("Cannot send frame to encoder."));
            offset += n;
            observeEncoderPending();
            if (!encoderStats_.limit) waitEncoderPendingAtMost(0);
        }
        if (encoderStats_.limit && p_.bytesToWrite()>0) {
            // Service synchronous Qt I/O even on a worker without an event
            // loop. A zero-time poll is not an idle timeout or a write error.
            WfsExportProfile::timed(profile_,WfsExportProfile::Stage::EncoderWait,[&]{
                p_.waitForBytesWritten(0);
            });
        }
        checkEncoder();
        observeEncoderPending();
        ++encoderStats_.frames;
        encoderStats_.bytes+=quint64(bytes);
        if (p_.bytesToWrite()>0) ++encoderStats_.returnedPending;
    }

    // Explicitly drain before signaling EOF; failures and Cancel propagate
    // instead of silently dropping pending bytes on a stopped process.
    void flushEncoder()
    {
        encoderStats_.pendingAtDrain=p_.bytesToWrite();
        waitEncoderPendingAtMost(0);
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
    void checkEncoder()
    {
        checkCancellation();
        drainError();
        if (encoderWriteFailed_ || p_.error()==QProcess::WriteError)
            fail(QStringLiteral("Cannot send frame to encoder: ")+p_.errorString());
        if (p_.state()!=QProcess::Running)
            fail(QStringLiteral("Video encoder stopped early."));
    }

    void observeEncoderPending()
    {
        const qint64 pending=p_.bytesToWrite();
        encoderStats_.peakPending=qMax(encoderStats_.peakPending,pending);
        if (encoderStats_.limit && pending>encoderStats_.limit)
            fail(QStringLiteral("Encoder pending buffer exceeded its limit."));
    }

    void waitEncoderPendingAtMost(qint64 threshold)
    {
        QElapsedTimer idle;
        idle.start();
        checkEncoder();
        while (p_.bytesToWrite()>threshold) {
            checkEncoder();
            const qint64 before=p_.bytesToWrite();
            WfsExportProfile::timed(profile_,WfsExportProfile::Stage::EncoderWait,[&]{
                p_.waitForBytesWritten(PollMs);
            });
            checkEncoder();
            if (p_.bytesToWrite()<before) idle.restart();
            else if (idle.elapsed()>=60000)
                fail(QStringLiteral("Video encoder timed out."));
        }
    }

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
    bool encoderWriteFailed_=false;
    qint64 encoderFrameBytes_=0;
    EncoderStats encoderStats_;
};

} // namespace WfsExportIo
#endif // WFS_TIMELINE_EXPORT_PROCESS_H
