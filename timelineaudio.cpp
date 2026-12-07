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
#include <set>
#include <QMetaObject>
namespace {
using namespace WfsAudioRules;
constexpr qint64 PerSourceLimit=WfsPcmCache::PerSourceLimit, CacheLimit=WfsPcmCache::DiskLimit;
static_assert(WfsPcmCache::BytesPerFrame==BytesPerFrame && WfsPcmCache::BlockFrames==SampleRate);
static_assert(WfsAudioPump::BytesPerFrame==BytesPerFrame && WfsAudioPump::FramesPerMs==FramesPerMs);
static_assert(WfsWaveform::FramesPerMs==FramesPerMs && WfsWaveform::BytesPerFrame==BytesPerFrame);
static_assert(WfsWaveform::MaxMs==WfsProject::MaxTime);
using WfsTimelineFft::FftSize;
QString pathText(const std::string &s){return QString::fromUtf8(s.data(),int(s.size()));}
}
using namespace WfsAudioRules;
namespace {
// Both consumers use the same ordered summation, gain and quantization.
template<class Reader>
QByteArray mixPcm(const std::vector<Region> &regions,const WfsIntervals::Index &index,
                  qint64 startFrame,int frames,Reader &&read)
{
    std::vector<float> sum(std::size_t(frames)*Channels,0.0f);
    for(const auto i:index.overlap(startFrame,startFrame+frames)){
        const auto &r=regions[i];
        const qint64 begin=qMax(startFrame,qint64(r.start*FramesPerMs));
        const qint64 end=qMin(startFrame+frames,qint64(r.end*FramesPerMs));
        if(begin>=end)continue;
        const qint64 source=qint64(r.sourceIn*FramesPerMs)+begin-qint64(r.start*FramesPerMs);
        const auto raw=read(pathText(r.path),source,end-begin);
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
    return pcm;
}
QJsonObject intervalsJson(const WfsAudioPump::Intervals &s)
{
    return {{"calls",qint64(s.calls)},{"gaps",qint64(s.gaps)},{"totalGapUs",qint64(s.totalUs)},
        {"maxGapUs",qint64(s.maxUs)},{"over40ms",qint64(s.over40ms)},
        {"over100ms",qint64(s.over100ms)},{"over200ms",qint64(s.over200ms)}};
}
}
// Sink, timer, playback mix and PCM cache are owned by serviceThread_.
// GUI accesses only immutable plans, latest commands and published views.
class TimelineAudio::Service final : public QObject
{
public:
    struct Source {QString filename;qint64 bytes=0,frames=0;quint64 id=0;};
    struct Plan {
        std::vector<Region> regions;
        WfsIntervals::Index index;
        std::map<QString,Source> sources;
    };
    struct View {
        ClockSnapshot clock;
        qint64 stampUs=-1;
        QJsonObject profile;
        WfsPcmCache::Stats pcm;
        qint64 blocks=0,readNs=0,maxReadNs=0,mixNs=0,maxMixNs=0,playbackCalls=0,underrunTransitions=0;
        QString failure;
    };
    Service(){
        pumpTimer_=new QTimer(this);
        pumpTimer_->setInterval(WfsAudioPump::IntervalMs);
        pumpTimer_->setTimerType(Qt::PreciseTimer);
        connect(pumpTimer_,&QTimer::timeout,this,[this]{serviceTick();});
        // Initialize the empty diagnostics before moving the inactive object.
        publishView(true);
    }
    void publishPlan(std::shared_ptr<const Plan> plan){plans_.publish(std::move(plan));}
    void submit(WfsAudioService::Transport sample){commands_.publish(sample);}
    View view()const{return views_.read();}
    // Explicit lifecycle barriers are invoked only on the service thread.
    void begin(qint64 position,float volume){
        Q_ASSERT(QThread::currentThread()==thread());
        if(sink_||deviceFailed_)return;
        plan_=plans_.read();
        if(!startSink(position,volume)){publishView(true);return;}
        QElapsedTimer prime;prime.start();
        pump(false);publishView(true);
        const auto primeUs=prime.nsecsElapsed()/1000;
        qInfo().noquote()<<"WFS-OPT4.4d audio-prime"<<"epoch="<<sinkEpoch_
            <<"timelineMs="<<position<<"primeAndPublishUs="<<primeUs
            <<"sinkActive="<<bool(sink_&&output_)<<"acceptedBytes="<<ledger_.accepted;
    }
    void stop(const char *reason){
        Q_ASSERT(QThread::currentThread()==thread());
        commands_.publish({});suspendWithReason(reason);
        plan_.reset();
    }
    void clearProject(){
        stop("reset");
        plans_.publish({});plan_.reset();pcmBlocks_.clear();readErrors_.clear();
        pcmReadNs_=pcmMaxReadNs_=mixNs_=maxMixNs_=mixPlaybackCalls_=underrunTransitions_=0;
        ledger_={};pumpIntervals_={};syncIntervals_={};idleMonitor_={};
        timerCalls_=writeCalls_=shortWrites_=zeroWrites_=writeFailures_=0;
        generatedBytes_=acceptedBytes_=discardedPendingBytes_=0;
        pumpWorkUs_=maxPumpWorkUs_=maxQueuedBytes_=driftResets_=maxAbsDriftUs_=0;
        minQueuedBytes_=-1;zeroQueueSamples_=staleSyncSamples_=0;
        lastTimelineMs_=lastPumpTraceUs_=-1;lastProfileUs_=-1;
        deviceFailed_=false;failure_.clear();lastProfile_=QJsonObject{};publishView(true);
    }
private:
    WfsAudioService::Latest<std::shared_ptr<const Plan>> plans_;
    WfsAudioService::Latest<WfsAudioService::Transport> commands_;
    WfsAudioService::Latest<View> views_;
    std::shared_ptr<const Plan> plan_;
    std::uint64_t planVersion_=0,commandVersion_=0;
    QTimer *pumpTimer_=nullptr;
    QElapsedTimer sinkClock_,driftClock_;
    WfsAudioPump::Ledger ledger_;
    WfsAudioPump::Intervals pumpIntervals_,syncIntervals_;
    WfsAudioPump::IdleMonitor idleMonitor_;
    qint64 timerCalls_=0,writeCalls_=0,shortWrites_=0,zeroWrites_=0,writeFailures_=0;
    qint64 generatedBytes_=0,acceptedBytes_=0,discardedPendingBytes_=0;
    qint64 pumpWorkUs_=0,maxPumpWorkUs_=0,maxQueuedBytes_=0,driftResets_=0,maxAbsDriftUs_=0;
    qint64 lastTimelineMs_=-1,lastPumpTraceUs_=-1,minQueuedBytes_=-1,zeroQueueSamples_=0,staleSyncSamples_=0;
    qint64 lastProfileUs_=-1;
    QJsonObject lastProfile_;
    bool observingSink_=false,primed_=false,lastUnderrun_=false,deviceFailed_=false;
    float lastVolume_=1;
    QString failure_;
    WfsPcmCache::Blocks pcmBlocks_{WfsAudioService::PlaybackBlocks};
    std::set<quint64> readErrors_;
    qint64 pcmReadNs_=0,pcmMaxReadNs_=0,mixNs_=0,maxMixNs_=0,mixPlaybackCalls_=0,underrunTransitions_=0;
    std::unique_ptr<QAudioSink> sink_;
    QIODevice *output_=nullptr;
    QByteArray pending_;
    qint64 cursor_=0,anchor_=0;
    quint64 sinkEpoch_=0;
    QByteArray readFrames(const Source &entry,qint64 source,qint64 count);
    QByteArray mix(qint64 startFrame,int frames);
    void serviceTick();
    void publishView(bool force=false);
    void suspendWithReason(const char *reason);
    bool startSink(qint64 position,float volume);
    void pump(bool timerCall);
    bool checkSink();
    void observeSinkState(QAudio::State state);
    void tracePump(const char *event,const char *reason="");
    QJsonObject pumpSnapshot()const;
};

QByteArray TimelineAudio::Service::readFrames(const Source &entry,qint64 source,qint64 count)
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
        if(readErrors_.insert(entry.id).second){
            qWarning().noquote()<<"WFS-OPT4.4a pcm-read-failed"<<"sourceId="<<entry.id
                <<"sourceFrame="<<source<<"frames="<<count;
        }
        return {};
    }
    return result;
}
QByteArray TimelineAudio::Service::mix(qint64 startFrame,int frames)
{
    QElapsedTimer timer;timer.start();++mixPlaybackCalls_;
    const auto pcm=plan_?mixPcm(plan_->regions,plan_->index,startFrame,frames,
        [this](const QString &path,qint64 source,qint64 count)->QByteArray{
            const auto it=plan_->sources.find(path);
            return it==plan_->sources.end()?QByteArray{}:readFrames(it->second,source,count);
        }):QByteArray(frames*BytesPerFrame,'\0');
    const auto ns=timer.nsecsElapsed();mixNs_+=ns;maxMixNs_=qMax(maxMixNs_,ns);
    return pcm;
}
void TimelineAudio::Service::suspendWithReason(const char *reason)
{
    pumpTimer_->stop();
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
    sinkClock_.invalidate();ledger_={};primed_=false;pumpIntervals_.newEpoch();syncIntervals_.newEpoch();
    lastTimelineMs_=lastPumpTraceUs_=-1;
    if(wasStarted)qInfo().noquote()<<"WFS-AV audio-stop"
        <<"epoch="<<sinkEpoch_<<"reason="<<reason;
    publishView(true);
}

QJsonObject TimelineAudio::Service::pumpSnapshot() const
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
        {"timerCalls",timerCalls_},{"timerActive",pumpTimer_->isActive()},
        {"workUs",pumpWorkUs_},{"maxWorkUs",maxPumpWorkUs_},
        {"writeCalls",writeCalls_},{"shortWrites",shortWrites_},{"zeroWrites",zeroWrites_},{"writeFailures",writeFailures_},
        {"generatedBytes",generatedBytes_},{"acceptedBytes",acceptedBytes_},{"discardedPendingBytes",discardedPendingBytes_},
        {"pendingBytes",qint64(pending_.size())},
        {"byteAccountingOk",generatedBytes_==acceptedBytes_+discardedPendingBytes_+qint64(pending_.size())&&
            ledger_.pending()==qint64(pending_.size())},
        {"requestedBufferBytes",qint64(WfsAudioPump::BufferBytes)},{"requestedTargetBytes",qint64(WfsAudioPump::TargetBytes)},
        {"bufferBytes",capacity},{"targetBytes",qint64(WfsAudioPump::align(std::min<WfsAudioPump::Count>(capacity,WfsAudioPump::TargetBytes)))},
        {"freeBytes",free},{"queuedBytes",queued},{"maxQueuedBytes",maxQueuedBytes_},{"minQueuedBeforeRefillBytes",minQueuedBytes_},
        {"zeroQueueSamples",zeroQueueSamples_},{"staleSyncSamples",staleSyncSamples_},{"serviceThread",true},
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

void TimelineAudio::Service::observeSinkState(QAudio::State state)
{
    if(!observingSink_||!sinkClock_.isValid())return;
    using WfsAudioPump::State;
    // An initial Active notification may precede the first accepted byte.
    // Count starvation only after actual playback has started.
    const auto mapped=state==QAudio::IdleState?State::Idle:
        state==QAudio::ActiveState&&ledger_.accepted>0?State::Active:State::Other;
    idleMonitor_.observe(mapped,sinkClock_.nsecsElapsed()/1000);
}

void TimelineAudio::Service::tracePump(const char *event,const char *reason)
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
    qInfo().noquote()<<"WFS-OPT4.4a.2"<<event<<"reason="<<reason<<"epoch="<<sinkEpoch_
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
        <<"minQueuedBeforeRefillBytes="<<minQueuedBytes_<<"zeroQueueSamples="<<zeroQueueSamples_
        <<"staleSyncSamples="<<staleSyncSamples_<<"maxSyncGapUs="<<syncIntervals_.maxUs<<"maxPumpWorkUs="<<maxPumpWorkUs_
        <<"idleTransitions="<<idleMonitor_.entries<<"observedIdleUs="<<idleMonitor_.duration(now)
        <<"maxObservedIdleUs="<<idleMonitor_.longest(now)<<"maxQueuedBytes="<<maxQueuedBytes_
        <<"byteAccountingOk="<<(generatedBytes_==acceptedBytes_+discardedPendingBytes_+qint64(pending_.size())&&ledger_.pending()==qint64(pending_.size()))
        <<"shortWrites="<<shortWrites_<<"zeroWrites="<<zeroWrites_<<"writeFailures="<<writeFailures_
        <<"driftResets="<<driftResets_<<"maxAbsDriftUs="<<maxAbsDriftUs_;
}

bool TimelineAudio::Service::checkSink()
{
    if(!sink_||!output_)return false;
    observeSinkState(sink_->state());
    const auto error=sink_->error();
    const bool underrun=error==QAudio::UnderrunError;
    if(underrun&&!lastUnderrun_)++underrunTransitions_;
    lastUnderrun_=underrun;
    if((error!=QAudio::NoError && error!=QAudio::UnderrunError)||sink_->state()==QAudio::StoppedState){
        deviceFailed_=true;failure_=tr("Timeline audio output failed.");
        suspendWithReason("device-error");return false;
    }
    return true;
}

void TimelineAudio::Service::pump(bool timerCall)
{
    if(!checkSink())return;
    const qint64 begin=sinkClock_.nsecsElapsed()/1000;
    const qint64 gap=pumpIntervals_.last>=0?begin-pumpIntervals_.last:0;
    pumpIntervals_.observe(begin);
    if(timerCall)++timerCalls_;
    // Sample occupancy before refilling, after initial startup.
    qint64 queuedBefore=-1;
    if(primed_){
        const auto state=sink_->state();
        if(state==QAudio::ActiveState||state==QAudio::IdleState){
            const qint64 capacity=sink_->bufferSize(),free=sink_->bytesFree();
            if(free>=0&&free<=capacity){
                const qint64 queued=capacity-free;queuedBefore=queued;
                minQueuedBytes_=minQueuedBytes_<0?queued:qMin(minQueuedBytes_,queued);
                if(!queued)++zeroQueueSamples_;
            }
        }
    }
    bool failed=false;
    for(int attempt=0;attempt<WfsAudioPump::MaxWrites;++attempt){
        const auto state=sink_->state();
        if(state!=QAudio::ActiveState && state!=QAudio::IdleState)break;
        const auto budget=WfsAudioPump::plan(sink_->bufferSize(),sink_->bytesFree(),pending_.size());
        if(!budget.write)break;
        if(budget.generate){
            if(!ledger_.add(budget.generate)){failed=true;break;}
            pending_=mix(cursor_,int(budget.generate/BytesPerFrame));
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
    primed_=ledger_.accepted>0;
    if(gap>100000){
        qInfo().noquote()<<"WFS-OPT4.4a.2 service-gap"<<"epoch="<<sinkEpoch_
            <<"epochWallUs="<<begin<<"gapUs="<<gap<<"queuedBeforeRefillBytes="<<queuedBefore
            <<"processedUs="<<sink_->processedUSecs()<<"timelineMs="<<lastTimelineMs_;
        tracePump("service-gap");
    }else tracePump("sample");
    publishView();
}

bool TimelineAudio::Service::startSink(qint64 position,float volume)
{
    if(deviceFailed_)return false;
    QElapsedTimer startup;startup.start();
    QAudioFormat format;format.setSampleRate(SampleRate);format.setChannelCount(Channels);
    format.setSampleFormat(QAudioFormat::Int16);
    const auto device=QMediaDevices::defaultAudioOutput();
    if(device.isNull() || !device.isFormatSupported(format)){
        deviceFailed_=true;failure_=tr("Timeline mixer requires a 48 kHz stereo Int16 audio output.");
        qInfo().noquote()<<"WFS-OPT4.4d audio-start-failed"<<"timelineMs="<<position
            <<"reason=device-or-format"<<"elapsedUs="<<startup.nsecsElapsed()/1000;
        return false;
    }
    const qint64 deviceUs=startup.nsecsElapsed()/1000;
    sink_=std::make_unique<QAudioSink>(device,format);
    sink_->setBufferSize(qsizetype(WfsAudioPump::BufferBytes));
    lastVolume_=volume;sink_->setVolume(volume);
    const qint64 configuredUs=startup.nsecsElapsed()/1000;
    output_=sink_->start();
    const qint64 startedUs=startup.nsecsElapsed()/1000;
    if(!output_){
        qInfo().noquote()<<"WFS-OPT4.4d audio-start-failed"<<"timelineMs="<<position
            <<"reason=sink-start"<<"elapsedUs="<<startedUs;
        deviceFailed_=true;failure_=tr("Cannot start Timeline audio output.");suspendWithReason("start-failed");return false;
    }
    anchor_=position*FramesPerMs;cursor_=anchor_;
    ++sinkEpoch_;
    ledger_={};primed_=false;sinkClock_.start();pumpIntervals_.newEpoch();syncIntervals_.newEpoch();
    lastTimelineMs_=position;lastPumpTraceUs_=-1;observingSink_=true;
    const auto epoch=sinkEpoch_;
    connect(sink_.get(),&QAudioSink::stateChanged,this,[this,epoch](QAudio::State state){
        if(observingSink_&&epoch==sinkEpoch_)observeSinkState(state);
    });
    observeSinkState(sink_->state());
    qInfo().noquote()<<"WFS-AV audio-start"<<"epoch="<<sinkEpoch_
        <<"anchorMs="<<position;
    qInfo().noquote()<<"WFS-OPT4.4a.2 sink-start"<<"epoch="<<sinkEpoch_
        <<"requestedBytes="<<WfsAudioPump::BufferBytes<<"actualBytes="<<sink_->bufferSize()
        <<"targetBytes="<<WfsAudioPump::align(std::min<WfsAudioPump::Count>(sink_->bufferSize(),WfsAudioPump::TargetBytes))
        <<"timerMs="<<WfsAudioPump::IntervalMs;
    qInfo().noquote()<<"WFS-OPT4.4d audio-start-timing"<<"epoch="<<sinkEpoch_
        <<"anchorMs="<<position<<"deviceAndFormatUs="<<deviceUs
        <<"constructConfigureUs="<<configuredUs-deviceUs<<"backendStartUs="<<startedUs-configuredUs
        <<"totalStartUs="<<startedUs<<"backendElapsedUs="<<sink_->elapsedUSecs()
        <<"epochWallUs="<<sinkClock_.nsecsElapsed()/1000;
    pumpTimer_->start();
    return true;
}
void TimelineAudio::Service::publishView(bool force)
{
    const qint64 now=WfsAudioService::nowUs();
    if(force||lastProfileUs_<0||now-lastProfileUs_>=WfsAudioService::ProfileIntervalUs){
        lastProfile_=pumpSnapshot();lastProfileUs_=now;
    }
    View v;v.stampUs=now;v.clock.hasRegions=plan_&&!plan_->regions.empty();
    v.clock.deviceFailed=deviceFailed_;v.failure=failure_;
    if(sink_&&output_){
        v.clock.hasSink=true;v.clock.epoch=sinkEpoch_;v.clock.anchorMs=anchor_/FramesPerMs;
        v.clock.processedUs=sink_->processedUSecs();v.clock.state=int(sink_->state());v.clock.error=int(sink_->error());
    }
    v.profile=lastProfile_;v.pcm=pcmBlocks_.stats();v.blocks=qint64(pcmBlocks_.size());
    v.readNs=pcmReadNs_;v.maxReadNs=pcmMaxReadNs_;v.mixNs=mixNs_;v.maxMixNs=maxMixNs_;
    v.playbackCalls=mixPlaybackCalls_;v.underrunTransitions=underrunTransitions_;
    if(force)views_.publish(std::move(v));else views_.tryPublish(std::move(v));
}

void TimelineAudio::Service::serviceTick()
{
    Q_ASSERT(QThread::currentThread()==thread());
    // No waiting on the GUI during steady-state feeding.
    plans_.tryRead(planVersion_,plan_);
    if(!checkSink())return;
    WfsAudioService::Transport sample;
    if(commands_.tryRead(commandVersion_,sample)&&sample.positionMs>=0){
        const qint64 now=WfsAudioService::nowUs();
        if(sample.volume!=lastVolume_){lastVolume_=sample.volume;sink_->setVolume(lastVolume_);}
        lastTimelineMs_=sample.positionMs;
        syncIntervals_.observe(sinkClock_.nsecsElapsed()/1000);
        if(WfsAudioService::fresh(sample.stampUs,now)){
            const qint64 age=now-sample.stampUs;
            const qint64 target=sample.positionMs*FramesPerMs+age*SampleRate/1000000;
            const qint64 processed=sink_->processedUSecs();
            const qint64 audible=anchor_+processed*SampleRate/1000000;
            maxAbsDriftUs_=qMax(maxAbsDriftUs_,qAbs((audible-target)*1000000/SampleRate));
            if(qAbs(audible-target)>FramesPerMs*350){
                if(!driftClock_.isValid())driftClock_.start();
                else if(driftClock_.elapsed()>1000){
                    ++driftResets_;
                    qInfo().noquote()<<"WFS-AV drift-reset"<<"epoch="<<sinkEpoch_
                        <<"timelineMs="<<sample.positionMs<<"audioMinusTimelineFrames="<<(audible-target)
                        <<"sustainedMs="<<driftClock_.elapsed()<<"commandAgeUs="<<age;
                    tracePump("drift-reset","sustained-drift");
                    const qint64 position=target/FramesPerMs;
                    suspendWithReason("sustained-drift");
                    if(!startSink(position,lastVolume_)){publishView(true);return;}
                    syncIntervals_.observe(sinkClock_.nsecsElapsed()/1000);
                }
            }else driftClock_.invalidate();
        }else{
            ++staleSyncSamples_;driftClock_.invalidate();
        }
    }
    pump(true);
}

TimelineAudio::TimelineAudio(QObject *parent):QObject(parent)
{
    static_assert(WfsAudioService::PlaybackBlocks+WfsAudioService::AnalysisBlocks==WfsPcmCache::BlockLimit);
    service_=new Service;
    serviceThread_.setObjectName(QStringLiteral("WFS Audio Playback"));
    service_->moveToThread(&serviceThread_);
    connect(&serviceThread_,&QThread::finished,service_,&QObject::deleteLater);
    serviceThread_.start();
    decoder_.setProcessChannelMode(QProcess::SeparateChannels);
    decodeTimeout_.setSingleShot(true);decodeTimeout_.setInterval(600000);
    connect(&decodeTimeout_,&QTimer::timeout,this,[this]{decodeFailed_=true;decoder_.kill();});
    connect(&decoder_,&QProcess::readyReadStandardOutput,this,[this]{
        if(decoder_.isReadable())decoder_.readAllStandardOutput();
    });
    connect(&decoder_,&QProcess::readyReadStandardError,this,[this]{
        if(decoder_.isReadable())decoder_.readAllStandardError();
    });
    connect(&decoder_,qOverload<int,QProcess::ExitStatus>(&QProcess::finished),this,
        [this](int code,QProcess::ExitStatus status){finish(code==0 && status==QProcess::NormalExit);});
    connect(&decoder_,&QProcess::errorOccurred,this,[this](QProcess::ProcessError error){
        if(error==QProcess::FailedToStart)finish(false);
    });
}
TimelineAudio::~TimelineAudio(){
    reset();
    serviceThread_.quit();serviceThread_.wait();service_=nullptr;
}
void TimelineAudio::reset()
{
    // Stop the service and clear its plan before any PCM file deletion.
    auto *service=service_;
    QMetaObject::invokeMethod(service,[service]{service->clearProject();},Qt::BlockingQueuedConnection);
    servicePlaying_=false;serviceFailureReported_=false;guiSyncIntervals_={};
    resetting_=true;decodeTimeout_.stop();queue_.clear();importPath_.clear();
    if(decoder_.state()!=QProcess::NotRunning){decoder_.kill();decoder_.waitForFinished(1000);}
    // A fresh/reset decoder may never have been opened. A finished child
    // can still have readable buffered output, so do not test Running.
    if(decoder_.isReadable()){
        decoder_.readAllStandardOutput();decoder_.readAllStandardError();
    }
    if(scanner_){
        scanCancel_->store(true);scanner_->disconnect(this);scanner_->future().waitForFinished();
        delete scanner_;scanner_=nullptr;scanCancel_.reset();
    }
    decoding_.clear();
    pcmBlocks_.clear();pcmReadNs_=pcmMaxReadNs_=mixNs_=maxMixNs_=0;
    mixSpectrumCalls_=mixActivityCalls_=0;
    fftCalls_=fftZeroMono_=0;fftNs_=fftMaxNs_=0;
    decodeLimit_=0;decodeFreeBytes_=-1;decodeFailureReason_.clear();
    for(auto &pair:cache_)QFile::remove(pair.second->filename);
    linesLevels_.reset();cache_.clear();regions_.clear();regionIndex_.rebuild(regions_,FramesPerMs);totalBytes_=0;resetting_=false;
}
void TimelineAudio::setTimeline(const WfsProject::Timeline &timeline,bool preview)
{
    auto next=preview?WfsAudioRules::build(timeline,WfsVideoPlan::build(timeline)):std::vector<Region>{};
    if(next!=regions_){
        linesLevels_.reset();suspendWithReason("regions-changed");regions_=std::move(next);
        regionIndex_.rebuild(regions_,FramesPerMs);publishPlaybackPlan();
    }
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
    QElapsedTimer timer;timer.start();
    ScanResult result;QFile file(path);
    if(!file.open(QIODevice::ReadOnly))return result;
    const qint64 bytes=file.size();
    if(bytes<=0||bytes>PerSourceLimit||bytes%BytesPerFrame)return result;
    WfsWaveform::Builder builder(bytes/BytesPerFrame);
    // Existing background scan: one pass over PCM, never in paintEvent.
    while(!file.atEnd()&&!cancel->load()){
        const auto data=file.read(65536);
        if(data.isEmpty()||!builder.append(reinterpret_cast<const unsigned char*>(data.constData()),
                                          std::size_t(data.size())))return ScanResult{};
    }
    if(cancel->load()||builder.frames()*BytesPerFrame!=bytes||file.size()!=bytes)return ScanResult{};
    result.waveform=builder.finish();
    if(cancel->load()||!result.waveform)return ScanResult{};
    result.frames=builder.frames();result.scanNs=timer.nsecsElapsed();result.ok=true;
    return result;
}
void TimelineAudio::finish(bool success)
{
    if(resetting_ || decoding_.isEmpty() || scanner_)return;
    decodeTimeout_.stop();
    // finish(false) can also be called before any process is started.
    if(decoder_.isReadable()){
        decoder_.readAllStandardOutput();decoder_.readAllStandardError();
    }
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
    const bool readable=result.ok&&result.waveform&&result.waveform->frames()==result.frames&&
        result.frames*BytesPerFrame<=decodeLimit_&&
        verify.open(QIODevice::ReadOnly)&&verify.size()==result.frames*BytesPerFrame;
    verify.close();
    if(readable){
        entry.frames=result.frames;entry.bytes=result.frames*BytesPerFrame;totalBytes_+=entry.bytes;
        entry.waveform=result.waveform;entry.scanNs=result.scanNs;entry.ready=true;linesLevels_.reset();publishPlaybackPlan();
        qInfo().noquote()<<"WFS-OPT4.4a pcm-ready"<<"source="<<QFileInfo(path).fileName()
            <<"bytes="<<entry.bytes<<"readyDiskBytes="<<totalBytes_;
        qInfo().noquote()<<"WFS-OPT4.4b waveform-ready"<<"sourceId="<<entry.id
            <<"frames="<<entry.frames<<"pcmBytes="<<entry.bytes<<"binMs="<<WfsWaveform::BinMs
            <<"baseBins="<<entry.waveform->bins()<<"levels="<<entry.waveform->levels()
            <<"payloadBytes="<<entry.waveform->payloadBytes()<<"scanNs="<<entry.scanNs;
        emit waveformReady(path,entry.waveform);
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
    if(use==MixUse::Spectrum)++mixSpectrumCalls_;else ++mixActivityCalls_;
    const auto pcm=mixPcm(regions_,regionIndex_,startFrame,frames,
        [this](const QString &path,qint64 source,qint64 count)->QByteArray{
            const auto it=cache_.find(path);
            if(it==cache_.end()||!it->second->ready)return {};
            return readFrames(*it->second,source,count);
        });
    const auto ns=timer.nsecsElapsed();mixNs_+=ns;maxMixNs_=qMax(maxMixNs_,ns);
    return pcm;
}
void TimelineAudio::publishPlaybackPlan()
{
    auto plan=std::make_shared<Service::Plan>();
    plan->regions=regions_;plan->index=regionIndex_;
    for(const auto &pair:cache_){
        const auto &e=*pair.second;
        if(e.ready)plan->sources.emplace(pair.first,Service::Source{e.filename,e.bytes,e.frames,e.id});
    }
    service_->publishPlan(std::move(plan));
}
void TimelineAudio::suspend()
{
    suspendWithReason("transport");
}
void TimelineAudio::suspendWithReason(const char *reason)
{
    if(!servicePlaying_)return;
    auto *service=service_;
    QMetaObject::invokeMethod(service,[service,reason]{service->stop(reason);},Qt::BlockingQueuedConnection);
    servicePlaying_=false;guiSyncIntervals_.newEpoch();
}

TimelineAudio::ClockSnapshot TimelineAudio::clockSnapshot() const
{
    const auto view=service_->view();
    auto out=view.clock;out.hasRegions=!regions_.empty();
    // Stale backend samples must not authorize video clock compensation.
    if(!WfsAudioService::fresh(view.stampUs,WfsAudioService::nowUs()))out.processedUs=-1;
    return out;
}
QJsonObject TimelineAudio::resourceSnapshot() const
{
    qint64 ready=0,failed=0,peaks=0,baseBins=0,scanNs=0,maxScanNs=0,maxLevels=0;
    for(const auto &pair:cache_){
        const auto &entry=*pair.second;
        ready+=entry.ready;failed+=entry.failed;
        if(entry.waveform){
            peaks+=qint64(entry.waveform->payloadBytes());baseBins+=qint64(entry.waveform->bins());
            maxLevels=qMax(maxLevels,qint64(entry.waveform->levels()));
            scanNs+=entry.scanNs;maxScanNs=qMax(maxScanNs,entry.scanNs);
        }
    }
    const auto worker=service_->view();
    const auto &a=pcmBlocks_.stats(),&b=worker.pcm;
    WfsPcmCache::Stats s=a;
    s.requests+=b.requests;s.requestedBytes+=b.requestedBytes;s.requestFailures+=b.requestFailures;
    s.blockHits+=b.blockHits;s.blockMisses+=b.blockMisses;s.readFailures+=b.readFailures;
    s.loadedBytes+=b.loadedBytes;s.evictions+=b.evictions;s.residentBytes+=b.residentBytes;
    // Sum of individual peaks is a conservative upper bound.
    s.peakResidentBytes+=b.peakResidentBytes;
    auto pump=worker.profile;
    pump.insert("guiSync",intervalsJson(guiSyncIntervals_));
    pump.insert("snapshotAgeUs",worker.stampUs>=0?qint64(WfsAudioService::nowUs()-worker.stampUs):qint64(-1));
    pump.insert("serviceThread",true);
    const QJsonObject pcmProfile{
        {"blocks",qint64(pcmBlocks_.size())+worker.blocks},{"blockLimit",qint64(WfsPcmCache::BlockLimit)},
        {"blockBytes",qint64(WfsPcmCache::BlockBytes)},
        {"limitBytes",qint64(WfsPcmCache::BlockLimit*WfsPcmCache::BlockBytes)},
        {"residentBytes",qint64(s.residentBytes)},{"peakResidentBytes",qint64(s.peakResidentBytes)},
        {"requests",qint64(s.requests)},{"requestedBytes",qint64(s.requestedBytes)},
        {"blockHits",qint64(s.blockHits)},{"blockMisses",qint64(s.blockMisses)},
        {"loadedBytes",qint64(s.loadedBytes)},{"evictions",qint64(s.evictions)},
        {"readFailures",qint64(s.readFailures)},{"requestFailures",qint64(s.requestFailures)},
        {"readNs",pcmReadNs_+worker.readNs},{"maxReadNs",qMax(pcmMaxReadNs_,worker.maxReadNs)},
        {"playbackBlocks",worker.blocks},{"analysisBlocks",qint64(pcmBlocks_.size())},
        {"playbackBlockLimit",qint64(WfsAudioService::PlaybackBlocks)},{"analysisBlockLimit",qint64(WfsAudioService::AnalysisBlocks)},
        {"playbackResidentBytes",qint64(b.residentBytes)},{"analysisResidentBytes",qint64(a.residentBytes)}};
    const QJsonObject mixProfile{
        {"playbackCalls",worker.playbackCalls},{"spectrumCalls",qint64(mixSpectrumCalls_)},
        {"activityCalls",qint64(mixActivityCalls_)},{"totalNs",mixNs_+worker.mixNs},{"maxNs",qMax(maxMixNs_,worker.maxMixNs)},
        {"underrunTransitions",worker.underrunTransitions}};
    // totalBytes_ counts successfully published PCM files on disk, not RAM
    // or a staging decode. Envelopes share immutable storage with TimelineWidget.
    return {{"sources",qint64(cache_.size())},{"ready",ready},{"failed",failed},
        {"queued",qint64(queue_.size())},{"decodingOrScanning",!decoding_.isEmpty()},
        {"scanning",scanner_!=nullptr},{"regions",qint64(regions_.size())},
        {"readyPcmDiskBytes",totalBytes_},{"perSourceLimitBytes",PerSourceLimit},
        {"cacheLimitBytes",CacheLimit},{"peakPayloadBytes",peaks},
        {"waveform",QJsonObject{{"binMs",qint64(WfsWaveform::BinMs)},{"baseBins",baseBins},
            {"maxLevels",maxLevels},{"payloadBytes",peaks},{"scanNs",scanNs},{"maxScanNs",maxScanNs}}},
        {"readAheadPayloadBytes",qint64(s.residentBytes)},{"pendingPayloadBytes",pump.value("pendingBytes").toInteger()},
        {"pcmReadAhead",pcmProfile},{"mixProfile",mixProfile},{"pumpProfile",pump},
        {"fftAnalysis",QJsonObject{{"calls",qint64(fftCalls_)},{"zeroMonoWindows",qint64(fftZeroMono_)},
            {"totalNs",fftNs_},{"maxNs",fftMaxNs_},{"accountingOk",fftCalls_==mixSpectrumCalls_&&fftZeroMono_<=fftCalls_},
            {"linesCalls",qint64(linesLevels_.profile().calls)},{"linesReads",qint64(linesLevels_.profile().reads)},
            {"linesMeanMs",linesLevels_.profile().meanMs},{"linesMaxMs",linesLevels_.profile().maxMs}}},
        {"diskReserveBytes",qint64(WfsPcmCache::FreeReserve)},{"lastDecodeFreeBytes",decodeFreeBytes_},
        {"decodeLimitBytes",decodeLimit_},
        {"sinkActive",worker.clock.hasSink},{"deviceFailed",worker.clock.deviceFailed}};
}

void TimelineAudio::sync(qint64 position,bool playing,float volume)
{
    if(!playing||regions_.empty()){
        suspendWithReason(!playing?"not-playing":"no-regions");return;
    }
    const qint64 stamp=WfsAudioService::nowUs();
    const qint64 guiGap=guiSyncIntervals_.last>=0?stamp-guiSyncIntervals_.last:0;
    guiSyncIntervals_.observe(stamp);
    auto worker=service_->view();
    if(guiGap>200000){
        qInfo().noquote()<<"WFS-OPT4.4a.2 gui-sync-gap"<<"timelineMs="<<position
            <<"gapUs="<<guiGap<<"epoch="<<worker.clock.epoch
            <<"processedUs="<<worker.clock.processedUs
            <<"snapshotAgeUs="<<(worker.stampUs>=0?stamp-worker.stampUs:-1)
            <<"serviceMaxGapUs="<<worker.profile.value("pump").toObject().value("maxGapUs").toInteger()
            <<"minQueuedBeforeRefillBytes="<<worker.profile.value("minQueuedBeforeRefillBytes").toInteger(-1);
    }
    if(!worker.clock.hasSink&&!worker.clock.deviceFailed){
        auto *service=service_;
        // Lifecycle barrier on startup or after a failed write only.
        servicePlaying_=true;
        QElapsedTimer barrier;barrier.start();
        QMetaObject::invokeMethod(service,[service,position,volume]{service->begin(position,volume);},Qt::BlockingQueuedConnection);
        worker=service_->view();
        const auto barrierUs=barrier.nsecsElapsed()/1000;
        qInfo().noquote()<<"WFS-OPT4.4d audio-start-barrier"<<"epoch="<<worker.clock.epoch
            <<"timelineMs="<<position<<"waitUs="<<barrierUs<<"sinkActive="<<worker.clock.hasSink
            <<"processedUs="<<worker.clock.processedUs<<"anchorMs="<<worker.clock.anchorMs
            <<"snapshotAgeUs="<<(worker.stampUs>=0?WfsAudioService::nowUs()-worker.stampUs:-1);
    }
    if(worker.clock.deviceFailed){
        if(!serviceFailureReported_){serviceFailureReported_=true;emit notice(worker.failure);}
        return;
    }
    if(worker.clock.hasSink){
        servicePlaying_=true;service_->submit({position,stamp,volume});
    }
}
QVector<float> TimelineAudio::spectrum(qint64 position)
{
    const auto values=spectrumBands(position);
    return QVector<float>(values.begin(),values.end());
}

WfsTimelineFft::Bands TimelineAudio::spectrumBands(qint64 position)
{
    const auto pcm=mix(position*FramesPerMs,FftSize,MixUse::Spectrum);
    QElapsedTimer clock;clock.start();bool zeroMono=false;
    const auto values=WfsTimelineFft::bands(reinterpret_cast<const unsigned char*>(pcm.constData()),std::size_t(pcm.size()),&zeroMono);
    const auto ns=clock.nsecsElapsed();++fftCalls_;fftZeroMono_+=zeroMono;
    fftNs_+=ns;fftMaxNs_=qMax(fftMaxNs_,ns);
    return values;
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
