#ifndef WFSTIMELINEPLAYBACK_H
#define WFSTIMELINEPLAYBACK_H

#include "timelinevideoplan.h"
#include "timelineeffectplan.h"
#include "timelinepreviewseek.h"
#include "timelineframecache.h"
#include "timelinepreloader.h"
#include "timelineproxystore.h"
#include "timelineclockcompensation.h"
#include <QImage>
#include <QUrl>
#include <QObject>
#include <QTimer>
#include <QElapsedTimer>
#include <QPointer>
#include <QString>

class MainWindow;
class QMediaPlayer;
class QUrl;

// Timeline transport can promote the verified standby player at a cut.
// Source mode retains the currently selected player and original media.
class TimelinePlayback final : public QObject
{
    Q_OBJECT
public:
    explicit TimelinePlayback(MainWindow *window);
    bool active() const { return active_; }
    QJsonObject resourceSnapshot() const {
        return {{"active",active_},{"running",running_},
            {"positionMs",position_},{"planEndMs",qint64(plan_.end)},
            {"avRunId",qint64(avRunId_)},{"avRunAgeMs",avRunClock_.isValid()?avRunClock_.elapsed():qint64(-1)},
            {"phase",QString::fromLatin1(phase_==Phase::Media?"media":phase_==Phase::Gap?"gap":
                phase_==Phase::Waiting?"waiting":"end")},
            {"videoSegments",qint64(plan_.segments.size())},
            {"effectItems",qint64(effectPlan_.items.size())},
            {"videoAnimationClips",qint64(videoAnimations_.size())},
            {"frameCacheImages",qint64(frameCache_.size())},
            {"frameCachePayloadBytes",qint64(frameCache_.bytes())},
            {"frameCacheLimitBytes",qint64(WfsFrameCache::maxImageBytes)},
            {"frameCacheImageLimit",qint64(WfsFrameCache::maxImages)},
            {"preloaderBusy",preloader_.busy()},
            {"preparedBoundaryPayloadBytes",preparedBoundary_?
                qint64(preparedBoundary_->image.sizeInBytes()):qint64(0)},
            {"proxy",proxyStore_.resourceSnapshot()}};
    }
    void enter();
    void leave(bool restoreSource=true);
    void resetForProject(); // Also clears inactive plans and pending callbacks.
    void seek(qint64 position,bool coalesce=false);
    void toggle();
    void pause();
    void jump(qint64 delta);
    qint64 sourcePosition() const;
    void resetProxyPreparation();
    void stopProxyPreparation();
    void cancelProxyWork(const char *reason="foreground-request"){
        proxyIdleClock_.invalidate();proxyStore_.cancelWork(reason);
    }
signals:
    void modeChanged(bool timelineMode);
private:
    enum class Phase { End, Waiting, Media, Gap };
    bool activate();
    void refreshPlan();
    void beginAt(qint64 position,bool naturalBoundary=false);
    void beginGap(const QString &reason,bool retainStandby=false);
    void tick();
    void updateUi();
    void failSegment(const QString &reason);
    void advance();
    bool promoteBoundary(const WfsVideoPlan::Segment &next);
    void bindFrameTrace();
    void traceSeek(const char *event) const;
    void traceAvClock(const char *event,bool force=false);
    void armClockCompensation(quint64 audioEpoch);
    void serviceClockCompensation();
    void stopClockCompensation(const char *reason);
    void stopSeekFrameWatch();
    void startSeekFrameWatch(const QUrl &source,bool reuseExisting);
    void rememberCurrentFrame();
    void presentCachedSeekFrame();
    void dispatchSeek();
    void cancelPreload(bool keepDecoder=false);
    void queueProxySources();
    void serviceProxy();
    TimelineProxyStore proxyStore_;
    void collectPreload(bool showScrub);
    void servicePreload();
    TimelinePreloader preloader_;
    WfsPreload::Request preloadWanted_,preloadAttempted_;
    std::optional<TimelinePreloader::Prepared> preparedBoundary_;
    WfsFrameCache::Cache<QImage> frameCache_;
    WfsFrameCache::Source cacheDecoderKey_;
    QUrl cacheDecoderSource_;
    QElapsedTimer seekRequestClock_;
    qint64 seekRequestPosition_=-1;
    quint64 seekRequestId_=0; // Monotonic within this transport instance.
    MainWindow *window_;
    QTimer tickTimer_, seekTimer_, proxyTimer_;
    bool proxySourcesDirty_=true;
    QString proxyWaitState_; // Diagnostic transition suppression, not a scheduler gate.
    QElapsedTimer proxyIdleClock_,proxyValidationClock_;
    WfsFrameCache::Source selectedProxySource_;
    bool selectedProxyVideo_=false;
    QElapsedTimer waitClock_, gapClock_;
    QMetaObject::Connection frameTraceConnection_;
    QMetaObject::Connection seekFrameConnection_;
    WfsPreviewSeek::Gate seekGate_;
    QElapsedTimer issuedSeekClock_, runningPrimeClock_;
    bool seekPriming_=false;
    bool waitingPlaybackStarted_=false;
    int playbackSeekRetries_=0,pausedPrimeAttempts_=0;
    QElapsedTimer promotionClock_;
    // A bounded, video-only rate pulse after verified promotion. Its
    // elapsed clock never advances the project position independently.
    WfsClockCompensation::Pulse compensationPulse_;
    WfsClockCompensation::Evidence compensationLast_;
    QElapsedTimer compensationClock_;
    QPointer<QMediaPlayer> compensationPlayer_;
    quint64 compensationEpoch_=0;
    bool compensationRateOwned_=false;
    bool compensationDisabled_=false;
    qint64 promotionFirstPts_=-1;
    qint64 nextWaitTraceMs_=0,nextFrameTraceMs_=0;
    qint64 imageCommittedEvents_=0,cachedCommittedFrames_=0;
    WfsVideoPlan::Plan plan_;
    WfsEffectPlan::Plan effectPlan_;
    std::map<std::uint64_t,WfsProject::Clip> videoAnimations_;
    void refreshVideoAnimations(const WfsProject::Timeline &timeline);
    WfsVideoPlan::Segment segment_;
    Phase phase_=Phase::End;
    qint64 position_=0, targetSource_=0, gapStart_=0;
    QString analyzedPath_;
    bool active_=false, running_=false, seekIssued_=false;
    bool refreshQueued_=false;
    quint64 projectGeneration_=0;
    bool sourceMuted_=false;
    QElapsedTimer spectrumClock_;
    // Diagnostics only: reset on each user Play request.
    QElapsedTimer avRunClock_;
    quint64 avRunId_=0;
    qint64 avLastLogMs_=-1,avLastPositionMs_=-1;
};
#endif
