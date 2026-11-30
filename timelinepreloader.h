#ifndef WFS_TIMELINE_PRELOADER_H
#define WFS_TIMELINE_PRELOADER_H

#include "timelinepreloadpolicy.h"
#include <QObject>
#include <QElapsedTimer>
#include <QImage>
#include <QUrl>
#include <optional>

class QMediaPlayer;
class QVideoSink;
class QVideoFrame;

// An isolated, muted, one-job image decoder. Never routes raw frames to
// SpectrumDisplay, changes the primary player, or satisfies its seek gate.
class TimelinePreloader final : public QObject {
public:
    struct Prepared {
        WfsPreload::Request request;
        QImage image;
        qint64 startUs=-1,endUs=-1;
    };
    explicit TimelinePreloader(QObject *parent=nullptr):QObject(parent){}
    ~TimelinePreloader() override;
    void start(const WfsPreload::Request &request);
    void poll();
    void cancel(bool keepDecoder=false);
    bool busy() const {return busy_;}
    std::optional<Prepared> take();
private:
    void releaseDecoder();
    void observe(const QVideoFrame &frame);
    void fail(const char *reason);
    QMediaPlayer *player_=nullptr;
    QVideoSink *sink_=nullptr;
    QUrl source_;
    WfsFrameCache::Source decoderKey_;
    WfsPreload::Request job_;
    std::optional<Prepared> result_;
    QElapsedTimer jobClock_,seekClock_,idleClock_;
    quint64 generation_=0;
    bool busy_=false,issued_=false,primed_=false;
};
#endif
