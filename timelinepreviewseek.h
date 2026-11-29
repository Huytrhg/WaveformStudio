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
