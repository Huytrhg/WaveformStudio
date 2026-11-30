#ifndef WFS_TIMELINE_PREVIEW_SEEK_H
#define WFS_TIMELINE_PREVIEW_SEEK_H

#include <cmath>
#include <cstdint>

namespace WfsPreviewSeek {
// After a short paused-seek grace period, request actual frame production.
// QMediaPlayer remains owned by the Timeline transport: this policy must not
// bypass the frame timestamp gate or change the Timeline running state.
inline bool shouldPrimePausedSeek(bool running, bool alreadyPriming, int elapsedMs)
{
    return !running && !alreadyPriming && elapsedMs>=250;
}

// QMediaPlayer positions are milliseconds; QVideoFrame PTS/end times are
// microseconds. Inspect metadata only: never map, copy or retain frame pixels.
inline bool frameCovers(std::int64_t targetMs, std::int64_t startUs,
                        std::int64_t endUs, double frameRate)
{
    if(targetMs<0 || startUs<0)return false;
    const long double target=static_cast<long double>(targetMs)*1000.0L;
    const long double start=static_cast<long double>(startUs);
    const double rate=std::isfinite(frameRate) && frameRate>0.0 && frameRate<=1000.0
        ? frameRate : 30.0;
    const long double end=endUs>startUs ? static_cast<long double>(endUs)
                                      : start+1000000.0L/rate;
    // Allow integer-ms rounding, not the previous broad 100-ms frame window.
    constexpr long double roundingUs=2000.0L;
    return target>=start-roundingUs && target<end+roundingUs;
}

// When seeking to an arbitrary millisecond, some Qt backends report the
// *next* decoded frame rather than the frame covering the exact requested
// instant. Accept only a fresh frame no more than one frame interval beyond
// the request (bounded to 50 ms for unusually slow/unknown frame rates).
// This is not a general-purpose seek tolerance and cannot accept an old scene
// from seconds earlier.
inline bool nextFrameNearSeek(std::int64_t targetMs, std::int64_t startUs,
                              double frameRate)
{
    if(targetMs<0 || startUs<0)return false;
    const long double target=static_cast<long double>(targetMs)*1000.0L;
    const long double start=static_cast<long double>(startUs);
    const long double interval=std::isfinite(frameRate) && frameRate>0.0 && frameRate<=1000.0
        ? 1000000.0L/frameRate : 33333.34L;
    const long double allowance=std::fmin(50000.0L,interval+2000.0L);
    return start>target && start-target<=allowance;
}

// A running decoder can pass the requested timestamp before the next
// transport tick. Keep this recovery bounded and separate from paused seeks.
inline constexpr int playbackCatchUpMs=250;
// Cold-source paused seeks can take a few hundred milliseconds. Let the
// exact committed image win before starting the moving decoder.
inline constexpr int runningPrimeGraceMs=350;
inline constexpr int playbackRetryGraceMs=250;
inline constexpr int maxPlaybackSeekRetries=2;
inline constexpr int playbackFrameLagMs=100;

enum class RunningWaitAction { Wait, Prime, Retry, PauseAtBoundary };
inline RunningWaitAction runningWaitAction(bool primed, std::int64_t seekAgeMs,
                                          std::int64_t primeAgeMs,
                                          bool missed, int retries)
{
    if(!primed)
        return seekAgeMs>=runningPrimeGraceMs ? RunningWaitAction::Prime
                                            : RunningWaitAction::Wait;
    if(!missed || primeAgeMs<playbackRetryGraceMs)return RunningWaitAction::Wait;
    return retries<maxPlaybackSeekRetries ? RunningWaitAction::Retry
                                         : RunningWaitAction::PauseAtBoundary;
}

// The committed Preview image is paced at ~30fps, even for 60fps media.
// Backend position updates and paint/commit callbacks are asynchronous.
// Permit a small lag from the END of the committed frame, but only inside
// the existing bounded running handoff window (checked by the caller).
inline bool playbackFrameNearPosition(std::int64_t positionMs,
                                      std::int64_t startUs,
                                      std::int64_t endUs, double rate)
{
    if(positionMs<0 || startUs<0)return false;
    if(frameCovers(positionMs,startUs,endUs,rate) ||
       nextFrameNearSeek(positionMs,startUs,rate))return true;
    const long double start=static_cast<long double>(startUs);
    const double fps=std::isfinite(rate) && rate>0.0 && rate<=1000.0 ? rate : 30.0;
    const long double end=endUs>startUs ? static_cast<long double>(endUs)
                                      : start+1000000.0L/fps;
    const long double lag=static_cast<long double>(positionMs)*1000.0L-end;
    return lag>=0 && lag<=playbackFrameLagMs*1000.0L;
}

// One generation per seek. Disconnecting a Qt connection does not necessarily
// remove already queued calls, so an obsolete callback must not satisfy a
// newer request. Callers also check the expected player source URL.
class Gate {
public:
    using Token=std::uint64_t;
    Token begin(std::int64_t targetMs)
    {
        cancel();targetMs_=targetMs;active_=targetMs>=0;return generation_;
    }
    void cancel()
    {
        ++generation_;active_=false;issued_=false;unchanged_=false;
        valid_=false;afterIssue_=false;startUs_=-1;endUs_=-1;rate_=0;
    }
    void issue(bool positionAlreadyAtTarget)
    {
        if(!active_)return;
        issued_=true;unchanged_=positionAlreadyAtTarget;
    }
    void observe(Token token,bool valid,std::int64_t startUs,
                 std::int64_t endUs,double rate)
    {
        if(!active_ || token!=generation_)return;
        valid_=valid;startUs_=startUs;endUs_=endUs;rate_=rate;
        afterIssue_=issued_;
    }
    bool ready(std::int64_t playerPositionMs) const
    {
        if(!active_ || !issued_ || !valid_ || playerPositionMs<0)return false;
        const auto distance=std::abs(static_cast<long double>(playerPositionMs)-targetMs_);
        if(distance>100.0L)return false;
        if(startUs_>=0){
            if(frameCovers(targetMs_,startUs_,endUs_,rate_))return true;
            // Never grant this relaxation to a cached pre-seek frame. A paused
            // seek that lands between frame timestamps may return the next
            // frame first; the older gate would wait indefinitely in this case.
            return afterIssue_ && nextFrameNearSeek(targetMs_,startUs_,rate_);
        }
        // Some backends omit PTS. Do not stall all such sources indefinitely:
        // require a frame delivered after issuing the seek, or a valid cached
        // frame when no position change was needed. This is explicitly weaker
        // than timestamp verification; never call it frame-accurate seeking.
        return afterIssue_ || unchanged_;
    }
    // Only for Timeline Play while waiting for a committed image. First try
    // the existing strict gate, then allow a fresh, known-PTS image near the
    // actual player position. Both must remain inside the new segment and
    // within the bounded forward window. Never reuse this for paused seeks.
    bool readyForPlayback(std::int64_t playerPositionMs,
                          std::int64_t sourceEndMs) const
    {
        if(sourceEndMs<=targetMs_ || playerPositionMs>=sourceEndMs)return false;
        const long double endUs=static_cast<long double>(sourceEndMs)*1000.0L;
        if(startUs_>=0 && static_cast<long double>(startUs_)>=endUs)return false;
        if(ready(playerPositionMs))return true;
        if(!active_ || !issued_ || !valid_ || !afterIssue_ || startUs_<0 ||
           playerPositionMs<targetMs_)return false;
        const long double offset=static_cast<long double>(playerPositionMs)-targetMs_;
        const long double ptsOffset=static_cast<long double>(startUs_)-
                                    static_cast<long double>(targetMs_)*1000.0L;
        if(offset>playbackCatchUpMs || ptsOffset>playbackCatchUpMs*1000.0L ||
           (ptsOffset<0 && !frameCovers(targetMs_,startUs_,endUs_,rate_)))return false;
        return playbackFrameNearPosition(playerPositionMs,startUs_,endUs_,rate_);
    }
    // A missed window needs a new seek generation, not a progressively wider
    // tolerance. The transport owns the bounded retry count and load timeout.
    bool playbackWindowMissed(std::int64_t playerPositionMs,
                              std::int64_t sourceEndMs) const
    {
        if(!active_ || !issued_)return false;
        if(sourceEndMs<=targetMs_ || playerPositionMs>=sourceEndMs ||
           static_cast<long double>(playerPositionMs)-targetMs_>playbackCatchUpMs)return true;
        if(!valid_ || !afterIssue_ || startUs_<0)return false;
        const long double pts=static_cast<long double>(startUs_);
        return pts>=static_cast<long double>(sourceEndMs)*1000.0L ||
               pts-static_cast<long double>(targetMs_)*1000.0L>playbackCatchUpMs*1000.0L;
    }
    bool timestampFallback() const {return valid_ && startUs_<0;}
    std::int64_t lastFramePtsUs() const {return startUs_;}
private:
    Token generation_=0;
    std::int64_t targetMs_=0,startUs_=-1,endUs_=-1;
    double rate_=0;
    bool active_=false,issued_=false,unchanged_=false,valid_=false,afterIssue_=false;
};
}
#endif
