#ifndef WFS_TIMELINE_PRELOADER_H
#define WFS_TIMELINE_PRELOADER_H

#include "timelinepreloadpolicy.h"
#include "timelinestandbypolicy.h"
#include <QObject>
#include <QElapsedTimer>
#include <QImage>
#include <QUrl>
#include <optional>

class QMediaPlayer;
class QVideoSink;
class QVideoFrame;

// Isolated standby decoder. Only a verified boundary job can transfer
// ownership of the paused player and its private sink to active Preview.
class TimelinePreloader final : public QObject {
public:
    struct Prepared {
        WfsPreload::Request request;
        QImage image;
        qint64 startUs=-1,endUs=-1;
    };
    struct Promotion {QMediaPlayer *player=nullptr; Prepared prepared; double rate=0;};
    explicit TimelinePreloader(QObject *parent=nullptr):QObject(parent){}
    ~TimelinePreloader() override;
    void start(const WfsPreload::Request &request);
    // A positive remaining project-clock distance permits a single fresh
    // retry. Default zero at the actual cut: never reopen there.
    void poll(qint64 recoveryRemainingMs=0);
    void cancel(bool keepDecoder=false);
    bool busy() const {return busy_;}
    std::optional<Prepared> take();
    std::optional<Promotion> takePromotable(const WfsPreload::Request &request,qint64 sourceEndMs);
    void recycle(QMediaPlayer *player,const WfsFrameCache::Source &source);
private:
    void watchSink();
    void releaseDecoder();
    void observe(const QVideoFrame &frame);
    void fail(const char *reason,bool allowRecovery=true);
    void openDecoder(const WfsPreload::Request &request);
    void resetRecoveryState();
    bool tryFreshRecovery(const char *reason);
    void resetBoundaryState();
    void requestBoundaryPause();
    void pauseBoundary();
    void serviceBoundary();
    void correctBoundary();
    void serviceFrameDetour();
    void abortFrameDetour(const char *reason);
    bool exactBoundary(const Prepared &prepared) const;
    QMediaPlayer *player_=nullptr;
    QVideoSink *sink_=nullptr;
    QUrl source_;
    WfsFrameCache::Source decoderKey_;
    WfsPreload::Request job_;
    std::optional<Prepared> result_,boundaryReady_,boundaryCandidate_;
    QElapsedTimer jobClock_,seekClock_,idleClock_,boundaryClock_,exactClock_;
    quint64 generation_=0,boundaryGeneration_=0;
    WfsStandby::Stage boundaryStage_=WfsStandby::Stage::Acquire;
    int boundaryCorrections_=0;
    // One two-step correction per decoder attempt. The outward frame
    // is never a prepared result or promotion candidate.
    bool frameDetourUsed_=false;
    qint64 frameDetourAwayMs_=-1,frameDetourBudgetMs_=0;
    QElapsedTimer frameDetourClock_;
    bool firstAttemptReused_=false,recoveryAttempted_=false;
    qint64 recoveryRemainingMs_=0,recoveryBudgetMs_=0;
    bool busy_=false,issued_=false,primed_=false;
};
#endif
