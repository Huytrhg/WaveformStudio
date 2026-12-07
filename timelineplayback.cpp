#include "timelineplayback.h"
#include "timelinegappolicy.h"
#include "timelineboundaryhold.h"
#include "timelinehandoffpolicy.h"
#include "timelineavclockdiagnostics.h"
#include "timelineproxyjobpolicy.h"
#include "spectrumanalyzer.h"
#include "mainwindow.h"
#include "timelinewidget.h"
#include "timelineaudio.h"
#include <QAudioOutput>
#include <QFileInfo>
#include <QDateTime>
#include <QMediaPlayer>
#include <QLabel>
#include <QListWidget>
#include <QAbstractItemModel>
#include <QApplication>
#include <QProcess>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSlider>
#include <QStatusBar>
#include <QUrl>
#include <QDebug>
#include <QVideoSink>
#include <QVideoFrame>
#include <QImage>
#include <set>
#include <cmath>

namespace {
constexpr qint64 loadTimeoutMs=15000;
constexpr qint64 seekToleranceMs=100;

bool healthyCompensationAudio(const TimelineAudio::ClockSnapshot &audio)
{
    return audio.hasRegions && audio.hasSink && !audio.deviceFailed &&
        audio.epoch!=0 && audio.anchorMs>=0 && audio.processedUs>=0 &&
        audio.state==int(QAudio::ActiveState) && audio.error==int(QAudio::NoError);
}
bool rateMatches(double actual,double expected)
{
    return std::isfinite(actual) && std::abs(actual-expected)<0.001;
}

// File identity is checked on requests/source changes, not on every frame.
// Keep the decoder's original identity while the same source remains open.
WfsFrameCache::Source cacheKey(const std::string &path)
{
    if(path.empty())return {};
    const QFileInfo info(QString::fromUtf8(path.data(),int(path.size())));
    const auto modified=info.lastModified();
    if(!info.isFile() || info.size()<=0 || !modified.isValid())return {};
    return {path,info.size(),modified.toMSecsSinceEpoch()};
}
}

TimelinePlayback::TimelinePlayback(MainWindow *window) : QObject(window),window_(window)
{
    // Optional process-local A/B and recovery switch; no project setting.
    compensationDisabled_=qEnvironmentVariableIntValue("WFS_DISABLE_BOUNDARY_CLOCK_COMPENSATION")!=0;
    if(compensationDisabled_)qInfo().noquote()<<"WFS-AV compensation-disabled reason=environment";
    tickTimer_.setInterval(20);tickTimer_.setTimerType(Qt::PreciseTimer);
    seekTimer_.setSingleShot(true);seekTimer_.setInterval(WfsFrameCache::scrubDelayMs);
    connect(&tickTimer_,&QTimer::timeout,this,[this]{tick();});
    connect(&seekTimer_,&QTimer::timeout,this,[this]{dispatchSeek();});
    // Shared store lives across Source/Timeline modes. Library signals
    // only mark dirty; defer file metadata reads until the idle service.
    if(auto *list=window_->findChild<QListWidget *>("projectMediaList")){
        auto dirty=[this]{proxySourcesDirty_=true;};
        connect(list->model(),&QAbstractItemModel::rowsInserted,this,dirty);
        connect(list->model(),&QAbstractItemModel::rowsRemoved,this,dirty);
        connect(list->model(),&QAbstractItemModel::modelReset,this,dirty);
        connect(list->model(),&QAbstractItemModel::dataChanged,this,dirty);
        connect(list,&QListWidget::currentRowChanged,this,dirty);
    }
    proxyTimer_.setInterval(int(WfsProxyJobs::pollMs));
    connect(&proxyTimer_,&QTimer::timeout,this,[this]{serviceProxy();});
    proxyTimer_.start();
    connect(window_,&MainWindow::previewPlaybackStateChanged,this,[this](QMediaPlayer::PlaybackState state){
        if(state==QMediaPlayer::PlayingState)cancelProxyWork("player-playing");
    });
    connect(window_,&MainWindow::timelinePreviewImageCommitted,this,
            [this](qint64,qint64,double){rememberCurrentFrame();});
    connect(window_->timelineAudio,&TimelineAudio::waveformReady,this,[this]{
        if(active_){
            // Audio cache readiness invalidates any samples computed
            // before the source became available.
            window_->resetTimelineSpectrum();
            spectrumClock_.invalidate();
            if(!running_)updateUi();
        }
    });
    connect(window_->timelineWidget,&TimelineWidget::historyChanged,this,[this]{
        proxySourcesDirty_=true;
        if(!active_ || refreshQueued_)return;
        refreshQueued_=true;
        const auto generation=projectGeneration_;
        QTimer::singleShot(0,this,[this,generation]{
            if(generation!=projectGeneration_ || !refreshQueued_)return;
            refreshQueued_=false;refreshPlan();
        });
    });
}

void TimelinePlayback::refreshVideoAnimations(const WfsProject::Timeline &timeline)
{
    videoAnimations_.clear();
    for(const auto &track:timeline.tracks)if(WfsProject::effectiveTrackKind(track)=="Video")
        for(const auto &clip:track.clips)if(!clip.animation.empty())videoAnimations_.emplace(clip.id,clip);
}
bool TimelinePlayback::activate()
{
    if(active_)return true;
    const auto timeline=window_->timelineWidget->projectTimeline();
    plan_=WfsVideoPlan::build(timeline);effectPlan_=WfsEffectPlan::build(timeline);
    refreshVideoAnimations(timeline);
    if(plan_.end<=0) {
        window_->statusBar()->showMessage(tr("Add a Video, Audio or Effect clip to the Timeline first."),5000);
        return false;
    }
    // Set mode before pausing/changing player: source metadata slots must not
    // treat Timeline switches as imports or reset the project playhead.
    active_=true;running_=false;phase_=Phase::End;
    cancelPreload();
    queueProxySources();
    frameCache_.clear();cacheDecoderKey_={};cacheDecoderSource_=QUrl();
    seekRequestClock_.invalidate();seekRequestPosition_=-1;
    window_->setTimelineStillPresentation(true);
    window_->enterTimelineEffects();
    window_->refreshTimelineEffectCache(effectPlan_);
    sourceMuted_=window_->audioOutput->isMuted();window_->audioOutput->setMuted(true);
    window_->clearTimelineAudio();
    window_->timelineAudio->setTimeline(timeline,true);
    spectrumClock_.invalidate();
    window_->player->pause();
    emit modeChanged(true);
    bindFrameTrace();
    tickTimer_.start();
    return true;
}

void TimelinePlayback::bindFrameTrace()
{
    QObject::disconnect(frameTraceConnection_);frameTraceConnection_={};
    // Diagnostic only: inspect backend frame delivery without mapping pixels.
    if(auto *sink=window_->player->videoSink()){
        const auto generation=projectGeneration_;
        frameTraceConnection_=connect(sink,&QVideoSink::videoFrameChanged,this,
            [this,sink,generation](const QVideoFrame &frame){
                if(generation!=projectGeneration_ || window_->player->videoSink()!=sink ||
                   !active_ || phase_!=Phase::Waiting || !waitClock_.isValid())return;
                const qint64 elapsed=waitClock_.elapsed();
                if(elapsed<nextFrameTraceMs_)return;
                nextFrameTraceMs_=elapsed+300;
                qInfo().noquote()<<"WFS-SEEK frame valid="<<frame.isValid()
                    <<"startUs="<<frame.startTime()<<"endUs="<<frame.endTime()
                    <<"targetMs="<<targetSource_<<"playerMs="<<window_->player->position();
            });
    }
}

void TimelinePlayback::enter()
{
    if(active_)return;
    if(activate())beginAt(window_->timelineWidget->playheadPosition());
}

void TimelinePlayback::leave(bool restoreSource)
{
    if(!active_)return;
    traceAvClock("leave",true);avRunClock_.invalidate();
    stopClockCompensation("leave");
    running_=false;window_->timelineAudio->suspend();promotionClock_.invalidate();promotionFirstPts_=-1;
    window_->timelineWidget->endPlaybackFollow();
    tickTimer_.stop();seekTimer_.stop();stopSeekFrameWatch();
    QObject::disconnect(frameTraceConnection_);frameTraceConnection_={};
    window_->player->pause();
    // Attaching Source audio can emit synchronous backend metadata; keep
    // Timeline mode active until that attachment is complete.
    if(window_->player->audioOutput()!=window_->audioOutput)
        window_->player->setAudioOutput(window_->audioOutput);
    active_=false;phase_=Phase::End;analyzedPath_.clear();
    cancelPreload();proxySourcesDirty_=true;
    frameCache_.clear();cacheDecoderKey_={};cacheDecoderSource_=QUrl();
    seekRequestClock_.invalidate();seekRequestPosition_=-1;
    window_->leaveTimelineEffects();
    window_->applyTimelineVideoFrame(WfsAnimation::VideoFrame{});videoAnimations_.clear();
    window_->timelineAudio->suspend();
    window_->audioOutput->setMuted(sourceMuted_);
    window_->timelineAudio->setTimeline(window_->timelineWidget->projectTimeline(),false);
    window_->setTimelinePreviewBlank(false,QString());
    window_->setTimelineStillPresentation(false);
    const auto source=window_->player->source().toLocalFile();
    window_->videoInfoLabel->setText(source.isEmpty()?tr("No video loaded"):QFileInfo(source).fileName());
    const qint64 duration=qBound<qint64>(qint64(0),window_->player->duration(),qint64(2147483647));
    window_->positionSlider->setRange(0,int(duration));
    window_->positionSlider->setEnabled(duration>0);
    window_->updatePosition(window_->player->position());
    window_->updatePlaybackState(window_->player->playbackState());
    if(restoreSource && !source.isEmpty())window_->analyzeTimelineSource(source);
    else window_->clearTimelineAudio();
    emit modeChanged(false);
}

void TimelinePlayback::resetForProject()
{
    // leave() deliberately retains Source-mode state and is a no-op when
    // inactive. Project replacement needs a separate, unconditional reset.
    ++projectGeneration_;
    leave(false);
    // Unconditional full reset, including projects replaced from Source mode.
    window_->resetTimelineSpectrum();
    stopClockCompensation("project-reset");
    active_=false;running_=false;phase_=Phase::End;
    window_->timelineWidget->endPlaybackFollow();
    tickTimer_.stop();seekTimer_.stop();stopSeekFrameWatch();
    QObject::disconnect(frameTraceConnection_);frameTraceConnection_={};
    refreshQueued_=false;
    cancelPreload();
    frameCache_.clear();cacheDecoderKey_={};cacheDecoderSource_=QUrl();
    plan_={};effectPlan_={};videoAnimations_.clear();segment_={};
    position_=targetSource_=gapStart_=0;analyzedPath_.clear();
    seekIssued_=false;waitingPlaybackStarted_=false;
    playbackSeekRetries_=pausedPrimeAttempts_=0;
    waitClock_.invalidate();gapClock_.invalidate();spectrumClock_.invalidate();
    seekRequestClock_.invalidate();seekRequestPosition_=-1;
    promotionClock_.invalidate();promotionFirstPts_=-1;
    avRunClock_.invalidate();avLastLogMs_=avLastPositionMs_=-1;
    nextWaitTraceMs_=nextFrameTraceMs_=0;
    imageCommittedEvents_=cachedCommittedFrames_=0;
    // Cancel old jobs and release resident metadata, not disk proxy packs.
    resetProxyPreparation();
}

void TimelinePlayback::refreshPlan()
{
    if(!active_ || window_->timelineWidget->hasActiveGesture())return;
    stopClockCompensation("plan-refresh");
    const auto timeline=window_->timelineWidget->projectTimeline();
    const bool hadEffects=!effectPlan_.items.empty();
    effectPlan_=WfsEffectPlan::build(timeline);
    if(hadEffects && effectPlan_.items.empty())window_->clearTimelineAudio();
    refreshVideoAnimations(timeline);
    window_->refreshTimelineEffectCache(effectPlan_);
    window_->timelineAudio->setTimeline(timeline,true);
    auto next=WfsVideoPlan::build(timeline);
    if(next==plan_){spectrumClock_.invalidate();updateUi();return;}
    const auto *chosen=next.at(position_);
    qint64 startUs=-1,endUs=-1;double rate=0;
    const bool committed=window_->committedTimelineFrameMetadata(startUs,endUs,rate);
    const bool keep=chosen && committed &&
        window_->player->source()==cacheDecoderSource_ &&
        WfsPreload::keepPausedFrame(!running_ && phase_==Phase::Media,
            seekTimer_.isActive(),cacheDecoderKey_,cacheKey(chosen->path),
            segment_.sourceAt(position_),chosen->sourceAt(position_),
            window_->player->position(),startUs,endUs);
    promotionClock_.invalidate();promotionFirstPts_=-1;
    plan_=std::move(next);seekTimer_.stop();stopSeekFrameWatch();cancelPreload();
    queueProxySources();
    // Invalidate on effective VideoPlan changes (including relinks).
    frameCache_.clear();seekRequestClock_.invalidate();seekRequestPosition_=-1;
    if(keep){
        segment_=*plan_.at(position_);targetSource_=qint64(segment_.sourceAt(position_));
        spectrumClock_.invalidate();rememberCurrentFrame();
        traceSeek("plan-refresh-kept-exact-frame");updateUi();return;
    }
    beginAt(qMin(position_,qint64(plan_.end)));
}

void TimelinePlayback::seek(qint64 position,bool coalesce)
{
    QElapsedTimer requestClock;requestClock.start();
    if(!activate())return;
    traceAvClock("seek-request",true);avRunClock_.invalidate();
    stopClockCompensation("seek");
    promotionClock_.invalidate();promotionFirstPts_=-1;
    const bool interruptMovingWait=running_ && phase_==Phase::Waiting && waitingPlaybackStarted_;
    window_->clearTimelineBoundaryHold();
    window_->setTimelineStillPresentation(true);
    running_=false;window_->timelineAudio->suspend();window_->player->pause();
    if(refreshQueued_){refreshQueued_=false;refreshPlan();}
    const qint64 target=qBound<qint64>(qint64(0),position,qint64(plan_.end));
    using WfsFrameCache::SeekAction;
    const auto action=WfsFrameCache::seekAction(coalesce,target==position_,
        phase_==Phase::Waiting || phase_==Phase::Media,seekTimer_.isActive(),interruptMovingWait);
    if(action==SeekAction::Keep){updateUi();return;}
    if(action==SeekAction::DispatchPending){dispatchSeek();return;}

    const bool wasPending=seekTimer_.isActive();
    seekTimer_.stop();stopSeekFrameWatch();
    if(!wasPending){
        collectPreload(false);
        // Preserve a verified pinned boundary image in LRU when the user
        // jumps instead of playing across the prepared cut.
        if(preparedBoundary_){
            const auto &p=*preparedBoundary_;
            frameCache_.insert(p.request.source,p.startUs,p.endUs,p.image,
                               std::size_t(p.image.sizeInBytes()));
        }
        cancelPreload(true);
    }
    ++seekRequestId_;
    window_->resetTimelineSpectrumForSeek(target,seekRequestId_);
    position_=target;seekRequestPosition_=target;seekRequestClock_=requestClock;
    spectrumClock_.invalidate();
    qInfo().noquote()<<"WFS-SEEK request"<<"timelineMs="<<target<<"coalesced="<<coalesce
        <<"requestId="<<seekRequestId_;
    // Single click, slider release and final scrub release dispatch now.
    // Only intermediate drag events keep the existing trailing debounce.
    if(action==SeekAction::Dispatch){dispatchSeek();return;}
    window_->showTimelineSpectrum(QVector<float>());
    window_->setTimelinePreviewBlank(true,tr("Seeking Timeline frame"),false);
    presentCachedSeekFrame();
    preloadWanted_={};
    if(!window_->hasTimelineSeekImage()){
        if(const auto *chosen=plan_.at(position_);chosen && !chosen->path.empty())
            preloadWanted_={WfsPreload::Purpose::Scrub,cacheKey(chosen->path),
                           position_,chosen->sourceAt(position_)};
    }
    // An exact RAM/disk image already satisfies visual scrubbing. Delay
    // the primary decoder's expensive seek until release or a short idle
    // period; misses retain the original shorter debounce and fallback.
    seekTimer_.start(window_->hasTimelineSeekImage()?WfsProxy::scrubIdleMs:WfsFrameCache::scrubDelayMs);
    updateUi();
    // The standby decoder can now work while mouse events keep the primary
    // trailing debounce active. Never cancel its in-flight job per move.
    servicePreload();
}

void TimelinePlayback::dispatchSeek()
{
    seekTimer_.stop();
    if(!active_)return;
    const QUrl previousSource=window_->player->source();
    beginAt(position_);
    // A ready same-source decoder can issue the request now. For a new
    // source, retain the accepted async load path rather than probing stale
    // backend metadata synchronously just after setSource().
    if(phase_==Phase::Waiting && window_->player->source()==previousSource)tick();
}

void TimelinePlayback::rememberCurrentFrame()
{
    if(!active_ || phase_!=Phase::Media || seekTimer_.isActive() ||
       !cacheDecoderKey_.valid() || window_->player->source()!=cacheDecoderSource_)return;
    qint64 startUs=-1,endUs=-1;double rate=0;
    if(!window_->committedTimelineFrameMetadata(startUs,endUs,rate) ||
       startUs<0 || endUs<=startUs)return;
    if(promotionClock_.isValid() && promotionFirstPts_>=0 && startUs>promotionFirstPts_){
        qInfo().noquote()<<"WFS-HANDOFF first-live-frame"
            <<"timelineMs="<<position_<<"ptsUs="<<startUs<<"elapsedMs="<<promotionClock_.elapsed();
        promotionFirstPts_=-1;
    }
    const qint64 playerPosition=window_->player->position();
    // Cache only the actual image committed on the accepted Media path.
    // Known PTS must be plausible for the current source clock. Inserting
    // a paced frame never fills its skipped neighbour's PTS interval.
    const bool near=running_?WfsPreviewSeek::playbackFrameNearPosition(playerPosition,startUs,endUs,rate):
        (WfsPreviewSeek::frameCovers(playerPosition,startUs,endUs,rate) ||
         WfsPreviewSeek::nextFrameNearSeek(playerPosition,startUs,rate));
    if(!near)return;
    const QImage image=window_->committedTimelineFrameImage();
    if(image.isNull() || image.sizeInBytes()<=0 ||
       std::size_t(image.sizeInBytes())>WfsFrameCache::maxImageBytes)return;
    // Own the CPU pixels in cache; never retain a backend-mapped decoder
    // buffer through an image returned by QVideoFrame::toImage(). This is
    // one bounded CPU copy of the already-converted Preview image.
    const QImage owned=image.copy();
    if(owned.isNull() || owned.sizeInBytes()<=0)return;
    frameCache_.insert(cacheDecoderKey_,startUs,endUs,owned,std::size_t(owned.sizeInBytes()));
}

void TimelinePlayback::presentCachedSeekFrame()
{
    if(!seekRequestClock_.isValid() || seekRequestPosition_!=position_)return;
    const auto *chosen=plan_.at(position_);
    if(!chosen||chosen->path.empty()){
        qInfo().noquote()<<"WFS-OPT4.4d.1 seek-cache"<<"requestId="<<seekRequestId_
            <<"timelineMs="<<position_<<"clipId="<<(chosen?qulonglong(chosen->clipId):0)
            <<"sourceId= none proxyResult= gap-or-no-source";
        return;
    }
    const auto source=cacheKey(chosen->path);
    const auto target=chosen->sourceAt(position_);
    const auto sourceId=TimelineProxyStore::sourceId(source);
    WfsFrameCache::Cache<QImage>::Hit hit;
    const bool found=frameCache_.find(source,target,hit);
    qInfo().noquote()<<"WFS-SEEK frame-cache"<<"hit="<<found
        <<"timelineMs="<<position_<<"targetMs="<<target
        <<"entries="<<qulonglong(frameCache_.size())
        <<"bytes="<<qulonglong(frameCache_.bytes())
        <<"requestAgeMs="<<seekRequestClock_.elapsed();
    proxyStore_.prioritize(source);
    if(found){
        window_->setTimelineSeekImage(hit.image,qint64(target),qint64(hit.startUs),seekRequestClock_,0,seekRequestId_);
        qInfo().noquote()<<"WFS-OPT4.4d.1 seek-cache"<<"requestId="<<seekRequestId_
            <<"clipId="<<qulonglong(chosen->clipId)<<"sourceId="<<sourceId
            <<"timelineMs="<<position_<<"targetMs="<<target<<"ramHit="<<true
            <<"proxyResult= not-needed"<<"imageQueued="<<window_->hasTimelineSeekImage()
            <<"requestAgeMs="<<seekRequestClock_.elapsed();
        return;
    }
    // Disk proxy images remain presentation-only; decoder commit is still
    // governed by the verified source/PTS seek gate.
    TimelineProxyStore::Hit proxyHit;
    QElapsedTimer lookup;lookup.start();
    const bool proxyFound=proxyStore_.find(source,qint64(target),proxyHit);
    const auto lookupMs=lookup.elapsed();
    if(proxyFound){
        qInfo().noquote()<<"WFS-PROXY hit"<<"timelineMs="<<position_
            <<"targetMs="<<target<<"ptsUs="<<proxyHit.startUs
            <<"readMs="<<lookupMs<<"requestAgeMs="<<seekRequestClock_.elapsed();
        window_->setTimelineSeekImage(proxyHit.image,qint64(target),proxyHit.startUs,seekRequestClock_,0,seekRequestId_);
    }
    qInfo().noquote()<<"WFS-OPT4.4d.1 seek-cache"<<"requestId="<<seekRequestId_
        <<"clipId="<<qulonglong(chosen->clipId)<<"sourceId="<<sourceId
        <<"timelineMs="<<position_<<"targetMs="<<target<<"ramHit="<<false
        <<"proxyHit="<<proxyFound<<"proxyResult="<<proxyHit.reason
        <<"lookupMs="<<lookupMs<<"imageQueued="<<window_->hasTimelineSeekImage()
        <<"ptsUs="<<proxyHit.startUs<<"endUs="<<proxyHit.endUs
        <<"requestAgeMs="<<seekRequestClock_.elapsed();
}

void TimelinePlayback::resetProxyPreparation()
{
    proxyStore_.reset();proxySourcesDirty_=true;proxyIdleClock_.invalidate();
    proxyValidationClock_.invalidate();selectedProxySource_={};selectedProxyVideo_=false;
    proxyWaitState_.clear();
}

void TimelinePlayback::stopProxyPreparation()
{
    proxyTimer_.stop();proxyStore_.reset("shutdown");proxyWaitState_.clear();
}

void TimelinePlayback::queueProxySources()
{
    std::vector<WfsFrameCache::Source> sources;
    std::set<std::string> seen;
    const auto add=[&](const std::string &path){
        if(path.empty()||!seen.insert(path).second)return;
        const auto source=cacheKey(path);
        if(source.valid())sources.push_back(source);
    };
    // The current Timeline target keeps priority. In Source mode the
    // selected library video comes first. Include library-only sources
    // and visible Timeline references, even before entering Preview.
    auto *list=window_->findChild<QListWidget *>("projectMediaList");
    const auto *selected=list?list->currentItem():nullptr;
    const auto videoItem=[](const QListWidgetItem *item){
        return item && item->data(Qt::UserRole+2).toString()==QStringLiteral("Video");
    };
    selectedProxyVideo_=videoItem(selected);
    const std::string selectedPath=selectedProxyVideo_?
        selected->data(Qt::UserRole).toString().toUtf8().toStdString():std::string{};
    selectedProxySource_=cacheKey(selectedPath);
    if(active_){
        if(const auto *chosen=plan_.at(position_))add(chosen->path);
        for(const auto &segment:plan_.segments)add(segment.path);
    }
    add(selectedPath);
    if(list)for(int i=0;i<list->count();++i){
        const auto *item=list->item(i);
        if(videoItem(item))add(item->data(Qt::UserRole).toString().toUtf8().toStdString());
    }
    if(!active_){
        const auto projectPlan=WfsVideoPlan::build(window_->timelineWidget->projectTimeline());
        for(const auto &segment:projectPlan.segments)add(segment.path);
    }
    proxyStore_.setSources(sources);
    proxySourcesDirty_=false;proxyValidationClock_.invalidate();
}

void TimelinePlayback::serviceProxy()
{
    // No work starts while playback, import, editing, modal dialogs or
    // either export path is active. Running jobs cancel cooperatively;
    // a cancelled source is eligible again, but not a genuine failure.
    WfsProxyJobs::Blockers blockers;
    for(auto *process:window_->findChildren<QProcess *>(QString(),Qt::FindDirectChildrenOnly)){
        if(process->state()!=QProcess::NotRunning)blockers.windowProcess=true;
        if(process->property("wfsSourceExport").toBool())blockers.sourceExport=true;
    }
    for(auto *process:window_->spectrumAnalyzer->findChildren<QProcess *>(QString(),Qt::FindDirectChildrenOnly))
        if(process->state()!=QProcess::NotRunning){blockers.sourceAnalysis=true;break;}
    blockers.timelineExport=window_->timelineExportRunning;
    blockers.timelineRunning=running_;
    blockers.playerPlaying=window_->player->playbackState()==QMediaPlayer::PlayingState;
    blockers.timelineWaiting=active_ && phase_==Phase::Waiting;
    blockers.seekTimer=seekTimer_.isActive();
    blockers.sourceSeeking=window_->isSeeking;
    blockers.gesture=window_->timelineWidget->hasActiveGesture();
    blockers.mediaImport=window_->mediaImportBusy();
    blockers.audioCache=window_->timelineAudio->preparingCache();
    blockers.modal=QApplication::activeModalWidget()!=nullptr;
    const char *blocker=WfsProxyJobs::busyReason(blockers);
    const bool busy=blocker!=nullptr;
    if(busy)cancelProxyWork(blocker);
    else{
        if(!proxyIdleClock_.isValid())proxyIdleClock_.start();
        if(proxySourcesDirty_)queueProxySources();
        if(!proxyValidationClock_.isValid() || proxyValidationClock_.elapsed()>=WfsProxyJobs::validateMs){
            proxyStore_.refreshReady();proxyValidationClock_.restart();
        }
    }
    const qint64 idleMs=proxyIdleClock_.isValid()?proxyIdleClock_.elapsed():-1;
    const bool allowStart=WfsProxyJobs::mayStart(busy,proxySourcesDirty_,idleMs);
    proxyStore_.poll(allowStart,idleMs);
    const bool retryWait=allowStart && proxyStore_.waitingForRetry(idleMs);
    const bool pending=proxySourcesDirty_ || proxyStore_.hasPendingWork();
    const QString waitState=!pending?QStringLiteral("settled"):
        busy?QStringLiteral("blocked:")+QString::fromLatin1(blocker):
        proxySourcesDirty_?QStringLiteral("queue-update"):
        retryWait?QStringLiteral("retry-wait"):
        allowStart?QStringLiteral("idle-permitted"):QStringLiteral("idle-debounce");
    // State transitions only, never one log line per 250 ms poll.
    if(waitState!=proxyWaitState_){
        proxyWaitState_=waitState;
        qInfo().noquote()<<"WFS-OPT4.2b idle-state"<<"state="<<waitState
            <<"queueDirty="<<proxySourcesDirty_<<"idleMs="<<idleMs
            <<"allowStart="<<allowStart;
    }
    // Separate label: never modify media item text/data (project identity).
    if(auto *label=window_->findChild<QLabel *>("projectProxyStatus")){
        QString message=proxyStore_.summary();
        if(pending && busy)message+=QStringLiteral(" (paused: ")+QString::fromLatin1(blocker)+QStringLiteral(")");
        else if(retryWait)message+=QStringLiteral(" (adaptive retry delay)");
        else if(pending && !allowStart)message+=QStringLiteral(" (waiting for idle window)");
        if(proxySourcesDirty_)message+=QStringLiteral("\nMedia queue update deferred until idle");
        else if(selectedProxyVideo_)
            message+=QStringLiteral("\nSelected: ")+proxyStore_.status(selectedProxySource_);
        if(label->text()!=message)label->setText(message);
    }
}

void TimelinePlayback::cancelPreload(bool keepDecoder)
{
    preloadWanted_={};preloadAttempted_={};preparedBoundary_.reset();
    preloader_.cancel(keepDecoder);
}

void TimelinePlayback::collectPreload(bool showScrub)
{
    auto prepared=preloader_.take();
    if(!prepared)return;
    const auto &request=prepared->request;
    if(!(cacheKey(request.source.path)==request.source))return;
    frameCache_.insert(request.source,prepared->startUs,prepared->endUs,
                       prepared->image,std::size_t(prepared->image.sizeInBytes()));
    if(request.purpose==WfsPreload::Purpose::Boundary && request==preloadWanted_){
        // Pin the actual decoded image; take() retained its paused
        // decoder evidence separately for promotion. Do not cancel it.
        preparedBoundary_=*prepared;
    }
    if(showScrub && seekTimer_.isActive() && !window_->hasTimelineSeekImage() &&
       request.purpose==WfsPreload::Purpose::Scrub && seekRequestPosition_==position_){
        if(const auto *chosen=plan_.at(position_);chosen &&
           WfsPreload::exactImageFor(request,cacheKey(chosen->path),
               chosen->sourceAt(position_),prepared->startUs,prepared->endUs)){
            presentCachedSeekFrame();
            preloadWanted_={};updateUi();
        }
    }
}

void TimelinePlayback::servicePreload()
{
    if(!active_)return;
    if(window_->timelineExportRunning){cancelPreload();return;}
    // Look ahead to the next actual video, even across a genuine black
    // interval. Keep the existing 3s horizon measured to the VIDEO cut.
    const bool inGap=phase_==Phase::Gap && WfsGap::genuine(segment_);
    const bool stablePlan=!refreshQueued_ && !window_->timelineWidget->hasActiveGesture();
    const auto *next=running_ && !seekTimer_.isActive() && (phase_==Phase::Media || inGap)?
        WfsGap::nextVideo(plan_,segment_,inGap):nullptr;
    const bool gapTarget=next && (inGap || next->start!=segment_.end);
    if(gapTarget && !stablePlan)next=nullptr;
    // Only a live, matching boundary can spend time on standby recovery.
    // Use the existing outgoing media clock or existing elapsed Gap clock.
    qint64 remaining=0;
    const auto *player=window_->player;
    if(next && stablePlan &&
       preloadWanted_.purpose==WfsPreload::Purpose::Boundary &&
       preloadWanted_==preloadAttempted_ &&
       preloadWanted_.timelineMs==next->start &&
       preloadWanted_.sourceMs==next->sourceIn &&
       preloadWanted_.source.path==next->path){
        if(inGap && gapClock_.isValid()){
            const auto livePosition=qMax(position_,qMin(qint64(segment_.end),gapStart_+gapClock_.elapsed()));
            remaining=qint64(WfsGap::remaining(livePosition,next->start));
        }else if(phase_==Phase::Media &&
           player->source()==cacheDecoderSource_ && cacheDecoderKey_.valid() &&
           player->playbackState()==QMediaPlayer::PlayingState &&
           player->mediaStatus()!=QMediaPlayer::StalledMedia &&
           player->mediaStatus()!=QMediaPlayer::InvalidMedia &&
           player->mediaStatus()!=QMediaPlayer::EndOfMedia &&
           (rateMatches(player->playbackRate(),1.0) ||
            rateMatches(player->playbackRate(),WfsClockCompensation::boostRate))){
            const qint64 mapped=qint64(segment_.start)+player->position()-qint64(segment_.sourceIn);
            const auto livePosition=qMax(position_,qBound<qint64>(
                qint64(segment_.start),mapped,qint64(segment_.end)));
            remaining=qint64(WfsGap::remaining(livePosition,next->start));
        }
    }
    preloader_.poll(remaining);collectPreload(true);
    if(!seekTimer_.isActive()){
        if(!next || !WfsPreload::inLookahead(position_,next->start))return;
        if(preloadWanted_.purpose!=WfsPreload::Purpose::Boundary ||
           preloadWanted_.timelineMs!=next->start || preloadWanted_.sourceMs!=next->sourceIn ||
           preloadWanted_.source.path!=next->path){
            cancelPreload(true);
            preloadWanted_={WfsPreload::Purpose::Boundary,cacheKey(next->path),
                           next->start,next->sourceIn};
            if(gapTarget)qInfo().noquote()<<"WFS-PRELOAD gap-target"
                <<"phase="<<(inGap?"gap":"media")<<"timelineMs="<<next->start
                <<"targetMs="<<next->sourceIn<<"remainingMs="<<qint64(next->start)-position_;
            WfsFrameCache::Cache<QImage>::Hit hit;
            if(frameCache_.find(preloadWanted_.source,preloadWanted_.sourceMs,hit)){
                preparedBoundary_=TimelinePreloader::Prepared{preloadWanted_,hit.image,hit.startUs,hit.endUs};
                qInfo().noquote()<<"WFS-PRELOAD boundary-cached"
                    <<"timelineMs="<<next->start<<"targetMs="<<next->sourceIn;
            }else{
                proxyStore_.prioritize(preloadWanted_.source);
                TimelineProxyStore::Hit proxyHit;
                if(proxyStore_.find(preloadWanted_.source,next->sourceIn,proxyHit)){
                    preparedBoundary_=TimelinePreloader::Prepared{preloadWanted_,
                        proxyHit.image,proxyHit.startUs,proxyHit.endUs};
                    qInfo().noquote()<<"WFS-PROXY boundary-ready"
                        <<"timelineMs="<<next->start<<"targetMs="<<next->sourceIn;
                }
            }
        }
    }
    if(WfsPreload::shouldStart(preloadWanted_,preloadAttempted_,preloader_.busy())){
        preloadAttempted_=preloadWanted_;
        preloader_.start(preloadWanted_);
    }
}

void TimelinePlayback::jump(qint64 delta)
{
    if(active_)seek(qBound<qint64>(qint64(0),position_+delta,qint64(plan_.end)));
}

void TimelinePlayback::toggle()
{
    if(!active_)return;
    if(running_){pause();return;}
    if(plan_.end<=0)return;
    // A backend that accepted the temporary rate but refuses restoration
    // must not silently resume Timeline playback at that rate.
    if(compensationDisabled_ && !rateMatches(window_->player->playbackRate(),1.0)){
        window_->player->setPlaybackRate(1.0);
        if(!rateMatches(window_->player->playbackRate(),1.0)){
            window_->statusBar()->showMessage(tr("Cannot restore normal video rate. Reopen WaveformStudio."),10000);
            return;
        }
    }
    cancelProxyWork("timeline-play-request");
    running_=true;traceSeek("play-request");
    ++avRunId_;avRunClock_.restart();avLastLogMs_=avLastPositionMs_=-1;
    traceAvClock("play-request",true);
    if(seekTimer_.isActive()){seekTimer_.stop();beginAt(position_);}
    else if(position_>=plan_.end || phase_==Phase::End)beginAt(0);
    else if(phase_==Phase::Gap){gapStart_=position_;gapClock_.restart();}
    else if(phase_==Phase::Media)window_->player->play();
    else if(phase_==Phase::Waiting && seekPriming_){
        // A paused prime may already have moved past the requested frame.
        // Re-enter the exact target rather than inheriting its decoder clock.
        beginAt(position_);return;
    }
    // Waiting owns decoder priming and the committed-image gate.
    updateUi();
}

void TimelinePlayback::pause()
{
    traceAvClock("pause-request",true);avRunClock_.invalidate();
    stopClockCompensation("pause");
    promotionClock_.invalidate();promotionFirstPts_=-1;
    if(window_->timelineExportRunning){cancelPreload();proxyStore_.cancelWork("timeline-export");}
    else cancelPreload(true);
    window_->clearTimelineBoundaryHold();
    window_->setTimelineStillPresentation(true);
    running_=false;window_->timelineAudio->suspend();window_->player->pause();seekPriming_=false;
    if(phase_==Phase::Waiting && waitingPlaybackStarted_ &&
       !seekGate_.ready(window_->player->position())){
        // Playhead is still the requested boundary. Pausing during running
        // recovery must seek that frame, not inherit a later moving image.
        beginAt(position_);return;
    }
    if(phase_==Phase::Waiting && seekIssued_)issuedSeekClock_.restart();
    gapStart_=position_;traceSeek("pause-request");updateUi();
}

qint64 TimelinePlayback::sourcePosition() const
{
    if(seekTimer_.isActive())return window_->player->position();
    if(phase_==Phase::Waiting || phase_==Phase::Media)
        return qMax<qint64>(qint64(0),qint64(segment_.sourceAt(position_)));
    return 0;
}

void TimelinePlayback::beginAt(qint64 position,bool naturalBoundary)
{
    if(!active_)return;
    stopClockCompensation("begin-at");
    promotionClock_.invalidate();promotionFirstPts_=-1;
    if(naturalBoundary || position!=seekRequestPosition_){
        seekRequestClock_.invalidate();seekRequestPosition_=-1;
    }
    window_->clearTimelineBoundaryHold();
    const auto *incoming=plan_.at(qBound<qint64>(qint64(0),position,qint64(plan_.end)));
    collectPreload(false);
    // A scheduled, genuinely empty video interval is not a seek/error.
    // Keep the existing Timeline mixer and any matching standby request.
    // Never keep a standby for a changed plan or an unresolved clip.
    if(WfsGap::enterContinuously(running_ && phase_==Phase::Media,naturalBoundary,
            !refreshQueued_ && !seekTimer_.isActive() &&
            !window_->timelineWidget->hasActiveGesture() && !window_->timelineExportRunning,
            segment_.end,position,incoming)){
        const auto *next=WfsGap::nextVideo(plan_,*incoming,true);
        const bool retain=next && preloadWanted_.valid() &&
            preloadWanted_==WfsPreload::Request{WfsPreload::Purpose::Boundary,
                cacheKey(next->path),next->start,next->sourceIn};
        position_=position;segment_=*incoming;spectrumClock_.invalidate();
        qInfo().noquote()<<"WFS-HANDOFF gap-enter-continuous"
            <<"timelineMs="<<position_<<"endMs="<<segment_.end<<"standbyRetained="<<retain;
        beginGap(tr("Timeline gap"),retain);return;
    }
    std::optional<TimelinePreloader::Prepared> prepared;
    if(naturalBoundary && running_ && incoming && !incoming->path.empty()){
        const auto source=cacheKey(incoming->path);
        const auto target=incoming->sourceAt(position);
        if(preparedBoundary_ && preparedBoundary_->request.timelineMs==position &&
           preparedBoundary_->request.sourceMs==target &&
           WfsPreload::exactImageFor(preparedBoundary_->request,source,target,
               preparedBoundary_->startUs,preparedBoundary_->endUs)){
            prepared=preparedBoundary_;
        }else{
            WfsFrameCache::Cache<QImage>::Hit hit;
            if(frameCache_.find(source,target,hit))
                prepared=TimelinePreloader::Prepared{
                    {WfsPreload::Purpose::Boundary,source,position,target},
                    hit.image,hit.startUs,hit.endUs};
            else{
                TimelineProxyStore::Hit proxyHit;
                if(proxyStore_.find(source,target,proxyHit))
                    prepared=TimelinePreloader::Prepared{
                        {WfsPreload::Purpose::Boundary,source,position,target},
                        proxyHit.image,proxyHit.startUs,proxyHit.endUs};
            }
        }
    }
    cancelPreload(true);
    if(!prepared && WfsBoundaryHold::eligible(naturalBoundary,running_,phase_==Phase::Media,
                                incoming && !incoming->path.empty()))
        window_->holdTimelineBoundaryFrame();
    window_->setTimelineStillPresentation(true);
    stopSeekFrameWatch();
    window_->timelineAudio->suspend();spectrumClock_.invalidate();
    position_=qBound<qint64>(qint64(0),position,qint64(plan_.end));
    const auto *chosen=plan_.at(position_);
    if(!chosen){
        phase_=Phase::End;running_=false;
        cancelPreload();
        window_->player->stop();window_->player->setSource(QUrl());
        cacheDecoderKey_={};cacheDecoderSource_=QUrl();
        seekRequestClock_.invalidate();seekRequestPosition_=-1;
        analyzedPath_.clear();window_->clearTimelineAudio();
        window_->setTimelinePreviewBlank(true,tr("End of Timeline"));
        window_->videoInfoLabel->setText(tr("Timeline | End"));
        updateUi();return;
    }
    segment_=*chosen;
    if(segment_.path.empty()) {
        beginGap(segment_.clipId?tr("Clip has no source"):tr("Timeline gap"));return;
    }
    const QString path=QString::fromUtf8(segment_.path.data(),int(segment_.path.size()));
    if(!QFileInfo(path).isFile()){beginGap(tr("Missing video source: %1").arg(QFileInfo(path).fileName()));return;}
    proxyStore_.prioritize(cacheKey(segment_.path));
    phase_=Phase::Waiting;seekIssued_=false;targetSource_=qint64(segment_.sourceAt(position_));
    waitingPlaybackStarted_=false;playbackSeekRetries_=0;pausedPrimeAttempts_=0;
    issuedSeekClock_.invalidate();
    imageCommittedEvents_=0;cachedCommittedFrames_=0;
    nextWaitTraceMs_=0;nextFrameTraceMs_=0;
    window_->showTimelineSpectrum(QVector<float>());
    waitClock_.restart();
    window_->player->pause();
    const QUrl source=QUrl::fromLocalFile(path);
    const bool differentSource=window_->player->source()!=source;
    if(differentSource || cacheDecoderSource_!=source){
        cacheDecoderSource_=source;cacheDecoderKey_=cacheKey(segment_.path);
    }
    // When already paused at this exact frame Qt may not emit a new frame.
    // Keep that valid image rather than clearing it and waiting indefinitely.
    const bool resetFrame=differentSource || window_->player->position()!=targetSource_;
    window_->setTimelinePreviewBlank(true,tr("Loading Timeline clip"),resetFrame,true);
    if(prepared){
        QElapsedTimer presentationClock;presentationClock.start();
        window_->setTimelineSeekImage(prepared->image,targetSource_,prepared->startUs,
                                      presentationClock,WfsPreload::boundaryImageMs);
        qInfo().noquote()<<"WFS-PRELOAD boundary-image-used"
            <<"timelineMs="<<position_<<"targetMs="<<targetSource_
            <<"ptsUs="<<prepared->startUs;
    }else if(!naturalBoundary)presentCachedSeekFrame();
    else qInfo().noquote()<<"WFS-PRELOAD boundary-unprepared"
            <<"timelineMs="<<position_<<"targetMs="<<targetSource_;
    startSeekFrameWatch(source,!resetFrame);
    traceSeek(differentSource?"begin-new-source":"begin-same-source");
    if(differentSource){
        window_->player->stop();window_->player->setSource(source);
    }
    analyzedPath_=path;
    window_->videoInfoLabel->setText(tr("Timeline | %1").arg(QFileInfo(path).fileName()));
    updateUi();
}

void TimelinePlayback::beginGap(const QString &reason,bool retainStandby)
{
    stopClockCompensation("gap");
    promotionClock_.invalidate();promotionFirstPts_=-1;
    if(!retainStandby)cancelPreload();
    stopSeekFrameWatch();
    phase_=Phase::Gap;gapStart_=position_;gapClock_.restart();
    window_->player->stop();window_->player->setSource(QUrl());
    cacheDecoderKey_={};cacheDecoderSource_=QUrl();
    seekRequestClock_.invalidate();seekRequestPosition_=-1;
    analyzedPath_.clear();
    window_->setTimelinePreviewBlank(true,reason);
    window_->videoInfoLabel->setText(tr("Timeline | %1").arg(reason));
    updateUi();traceAvClock("gap-enter",true);
}

void TimelinePlayback::failSegment(const QString &reason)
{
    traceSeek("seek-failed");
    qWarning().noquote()<<"WFS-SEEK failure:"<<reason;
    window_->statusBar()->showMessage(reason,6000);
    beginGap(reason);
}

void TimelinePlayback::advance()
{
    traceAvClock("cut-before",true);
    stopClockCompensation("cut");
    // For an exact contiguous cut within the same open file, the decoder
    // and Timeline audio are already progressing at the correct source time.
    // Re-evaluate clip-local animation/effects without a redundant seek.
    const auto *next=plan_.at(segment_.end);
    auto *player=window_->player;
    if(next && !next->path.empty() && player->source()==cacheDecoderSource_ &&
       player->mediaStatus()!=QMediaPlayer::EndOfMedia &&
       player->mediaStatus()!=QMediaPlayer::InvalidMedia){
        const auto mapped=qint64(next->start)+player->position()-qint64(next->sourceIn);
        if(WfsPreload::continuousCut(running_ && phase_==Phase::Media &&
              player->playbackState()==QMediaPlayer::PlayingState,
              cacheDecoderKey_,cacheKey(next->path),segment_.sourceAt(segment_.end),
              next->sourceIn,mapped,next->start,next->end)){
            cancelPreload(true);
            promotionClock_.invalidate();promotionFirstPts_=-1;
            segment_=*next;position_=mapped;targetSource_=qint64(next->sourceIn);
            spectrumClock_.invalidate();
            traceSeek("continuous-same-source-cut");updateUi();
            traceAvClock("cut-contiguous",true);return;
        }
    }
    // A prepared source decoder, unlike an image cache hit, can become
    // active without reopening or seeking at the cut.
    if(next && promoteBoundary(*next))return;
    const bool fromGap=phase_==Phase::Gap && WfsGap::genuine(segment_);
    if(next && !next->path.empty() && running_ && (phase_==Phase::Media || fromGap))
        qInfo().noquote()<<"WFS-HANDOFF fallback"<<"timelineMs="<<segment_.end
            <<"targetMs="<<next->sourceIn<<"fromGap="<<fromGap;
    // Otherwise advance by the scheduled boundary, never by time spent loading.
    beginAt(qint64(segment_.end),true);
}

bool TimelinePlayback::promoteBoundary(const WfsVideoPlan::Segment &next)
{
    const bool fromGap=phase_==Phase::Gap && WfsGap::genuine(segment_);
    if(!running_ || (phase_!=Phase::Media && !fromGap) || next.path.empty() ||
       next.start!=segment_.end || window_->timelineExportRunning)return false;
    if(fromGap && (seekTimer_.isActive() || refreshQueued_ ||
                   window_->timelineWidget->hasActiveGesture()))return false;
    const auto source=cacheKey(next.path);
    const WfsPreload::Request request{WfsPreload::Purpose::Boundary,source,next.start,next.sourceIn};
    if(!request.valid())return false;
    preloader_.poll();collectPreload(false);
    auto promotion=preloader_.takePromotable(request,qint64(next.sourceAt(next.end)));
    if(!promotion)return false;
    QElapsedTimer switchClock;switchClock.start();
    // Only an already healthy audio sink that survives this verified cut
    // can authorize clock compensation. Never arm on a cold seek/fallback.
    const auto audioBefore=window_->timelineAudio->clockSnapshot();
    const auto outgoingKey=cacheDecoderKey_;
    stopSeekFrameWatch();
    QObject::disconnect(frameTraceConnection_);frameTraceConnection_={};
    segment_=next;position_=qint64(next.start);targetSource_=qint64(next.sourceIn);
    cacheDecoderKey_=source;cacheDecoderSource_=promotion->player->source();
    analyzedPath_=cacheDecoderSource_.toLocalFile();
    seekRequestClock_.invalidate();seekRequestPosition_=-1;
    preloadWanted_={};preloadAttempted_={};preparedBoundary_.reset();
    spectrumClock_.invalidate();
    // Enter/stay in Media with the actual verified incoming decoder.
    // Never call beginAt(), suspend audio, or use a Proxy as decoder proof.
    if(fromGap){phase_=Phase::Media;gapClock_.invalidate();}
    promotionClock_.restart();promotionFirstPts_=promotion->prepared.startUs;
    auto *outgoing=window_->promoteTimelineDecoder(promotion->player,promotion->prepared.image,
        promotion->prepared.startUs,promotion->prepared.endUs,promotion->rate);
    bindFrameTrace();
    preloader_.recycle(outgoing,outgoingKey);
    window_->videoInfoLabel->setText(tr("Timeline | %1").arg(QFileInfo(analyzedPath_).fileName()));
    window_->player->play();
    qInfo().noquote()<<"WFS-HANDOFF promoted"<<"timelineMs="<<position_
        <<"targetMs="<<targetSource_<<"ptsUs="<<promotion->prepared.startUs
        <<"switchMs="<<switchClock.elapsed()<<"fromGap="<<fromGap;
    updateUi();
    if(healthyCompensationAudio(audioBefore))armClockCompensation(audioBefore.epoch);
    traceAvClock("cut-promoted",true);return true;
}

void TimelinePlayback::tick()
{
    if(!active_)return;
    servicePreload();
    if(seekTimer_.isActive())return;
    auto *player=window_->player;
    if(phase_==Phase::Waiting){
        const qint64 elapsed=waitClock_.elapsed();
        if(elapsed>=nextWaitTraceMs_){
            traceSeek("waiting");
            nextWaitTraceMs_=elapsed+1000;
        }
        const auto status=player->mediaStatus();
        if(status==QMediaPlayer::InvalidMedia || waitClock_.elapsed()>loadTimeoutMs){
            failSegment(tr("Video unavailable or seek timed out"));return;
        }
        // StalledMedia (5) can occur on a paused seek after source metadata
        // is already known. Do not block frame inspection solely on it.
        const bool ready=status==QMediaPlayer::LoadedMedia || status==QMediaPlayer::BufferedMedia ||
            status==QMediaPlayer::BufferingMedia || status==QMediaPlayer::EndOfMedia ||
            status==QMediaPlayer::StalledMedia;
        if(!ready || player->duration()<=0)return;
        if(!player->hasVideo() || targetSource_>=player->duration()){
            failSegment(tr("Video missing or source shorter than clip"));return;
        }
        if(!seekIssued_){
            if(!player->isSeekable() && targetSource_!=0)return;
            seekIssued_=true;traceSeek("issuing-set-position");
            const bool unchanged=player->position()==targetSource_;
            // Arm before setPosition: synchronous backends may send a frame.
            seekGate_.issue(unchanged);
            issuedSeekClock_.restart();
            player->pause();
            if(!unchanged)player->setPosition(targetSource_);
        }
        // Preserve the strict paused gate. A running decoder can deliver
        // multiple images before a transport tick; its current committed
        // image may be slightly beyond the requested source position.
        const qint64 sourceEnd=qint64(segment_.sourceAt(segment_.end));
        const qint64 playerPosition=player->position();
        const bool strictReady=seekGate_.ready(playerPosition);
        const bool imageReady=running_ ? seekGate_.readyForPlayback(playerPosition,sourceEnd)
                                       : strictReady;
        if(!imageReady){
            const qint64 seekAge=issuedSeekClock_.isValid()?issuedSeekClock_.elapsed():-1;
            if(running_){
                using WfsPreviewSeek::RunningWaitAction;
                const qint64 primeAge=runningPrimeClock_.isValid()?runningPrimeClock_.elapsed():-1;
                const bool missed=status==QMediaPlayer::EndOfMedia ||
                    seekGate_.playbackWindowMissed(playerPosition,sourceEnd);
                const auto action=WfsPreviewSeek::runningWaitAction(waitingPlaybackStarted_,
                    seekAge,primeAge,missed,playbackSeekRetries_);
                if(action==RunningWaitAction::Retry || action==RunningWaitAction::PauseAtBoundary){
                    const bool exhausted=action==RunningWaitAction::PauseAtBoundary;
                    if(exhausted){
                        // Never let a decoder play seconds ahead of a frozen
                        // Timeline once recovery is exhausted. Re-seek the
                        // original target with the accepted paused gate.
                        running_=false;
                        window_->clearTimelineBoundaryHold();
                        window_->timelineAudio->suspend();
                        traceSeek("running-handoff-exhausted-paused");
                        window_->statusBar()->showMessage(
                            tr("Clip transition delayed; paused at boundary. Press Play to resume."),6000);
                    }else{
                        ++playbackSeekRetries_;
                        traceSeek("retry-running-handoff");
                    }
                    player->pause();
                    stopSeekFrameWatch();
                    seekIssued_=false;waitingPlaybackStarted_=false;
                    // Keep original target and total waitClock_ deadline,
                    // including the last paused fallback. No stale image.
                    window_->setTimelinePreviewBlank(true,tr("Loading Timeline clip"),true,!exhausted);
                    startSeekFrameWatch(player->source(),false);
                    updateUi();return;
                }
                if(action==RunningWaitAction::Prime){
                    waitingPlaybackStarted_=true;
                    runningPrimeClock_.restart();
                    traceSeek("prime-running-decoder");
                    player->play();
                }else if(waitingPlaybackStarted_ && !missed &&
                         player->playbackState()!=QMediaPlayer::PlayingState){
                    player->play();
                }
            }else{
                const qint64 primeAge=runningPrimeClock_.isValid()?runningPrimeClock_.elapsed():-1;
                const bool missed=status==QMediaPlayer::EndOfMedia ||
                    seekGate_.playbackWindowMissed(playerPosition,sourceEnd);
                if(WfsHandoff::stopPausedPrime(seekPriming_,primeAge,playerPosition,targetSource_,missed)){
                    traceSeek("paused-prime-reseek");
                    player->pause();stopSeekFrameWatch();
                    seekIssued_=false;waitingPlaybackStarted_=false;
                    window_->setTimelinePreviewBlank(true,tr("Loading Timeline clip"),true);
                    presentCachedSeekFrame();
                    startSeekFrameWatch(player->source(),false);
                    updateUi();return;
                }
                if(WfsHandoff::primePaused(seekPriming_,pausedPrimeAttempts_,seekAge)){
                    ++pausedPrimeAttempts_;seekPriming_=true;runningPrimeClock_.restart();
                    traceSeek("prime-paused-decoder");
                    player->play();
                }
            }
            return;
        }
        if(seekPriming_ && !running_)player->pause();
        if(running_ && !strictReady){
            // Synchronize the Timeline and detached audio to the accepted
            // current decoder position, never beyond the scheduled segment.
            position_=qBound<qint64>(position_,
                qint64(segment_.start)+playerPosition-qint64(segment_.sourceIn),
                qint64(segment_.end)-1);
            traceSeek("running-handoff-catchup");
        }
        traceSeek("committed-preview-image-ready");
        stopSeekFrameWatch();
        phase_=Phase::Media;
        window_->setTimelinePreviewBlank(false,QString());
        rememberCurrentFrame();
        seekRequestClock_.invalidate();seekRequestPosition_=-1;
        if(running_)player->play();
        updateUi();traceAvClock("media-ready",true);return;
    }
    if(phase_==Phase::Gap){
        if(!running_)return;
        position_=qMin(qint64(segment_.end),gapStart_+gapClock_.elapsed());
        if(position_>=segment_.end){advance();return;}
        updateUi();return;
    }
    if(phase_!=Phase::Media || !running_)return;
    if(player->mediaStatus()==QMediaPlayer::InvalidMedia){failSegment(tr("Video playback failed"));return;}
    const qint64 mapped=qint64(segment_.start)+player->position()-qint64(segment_.sourceIn);
    position_=qBound<qint64>(qint64(segment_.start),mapped,qint64(segment_.end));
    if(position_>=segment_.end){advance();return;}
    if(player->mediaStatus()==QMediaPlayer::EndOfMedia){
        // Some backends report EndOfMedia before the last position callback.
        if(player->duration()>=segment_.sourceAt(segment_.end)){advance();return;}
        // A replaced/truncated source may end before the stored clip boundary.
        position_=qBound<qint64>(qint64(segment_.start),
            qint64(segment_.start)+player->duration()-qint64(segment_.sourceIn),qint64(segment_.end));
        failSegment(tr("Source ended before the clip boundary"));return;
    }
    updateUi();
}

void TimelinePlayback::updateUi()
{
    if(!active_)return;
    // Publish the newest transport sample before rendering/FFT/GUI work.
    // The dedicated audio service feeds its sink independently.
    const bool normalPlaying=window_->player->playbackState()==QMediaPlayer::PlayingState &&
        window_->player->mediaStatus()!=QMediaPlayer::StalledMedia;
    const auto bridgeAge=promotionClock_.isValid()?promotionClock_.elapsed():-1;
    const bool playing=running_ && !seekTimer_.isActive() && (phase_==Phase::Gap ||
        WfsHandoff::keepAudio(phase_==Phase::Media,normalPlaying,bridgeAge));
    if(bridgeAge>=WfsHandoff::audioBridgeMs && promotionClock_.isValid()){
        if(!normalPlaying || promotionFirstPts_>=0)
            qInfo().noquote()<<"WFS-HANDOFF startup-grace-ended"
                <<"timelineMs="<<position_<<"playing="<<normalPlaying;
        promotionClock_.invalidate();promotionFirstPts_=-1;
    }
    window_->timelineAudio->sync(position_,playing,sourceMuted_?0.0f:window_->audioOutput->volume());
    // Use Timeline transport intent rather than QMediaPlayer's temporary
    // priming state or StalledMedia transitions to select presentation.
    window_->setTimelineStillPresentation(!running_ || seekTimer_.isActive() ||
        (phase_!=Phase::Media && phase_!=Phase::Gap));
    const auto *segment=plan_.at(position_);
    const auto it=segment?videoAnimations_.find(segment->clipId):videoAnimations_.end();
    const auto frame=it==videoAnimations_.end()?WfsAnimation::VideoFrame{}:
        WfsAnimation::videoAt(it->second.animation,position_-it->second.timing.start,it->second.timing.duration);
    window_->applyTimelineVideoFrame(frame);
    const bool spectrumReady=window_->hasTimelineSeekImage() ||
        (!seekTimer_.isActive() && (phase_==Phase::Media || phase_==Phase::Gap));
    window_->applyTimelineEffects(effectPlan_,position_,spectrumReady);
    serviceClockCompensation();
    traceAvClock("sample");
    // Preserve the legacy raw-band presence/message update cadence.
    // Scheduled Spectrum and overlay envelopes use shared project time.
    if(!effectPlan_.items.empty() && spectrumReady && (!spectrumClock_.isValid() || (running_ && spectrumClock_.elapsed()>=50))){
        spectrumClock_.restart();window_->showTimelineSpectrum(window_->sampleTimelineSpectrum(position_));
    }
    window_->timelineWidget->setPlayhead(position_,running_);
    if(!window_->isSeeking){
        const QSignalBlocker block(window_->positionSlider);
        window_->positionSlider->setRange(0,int(plan_.end));
        window_->positionSlider->setEnabled(plan_.end>0);
        window_->positionSlider->setValue(int(position_));
    }
    window_->updateTimeLabel(position_,qint64(plan_.end));
    window_->playButton->setText(running_?tr("Pause Timeline"):tr("Play Timeline"));
}

void TimelinePlayback::stopSeekFrameWatch()
{
    QObject::disconnect(seekFrameConnection_);
    seekFrameConnection_={};
    seekGate_.cancel();
    issuedSeekClock_.invalidate();runningPrimeClock_.invalidate();
    // Do not stop a user-initiated playback request.
    if(seekPriming_ && !running_)window_->player->pause();
    seekPriming_=false;
}

void TimelinePlayback::startSeekFrameWatch(const QUrl &source,bool reuseExisting)
{
    const auto token=seekGate_.begin(targetSource_);
    // Only the actual SpectrumDisplay image-commit event can satisfy a seek.
    // Raw QVideoSink callbacks may precede conversion, be throttled, or be
    // rejected by the Preview widget.
    const auto generation=projectGeneration_;
    seekFrameConnection_=connect(window_,&MainWindow::timelinePreviewImageCommitted,this,
        [this,source,token,generation](qint64 startUs,qint64 endUs,double rate){
            if(generation!=projectGeneration_ || !active_ || phase_!=Phase::Waiting || seekTimer_.isActive() ||
               window_->player->source()!=source)return;
            ++imageCommittedEvents_;
            seekGate_.observe(token,true,startUs,endUs,rate);
            const qint64 position=window_->player->position();
            const bool ready=running_ ? seekGate_.readyForPlayback(position,
                qint64(segment_.sourceAt(segment_.end))) : seekGate_.ready(position);
            if(ready){
                QTimer::singleShot(0,this,[this,generation]{
                    if(generation==projectGeneration_ && active_ &&
                       phase_==Phase::Waiting && !seekTimer_.isActive())tick();
                });
            }
        });
    if(reuseExisting && window_->player->source()==source){
        // On first entering Timeline Preview, the sink may already hold a
        // valid zero-frame while the rendering widget has no QImage yet.
        // Safely adopt that frame into SpectrumDisplay before testing cache.
        window_->adoptCachedTimelineFrame(targetSource_);
        // No fresh callback is guaranteed if the player is already paused at
        // the target. Only reuse a frame that SpectrumDisplay actually holds.
        qint64 startUs=-1,endUs=-1;
        double rate=0;
        if(window_->committedTimelineFrameMetadata(startUs,endUs,rate)){
            ++cachedCommittedFrames_;
            seekGate_.observe(token,true,startUs,endUs,rate);
        }
    }
}

void TimelinePlayback::armClockCompensation(quint64 audioEpoch)
{
    using namespace WfsClockCompensation;
    stopClockCompensation("rearm");
    auto *player=window_->player;
    if(compensationDisabled_ || !active_ || !running_ || phase_!=Phase::Media ||
       window_->timelineExportRunning || sourceMuted_ || window_->audioOutput->volume()<=0 ||
       player->audioOutput()!=nullptr || !rateMatches(player->playbackRate(),1.0) ||
       qint64(segment_.end)-position_<minStartRemainingMs+warmupMs+2*sampleMs)return;
    const auto audio=window_->timelineAudio->clockSnapshot();
    if(!healthyCompensationAudio(audio) || audio.epoch!=audioEpoch)return;
    compensationPulse_.arm();compensationLast_={};
    compensationPlayer_=player;compensationEpoch_=audioEpoch;
    compensationClock_.restart();
    qInfo().noquote()<<"WFS-AV compensation-armed"<<"epoch="<<audioEpoch
        <<"timelineMs="<<position_<<"segmentEndMs="<<segment_.end;
}

void TimelinePlayback::stopClockCompensation(const char *reason)
{
    if(!compensationClock_.isValid())return;
    const auto age=compensationClock_.elapsed();
    const auto epoch=compensationEpoch_;
    const auto last=compensationLast_;
    auto *player=compensationPlayer_.data();
    const bool owned=compensationRateOwned_;
    // Clear ownership first: rate changes may emit synchronous Qt signals.
    compensationPulse_.cancel();compensationClock_.invalidate();
    compensationPlayer_.clear();compensationRateOwned_=false;
    compensationEpoch_=0;compensationLast_={};
    if(owned && player){
        player->setPlaybackRate(1.0);
        if(!rateMatches(player->playbackRate(),1.0)){
            compensationDisabled_=true;
            qWarning().noquote()<<"WFS-AV compensation-restore-failed"
                <<"timelineMs="<<position_<<"rate="<<player->playbackRate();
            player->pause();
            if(active_ && player==window_->player){
                running_=false;
                window_->timelineAudio->suspend();
                window_->statusBar()->showMessage(tr("Cannot restore normal video rate. Reopen WaveformStudio."),10000);
            }
        }
    }
    qInfo().noquote()<<"WFS-AV compensation-stop"<<"reason="<<reason
        <<"epoch="<<epoch<<"timelineMs="<<position_<<"ageMs="<<age
        <<"rateRequested="<<owned<<"rate="<<(player?player->playbackRate():0.0)
        <<"lastOffsetUs="<<(last.valid?QString::number(qint64(last.offsetUs)):QStringLiteral("na"))
        <<"lastLeadUs="<<(last.valid?QString::number(qint64(last.leadUs)):QStringLiteral("na"));
}

void TimelinePlayback::serviceClockCompensation()
{
    using namespace WfsClockCompensation;
    if(!compensationClock_.isValid())return;
    auto *player=compensationPlayer_.data();
    const auto age=compensationClock_.elapsed();
    const qint64 remaining=qint64(segment_.end)-position_;
    // No change during paused/seek/gap/export, unprepared transition,
    // source replacement, user mute, or non-playing backend state.
    if(!player || player!=window_->player || !active_ || !running_ ||
       phase_!=Phase::Media || seekTimer_.isActive() ||
       window_->timelineExportRunning || sourceMuted_ || window_->audioOutput->volume()<=0 ||
       player->audioOutput()!=nullptr || player->source()!=cacheDecoderSource_ ||
       !cacheDecoderKey_.valid() || player->playbackState()!=QMediaPlayer::PlayingState ||
       player->mediaStatus()==QMediaPlayer::StalledMedia ||
       player->mediaStatus()==QMediaPlayer::InvalidMedia ||
       player->mediaStatus()==QMediaPlayer::EndOfMedia){
        stopClockCompensation("transport-or-backend");return;
    }
    if(!rateMatches(player->playbackRate(),compensationRateOwned_?boostRate:1.0)){
        compensationDisabled_=true;
        stopClockCompensation("rate-changed");return;
    }
    if(compensationPulse_.expired(age,remaining)){
        stopClockCompensation("budget-or-cut");return;
    }
    if(!compensationPulse_.due(age))return;
    const auto audio=window_->timelineAudio->clockSnapshot();
    qint64 startUs=-1,endUs=-1;double frameRate=0;
    const bool realFrame=!window_->hasTimelineSeekImage() &&
        window_->committedTimelineFrameMetadata(startUs,endUs,frameRate);
    const auto e=evidence(healthyCompensationAudio(audio) &&
        audio.epoch==compensationEpoch_ && realFrame,
        audio.anchorMs,audio.processedUs,position_,
        qint64(segment_.sourceAt(position_)),startUs,endUs);
    compensationLast_=e;
    const auto action=compensationPulse_.observe(age,remaining,e);
    if(action==Action::Stop){
        stopClockCompensation(e.valid?"policy-stop":"clock-or-frame-unavailable");return;
    }
    if(action!=Action::Start)return;
    // Never move the playhead by an invented offset or seek the decoder.
    // Leave the separate audio mixer at 1x. Only the actual promoted
    // video decoder may temporarily catch up with processed audio.
    compensationRateOwned_=true;
    player->setPlaybackRate(boostRate);
    if(!rateMatches(player->playbackRate(),boostRate)){
        compensationDisabled_=true;
        stopClockCompensation("rate-not-applied");return;
    }
    qInfo().noquote()<<"WFS-AV compensation-start"<<"epoch="<<audio.epoch
        <<"timelineMs="<<position_<<"ageMs="<<age
        <<"offsetUs="<<e.offsetUs<<"leadUs="<<e.leadUs
        <<"rate="<<player->playbackRate();
}

// Read-only software clock measurements. No frame conversion, new timer,
// seek, resync decision, or independent clock is introduced here.
void TimelinePlayback::traceAvClock(const char *event,bool force)
{
    if(!active_ || !running_ || !avRunClock_.isValid())return;
    const qint64 elapsed=avRunClock_.elapsed();
    if(!WfsAVClock::sampleDue(elapsed,avLastLogMs_,force))return;
    const auto *player=window_->player;
    const auto audio=window_->timelineAudio->clockSnapshot();
    const char *phase=phase_==Phase::Media?"media":phase_==Phase::Gap?"gap":
                      phase_==Phase::Waiting?"waiting":"end";
    qint64 mappedSource=-1,startUs=-1,endUs=-1;
    if(phase_==Phase::Media && !seekTimer_.isActive() &&
       cacheDecoderKey_.valid() && player->source()==cacheDecoderSource_){
        // At cut-before, segment_ is deliberately still the outgoing
        // segment; include its bounds rather than looking up the incoming one.
        mappedSource=qint64(segment_.sourceAt(position_));
        double rate=0;
        if(window_->hasTimelineSeekImage() ||
           !window_->committedTimelineFrameMetadata(startUs,endUs,rate) ||
           startUs<0 || endUs<=startUs)startUs=endUs=-1;
    }
    const auto offset=audio.hasSink?WfsAVClock::audioMinusTimelineUs(
        audio.anchorMs,audio.processedUs,position_):std::optional<WfsAVClock::Time>{};
    const auto gap=WfsAVClock::sourceOutsideFrameUs(mappedSource,startUs,endUs);
    const auto text=[](const std::optional<WfsAVClock::Time> &value){
        return value?QString::number(qint64(*value)):QStringLiteral("na");
    };
    qInfo().noquote()<<"WFS-AV clock"<<"event="<<event<<"run="<<avRunId_
        <<"phase="<<phase<<"elapsedMs="<<elapsed
        <<"timelineMs="<<position_
        <<"previousTimelineMs="<<avLastPositionMs_
        <<"wallDeltaMs="<<(avLastLogMs_>=0?elapsed-avLastLogMs_:-1)
        <<"segmentStartMs="<<segment_.start<<"segmentEndMs="<<segment_.end
        <<"sourceInMs="<<segment_.sourceIn
        <<"playerMs="<<player->position()<<"sourceMs="<<mappedSource
        <<"mediaStatus="<<int(player->mediaStatus())
        <<"playbackState="<<int(player->playbackState())
        <<"videoRate="<<player->playbackRate()
        <<"compensating="<<compensationRateOwned_
        <<"frameStartUs="<<startUs<<"frameEndUs="<<endUs
        <<"sourceOutsideFrameUs="<<text(gap)
        <<"audioRegions="<<audio.hasRegions<<"audioSink="<<audio.hasSink
        <<"audioEpoch="<<audio.epoch<<"audioAnchorMs="<<audio.anchorMs
        <<"audioProcessedUs="<<audio.processedUs
        <<"audioState="<<audio.state<<"audioError="<<audio.error
        <<"audioDeviceFailed="<<audio.deviceFailed
        <<"audioMinusTimelineUs="<<text(offset);
    avLastLogMs_=elapsed;avLastPositionMs_=position_;
}

// Read-only, low-frequency playback trace for Qt Creator Application Output.
// No source paths or user media content are printed.
void TimelinePlayback::traceSeek(const char *event) const
{
    auto *p=window_->player;
    qInfo().noquote()<<"WFS-SEEK"<<event
        <<"requestId="<<(seekRequestClock_.isValid()?seekRequestId_:quint64(0))
        <<"clipId="<<qulonglong(segment_.clipId)<<"sourceId="<<TimelineProxyStore::sourceId(cacheDecoderKey_)
        <<"timelineMs="<<position_<<"targetMs="<<targetSource_
        <<"playerMs="<<p->position()<<"durationMs="<<p->duration()
        <<"mediaStatus="<<int(p->mediaStatus())
        <<"playbackState="<<int(p->playbackState())
        <<"seekable="<<p->isSeekable()<<"hasVideo="<<p->hasVideo()
        <<"seekIssued="<<seekIssued_<<"running="<<running_
        <<"waitMs="<<(waitClock_.isValid()?waitClock_.elapsed():-1)
        <<"imageCommits="<<imageCommittedEvents_
        <<"cachedCommits="<<cachedCommittedFrames_
        <<"lastCommittedPtsUs="<<seekGate_.lastFramePtsUs()
        <<"handoffRetries="<<playbackSeekRetries_
        <<"pausedPrimeAttempts="<<pausedPrimeAttempts_
        <<"seekAgeMs="<<(issuedSeekClock_.isValid()?issuedSeekClock_.elapsed():-1)
        <<"primeAgeMs="<<(runningPrimeClock_.isValid()?runningPrimeClock_.elapsed():-1)
        <<"requestAgeMs="<<(seekRequestClock_.isValid()?seekRequestClock_.elapsed():-1);
}
