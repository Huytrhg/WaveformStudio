#ifndef WFS_TIMELINE_FRAME_BOUNDARY_POLICY_H
#define WFS_TIMELINE_FRAME_BOUNDARY_POLICY_H

#include <algorithm>
#include <cstdint>
#include <limits>
#include <optional>

namespace WfsFrameBoundary {
using Time=std::int64_t;
inline constexpr Time maxTimestampMs=std::numeric_limits<Time>::max()/1000;
inline constexpr Time maxFrameUs=100000,adjacentGapUs=1000;
inline constexpr Time outwardLimitMs=350,returnLimitMs=700;
inline constexpr Time maxBudgetMs=1120,minBudgetMs=500;

inline bool interval(Time start,Time end){
    return start>=0 && end>start;
}
inline bool covers(Time ms,Time start,Time end){
    return ms>=0 && ms<=maxTimestampMs && interval(start,end) &&
        start<=ms*1000 && ms*1000<end;
}

// Diagnose only a known exact target image and an adjacent, wrong sink
// interval while the paused player already reports the requested clock.
// The neighbor lies outside BOTH old intervals, and inside the source.
// It is a temporary seek location, not a new clip in-point.
inline std::optional<Time> neighbor(bool matchingPausedSeekable,bool used,
                                    Time target,Time duration,Time player,
                                    Time preparedStart,Time preparedEnd,
                                    Time sinkStart,Time sinkEnd)
{
    if(!matchingPausedSeekable || used || target!=player || target<0 ||
       duration<=target || duration>maxTimestampMs ||
       !covers(target,preparedStart,preparedEnd) ||
       !interval(sinkStart,sinkEnd) || covers(target,sinkStart,sinkEnd))return {};
    const Time preparedWidth=preparedEnd-preparedStart,sinkWidth=sinkEnd-sinkStart;
    if(preparedWidth>maxFrameUs || sinkWidth>maxFrameUs)return {};
    const bool adjacent=(sinkEnd<=preparedStart && preparedStart-sinkEnd<=adjacentGapUs) ||
        (preparedEnd<=sinkStart && sinkStart-preparedEnd<=adjacentGapUs);
    if(!adjacent)return {};
    const Time frameMs=(std::max(preparedWidth,sinkWidth)+999)/1000;
    const Time step=std::max<Time>(80,2*frameMs+17);
    const Time firstMs=std::min(preparedStart,sinkStart)/1000;
    if(firstMs>=step)return firstMs-step;
    const Time lastUs=std::max(preparedEnd,sinkEnd);
    const Time lastMs=lastUs/1000+(lastUs%1000!=0);
    if(lastMs<duration && step<duration-lastMs)return lastMs+step;
    return {};
}

// These inputs use the existing standby attempt deadline and live cut
// estimate. Do not restart the job clock for a two-step correction.
inline Time budget(Time age,Time deadline,Time remaining,Time lookahead,Time guard){
    if(age<0 || deadline<=age || remaining<=0 || lookahead<=0 || lookahead>3000 ||
       guard<0 || guard>=lookahead)return 0;
    const Time wall=std::min(remaining,lookahead)*100/105;
    const Time available=std::min({deadline-age,wall-guard,maxBudgetMs});
    return available>=minBudgetMs?available:0;
}
inline bool expired(Time age,Time total){return age<0 || total<minBudgetMs || age>=total;}

enum class Outward { Wait, Return, Abort };
// A position notification alone is insufficient. Require the actual
// private-sink interval to cover the neighbor and exclude the target.
// No approximate frame is accepted for either step.
inline Outward outward(bool matchingPausedSeekable,Time age,Time total,
                       Time remaining,Time guard,Time target,Time away,
                       Time player,Time start,Time end)
{
    if(expired(age,total) || age>=outwardLimitMs || guard<0 || remaining<=guard ||
       target<0 || away<0 || target==away)return Outward::Abort;
    if(matchingPausedSeekable && player==away && covers(away,start,end) &&
       !covers(target,start,end))return Outward::Return;
    return Outward::Wait;
}
} // namespace WfsFrameBoundary
#endif
