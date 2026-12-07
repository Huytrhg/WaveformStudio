#ifndef WFSTIMELINEAUDIO_H
#define WFSTIMELINEAUDIO_H
#include "timelineaudiorules.h"
#include "timelinepcmcache.h"
#include "timelineaudiopumppolicy.h"
#include "timelineaudioservicepolicy.h"
#include "timelinewaveform.h"
#include "timelinespectrumfft.h"
#include <QMetaType>
#include <QThread>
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
Q_DECLARE_METATYPE(WfsWaveform::Ptr)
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
    WfsTimelineFft::Bands spectrumBands(qint64 position);
    // GUI-thread only. After an analysis read error, a prior raw window
    // may contain missing samples; retry with a full cache reset on seeks.
    bool analysisSamplesReusable() const {
        const auto &stats=pcmBlocks_.stats();
        return stats.readFailures==0&&stats.requestFailures==0;
    }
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
    void waveformReady(const QString &path,const WfsWaveform::Ptr &waveform);
    void imported(const QString &path,qint64 duration);
    void importFailed(const QString &reason);
    void notice(const QString &message);
private:
    struct Cache {
        QString filename;
        WfsWaveform::Ptr waveform;
        qint64 bytes=0,frames=0,scanNs=0;
        quint64 id=0;
        bool ready=false,failed=false,readErrorReported=false;
    };
    void request(const QString &path);
    void startNext();
    struct ScanResult { bool ok=false; qint64 frames=0,scanNs=0; WfsWaveform::Ptr waveform; };
    static ScanResult scanFile(const QString &path,const std::shared_ptr<std::atomic_bool> &cancel);
    void finish(bool success);
    void finalizeDecode(const ScanResult &result);
    QByteArray readFrames(Cache &entry,qint64 source,qint64 count);
    void completeImport(const QString &path,Cache &entry);
    enum class MixUse { Spectrum, Activity };
    QByteArray mix(qint64 startFrame,int frames,MixUse use);
    void suspendWithReason(const char *reason);
    void publishPlaybackPlan();
    class Service;
    QThread serviceThread_;
    Service *service_=nullptr;
    bool servicePlaying_=false,serviceFailureReported_=false;
    WfsAudioPump::Intervals guiSyncIntervals_;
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
    WfsPcmCache::Blocks pcmBlocks_{WfsAudioService::AnalysisBlocks};
    qint64 pcmReadNs_=0,pcmMaxReadNs_=0,mixNs_=0,maxMixNs_=0;
    quint64 mixSpectrumCalls_=0,mixActivityCalls_=0;
    quint64 fftCalls_=0,fftZeroMono_=0;
    qint64 fftNs_=0,fftMaxNs_=0;
    std::vector<WfsAudioRules::Region> regions_;
    WfsIntervals::Index regionIndex_;
    qint64 totalBytes_=0;
    quint64 serial_=0;
    bool resetting_=false,decodeFailed_=false;
};
#endif
