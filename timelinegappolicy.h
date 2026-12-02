#ifndef WFS_TIMELINE_GAP_POLICY_H
#define WFS_TIMELINE_GAP_POLICY_H

#include <cstdint>

namespace WfsGap {
using Time=std::int64_t;

// A planned black interval, not a clip with an absent/failed source.
template<class Segment> inline bool genuine(const Segment &s)
{
    return s.clipId==0 && s.path.empty() && s.start>=0 && s.end>s.start;
}

// VideoPlan merges adjacent empty intervals. Look through at most one
// such interval, never skip a clip with an unresolved or failed source.
// An immediately contiguous same-source cut still needs no standby;
// the same source after a real gap does need an exact decoder target.
template<class Plan,class Segment>
inline const Segment *nextVideo(const Plan &plan,const Segment &current,bool inGap)
{
    if(inGap?!genuine(current):current.path.empty())return nullptr;
    auto boundary=current.end;
    const auto *next=plan.at(boundary);
    if(!next || next->start!=boundary || next->end<=boundary)return nullptr;
    bool acrossGap=inGap;
    if(!inGap && genuine(*next)){
        acrossGap=true;boundary=next->end;next=plan.at(boundary);
    }
    if(!next || next->start!=boundary || next->end<=boundary || next->path.empty())return nullptr;
    if(!acrossGap && next->path==current.path && next->sourceIn==current.sourceAt(current.end))return nullptr;
    return next;
}

template<class Segment>
inline bool enterContinuously(bool runningMedia,bool natural,bool stablePlan,
                              Time outgoingEnd,Time position,const Segment *incoming)
{
    return runningMedia && natural && stablePlan && incoming && genuine(*incoming) &&
           position==outgoingEnd && incoming->start==position;
}

inline Time remaining(Time livePosition,Time target)
{
    return livePosition>=0 && target>livePosition?target-livePosition:0;
}
} // namespace WfsGap
#endif
