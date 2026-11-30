#include "timelinepreloader.h"
#include <QMediaPlayer>
#include <QVideoSink>
#include <QVideoFrame>
#include <QDebug>
#include <QSize>
#include <utility>

namespace {
const char *purposeName(WfsPreload::Purpose purpose) {
    return purpose==WfsPreload::Purpose::Boundary?"boundary":"scrub";
}
constexpr qsizetype maxPreparedBytes=8*1024*1024;
}

TimelinePreloader::~TimelinePreloader(){cancel();}

void TimelinePreloader::releaseDecoder()
{
    // Called by transport/poll, not by the frame callback. A fresh decoder
    // and sink for a different file isolate queued frames from the old file.
    ++generation_;
    auto *old=player_;
    player_=nullptr;sink_=nullptr;source_=QUrl();decoderKey_={};
    if(old){
        old->stop();
        old->setVideoOutput(nullptr);
        delete old;
    }
}

void TimelinePreloader::cancel()
{
    busy_=issued_=primed_=false;
    job_={};result_.reset();jobClock_.invalidate();seekClock_.invalidate();
    releaseDecoder();
}

void TimelinePreloader::start(const WfsPreload::Request &request)
{
    if(busy_ || !request.valid())return;
    result_.reset();job_=request;busy_=true;issued_=primed_=false;
    jobClock_.restart();seekClock_.invalidate();
    if(!player_ || !(decoderKey_==request.source)){
        releaseDecoder();
        player_=new QMediaPlayer(this);
        sink_=new QVideoSink(player_);
        decoderKey_=request.source;
        source_=QUrl::fromLocalFile(QString::fromUtf8(request.source.path.data(),
                                                    int(request.source.path.size())));
        const auto token=generation_;
        connect(sink_,&QVideoSink::videoFrameChanged,this,[this,token](const QVideoFrame &frame){
            if(token==generation_)observe(frame);
        });
        // No QAudioOutput: the detached Timeline audio engine remains
        // the sole audio source. The sink is never shared with Preview.
        player_->setVideoOutput(sink_);
        player_->setSource(source_);
    }else player_->pause();
    qInfo().noquote()<<"WFS-PRELOAD start"<<"purpose="<<purposeName(job_.purpose)
        <<"timelineMs="<<job_.timelineMs<<"targetMs="<<job_.sourceMs;
}

void TimelinePreloader::fail(const char *reason)
{
    if(!busy_)return;
    busy_=false;
    qInfo().noquote()<<"WFS-PRELOAD miss"<<"purpose="<<purposeName(job_.purpose)
        <<"timelineMs="<<job_.timelineMs<<"targetMs="<<job_.sourceMs
        <<"ageMs="<<jobClock_.elapsed()<<"reason="<<reason;
    // poll() owns failure handling, outside videoFrameChanged.
    if(job_.purpose==WfsPreload::Purpose::Boundary)releaseDecoder();
    else if(player_)player_->pause();
}

void TimelinePreloader::poll()
{
    if(!busy_ || !player_)return;
    const auto timeout=job_.purpose==WfsPreload::Purpose::Boundary?
        WfsPreload::boundaryTimeoutMs:WfsPreload::scrubTimeoutMs;
    if(jobClock_.elapsed()>=timeout){fail("deadline");return;}
    const auto status=player_->mediaStatus();
    if(status==QMediaPlayer::InvalidMedia){fail("invalid-media");return;}
    const bool ready=status==QMediaPlayer::LoadedMedia || status==QMediaPlayer::BufferedMedia ||
        status==QMediaPlayer::BufferingMedia || status==QMediaPlayer::StalledMedia ||
        status==QMediaPlayer::EndOfMedia;
    if(!ready || player_->duration()<=0)return;
    if(!player_->hasVideo() || job_.sourceMs>=player_->duration()){fail("no-target-video");return;}
    if(!issued_){
        if(!player_->isSeekable() && job_.sourceMs!=0)return;
        player_->pause();issued_=true;seekClock_.restart();
        // A paused backend need not emit a second zero/current frame.
        if(player_->position()==job_.sourceMs)observe(sink_->videoFrame());
        else player_->setPosition(job_.sourceMs);
    }
    if(busy_ && issued_ && !primed_ && seekClock_.elapsed()>=WfsPreload::primeAfterMs){
        primed_=true;
        player_->play();
    }
}

void TimelinePreloader::observe(const QVideoFrame &frame)
{
    if(!busy_ || !issued_ || !player_ || player_->source()!=source_ || !frame.isValid())return;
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
    busy_=false;
    qInfo().noquote()<<"WFS-PRELOAD ready"<<"purpose="<<purposeName(job_.purpose)
        <<"timelineMs="<<job_.timelineMs<<"targetMs="<<job_.sourceMs
        <<"ptsUs="<<start<<"ageMs="<<jobClock_.elapsed();
    // Do not call back into QMediaPlayer from inside its sink callback.
    // Further frames are ignored; take() pauses outside this callback.
}

std::optional<TimelinePreloader::Prepared> TimelinePreloader::take()
{
    if(result_ && player_)player_->pause();
    auto out=std::move(result_);result_.reset();return out;
}
