#include "timelineplayback.h"
#include "mainwindow.h"
#include "timelinewidget.h"
#include "timelineaudio.h"
#include <QAudioOutput>
#include <QFileInfo>
#include <QMediaPlayer>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSlider>
#include <QStatusBar>
#include <QUrl>
#include <QVideoFrame>
#include <QVideoSink>
#include <QDebug>

namespace {
constexpr qint64 loadTimeoutMs=15000;
}

TimelinePlayback::TimelinePlayback(MainWindow *window) : QObject(window),window_(window)
{
    tickTimer_.setInterval(20);tickTimer_.setTimerType(Qt::PreciseTimer);
    seekTimer_.setSingleShot(true);seekTimer_.setInterval(45);
    connect(&tickTimer_,&QTimer::timeout,this,[this]{tick();});
    connect(&seekTimer_,&QTimer::timeout,this,[this]{if(active_)beginAt(position_);});
    connect(window_->timelineAudio,&TimelineAudio::waveformReady,this,[this]{
        if(active_ && !running_){spectrumClock_.invalidate();updateUi();}
    });
    connect(window_->timelineWidget,&TimelineWidget::historyChanged,this,[this]{
        if(!active_ || refreshQueued_)return;
        refreshQueued_=true;
        QTimer::singleShot(0,this,[this]{if(!refreshQueued_)return;refreshQueued_=false;refreshPlan();});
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
    window_->enterTimelineEffects();
    window_->refreshTimelineEffectCache(effectPlan_);
    sourceMuted_=window_->audioOutput->isMuted();window_->audioOutput->setMuted(true);
    window_->clearTimelineAudio();
    window_->timelineAudio->setTimeline(timeline,true);
    spectrumClock_.invalidate();
    window_->player->pause();
    emit modeChanged(true);
    tickTimer_.start();
    return true;
}

void TimelinePlayback::enter()
{
    if(active_)return;
    if(activate())beginAt(window_->timelineWidget->playheadPosition());
}

void TimelinePlayback::leave(bool restoreSource)
{
    if(!active_)return;
    running_=false;tickTimer_.stop();seekTimer_.stop();cancelFrameWait();
    window_->player->pause();
    active_=false;phase_=Phase::End;analyzedPath_.clear();
    window_->leaveTimelineEffects();
    window_->applyTimelineVideoFrame(WfsAnimation::VideoFrame{});videoAnimations_.clear();
    window_->timelineAudio->suspend();window_->audioOutput->setMuted(sourceMuted_);
    window_->timelineAudio->setTimeline(window_->timelineWidget->projectTimeline(),false);
    window_->setTimelinePreviewBlank(false,QString());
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

void TimelinePlayback::refreshPlan()
{
    if(!active_ || window_->timelineWidget->hasActiveGesture())return;
    const auto timeline=window_->timelineWidget->projectTimeline();
    const bool hadEffects=!effectPlan_.items.empty();
    effectPlan_=WfsEffectPlan::build(timeline);
    if(hadEffects && effectPlan_.items.empty())window_->clearTimelineAudio();
    refreshVideoAnimations(timeline);
    window_->refreshTimelineEffectCache(effectPlan_);
    window_->timelineAudio->setTimeline(timeline,true);
    auto next=WfsVideoPlan::build(timeline);
    if(next==plan_){spectrumClock_.invalidate();updateUi();return;}
    plan_=std::move(next);seekTimer_.stop();
    beginAt(qMin(position_,qint64(plan_.end)));
}

void TimelinePlayback::seek(qint64 position)
{
    if(!activate())return;
    running_=false;window_->player->pause();window_->timelineAudio->suspend();
    if(refreshQueued_){refreshQueued_=false;refreshPlan();}
    // Scrubbing coalesces rapid mouse moves and always pauses. Exact target
    // time is maintained while Qt loads/seeks the chosen media.
    running_=false;window_->player->pause();window_->timelineAudio->suspend();
    const qint64 target=qBound<qint64>(qint64(0),position,qint64(plan_.end));
    // A no-op seek must not discard an already paused frame: Qt may not send
    // another callback for an unchanged position.
    if(target==position_ && phase_==Phase::Media && !seekTimer_.isActive()){
        updateUi();return;
    }
    cancelFrameWait();position_=target;
    // Hide the old scene now, not after the coalescing timer fires. Keep its
    // cached pixels for the unchanged-position case in beginAt(). Empty bands
    // keep SpectrumDisplay in its blank/loading path during this interval.
    window_->showTimelineSpectrum(QVector<float>());
    window_->setTimelinePreviewBlank(true,tr("Seeking Timeline frame"),false);
    seekTimer_.start();spectrumClock_.invalidate();updateUi();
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
    running_=true;
    // A user-initiated Play supersedes temporary paused-seek priming.
    seekPriming_=false;
    if(seekTimer_.isActive()){seekTimer_.stop();beginAt(position_);}
    else if(position_>=plan_.end || phase_==Phase::End)beginAt(0);
    else if(phase_==Phase::Gap){gapStart_=position_;gapClock_.restart();}
    else if(phase_==Phase::Media || (phase_==Phase::Waiting && seekIssued_))
        window_->player->play();
    updateUi();
}

void TimelinePlayback::pause()
{
    running_=false;window_->player->pause();
    seekPriming_=false;
    if(phase_==Phase::Waiting && seekIssued_)seekIssueClock_.restart();
    gapStart_=position_;updateUi();
}

qint64 TimelinePlayback::sourcePosition() const
{
    if(seekTimer_.isActive())return window_->player->position();
    if(phase_==Phase::Waiting || phase_==Phase::Media)
        return qMax<qint64>(qint64(0),qint64(segment_.sourceAt(position_)));
    return 0;
}

void TimelinePlayback::beginAt(qint64 position)
{
    if(!active_)return;
    cancelFrameWait();
    window_->timelineAudio->suspend();spectrumClock_.invalidate();
    position_=qBound<qint64>(qint64(0),position,qint64(plan_.end));
    const auto *chosen=plan_.at(position_);
    if(!chosen){
        phase_=Phase::End;running_=false;
        window_->player->stop();window_->player->setSource(QUrl());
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
    phase_=Phase::Waiting;seekIssued_=false;targetSource_=qint64(segment_.sourceAt(position_));
    window_->showTimelineSpectrum(QVector<float>());
    waitClock_.restart();
    window_->player->pause();
    const QUrl source=QUrl::fromLocalFile(path);
    const bool differentSource=window_->player->source()!=source;
    // When already paused at this exact frame Qt may not emit a new frame.
    // Keep that valid image rather than clearing it and waiting indefinitely.
    const bool resetFrame=differentSource || window_->player->position()!=targetSource_;
    window_->setTimelinePreviewBlank(true,tr("Loading Timeline clip"),resetFrame);
    watchSeekFrames(source,!resetFrame);
    if(differentSource){
        window_->player->stop();window_->player->setSource(source);
    }
    analyzedPath_=path;
    window_->videoInfoLabel->setText(tr("Timeline | %1").arg(QFileInfo(path).fileName()));
    updateUi();
}

void TimelinePlayback::beginGap(const QString &reason)
{
    cancelFrameWait();
    phase_=Phase::Gap;gapStart_=position_;gapClock_.restart();
    window_->player->stop();window_->player->setSource(QUrl());
    analyzedPath_.clear();
    window_->setTimelinePreviewBlank(true,reason);
    window_->videoInfoLabel->setText(tr("Timeline | %1").arg(reason));
    updateUi();
}

void TimelinePlayback::failSegment(const QString &reason)
{
    qWarning().noquote()<<"Timeline Preview:"<<reason;
    window_->statusBar()->showMessage(reason,6000);
    beginGap(reason);
}

void TimelinePlayback::advance()
{
    // Advance by the scheduled boundary, never by source duration or the
    // wall-clock time spent loading. The next interval may be a higher layer.
    beginAt(qint64(segment_.end));
}

void TimelinePlayback::cancelFrameWait()
{
    QObject::disconnect(seekFrameConnection_);seekFrameConnection_={};
    if(seekPriming_ && !running_)window_->player->pause();
    seekPriming_=false;seekIssueClock_.invalidate();
    seekFrameGate_.cancel();
}

void TimelinePlayback::watchSeekFrames(const QUrl &source,bool allowCachedFrame)
{
    const auto token=seekFrameGate_.begin(targetSource_);
    auto *sink=window_->player->videoSink();
    if(!sink)return; // The existing bounded load timeout reports the failure.
    seekFrameConnection_=connect(sink,&QVideoSink::videoFrameChanged,this,
        [this,source,token](const QVideoFrame &frame){
            if(!active_ || phase_!=Phase::Waiting || seekTimer_.isActive() ||
               window_->player->source()!=source)return;
            seekFrameGate_.observe(token,frame.isValid(),frame.startTime(),
                                   frame.endTime(),frame.streamFrameRate());
            // Process matching frames promptly. Waiting for the next 20-ms
            // tick may allow playback to advance past the requested frame.
            if(seekFrameGate_.ready(window_->player->position()))
                QTimer::singleShot(0,this,[this]{
                    if(active_ && phase_==Phase::Waiting && !seekTimer_.isActive())tick();
                });
        });
    if(allowCachedFrame && window_->player->source()==source){
        const auto frame=sink->videoFrame();
        seekFrameGate_.observe(token,frame.isValid(),frame.startTime(),
                               frame.endTime(),frame.streamFrameRate());
    }
}

void TimelinePlayback::tick()
{
    if(!active_ || seekTimer_.isActive())return;
    auto *player=window_->player;
    if(phase_==Phase::Waiting){
        const auto status=player->mediaStatus();
        if(status==QMediaPlayer::InvalidMedia){
            failSegment(tr("Video unavailable"));return;
        }
        if(waitClock_.elapsed()>loadTimeoutMs){
            const auto pts=seekFrameGate_.lastFramePtsUs();
            failSegment(tr("Video seek timed out. Target: %1 ms; last received frame PTS: %2.")
                .arg(targetSource_).arg(pts>=0?QString::number(qint64(pts)/1000)+" ms":tr("unavailable")));
            return;
        }
        const bool ready=status==QMediaPlayer::LoadedMedia || status==QMediaPlayer::BufferedMedia ||
            status==QMediaPlayer::BufferingMedia || status==QMediaPlayer::EndOfMedia;
        if(!ready || player->duration()<=0)return;
        if(!player->hasVideo() || targetSource_>=player->duration()){
            failSegment(tr("Video missing or source shorter than clip"));return;
        }
        if(!seekIssued_){
            if(!player->isSeekable() && targetSource_!=0)return;
            seekIssued_=true;
            player->pause(); // Request the paused state before decoding the initial seek frame.
            const bool unchanged=player->position()==targetSource_;
            // Arm before setPosition(): a backend can deliver a frame synchronously.
            seekFrameGate_.issue(unchanged);
            seekIssueClock_.restart();
            if(!unchanged)player->setPosition(targetSource_);
        }
        // A position callback is not evidence that the requested frame arrived.
        if(!seekFrameGate_.ready(player->position())){
            // Some Qt/FFmpeg backends update player position on a paused seek
            // but do not decode/publish a new QVideoFrame until playback runs.
            // Briefly prime the muted video player while keeping Timeline's
            // running_ flag false, UI time fixed, and audio suspended. Never
            // treat player position alone as a successful seek.
            if(WfsPreviewSeek::shouldPrimePausedSeek(running_,seekPriming_,
                    seekIssueClock_.isValid()?seekIssueClock_.elapsed():-1)){
                seekPriming_=true;
                player->play();
            }else if(running_ && player->playbackState()!=QMediaPlayer::PlayingState){
                player->play();
            }
            return;
        }
        if(seekPriming_ && !running_)player->pause();
        if(seekFrameGate_.timestampFallback())
            qWarning()<<"Timeline Preview: seek frame has no PTS; using frame-receipt fallback.";
        cancelFrameWait();phase_=Phase::Media;
        window_->setTimelinePreviewBlank(false,QString());
        if(running_)player->play();
        updateUi();return;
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
    const auto *segment=plan_.at(position_);
    const auto it=segment?videoAnimations_.find(segment->clipId):videoAnimations_.end();
    const auto frame=it==videoAnimations_.end()?WfsAnimation::VideoFrame{}:
        WfsAnimation::videoAt(it->second.animation,position_-it->second.timing.start,it->second.timing.duration);
    window_->applyTimelineVideoFrame(frame);
    window_->applyTimelineEffects(effectPlan_,position_);
    const bool playing=running_ && !seekTimer_.isActive() && (phase_==Phase::Gap ||
        (phase_==Phase::Media && window_->player->playbackState()==QMediaPlayer::PlayingState &&
         window_->player->mediaStatus()!=QMediaPlayer::StalledMedia));
    window_->timelineAudio->sync(position_,playing,sourceMuted_?0.0f:window_->audioOutput->volume());
    if(!seekTimer_.isActive() && !effectPlan_.items.empty() && phase_!=Phase::Waiting && phase_!=Phase::End && (!spectrumClock_.isValid() || (running_ && spectrumClock_.elapsed()>=50))){
        spectrumClock_.restart();window_->showTimelineSpectrum(window_->timelineAudio->spectrum(position_));
    }
    window_->timelineWidget->setPlayhead(position_);
    if(!window_->isSeeking){
        const QSignalBlocker block(window_->positionSlider);
        window_->positionSlider->setRange(0,int(plan_.end));
        window_->positionSlider->setEnabled(plan_.end>0);
        window_->positionSlider->setValue(int(position_));
    }
    window_->updateTimeLabel(position_,qint64(plan_.end));
    window_->playButton->setText(running_?tr("Pause Timeline"):tr("Play Timeline"));
}
