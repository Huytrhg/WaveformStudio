#include "timelinepreloader.h"
#include "timelineproxypolicy.h"
#include "timelinehandoffpolicy.h"
#include "timelinerecoverypolicy.h"
#include "timelineframeboundarypolicy.h"
#include <QMediaPlayer>
#include <QVideoSink>
#include <QVideoFrame>
#include <QDebug>
#include <QSize>
#include <QMetaObject>
#include <utility>

namespace {
const char *purposeName(WfsPreload::Purpose purpose) {
    return purpose==WfsPreload::Purpose::Boundary?"boundary":"scrub";
}
constexpr qsizetype maxPreparedBytes=8*1024*1024;
static_assert(WfsRecovery::lookaheadMs==WfsPreload::lookaheadMs,"Recovery lookahead must match transport");
static_assert(WfsRecovery::maxFreshBudgetMs==WfsStandby::stabilizationDeadlineMs,"Recovery must obey standby deadline");
static_assert(WfsFrameBoundary::returnLimitMs==WfsStandby::correctionDeadlineMs,"Detour return uses the original correction deadline");
}

TimelinePreloader::~TimelinePreloader(){cancel();}

void TimelinePreloader::resetBoundaryState()
{
    ++boundaryGeneration_;
    boundaryStage_=WfsStandby::Stage::Acquire;
    boundaryReady_.reset();boundaryCandidate_.reset();
    boundaryClock_.invalidate();exactClock_.invalidate();
    boundaryCorrections_=0;
    frameDetourUsed_=false;frameDetourAwayMs_=-1;frameDetourBudgetMs_=0;
    frameDetourClock_.invalidate();
}

void TimelinePreloader::resetRecoveryState()
{
    firstAttemptReused_=recoveryAttempted_=false;
    recoveryRemainingMs_=recoveryBudgetMs_=0;
}

void TimelinePreloader::releaseDecoder()
{
    // Called by transport/poll, not by the frame callback. A fresh decoder
    // and sink for a different file isolate queued frames from the old file.
    ++generation_;
    auto *old=player_;
    player_=nullptr;sink_=nullptr;source_=QUrl();decoderKey_={};
    idleClock_.invalidate();resetBoundaryState();
    if(old){
        old->stop();
        old->setVideoOutput(nullptr);
        delete old;
    }
}

void TimelinePreloader::cancel(bool keepDecoder)
{
    const bool retain=keepDecoder && player_ && player_->mediaStatus()!=QMediaPlayer::InvalidMedia;
    if(busy_)qInfo().noquote()<<"WFS-PRELOAD cancelled"
        <<"purpose="<<purposeName(job_.purpose)<<"timelineMs="<<job_.timelineMs
        <<"targetMs="<<job_.sourceMs<<"ageMs="<<jobClock_.elapsed()<<"retained="<<retain;
    busy_=issued_=primed_=false;
    job_={};result_.reset();resetBoundaryState();resetRecoveryState();
    jobClock_.invalidate();seekClock_.invalidate();
    if(retain){
        if(player_->playbackState()==QMediaPlayer::PlayingState)player_->pause();
        idleClock_.restart();
    }else releaseDecoder();
}

void TimelinePreloader::start(const WfsPreload::Request &request)
{
    if(busy_ || !request.valid())return;
    result_.reset();resetBoundaryState();resetRecoveryState();
    job_=request;busy_=true;issued_=primed_=false;
    jobClock_.restart();seekClock_.invalidate();idleClock_.invalidate();
    const bool reused=player_ && decoderKey_==request.source &&
        player_->mediaStatus()!=QMediaPlayer::InvalidMedia;
    firstAttemptReused_=reused;
    if(!reused)openDecoder(request);
    else player_->pause();
    qInfo().noquote()<<"WFS-PRELOAD start"<<"purpose="<<purposeName(job_.purpose)
        <<"timelineMs="<<job_.timelineMs<<"targetMs="<<job_.sourceMs
        <<"reused="<<reused;
}

void TimelinePreloader::openDecoder(const WfsPreload::Request &request)
{
    releaseDecoder();
    player_=new QMediaPlayer(this);
    sink_=new QVideoSink(player_);
    decoderKey_=request.source;
    source_=QUrl::fromLocalFile(QString::fromUtf8(request.source.path.data(),
                                                int(request.source.path.size())));
    watchSink();
    // No QAudioOutput: the detached Timeline audio engine remains
    // the sole audio source. The sink is never shared with Preview.
    player_->setVideoOutput(sink_);
    player_->setSource(source_);
}

bool TimelinePreloader::tryFreshRecovery(const char *reason)
{
    if(!busy_ || !job_.valid())return false;
    const auto firstAge=jobClock_.isValid()?jobClock_.elapsed():-1;
    const auto budget=WfsRecovery::freshBudget(
        job_.purpose==WfsPreload::Purpose::Boundary,firstAttemptReused_,
        recoveryAttempted_,firstAge,recoveryRemainingMs_);
    if(!budget)return false;
    recoveryAttempted_=true;recoveryBudgetMs_=budget;
    qInfo().noquote()<<"WFS-PRELOAD recovery-start"
        <<"timelineMs="<<job_.timelineMs<<"targetMs="<<job_.sourceMs
        <<"reason="<<reason<<"firstAgeMs="<<firstAge
        <<"remainingMs="<<recoveryRemainingMs_<<"budgetMs="<<recoveryBudgetMs_
        <<"corrections="<<boundaryCorrections_;
    // Keep the request and its independently owned fallback image.
    // Discard all promotion evidence and revoke old sink/queued-Pause
    // generations before creating exactly one replacement standby.
    // Charge the old decoder's teardown as well as the new open.
    jobClock_.restart();seekClock_.invalidate();
    issued_=primed_=false;
    openDecoder(job_);
    qInfo().noquote()<<"WFS-PRELOAD recovery-opened"
        <<"timelineMs="<<job_.timelineMs<<"targetMs="<<job_.sourceMs
        <<"ageMs="<<jobClock_.elapsed()<<"budgetMs="<<recoveryBudgetMs_;
    return true;
}

void TimelinePreloader::fail(const char *reason,bool allowRecovery)
{
    if(!busy_)return;
    if(allowRecovery && tryFreshRecovery(reason))return;
    if(allowRecovery && job_.purpose==WfsPreload::Purpose::Boundary &&
       firstAttemptReused_ && !recoveryAttempted_)
        qInfo().noquote()<<"WFS-PRELOAD recovery-skipped"
            <<"timelineMs="<<job_.timelineMs<<"targetMs="<<job_.sourceMs
            <<"reason="<<reason<<"firstAgeMs="<<jobClock_.elapsed()
            <<"remainingMs="<<recoveryRemainingMs_;
    busy_=false;
    qInfo().noquote()<<"WFS-PRELOAD miss"<<"purpose="<<purposeName(job_.purpose)
        <<"timelineMs="<<job_.timelineMs<<"targetMs="<<job_.sourceMs
        <<"ageMs="<<jobClock_.elapsed()<<"reason="<<reason
        <<"corrections="<<boundaryCorrections_<<"recovery="<<recoveryAttempted_;
    resetBoundaryState();
    // poll() owns failure handling, outside videoFrameChanged.
    if(player_ && player_->mediaStatus()==QMediaPlayer::InvalidMedia)releaseDecoder();
    else if(player_){
        player_->pause();
        // A failed boundary stabilization must not leave a moving standby
        // decoder consuming resources. Retain only a stopped/paused one.
        if(job_.purpose==WfsPreload::Purpose::Boundary &&
           player_->playbackState()==QMediaPlayer::PlayingState)releaseDecoder();
        else idleClock_.restart();
    }
}

void TimelinePreloader::poll(qint64 recoveryRemainingMs)
{
    recoveryRemainingMs_=recoveryRemainingMs;
    if(!player_)return;
    if(!busy_){
        if(!result_ && idleClock_.isValid() && idleClock_.elapsed()>=WfsProxy::decoderIdleMs){
            qInfo().noquote()<<"WFS-PRELOAD idle-release";
            releaseDecoder();
        }
        else if(boundaryStage_==WfsStandby::Stage::Stable && boundaryReady_ &&
                !exactBoundary(*boundaryReady_)){
            // A late backend callback may invalidate an already stable
            // decoder. Revoke its promotion evidence before the cut.
            qInfo().noquote()<<"WFS-PRELOAD promotion-invalidated"
                <<"timelineMs="<<job_.timelineMs<<"targetMs="<<job_.sourceMs
                <<"playerMs="<<player_->position()<<"corrections="<<boundaryCorrections_;
            boundaryCandidate_=std::move(boundaryReady_);boundaryReady_.reset();
            busy_=true;
            requestBoundaryPause();
        }
        return;
    }
    if(recoveryAttempted_ && WfsRecovery::exhausted(jobClock_.elapsed(),recoveryBudgetMs_)){
        fail("fresh-recovery-deadline",false);return;
    }
    if(job_.purpose==WfsPreload::Purpose::Boundary && boundaryStage_!=WfsStandby::Stage::Acquire){
        serviceBoundary();return;
    }
    const auto timeout=job_.purpose==WfsPreload::Purpose::Boundary?
        WfsPreload::boundaryTimeoutMs:WfsPreload::scrubTimeoutMs;
    if(jobClock_.elapsed()>=timeout){fail("deadline");return;}
    const auto status=player_->mediaStatus();
    if(status==QMediaPlayer::InvalidMedia){fail("invalid-media");return;}
    const bool ready=status==QMediaPlayer::LoadedMedia || status==QMediaPlayer::BufferedMedia ||
        status==QMediaPlayer::BufferingMedia || status==QMediaPlayer::StalledMedia ||
        status==QMediaPlayer::EndOfMedia;
    if(!ready || player_->duration()<=0)return;
    if(!player_->hasVideo() || job_.sourceMs>=player_->duration()){fail("no-target-video",false);return;}
    if(!issued_){
        if(!player_->isSeekable() && job_.sourceMs!=0)return;
        player_->pause();issued_=true;seekClock_.restart();
        // A paused backend need not emit a second zero/current frame.
        if(player_->position()==job_.sourceMs)observe(sink_->videoFrame());
        else player_->setPosition(job_.sourceMs);
    }
    // A synchronous frame from setPosition may have started stabilization.
    // Never issue Play once an exact boundary image has been captured.
    const bool boundary=job_.purpose==WfsPreload::Purpose::Boundary;
    if(boundary && boundaryStage_!=WfsStandby::Stage::Acquire)return;
    const int primeAfter=boundary?WfsStandby::primeAfterMs:WfsPreload::primeAfterMs;
    if(busy_ && issued_ && !primed_ && seekClock_.elapsed()>=primeAfter){
        primed_=true;
        player_->play();
    }
}

void TimelinePreloader::observe(const QVideoFrame &frame)
{
    if(!busy_ || !issued_ || !player_ || player_->source()!=source_ || !frame.isValid())return;
    // Outward evidence is read only from poll(), not captured into
    // the target-image cache or allowed to queue Pause/Promotion.
    if(frameDetourAwayMs_>=0)return;
    const bool boundary=job_.purpose==WfsPreload::Purpose::Boundary;
    if(!WfsStandby::canCapture(boundary,boundaryStage_))return;
    const auto start=frame.startTime(),end=frame.endTime();
    if(!WfsPreload::exactImageFor(job_,decoderKey_,job_.sourceMs,start,end))return;
    QImage image=frame.toImage();
    if(image.isNull())return;
    const QSize limit(960,540);
    if(image.width()>limit.width() || image.height()>limit.height())
        image=image.scaled(limit,Qt::KeepAspectRatio,Qt::FastTransformation);
    if(image.isNull() || image.sizeInBytes()<=0 || image.sizeInBytes()>maxPreparedBytes)return;
    // Own the pixels independently of the extra decoder's surfaces.
    auto owned=image.copy();
    if(owned.isNull())return;
    result_=Prepared{job_,std::move(owned),start,end};
    if(boundary){
        // The image is usable as a fallback now, but it is NOT evidence
        // that the decoder has stopped at the requested position.
        boundaryCandidate_=result_;
        requestBoundaryPause();
        qInfo().noquote()<<"WFS-PRELOAD image-ready"<<"purpose=boundary"
            <<"timelineMs="<<job_.timelineMs<<"targetMs="<<job_.sourceMs
            <<"ptsUs="<<start<<"ageMs="<<jobClock_.elapsed()
            <<"corrections="<<boundaryCorrections_;
        return;
    }
    busy_=false;
    qInfo().noquote()<<"WFS-PRELOAD ready"<<"purpose="<<purposeName(job_.purpose)
        <<"timelineMs="<<job_.timelineMs<<"targetMs="<<job_.sourceMs
        <<"ptsUs="<<start<<"ageMs="<<jobClock_.elapsed();
    // Scrub behavior is unchanged: take() pauses outside this callback.
}

std::optional<TimelinePreloader::Prepared> TimelinePreloader::take()
{
    if(result_ && player_ && result_->request.purpose==WfsPreload::Purpose::Scrub){
        player_->pause();idleClock_.restart();
    }
    auto out=std::move(result_);result_.reset();return out;
}

bool TimelinePreloader::exactBoundary(const Prepared &p) const
{
    if(!player_ || !sink_ || p.image.isNull())return false;
    const auto status=player_->mediaStatus();
    const bool usable=player_->source()==source_ && player_->hasVideo() &&
        player_->duration()>job_.sourceMs &&
        (status==QMediaPlayer::LoadedMedia || status==QMediaPlayer::BufferedMedia ||
         status==QMediaPlayer::BufferingMedia || status==QMediaPlayer::StalledMedia);
    const auto frame=sink_->videoFrame();
    return frame.isValid() && WfsHandoff::promotable(
        p.request==job_ && decoderKey_==job_.source,
        player_->playbackState()==QMediaPlayer::PausedState,usable,
        job_.sourceMs,player_->duration(),player_->position(),
        p.startUs,p.endUs,frame.startTime(),frame.endTime());
}

void TimelinePreloader::requestBoundaryPause()
{
    boundaryStage_=WfsStandby::Stage::PausePending;
    // Queue immediately instead of waiting for the 20ms transport poll.
    // Never invoke QMediaPlayer::pause from inside videoFrameChanged.
    // The generation also protects a recycled/promoted player from old
    // queued requests after a cancel or a new boundary job.
    const auto ticket=++boundaryGeneration_;
    QMetaObject::invokeMethod(this,[this,ticket]{
        if(WfsStandby::canPause(busy_,boundaryStage_,ticket,boundaryGeneration_))
            pauseBoundary();
    },Qt::QueuedConnection);
}

void TimelinePreloader::pauseBoundary()
{
    if(!player_ || !busy_ || boundaryStage_!=WfsStandby::Stage::PausePending)return;
    boundaryStage_=WfsStandby::Stage::Settling;
    boundaryClock_.restart();exactClock_.invalidate();
    player_->pause();
}

void TimelinePreloader::correctBoundary()
{
    if(!player_ || !sink_ || player_->playbackState()!=QMediaPlayer::PausedState ||
       !player_->isSeekable() || !WfsStandby::canCorrect(boundaryCorrections_) ||
       WfsStandby::expired(jobClock_.elapsed())){
        fail("boundary-correction-unavailable");return;
    }
    ++boundaryCorrections_;
    const auto frame=sink_->videoFrame();
    const auto neighbor=WfsFrameBoundary::neighbor(
        job_.purpose==WfsPreload::Purpose::Boundary && boundaryCandidate_ &&
        boundaryCandidate_->request==job_ && decoderKey_==job_.source &&
        player_->source()==source_ && player_->hasVideo() && frame.isValid(),
        frameDetourUsed_,job_.sourceMs,player_->duration(),player_->position(),
        boundaryCandidate_?boundaryCandidate_->startUs:-1,
        boundaryCandidate_?boundaryCandidate_->endUs:-1,frame.startTime(),frame.endTime());
    const qint64 attemptDeadline=recoveryAttempted_?
        recoveryBudgetMs_:WfsStandby::stabilizationDeadlineMs;
    const auto detourBudget=neighbor?WfsFrameBoundary::budget(
        jobClock_.elapsed(),attemptDeadline,recoveryRemainingMs_,
        WfsRecovery::lookaheadMs,WfsRecovery::cutGuardMs):0;
    qInfo().noquote()<<"WFS-PRELOAD stabilize-reseek"
        <<"timelineMs="<<job_.timelineMs<<"targetMs="<<job_.sourceMs
        <<"playerMs="<<player_->position()<<"ptsUs="<<frame.startTime()
        <<"attempt="<<boundaryCorrections_<<"ageMs="<<jobClock_.elapsed();
    // Keep result_ available for the presentation-only fallback. Discard
    // the old candidate and arm the next phase BEFORE setPosition, which
    // may synchronously produce the corrected frame.
    boundaryReady_.reset();boundaryCandidate_.reset();
    boundaryStage_=WfsStandby::Stage::Correcting;
    ++boundaryGeneration_;boundaryClock_.restart();exactClock_.invalidate();
    frameDetourAwayMs_=-1;frameDetourBudgetMs_=0;frameDetourClock_.invalidate();
    if(neighbor && detourBudget>0){
        frameDetourUsed_=true;frameDetourAwayMs_=qint64(*neighbor);
        frameDetourBudgetMs_=qint64(detourBudget);frameDetourClock_.start();
        qInfo().noquote()<<"WFS-PRELOAD frame-detour-start"
            <<"timelineMs="<<job_.timelineMs<<"targetMs="<<job_.sourceMs
            <<"awayMs="<<frameDetourAwayMs_<<"sinkPtsUs="<<frame.startTime()
            <<"ageMs="<<jobClock_.elapsed()<<"budgetMs="<<frameDetourBudgetMs_
            <<"attempt="<<boundaryCorrections_<<"recovery="<<recoveryAttempted_;
        player_->setPosition(frameDetourAwayMs_);
        return;
    }
    if(neighbor)qInfo().noquote()<<"WFS-PRELOAD frame-detour-skipped"
        <<"timelineMs="<<job_.timelineMs<<"targetMs="<<job_.sourceMs
        <<"ageMs="<<jobClock_.elapsed()<<"remainingMs="<<recoveryRemainingMs_;
    player_->setPosition(job_.sourceMs);
    // No Play/prime in a corrective seek.
}

void TimelinePreloader::serviceFrameDetour()
{
    using WfsFrameBoundary::Outward;
    const auto frame=sink_->videoFrame();
    const auto status=player_->mediaStatus();
    const bool usable=player_->source()==source_ && decoderKey_==job_.source &&
        player_->hasVideo() && player_->duration()>frameDetourAwayMs_ &&
        player_->isSeekable() && player_->playbackState()==QMediaPlayer::PausedState &&
        frame.isValid() &&
        (status==QMediaPlayer::LoadedMedia || status==QMediaPlayer::BufferedMedia ||
         status==QMediaPlayer::BufferingMedia || status==QMediaPlayer::StalledMedia);
    const auto action=WfsFrameBoundary::outward(usable,frameDetourClock_.elapsed(),
        frameDetourBudgetMs_,recoveryRemainingMs_,WfsRecovery::cutGuardMs,
        job_.sourceMs,frameDetourAwayMs_,player_->position(),frame.startTime(),frame.endTime());
    if(action==Outward::Abort){abortFrameDetour("outward-timeout-or-cut");return;}
    if(action!=Outward::Return)return;
    qInfo().noquote()<<"WFS-PRELOAD frame-detour-return"
        <<"timelineMs="<<job_.timelineMs<<"targetMs="<<job_.sourceMs
        <<"awayMs="<<frameDetourAwayMs_<<"playerMs="<<player_->position()
        <<"ptsUs="<<frame.startTime()<<"endUs="<<frame.endTime()
        <<"detourAgeMs="<<frameDetourClock_.elapsed();
    // The actual outward frame has been verified. Arm normal exact-target
    // capture before the return seek; do not reset the attempt deadline.
    frameDetourAwayMs_=-1;boundaryClock_.restart();
    player_->setPosition(job_.sourceMs);
}

void TimelinePreloader::abortFrameDetour(const char *reason)
{
    qInfo().noquote()<<"WFS-PRELOAD frame-detour-abort"
        <<"timelineMs="<<job_.timelineMs<<"targetMs="<<job_.sourceMs
        <<"reason="<<reason<<"awayMs="<<frameDetourAwayMs_
        <<"detourAgeMs="<<frameDetourClock_.elapsed()<<"ageMs="<<jobClock_.elapsed();
    frameDetourAwayMs_=-1;frameDetourBudgetMs_=0;frameDetourClock_.invalidate();
    // Do not issue another seek/reopen at the actual cut. An old exact
    // still remains available, but the decoder is not promotable.
    if(recoveryRemainingMs_<=WfsRecovery::cutGuardMs){fail(reason,false);return;}
    if(tryFreshRecovery(reason))return;
    if(WfsStandby::canCorrect(boundaryCorrections_))correctBoundary();
    else fail(reason,false);
}

void TimelinePreloader::serviceBoundary()
{
    using WfsStandby::Stage;
    using WfsStandby::Action;
    if(!player_ || !sink_)return;
    if(WfsStandby::expired(jobClock_.elapsed())){
        fail("boundary-stabilization-deadline");return;
    }
    if(player_->mediaStatus()==QMediaPlayer::InvalidMedia){
        fail("invalid-media");return;
    }
    if(frameDetourClock_.isValid() && WfsFrameBoundary::expired(
            frameDetourClock_.elapsed(),frameDetourBudgetMs_)){
        abortFrameDetour("frame-detour-deadline");return;
    }
    if(boundaryStage_==Stage::PausePending)pauseBoundary();
    const bool paused=player_->playbackState()==QMediaPlayer::PausedState;
    if(boundaryStage_==Stage::Correcting){
        if(frameDetourAwayMs_>=0){serviceFrameDetour();return;}
        // Some backends retain an exact private-sink frame without a new
        // notification. This still requires the original exact PTS gate.
        if(paused && player_->position()==job_.sourceMs)
            observe(sink_->videoFrame());
        if(boundaryStage_!=Stage::Correcting)return;
        const auto action=WfsStandby::correction(paused,boundaryClock_.elapsed(),
                                                jobClock_.elapsed(),boundaryCorrections_);
        if(action==Action::Correct){
            // A reused decoder that missed its first paused correction
            // can consume the remaining lookahead on another identical
            // seek. Prefer a bounded fresh attempt while it still fits;
            // otherwise preserve the old second-correction path.
            if(!tryFreshRecovery("reused-correction-timeout"))correctBoundary();
        }else if(action==Action::Fail)fail("boundary-correction-timeout");
        return;
    }
    if(boundaryStage_!=Stage::Settling)return;
    const bool exact=boundaryCandidate_ && exactBoundary(*boundaryCandidate_);
    if(exact){
        if(!exactClock_.isValid())exactClock_.start();
    }else exactClock_.invalidate();
    const auto action=WfsStandby::settle(paused,exact,
        exactClock_.isValid()?exactClock_.elapsed():-1,boundaryClock_.elapsed(),
        jobClock_.elapsed(),boundaryCorrections_);
    if(action==Action::Correct){correctBoundary();return;}
    if(action==Action::Fail){fail("boundary-stabilization-failed");return;}
    if(action!=Action::Ready)return;
    boundaryReady_=std::move(boundaryCandidate_);boundaryCandidate_.reset();
    boundaryStage_=Stage::Stable;busy_=false;idleClock_.restart();
    qInfo().noquote()<<"WFS-PRELOAD promotion-ready"
        <<"timelineMs="<<job_.timelineMs<<"targetMs="<<job_.sourceMs
        <<"playerMs="<<player_->position()<<"ptsUs="<<boundaryReady_->startUs
        <<"quietMs="<<exactClock_.elapsed()<<"ageMs="<<jobClock_.elapsed()
        <<"corrections="<<boundaryCorrections_<<"recovery="<<recoveryAttempted_
        <<"frameDetour="<<frameDetourClock_.isValid();
    frameDetourClock_.invalidate();frameDetourBudgetMs_=0;
}

void TimelinePreloader::watchSink()
{
    const auto token=++generation_;
    connect(sink_,&QVideoSink::videoFrameChanged,this,[this,token](const QVideoFrame &frame){
        if(token==generation_)observe(frame);
    });
}

std::optional<TimelinePreloader::Promotion> TimelinePreloader::takePromotable(
    const WfsPreload::Request &request,qint64 sourceEndMs)
{
    if(!player_ || !sink_ || busy_ || !boundaryReady_ ||
       boundaryStage_!=WfsStandby::Stage::Stable ||
       request.purpose!=WfsPreload::Purpose::Boundary){
        qInfo().noquote()<<"WFS-HANDOFF rejected"<<"reason=not-prepared"
            <<"busy="<<busy_<<"stage="<<int(boundaryStage_)
            <<"corrections="<<boundaryCorrections_<<"recovery="<<recoveryAttempted_
            <<"timelineMs="<<request.timelineMs<<"targetMs="<<request.sourceMs;
        return {};
    }
    const auto status=player_->mediaStatus();
    const bool usable=player_->source()==source_ && player_->hasVideo() &&
        player_->duration()>request.sourceMs &&
        (status==QMediaPlayer::LoadedMedia || status==QMediaPlayer::BufferedMedia ||
         status==QMediaPlayer::BufferingMedia || status==QMediaPlayer::StalledMedia);
    const auto frame=sink_->videoFrame();
    const auto &p=*boundaryReady_;
    if(!frame.isValid() || p.image.isNull() ||
       !WfsHandoff::promotable(p.request==request && decoderKey_==request.source,
            player_->playbackState()==QMediaPlayer::PausedState,usable,
            request.sourceMs,sourceEndMs,player_->position(),p.startUs,p.endUs,
            frame.startTime(),frame.endTime())){
        qInfo().noquote()<<"WFS-HANDOFF rejected"<<"reason=decoder-not-exact"
            <<"timelineMs="<<request.timelineMs<<"targetMs="<<request.sourceMs
            <<"playerMs="<<player_->position()<<"state="<<int(player_->playbackState())
            <<"status="<<int(status)<<"ptsUs="<<frame.startTime()
            <<"preparedPtsUs="<<p.startUs<<"matching="<<(p.request==request && decoderKey_==request.source);
        return {};
    }
    Promotion promotion{player_,p,frame.streamFrameRate()};
    // Do not stop, detach the output or reopen the incoming decoder.
    // Its private sink remains with it. Revoke all old callback generations.
    ++generation_;QObject::disconnect(sink_,nullptr,this,nullptr);
    player_=nullptr;sink_=nullptr;source_=QUrl();decoderKey_={};
    busy_=issued_=primed_=false;job_={};result_.reset();resetBoundaryState();resetRecoveryState();
    idleClock_.invalidate();jobClock_.invalidate();seekClock_.invalidate();
    return promotion;
}

void TimelinePreloader::recycle(QMediaPlayer *player,const WfsFrameCache::Source &source)
{
    cancel();
    if(!player)return;
    // MainWindow already detached source audio and disconnected the old
    // Preview sink callback. Retain the outgoing decoder without reopening.
    player_=player;player_->setParent(this);sink_=player_->videoSink();
    source_=player_->source();decoderKey_=source;
    if(!sink_ || !source.valid() || source_.isEmpty() ||
       player_->mediaStatus()==QMediaPlayer::InvalidMedia){
        releaseDecoder();return;
    }
    watchSink();idleClock_.restart();
}

