#include "timelineaudio.h"
#include "timelinespectrumfft.h"
#include <QAudioFormat>
#include <QAudioDevice>
#include <QMediaDevices>
#include <QFileInfo>
#include <QStorageInfo>
#include <QIODevice>
#include <QDebug>
#include <QtEndian>
#include <QtConcurrent/QtConcurrentRun>
#include <complex>
#include <cmath>
#include <algorithm>
namespace {
using namespace WfsAudioRules;
constexpr qint64 PerSourceLimit=WfsPcmCache::PerSourceLimit, CacheLimit=WfsPcmCache::DiskLimit;
static_assert(WfsPcmCache::BytesPerFrame==BytesPerFrame && WfsPcmCache::BlockFrames==SampleRate);
static_assert(WfsAudioPump::BytesPerFrame==BytesPerFrame && WfsAudioPump::FramesPerMs==FramesPerMs);
using WfsTimelineFft::FftSize;
QString pathText(const std::string &s){return QString::fromUtf8(s.data(),int(s.size()));}
}
using namespace WfsAudioRules;
TimelineAudio::TimelineAudio(QObject *parent):QObject(parent)
{
    // Keep feeding the sink between GUI transport ticks, without sharing the
    // GUI-confined PCM cache or performing IO on a native audio thread.
    pumpTimer_.setInterval(WfsAudioPump::IntervalMs);
    pumpTimer_.setTimerType(Qt::PreciseTimer);
    connect(&pumpTimer_,&QTimer::timeout,this,[this]{pump(true);});
    decoder_.setProcessChannelMode(QProcess::SeparateChannels);
    decodeTimeout_.setSingleShot(true);decodeTimeout_.setInterval(600000);
    connect(&decodeTimeout_,&QTimer::timeout,this,[this]{decodeFailed_=true;decoder_.kill();});
    connect(&decoder_,&QProcess::readyReadStandardOutput,this,[this]{decoder_.readAllStandardOutput();});
    connect(&decoder_,&QProcess::readyReadStandardError,this,[this]{decoder_.readAllStandardError();});
    connect(&decoder_,qOverload<int,QProcess::ExitStatus>(&QProcess::finished),this,
        [this](int code,QProcess::ExitStatus status){finish(code==0 && status==QProcess::NormalExit);});
    connect(&decoder_,&QProcess::errorOccurred,this,[this](QProcess::ProcessError error){
        if(error==QProcess::FailedToStart)finish(false);
    });
}
TimelineAudio::~TimelineAudio(){reset();}
void TimelineAudio::reset()
{
    suspendWithReason("reset");resetting_=true;decodeTimeout_.stop();queue_.clear();importPath_.clear();
    if(decoder_.state()!=QProcess::NotRunning){decoder_.kill();decoder_.waitForFinished(1000);}
    decoder_.readAllStandardOutput();decoder_.readAllStandardError();
    if(scanner_){
        scanCancel_->store(true);scanner_->disconnect(this);scanner_->future().waitForFinished();
        delete scanner_;scanner_=nullptr;scanCancel_.reset();
    }
    decoding_.clear();
    pcmBlocks_.clear();pcmReadNs_=pcmMaxReadNs_=mixNs_=maxMixNs_=0;
    mixPlaybackCalls_=mixSpectrumCalls_=mixActivityCalls_=underrunTransitions_=0;lastUnderrun_=false;
    decodeLimit_=0;decodeFreeBytes_=-1;decodeFailureReason_.clear();
    ledger_={};pumpIntervals_={};syncIntervals_={};idleMonitor_={};
    timerCalls_=writeCalls_=shortWrites_=zeroWrites_=writeFailures_=0;
    generatedBytes_=acceptedBytes_=discardedPendingBytes_=0;
    pumpWorkUs_=maxPumpWorkUs_=maxQueuedBytes_=driftResets_=maxAbsDriftUs_=0;
    lastTimelineMs_=lastPumpTraceUs_=-1;
    for(auto &pair:cache_)QFile::remove(pair.second->filename);
    linesLevels_.reset();cache_.clear();regions_.clear();regionIndex_.rebuild(regions_,FramesPerMs);totalBytes_=0;deviceFailed_=false;resetting_=false;
}
void TimelineAudio::setTimeline(const WfsProject::Timeline &timeline,bool preview)
{
    auto next=preview?WfsAudioRules::build(timeline,WfsVideoPlan::build(timeline)):std::vector<Region>{};
    if(next!=regions_){linesLevels_.reset();suspendWithReason("regions-changed");regions_=std::move(next);regionIndex_.rebuild(regions_,FramesPerMs);}
    for(const auto &track:timeline.tracks){
        const auto kind=WfsProject::effectiveTrackKind(track);
        if(kind!="Audio" && !(preview && kind=="Video"))continue;
        for(const auto &clip:track.clips){
            const QString path=pathText(clip.path);
            if(path.isEmpty())continue;
            request(path);
        }
    }
}
void TimelineAudio::importFile(const QString &path)
{
    if(importPending())return;
    importPath_=path;
    auto it=cache_.find(path);
    if(it!=cache_.end()){
        if(it->second->ready){completeImport(path,*it->second);return;}
        if(it->second->failed)cache_.erase(it);
    }
    request(path);
}
void TimelineAudio::request(const QString &path)
{
    if(path.isEmpty() || cache_.count(path))return;
    cache_[path]=std::make_unique<Cache>();
    queue_.append(path);startNext();
}
void TimelineAudio::startNext()
{
    if(resetting_ || !decoding_.isEmpty() || decoder_.state()!=QProcess::NotRunning || queue_.isEmpty())return;
    decoding_=queue_.takeFirst();
    auto &entry=*cache_.at(decoding_);
    entry.id=++serial_;
    entry.filename=directory_.filePath(QString("pcm-%1.raw").arg(entry.id));
    decodeFailed_=false;decodeFailureReason_.clear();
    const QStorageInfo storage(directory_.path());
    decodeFreeBytes_=directory_.isValid()&&storage.isValid()&&storage.isReady()?storage.bytesAvailable():-1;
    decodeLimit_=WfsPcmCache::decodeBudget(totalBytes_,decodeFreeBytes_);
    const QString ffmpeg=QStringLiteral("C:/ffmpeg/bin/ffmpeg.exe");
    if(!directory_.isValid() || !QFileInfo(ffmpeg).isFile() || !QFileInfo(decoding_).isFile()){
        decodeFailureReason_=QStringLiteral("source-or-decoder-unavailable");finish(false);return;
    }
    if(decodeLimit_<=BytesPerFrame){
        decodeFailureReason_=QStringLiteral("disk-budget-or-free-space");finish(false);return;
    }
    qInfo().noquote()<<"WFS-OPT4.4a pcm-prepare"
        <<"source="<<QFileInfo(decoding_).fileName()<<"limitBytes="<<decodeLimit_
        <<"readyDiskBytes="<<totalBytes_<<"freeBytes="<<decodeFreeBytes_;
    emit notice(tr("Preparing audio cache: %1").arg(QFileInfo(decoding_).fileName()));
    decoder_.setProgram(ffmpeg);
    // FFmpeg writes PCM directly to disk, not into the GUI event queue.
    // The extra byte allowance lets us detect a truncated cache rather than treating it as complete.
    decoder_.setArguments({"-hide_banner","-loglevel","error","-nostdin","-y","-threads","1","-filter_threads","1","-i",decoding_,
        "-map","0:a:0","-vn","-ac","2","-ar","48000","-f","s16le","-acodec","pcm_s16le",
        "-fs",QString::number(decodeLimit_+BytesPerFrame),entry.filename});
    decodeTimeout_.start();decoder_.start();
}
TimelineAudio::ScanResult TimelineAudio::scanFile(const QString &path,const std::shared_ptr<std::atomic_bool> &cancel)
{
    ScanResult result;QFile file(path);
    if(!file.open(QIODevice::ReadOnly) || file.size()<=0 || file.size()%BytesPerFrame)return result;
    float peak=0;
    while(!file.atEnd() && !cancel->load()){
        const auto data=file.read(65536);
        if(data.isEmpty() || data.size()%BytesPerFrame)return ScanResult{};
        const auto *raw=reinterpret_cast<const uchar*>(data.constData());
        for(qsizetype i=0;i<data.size();i+=BytesPerFrame){
            const float l=float(qFromLittleEndian<qint16>(raw+i))/32768.0f;
            const float r=float(qFromLittleEndian<qint16>(raw+i+2))/32768.0f;
            peak=std::max(peak,std::max(std::abs(l),std::abs(r)));
            if(++result.frames%(SampleRate/10)==0){result.peaks.append(peak);peak=0;}
        }
    }
    if(cancel->load() || result.frames*BytesPerFrame!=file.size())return ScanResult{};
    if(result.frames%(SampleRate/10)!=0)result.peaks.append(peak);
    result.ok=result.frames>0;
    return result;
}
void TimelineAudio::finish(bool success)
{
    if(resetting_ || decoding_.isEmpty() || scanner_)return;
    decodeTimeout_.stop();decoder_.readAllStandardOutput();decoder_.readAllStandardError();
    const auto &entry=*cache_.at(decoding_);
    const qint64 size=QFileInfo(entry.filename).size();
    if(!success || decodeFailed_ || size<=0 || size>decodeLimit_){
        if(decodeFailureReason_.isEmpty())decodeFailureReason_=size>decodeLimit_?QStringLiteral("pcm-limit-exceeded"):
            decodeFailed_?QStringLiteral("decode-timeout"):QStringLiteral("decode-failed-or-no-audio");
        finalizeDecode(ScanResult{});return;
    }
    scanCancel_=std::make_shared<std::atomic_bool>(false);
    scanner_=new QFutureWatcher<ScanResult>(this);
    auto *watcher=scanner_;
    connect(watcher,&QFutureWatcher<ScanResult>::finished,this,[this,watcher]{
        if(scanner_!=watcher)return;
        const auto result=watcher->result();
        scanner_=nullptr;scanCancel_.reset();watcher->deleteLater();finalizeDecode(result);
    });
    const auto path=entry.filename;const auto cancel=scanCancel_;
    watcher->setFuture(QtConcurrent::run([path,cancel]{return TimelineAudio::scanFile(path,cancel);}));
}
void TimelineAudio::finalizeDecode(const ScanResult &result)
{
    if(resetting_ || decoding_.isEmpty())return;
    const QString path=decoding_;decoding_.clear();auto &entry=*cache_.at(path);
    // Do not retain one open QFile handle for every decoded source.
    QFile verify(entry.filename);
    const bool readable=result.ok&&result.frames*BytesPerFrame<=decodeLimit_&&
        verify.open(QIODevice::ReadOnly)&&verify.size()==result.frames*BytesPerFrame;
    verify.close();
    if(readable){
        entry.frames=result.frames;entry.bytes=result.frames*BytesPerFrame;totalBytes_+=entry.bytes;
        entry.peaks=result.peaks;entry.ready=true;linesLevels_.reset();
        qInfo().noquote()<<"WFS-OPT4.4a pcm-ready"<<"source="<<QFileInfo(path).fileName()
            <<"bytes="<<entry.bytes<<"readyDiskBytes="<<totalBytes_;
        emit waveformReady(path,entry.peaks);
        emit notice(tr("Audio cache ready: %1").arg(QFileInfo(path).fileName()));
        if(importPath_==path)completeImport(path,entry);
    }else{
        entry.failed=true;QFile::remove(entry.filename);
        if(decodeFailureReason_.isEmpty())decodeFailureReason_=QStringLiteral("pcm-validation-failed");
        qWarning().noquote()<<"WFS-OPT4.4a pcm-unavailable"<<"source="<<QFileInfo(path).fileName()
            <<"reason="<<decodeFailureReason_<<"limitBytes="<<decodeLimit_
            <<"readyDiskBytes="<<totalBytes_<<"freeBytes="<<decodeFreeBytes_;
        const QString reason=decodeFailureReason_=="disk-budget-or-free-space"||decodeFailureReason_=="pcm-limit-exceeded"
            ?tr("Audio PCM disk budget or free space exceeded: %1").arg(QFileInfo(path).fileName())
            :tr("No readable audio, FFmpeg unavailable, or PCM cache validation failed: %1").arg(QFileInfo(path).fileName());
        if(importPath_==path){importPath_.clear();emit importFailed(reason);}
        else emit notice(reason);
    }
    QTimer::singleShot(0,this,[this]{startNext();});
}
QByteArray TimelineAudio::readFrames(Cache &entry,qint64 source,qint64 count)
{
    if(source<0||source>=entry.frames||count<=0)return {};
    count=qMin(count,entry.frames-source);
    QByteArray result;result.resize(qsizetype(count*BytesPerFrame));
    const bool ok=pcmBlocks_.read(entry.id,entry.frames,source,count,result.data(),
        [this,&entry](std::uint64_t,WfsPcmCache::Time first,char *dest,std::size_t bytes){
            QElapsedTimer timer;timer.start();
            QFile file(entry.filename);
            bool loaded=file.open(QIODevice::ReadOnly)&&file.size()==entry.bytes&&
                file.seek(qint64(first)*BytesPerFrame);
            qint64 done=0;
            while(loaded&&done<qint64(bytes)){
                const qint64 n=file.read(dest+done,qint64(bytes)-done);
                if(n<=0){loaded=false;break;}done+=n;
            }
            file.close();
            const qint64 ns=timer.nsecsElapsed();pcmReadNs_+=ns;pcmMaxReadNs_=qMax(pcmMaxReadNs_,ns);
            return loaded&&done==qint64(bytes);
        });
    if(!ok){
        if(!entry.readErrorReported){
            entry.readErrorReported=true;
            qWarning().noquote()<<"WFS-OPT4.4a pcm-read-failed"<<"sourceId="<<entry.id
                <<"sourceFrame="<<source<<"frames="<<count;
        }
        return {};
    }
    return result;
}
void TimelineAudio::completeImport(const QString &path,Cache &entry)
{
    importPath_.clear();
    const qint64 duration=(entry.frames+FramesPerMs-1)/FramesPerMs;
    if(duration<=0 || duration>WfsProject::MaxTime){emit importFailed(tr("Audio duration is outside Timeline limits."));return;}
    emit imported(path,duration);
}
QByteArray TimelineAudio::mix(qint64 startFrame,int frames,MixUse use)
{
    QElapsedTimer timer;timer.start();
    switch(use){
        case MixUse::Playback:++mixPlaybackCalls_;break;
        case MixUse::Spectrum:++mixSpectrumCalls_;break;
        case MixUse::Activity:++mixActivityCalls_;break;
    }
    std::vector<float> sum(std::size_t(frames)*Channels,0.0f);
    for(const auto i:regionIndex_.overlap(startFrame,startFrame+frames)){
        const auto &r=regions_[i];
        const qint64 begin=qMax(startFrame,qint64(r.start*FramesPerMs));
        const qint64 end=qMin(startFrame+frames,qint64(r.end*FramesPerMs));
        if(begin>=end)continue;
        const auto it=cache_.find(pathText(r.path));
        if(it==cache_.end() || !it->second->ready)continue;
        auto &entry=*it->second;
        const qint64 source=qint64(r.sourceIn*FramesPerMs)+begin-qint64(r.start*FramesPerMs);
        if(source<0 || source>=entry.frames)continue;
        const auto raw=readFrames(entry,source,end-begin);
        const auto *data=reinterpret_cast<const uchar*>(raw.constData());
        const qint64 count=raw.size()/BytesPerFrame;
        for(qint64 i=0;i<count;++i){
            const float gain=gainAtFrame(r,begin+i);
            const auto offset=std::size_t(begin-startFrame+i)*Channels;
            sum[offset]+=float(qFromLittleEndian<qint16>(data+i*BytesPerFrame))/32768.0f*gain;
            sum[offset+1]+=float(qFromLittleEndian<qint16>(data+i*BytesPerFrame+2))/32768.0f*gain;
        }
    }
    QByteArray pcm(frames*BytesPerFrame,'\0');
    auto *dest=reinterpret_cast<uchar*>(pcm.data());
    for(std::size_t i=0;i<sum.size();++i)qToLittleEndian<qint16>(toPcm(sum[i]),dest+i*2);
    const auto ns=timer.nsecsElapsed();mixNs_+=ns;maxMixNs_=qMax(maxMixNs_,ns);
    return pcm;
}
void TimelineAudio::suspend()
{
    suspendWithReason("transport");
}
void TimelineAudio::suspendWithReason(const char *reason)
{
    pumpTimer_.stop();
    const bool wasStarted=sink_ && output_;
    if(wasStarted && sinkClock_.isValid()){
        observeSinkState(sink_->state());
        tracePump("sink-stop",reason);
        idleMonitor_.endEpoch(sinkClock_.nsecsElapsed()/1000);
    }
    observingSink_=false;
    if(sink_){sink_->disconnect(this);sink_->reset();}
    discardedPendingBytes_+=qint64(pending_.size());
    output_=nullptr;sink_.reset();pending_.clear();driftClock_.invalidate();lastUnderrun_=false;
    sinkClock_.invalidate();ledger_={};pumpIntervals_.newEpoch();syncIntervals_.newEpoch();
    lastTimelineMs_=lastPumpTraceUs_=-1;
    if(wasStarted)qInfo().noquote()<<"WFS-AV audio-stop"
        <<"epoch="<<sinkEpoch_<<"reason="<<reason;
}

TimelineAudio::ClockSnapshot TimelineAudio::clockSnapshot() const
{
    ClockSnapshot out;
    out.hasRegions=!regions_.empty();out.deviceFailed=deviceFailed_;
    if(!sink_ || !output_)return out;
    out.hasSink=true;out.epoch=sinkEpoch_;
    out.anchorMs=anchor_/FramesPerMs;out.processedUs=sink_->processedUSecs();
    out.state=int(sink_->state());out.error=int(sink_->error());
    return out;
}
QJsonObject TimelineAudio::resourceSnapshot() const
{
    qint64 ready=0,failed=0,peaks=0;
    for(const auto &pair:cache_){
        const auto &entry=*pair.second;
        ready+=entry.ready;failed+=entry.failed;
        peaks+=qint64(entry.peaks.size())*qint64(sizeof(float));
    }
    const auto &s=pcmBlocks_.stats();
    const QJsonObject pcmProfile{
        {"blocks",qint64(pcmBlocks_.size())},{"blockLimit",qint64(WfsPcmCache::BlockLimit)},
        {"blockBytes",qint64(WfsPcmCache::BlockBytes)},
        {"limitBytes",qint64(WfsPcmCache::BlockLimit*WfsPcmCache::BlockBytes)},
        {"residentBytes",qint64(s.residentBytes)},{"peakResidentBytes",qint64(s.peakResidentBytes)},
        {"requests",qint64(s.requests)},{"requestedBytes",qint64(s.requestedBytes)},
        {"blockHits",qint64(s.blockHits)},{"blockMisses",qint64(s.blockMisses)},
        {"loadedBytes",qint64(s.loadedBytes)},{"evictions",qint64(s.evictions)},
        {"readFailures",qint64(s.readFailures)},{"requestFailures",qint64(s.requestFailures)},
        {"readNs",pcmReadNs_},{"maxReadNs",pcmMaxReadNs_}};
    const QJsonObject mixProfile{
        {"playbackCalls",qint64(mixPlaybackCalls_)},{"spectrumCalls",qint64(mixSpectrumCalls_)},
        {"activityCalls",qint64(mixActivityCalls_)},{"totalNs",mixNs_},{"maxNs",maxMixNs_},
        {"underrunTransitions",qint64(underrunTransitions_)}};
    // totalBytes_ counts successfully published PCM files on disk, not RAM
    // or a staging decode. Peak vectors may share storage with TimelineWidget.
    return {{"sources",qint64(cache_.size())},{"ready",ready},{"failed",failed},
        {"queued",qint64(queue_.size())},{"decodingOrScanning",!decoding_.isEmpty()},
        {"scanning",scanner_!=nullptr},{"regions",qint64(regions_.size())},
        {"readyPcmDiskBytes",totalBytes_},{"perSourceLimitBytes",PerSourceLimit},
        {"cacheLimitBytes",CacheLimit},{"peakPayloadBytes",peaks},
        {"readAheadPayloadBytes",qint64(s.residentBytes)},{"pendingPayloadBytes",qint64(pending_.size())},
        {"pcmReadAhead",pcmProfile},{"mixProfile",mixProfile},{"pumpProfile",pumpSnapshot()},
        {"diskReserveBytes",qint64(WfsPcmCache::FreeReserve)},{"lastDecodeFreeBytes",decodeFreeBytes_},
        {"decodeLimitBytes",decodeLimit_},
        {"sinkActive",sink_!=nullptr},{"deviceFailed",deviceFailed_}};
}

QJsonObject TimelineAudio::pumpSnapshot() const
{
    const auto interval=[](const WfsAudioPump::Intervals &s){
        return QJsonObject{{"calls",qint64(s.calls)},{"gaps",qint64(s.gaps)},
            {"totalGapUs",qint64(s.totalUs)},{"maxGapUs",qint64(s.maxUs)},
            {"over40ms",qint64(s.over40ms)},{"over100ms",qint64(s.over100ms)},{"over200ms",qint64(s.over200ms)}};
    };
    const qint64 now=sinkClock_.isValid()?sinkClock_.nsecsElapsed()/1000:0;
    const qint64 capacity=sink_?qint64(sink_->bufferSize()):0;
    const int state=sink_?int(sink_->state()):-1;
    const bool canRead=state==int(QAudio::ActiveState)||state==int(QAudio::IdleState);
    const qint64 free=canRead?qint64(sink_->bytesFree()):-1;
    const qint64 queued=free>=0&&free<=capacity?capacity-free:-1;
    const auto processed=sink_?sink_->processedUSecs():qint64(-1);
    return {{"pump",interval(pumpIntervals_)},{"sync",interval(syncIntervals_)},
        {"timerCalls",timerCalls_},{"timerActive",pumpTimer_.isActive()},
        {"workUs",pumpWorkUs_},{"maxWorkUs",maxPumpWorkUs_},
        {"writeCalls",writeCalls_},{"shortWrites",shortWrites_},{"zeroWrites",zeroWrites_},{"writeFailures",writeFailures_},
        {"generatedBytes",generatedBytes_},{"acceptedBytes",acceptedBytes_},{"discardedPendingBytes",discardedPendingBytes_},
        {"pendingBytes",qint64(pending_.size())},
        {"byteAccountingOk",generatedBytes_==acceptedBytes_+discardedPendingBytes_+qint64(pending_.size())&&
            ledger_.pending()==qint64(pending_.size())},
        {"requestedBufferBytes",qint64(WfsAudioPump::BufferBytes)},{"requestedTargetBytes",qint64(WfsAudioPump::TargetBytes)},
        {"bufferBytes",capacity},{"targetBytes",qint64(WfsAudioPump::align(std::min<WfsAudioPump::Count>(capacity,WfsAudioPump::TargetBytes)))},
        {"freeBytes",free},{"queuedBytes",queued},{"maxQueuedBytes",maxQueuedBytes_},
        {"observedStateChanges",qint64(idleMonitor_.changes)},
        {"idleTransitions",qint64(idleMonitor_.entries)},{"observedIdleUs",qint64(idleMonitor_.duration(now))},
        {"maxObservedIdleUs",qint64(idleMonitor_.longest(now))},
        {"driftResets",driftResets_},{"maxAbsDriftUs",maxAbsDriftUs_},
        {"epoch",qint64(sinkEpoch_)},{"epochWallUs",sinkClock_.isValid()?now:qint64(-1)},
        {"epochGeneratedBytes",qint64(ledger_.generated)},{"epochAcceptedBytes",qint64(ledger_.accepted)},
        {"processedUs",processed},{"sinkElapsedUs",sink_?sink_->elapsedUSecs():qint64(-1)},
        {"acceptedMinusProcessedBytesEstimate",processed>=0?qint64(ledger_.accepted)-processed*(SampleRate*BytesPerFrame)/1000000:qint64(-1)},
        {"wallMinusProcessedUs",sinkClock_.isValid()&&processed>=0?now-processed:qint64(-1)},
        {"timelineMs",lastTimelineMs_},{"syncAgeUs",syncIntervals_.last>=0?now-syncIntervals_.last:qint64(-1)},
        {"state",state},{"error",sink_?int(sink_->error()):-1}};
}

void TimelineAudio::observeSinkState(QAudio::State state)
{
    if(!observingSink_||!sinkClock_.isValid())return;
    using WfsAudioPump::State;
    // An initial Active notification may precede the first accepted byte.
    // Count starvation only after actual playback has started.
    const auto mapped=state==QAudio::IdleState?State::Idle:
        state==QAudio::ActiveState&&ledger_.accepted>0?State::Active:State::Other;
    idleMonitor_.observe(mapped,sinkClock_.nsecsElapsed()/1000);
}

void TimelineAudio::tracePump(const char *event,const char *reason)
{
    if(!sink_||!sinkClock_.isValid())return;
    const qint64 now=sinkClock_.nsecsElapsed()/1000;
    const bool periodic=qstrcmp(event,"sample")==0;
    if(periodic && lastPumpTraceUs_>=0 && now-lastPumpTraceUs_<5000000)return;
    lastPumpTraceUs_=now;
    const auto processed=sink_->processedUSecs();
    const qint64 capacity=sink_->bufferSize();
    const auto state=sink_->state();
    const qint64 free=state==QAudio::ActiveState||state==QAudio::IdleState?sink_->bytesFree():-1;
    qInfo().noquote()<<"WFS-OPT4.4a.1"<<event<<"reason="<<reason<<"epoch="<<sinkEpoch_
        <<"wallUs="<<now<<"processedUs="<<processed<<"sinkElapsedUs="<<sink_->elapsedUSecs()
        <<"wallMinusProcessedUs="<<now-processed<<"timelineMs="<<lastTimelineMs_
        <<"syncAgeUs="<<(syncIntervals_.last>=0?now-syncIntervals_.last:-1)
        <<"anchorMs="<<anchor_/FramesPerMs<<"epochGeneratedBytes="<<ledger_.generated
        <<"epochAcceptedBytes="<<ledger_.accepted<<"pendingBytes="<<pending_.size()
        <<"acceptedMinusProcessedBytesEstimate="<<(processed>=0?qint64(ledger_.accepted)-processed*(SampleRate*BytesPerFrame)/1000000:qint64(-1))
        <<"bufferBytes="<<capacity<<"freeBytes="<<free<<"queuedBytes="<<(free>=0&&free<=capacity?capacity-free:-1)
        <<"state="<<int(state)<<"error="<<int(sink_->error())
        <<"pumpCalls="<<pumpIntervals_.calls<<"timerCalls="<<timerCalls_
        <<"maxPumpGapUs="<<pumpIntervals_.maxUs<<"pumpGapsOver100ms="<<pumpIntervals_.over100ms
        <<"maxSyncGapUs="<<syncIntervals_.maxUs<<"maxPumpWorkUs="<<maxPumpWorkUs_
        <<"idleTransitions="<<idleMonitor_.entries<<"observedIdleUs="<<idleMonitor_.duration(now)
        <<"maxObservedIdleUs="<<idleMonitor_.longest(now)<<"maxQueuedBytes="<<maxQueuedBytes_
        <<"byteAccountingOk="<<(generatedBytes_==acceptedBytes_+discardedPendingBytes_+qint64(pending_.size())&&ledger_.pending()==qint64(pending_.size()))
        <<"shortWrites="<<shortWrites_<<"zeroWrites="<<zeroWrites_<<"writeFailures="<<writeFailures_
        <<"driftResets="<<driftResets_<<"maxAbsDriftUs="<<maxAbsDriftUs_;
}

bool TimelineAudio::checkSink()
{
    if(!sink_||!output_)return false;
    observeSinkState(sink_->state());
    const auto error=sink_->error();
    const bool underrun=error==QAudio::UnderrunError;
    if(underrun&&!lastUnderrun_)++underrunTransitions_;
    lastUnderrun_=underrun;
    if((error!=QAudio::NoError && error!=QAudio::UnderrunError)||sink_->state()==QAudio::StoppedState){
        suspendWithReason("device-error");deviceFailed_=true;emit notice(tr("Timeline audio output failed."));return false;
    }
    return true;
}

void TimelineAudio::pump(bool timerCall)
{
    if(!checkSink())return;
    const qint64 begin=sinkClock_.nsecsElapsed()/1000;
    pumpIntervals_.observe(begin);
    if(timerCall)++timerCalls_;
    bool failed=false;
    for(int attempt=0;attempt<WfsAudioPump::MaxWrites;++attempt){
        const auto state=sink_->state();
        if(state!=QAudio::ActiveState && state!=QAudio::IdleState)break;
        const auto budget=WfsAudioPump::plan(sink_->bufferSize(),sink_->bytesFree(),pending_.size());
        if(!budget.write)break;
        if(budget.generate){
            if(!ledger_.add(budget.generate)){failed=true;break;}
            pending_=mix(cursor_,int(budget.generate/BytesPerFrame),MixUse::Playback);
            cursor_+=budget.generate/BytesPerFrame;
            generatedBytes_+=budget.generate;
        }
        if(budget.write>pending_.size()){failed=true;break;}
        ++writeCalls_;
        const qint64 count=output_->write(pending_.constData(),qint64(budget.write));
        if(!ledger_.accept(budget.write,count)){failed=true;break;}
        acceptedBytes_+=count;
        if(count==0){++zeroWrites_;break;}
        pending_.remove(0,qsizetype(count));
        if(count<budget.write){++shortWrites_;break;}
    }
    const auto state=sink_->state();
    observeSinkState(state);
    if(state==QAudio::ActiveState||state==QAudio::IdleState){
        const qint64 capacity=sink_->bufferSize(),free=sink_->bytesFree();
        if(free>=0&&free<=capacity)maxQueuedBytes_=qMax(maxQueuedBytes_,capacity-free);
    }
    const qint64 work=sinkClock_.nsecsElapsed()/1000-begin;
    pumpWorkUs_+=work;maxPumpWorkUs_=qMax(maxPumpWorkUs_,work);
    if(failed){
        ++writeFailures_;suspendWithReason("write-error");return;
    }
    tracePump("sample");
}

bool TimelineAudio::startSink(qint64 position,float volume)
{
    if(deviceFailed_)return false;
    QAudioFormat format;format.setSampleRate(SampleRate);format.setChannelCount(Channels);
    format.setSampleFormat(QAudioFormat::Int16);
    const auto device=QMediaDevices::defaultAudioOutput();
    if(device.isNull() || !device.isFormatSupported(format)){
        deviceFailed_=true;emit notice(tr("Timeline mixer requires a 48 kHz stereo Int16 audio output."));return false;
    }
    sink_=std::make_unique<QAudioSink>(device,format);
    sink_->setBufferSize(qsizetype(WfsAudioPump::BufferBytes));
    sink_->setVolume(volume);
    output_=sink_->start();
    if(!output_){suspend();deviceFailed_=true;emit notice(tr("Cannot start Timeline audio output."));return false;}
    anchor_=position*FramesPerMs;cursor_=anchor_;
    ++sinkEpoch_;
    ledger_={};sinkClock_.start();pumpIntervals_.newEpoch();syncIntervals_.newEpoch();
    lastTimelineMs_=position;lastPumpTraceUs_=-1;observingSink_=true;
    const auto epoch=sinkEpoch_;
    connect(sink_.get(),&QAudioSink::stateChanged,this,[this,epoch](QAudio::State state){
        if(observingSink_&&epoch==sinkEpoch_)observeSinkState(state);
    });
    observeSinkState(sink_->state());
    qInfo().noquote()<<"WFS-AV audio-start"<<"epoch="<<sinkEpoch_
        <<"anchorMs="<<position;
    qInfo().noquote()<<"WFS-OPT4.4a.1 sink-start"<<"epoch="<<sinkEpoch_
        <<"requestedBytes="<<WfsAudioPump::BufferBytes<<"actualBytes="<<sink_->bufferSize()
        <<"targetBytes="<<WfsAudioPump::align(std::min<WfsAudioPump::Count>(sink_->bufferSize(),WfsAudioPump::TargetBytes))
        <<"timerMs="<<WfsAudioPump::IntervalMs;
    pumpTimer_.start();
    return true;
}
void TimelineAudio::sync(qint64 position,bool playing,float volume)
{
    if(!playing || regions_.empty()){
        if(sink_)suspendWithReason(!playing?"not-playing":"no-regions");
        return;
    }
    if(!sink_ && !startSink(position,volume))return;
    if(!checkSink())return;
    lastTimelineMs_=position;syncIntervals_.observe(sinkClock_.nsecsElapsed()/1000);
    sink_->setVolume(volume);
    const qint64 target=position*FramesPerMs;
    const qint64 processed=sink_->processedUSecs();
    const qint64 audible=anchor_+processed*SampleRate/1000000;
    maxAbsDriftUs_=qMax(maxAbsDriftUs_,qAbs(anchor_/FramesPerMs*1000+processed-position*1000));
    // Preserve the accepted clock authority and recovery thresholds.
    // Diagnostics distinguish a starved sink from clock-rate divergence.
    if(qAbs(audible-target)>FramesPerMs*350){
        if(!driftClock_.isValid())driftClock_.start();
        else if(driftClock_.elapsed()>1000){
            ++driftResets_;
            qInfo().noquote()<<"WFS-AV drift-reset"<<"epoch="<<sinkEpoch_
                <<"timelineMs="<<position<<"audioMinusTimelineFrames="<<(audible-target)
                <<"sustainedMs="<<driftClock_.elapsed();
            tracePump("drift-reset","sustained-drift");
            suspendWithReason("sustained-drift");if(!startSink(position,volume))return;
            syncIntervals_.observe(sinkClock_.nsecsElapsed()/1000);
        }
    }else driftClock_.invalidate();
    pump(false);
}
QVector<float> TimelineAudio::spectrum(qint64 position)
{
    const auto pcm=mix(position*FramesPerMs,FftSize,MixUse::Spectrum);
    const auto values=WfsTimelineFft::bands(reinterpret_cast<const unsigned char*>(pcm.constData()),std::size_t(pcm.size()));
    return QVector<float>(values.begin(),values.end());
}
double TimelineAudio::linesLevel(qint64 start,qint64 position,int)
{
    if(regions_.empty())return 0;
    constexpr int frames=WfsLines::activityFrames(SampleRate);
    return linesLevels_.levelAt(start,position,[this](WfsLines::ActivityTime at)->std::optional<double>{
        const qint64 frame=qint64(at)*FramesPerMs;
        for(const auto i:regionIndex_.overlap(frame,frame+frames)){
            const auto it=cache_.find(pathText(regions_[i].path));
            if(it==cache_.end() || !it->second->ready)return std::nullopt;
        }
        const auto pcm=mix(frame,frames,MixUse::Activity);
        return WfsLines::activityFromStereo16(reinterpret_cast<const unsigned char*>(pcm.constData()),std::size_t(pcm.size()),frames);
    });
}
