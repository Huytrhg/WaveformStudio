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
#include <QDebug>
#include <QVideoSink>
#include <QVideoFrame>
#include <QImage>

namespace {
constexpr qint64 loadTimeoutMs=15000;
constexpr qint64 seekToleranceMs=100;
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
    // Diagnostic only: inspect backend frame delivery without mapping pixels.
    if(auto *sink=window_->player->videoSink()){
        frameTraceConnection_=connect(sink,&QVideoSink::videoFrameChanged,this,
            [this](const QVideoFrame &frame){
                if(!active_ || phase_!=Phase::Waiting || !waitClock_.isValid())return;
                const qint64 elapsed=waitClock_.elapsed();
                if(elapsed<nextFrameTraceMs_)return;
                nextFrameTraceMs_=elapsed+300;
                qInfo().noquote()<<"WFS-SEEK frame valid="<<frame.isValid()
                    <<"startUs="<<frame.startTime()<<"endUs="<<frame.endTime()
                    <<"targetMs="<<targetSource_<<"playerMs="<<window_->player->position();
            });
    }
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
    running_=false;tickTimer_.stop();seekTimer_.stop();stopSeekFrameWatch();
    QObject::disconnect(frameTraceConnection_);frameTraceConnection_={};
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
    plan_=std::move(next);seekTimer_.stop();stopSeekFrameWatch();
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
    // Repeated mouse positions must not restart the decoder or reblank the
    // preview every time the Timeline emits the same seek position.
    if(target==position_ && (phase_==Phase::Waiting || phase_==Phase::Media)){
        updateUi();return;
    }
    stopSeekFrameWatch();
    position_=target;
    window_->showTimelineSpectrum(QVector<float>());
    window_->setTimelinePreviewBlank(true,tr("Seeking Timeline frame"),false);
    traceSeek("seek-request");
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
    running_=true;traceSeek("play-request");
    if(seekTimer_.isActive()){seekTimer_.stop();beginAt(position_);}
    else if(position_>=plan_.end || phase_==Phase::End)beginAt(0);
    else if(phase_==Phase::Gap){gapStart_=position_;gapClock_.restart();}
    else if(phase_==Phase::Media || (phase_==Phase::Waiting && seekIssued_))window_->player->play();
    updateUi();
}

void TimelinePlayback::pause()
{
    running_=false;window_->player->pause();seekPriming_=false;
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

void TimelinePlayback::beginAt(qint64 position)
{
    if(!active_)return;
    stopSeekFrameWatch();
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
    issuedSeekClock_.invalidate();
    imageConvertFailures_=0;imageCandidateChecks_=0;
    nextWaitTraceMs_=0;nextFrameTraceMs_=0;
    window_->showTimelineSpectrum(QVector<float>());
    waitClock_.restart();
    window_->player->pause();
    const QUrl source=QUrl::fromLocalFile(path);
    const bool differentSource=window_->player->source()!=source;
    // When already paused at this exact frame Qt may not emit a new frame.
    // Keep that valid image rather than clearing it and waiting indefinitely.
    const bool resetFrame=differentSource || window_->player->position()!=targetSource_;
    window_->setTimelinePreviewBlank(true,tr("Loading Timeline clip"),resetFrame);
    startSeekFrameWatch(source,!resetFrame);
    traceSeek(differentSource?"begin-new-source":"begin-same-source");
    if(differentSource){
        window_->player->stop();window_->player->setSource(source);
    }
    analyzedPath_=path;
    window_->videoInfoLabel->setText(tr("Timeline | %1").arg(QFileInfo(path).fileName()));
    updateUi();
}

void TimelinePlayback::beginGap(const QString &reason)
{
    stopSeekFrameWatch();
    phase_=Phase::Gap;gapStart_=position_;gapClock_.restart();
    window_->player->stop();window_->player->setSource(QUrl());
    analyzedPath_.clear();
    window_->setTimelinePreviewBlank(true,reason);
    window_->videoInfoLabel->setText(tr("Timeline | %1").arg(reason));
    updateUi();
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
    // Advance by the scheduled boundary, never by source duration or the
    // wall-clock time spent loading. The next interval may be a higher layer.
    beginAt(qint64(segment_.end));
}

void TimelinePlayback::tick()
{
    if(!active_ || seekTimer_.isActive())return;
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
        // Position changes are not proof of a displayed frame. Wait for an
        // actual video-sink frame after issuing the seek. A paused backend
        // that does not publish frames can be briefly primed without changing
        // Timeline running_ (or resuming the Timeline audio).
        if(!seekGate_.ready(player->position())){
            if(!running_ && !seekPriming_ && issuedSeekClock_.isValid() &&
               issuedSeekClock_.elapsed()>=250){
                seekPriming_=true;
                traceSeek("prime-paused-decoder");
                player->play();
            }else if(running_ && player->playbackState()!=QMediaPlayer::PlayingState){
                player->play();
            }
            return;
        }
        if(seekPriming_ && !running_)player->pause();
        traceSeek("sink-frame-image-ready");
        stopSeekFrameWatch();
        phase_=Phase::Media;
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
    if(!effectPlan_.items.empty() && phase_!=Phase::Waiting && phase_!=Phase::End && (!spectrumClock_.isValid() || (running_ && spectrumClock_.elapsed()>=50))){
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

void TimelinePlayback::stopSeekFrameWatch()
{
    QObject::disconnect(seekFrameConnection_);
    seekFrameConnection_={};
    seekGate_.cancel();
    issuedSeekClock_.invalidate();
    // Do not stop a user-initiated playback request.
    if(seekPriming_ && !running_)window_->player->pause();
    seekPriming_=false;
}

void TimelinePlayback::startSeekFrameWatch(const QUrl &source,bool reuseExisting)
{
    const auto token=seekGate_.begin(targetSource_);
    auto *sink=window_->player->videoSink();
    if(!sink){traceSeek("no-video-sink");return;}
    seekFrameConnection_=connect(sink,&QVideoSink::videoFrameChanged,this,
        [this,source,token](const QVideoFrame &frame){
            if(!active_ || phase_!=Phase::Waiting || seekTimer_.isActive() ||
                window_->player->source()!=source)return;
            // A valid QVideoFrame can still fail conversion in SpectrumDisplay.
            // Only inspect candidate frames that could satisfy this seek, then
            // demand a non-null QImage before releasing the Loading overlay.
            // Do not map or convert unrelated frames while scrubbing.
            const bool candidate=frame.isValid() &&
                (frame.startTime()<0 ||
                 WfsPreviewSeek::frameCovers(targetSource_,frame.startTime(),
                    frame.endTime(),frame.streamFrameRate()) ||
                 WfsPreviewSeek::nextFrameNearSeek(targetSource_,frame.startTime(),
                    frame.streamFrameRate()));
            bool imageReady=false;
            if(candidate){
                ++imageCandidateChecks_;
                imageReady=!frame.toImage().isNull();
                if(!imageReady){
                    ++imageConvertFailures_;
                    if(imageConvertFailures_<=3 || imageConvertFailures_%20==0)
                        qWarning().noquote()<<"WFS-SEEK frame-image-conversion-failed"
                            <<"targetMs="<<targetSource_
                            <<"ptsUs="<<frame.startTime()
                            <<"failures="<<imageConvertFailures_;
                }
            }
            seekGate_.observe(token,imageReady,frame.startTime(),
                              frame.endTime(),frame.streamFrameRate());
            if(seekGate_.ready(window_->player->position())){
                // This connection was registered after SpectrumDisplay's own
                // frame conversion callback. Queue a final state check after
                // the renderer had an opportunity to consume the frame.
                QTimer::singleShot(0,this,[this]{
                    if(active_ && phase_==Phase::Waiting && !seekTimer_.isActive())tick();
                });
            }
        });
    if(reuseExisting && window_->player->source()==source){
        // Only valid when the player was already at the requested source time.
        const auto frame=sink->videoFrame();
        // Cached frame is usable only if it can be converted as well.
        const bool imageReady=frame.isValid() && !frame.toImage().isNull();
        if(frame.isValid() && !imageReady)
            qWarning()<<"WFS-SEEK cached-frame-image-conversion-failed"
                <<"targetMs="<<targetSource_;
        seekGate_.observe(token,imageReady,frame.startTime(),
                          frame.endTime(),frame.streamFrameRate());
    }
}

// Read-only, low-frequency playback trace for Qt Creator Application Output.
// No source paths or user media content are printed.
void TimelinePlayback::traceSeek(const char *event) const
{
    auto *p=window_->player;
    qInfo().noquote()<<"WFS-SEEK"<<event
        <<"timelineMs="<<position_<<"targetMs="<<targetSource_
        <<"playerMs="<<p->position()<<"durationMs="<<p->duration()
        <<"mediaStatus="<<int(p->mediaStatus())
        <<"playbackState="<<int(p->playbackState())
        <<"seekable="<<p->isSeekable()<<"hasVideo="<<p->hasVideo()
        <<"seekIssued="<<seekIssued_<<"running="<<running_
        <<"waitMs="<<(waitClock_.isValid()?waitClock_.elapsed():-1)
        <<"imageCandidates="<<imageCandidateChecks_
        <<"imageFailures="<<imageConvertFailures_;
}
