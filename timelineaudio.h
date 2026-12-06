#ifndef WFSTIMELINEAUDIO_H
#define WFSTIMELINEAUDIO_H
#include "timelineaudiorules.h"
#include "timelinepcmcache.h"
#include "timelineaudiopumppolicy.h"
#include <QByteArray>
#include "spectrumlinesresponse.h"
#include "timelineintervalindex.h"
#include <QObject>
#include <QJsonObject>
#include <QProcess>
#include <QTimer>
#include <QTemporaryDir>
#include <QFile>
#include <QAudioSink>
#include <QVector>
#include <QStringList>
#include <map>
#include <memory>
#include <atomic>
#include <QFutureWatcher>
#include <QElapsedTimer>
class TimelineAudio final : public QObject
{
    Q_OBJECT
public:
    explicit TimelineAudio(QObject *parent=nullptr);
    ~TimelineAudio() override;
    void setTimeline(const WfsProject::Timeline &timeline,bool preview);
    void importFile(const QString &path);
    bool importPending() const { return !importPath_.isEmpty(); }
    // Read-only scheduling hint for background Preview proxy work.
    bool preparingCache() const { return !decoding_.isEmpty() || !queue_.isEmpty(); }
    void cancelImport() { importPath_.clear(); }
    void reset();
    void suspend();
    void sync(qint64 position,bool playing,float volume);
    QVector<float> spectrum(qint64 position);
    double linesLevel(qint64 start,qint64 position,int points);
    WfsLines::ActivityProfile linesProfile() const{return linesLevels_.profile();}
    // Read-only sampled backend clock; does not drive transport.
    struct ClockSnapshot {
        bool hasRegions=false,hasSink=false,deviceFailed=false;
        quint64 epoch=0;
        qint64 anchorMs=-1,processedUs=-1;
        int state=-1,error=-1;
    };
    ClockSnapshot clockSnapshot() const;
    QJsonObject resourceSnapshot() const; // GUI-thread only; no PCM reads.
signals:
    void waveformReady(const QString &path,const QVector<float> &peaks);
    void imported(const QString &path,qint64 duration);
    void importFailed(const QString &reason);
    void notice(const QString &message);
private:
    struct Cache {
        QString filename;
        QVector<float> peaks;
        qint64 bytes=0,frames=0;
        quint64 id=0;
        bool ready=false,failed=false,readErrorReported=false;
    };
    void request(const QString &path);
    void startNext();
    struct ScanResult { bool ok=false; qint64 frames=0; QVector<float> peaks; };
    static ScanResult scanFile(const QString &path,const std::shared_ptr<std::atomic_bool> &cancel);
    void finish(bool success);
    void finalizeDecode(const ScanResult &result);
    QByteArray readFrames(Cache &entry,qint64 source,qint64 count);
    void completeImport(const QString &path,Cache &entry);
    enum class MixUse { Playback, Spectrum, Activity };
    QByteArray mix(qint64 startFrame,int frames,MixUse use);
    bool startSink(qint64 position,float volume);
    void suspendWithReason(const char *reason);
    void pump(bool timerCall);
    bool checkSink();
    void observeSinkState(QAudio::State state);
    void tracePump(const char *event,const char *reason="");
    QJsonObject pumpSnapshot() const;
    QTimer pumpTimer_;
    QElapsedTimer sinkClock_;
    WfsAudioPump::Ledger ledger_;
    WfsAudioPump::Intervals pumpIntervals_,syncIntervals_;
    WfsAudioPump::IdleMonitor idleMonitor_;
    qint64 timerCalls_=0,writeCalls_=0,shortWrites_=0,zeroWrites_=0,writeFailures_=0;
    qint64 generatedBytes_=0,acceptedBytes_=0,discardedPendingBytes_=0;
    qint64 pumpWorkUs_=0,maxPumpWorkUs_=0,maxQueuedBytes_=0,driftResets_=0,maxAbsDriftUs_=0;
    qint64 lastTimelineMs_=-1,lastPumpTraceUs_=-1;
    bool observingSink_=false;
    WfsLines::ActivityBank linesLevels_;
    QTemporaryDir directory_;
    std::map<QString,std::unique_ptr<Cache>> cache_;
    QStringList queue_;
    QString decoding_,importPath_;
    QProcess decoder_;
    QTimer decodeTimeout_;
    QFutureWatcher<ScanResult> *scanner_=nullptr;
    std::shared_ptr<std::atomic_bool> scanCancel_;
    qint64 decodeLimit_=0,decodeFreeBytes_=-1;
    QString decodeFailureReason_;
    WfsPcmCache::Blocks pcmBlocks_;
    qint64 pcmReadNs_=0,pcmMaxReadNs_=0,mixNs_=0,maxMixNs_=0;
    quint64 mixPlaybackCalls_=0,mixSpectrumCalls_=0,mixActivityCalls_=0,underrunTransitions_=0;
    bool lastUnderrun_=false;
    QElapsedTimer driftClock_;
    std::vector<WfsAudioRules::Region> regions_;
    WfsIntervals::Index regionIndex_;
    std::unique_ptr<QAudioSink> sink_;
    QIODevice *output_=nullptr;
    QByteArray pending_;
    qint64 cursor_=0,anchor_=0,totalBytes_=0;
    quint64 sinkEpoch_=0;
    quint64 serial_=0;
    bool resetting_=false,decodeFailed_=false,deviceFailed_=false;
};
#endif
