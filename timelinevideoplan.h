#ifndef WFSTIMELINEVIDEOPLAN_H
#define WFSTIMELINEVIDEOPLAN_H

#include "projectrules.h"
#include <map>
#include <iterator>
#include <utility>

// Pure scheduling logic: half-open project intervals, first visible Video
// track wins (top row = foreground). One opaque source or black per interval.
namespace WfsVideoPlan {
using Time = WfsProject::Time;
struct Segment {
    Time start=0, end=0, sourceIn=0;
    std::uint64_t clipId=0;
    std::string path;
    bool operator==(const Segment &other) const {
        return start==other.start && end==other.end && sourceIn==other.sourceIn &&
            clipId==other.clipId && path==other.path;
    }
    Time sourceAt(Time position) const { return sourceIn+position-start; }
};
struct Plan {
    Time end=0;
    std::vector<Segment> segments;
    bool operator==(const Plan &other) const { return end==other.end && segments==other.segments; }
    const Segment *at(Time position) const {
        const auto it=std::upper_bound(segments.begin(),segments.end(),position,
            [](Time value,const Segment &segment){return value<segment.start;});
        if (it==segments.begin()) return nullptr;
        const auto &candidate=*std::prev(it);
        return position<candidate.end ? &candidate : nullptr;
    }
};
inline Plan build(const WfsProject::Timeline &timeline)
{
    struct Event { std::size_t track; const WfsProject::Clip *clip; bool starting; };
    using Key=std::pair<std::size_t,std::uint64_t>;
    std::map<Time,std::vector<Event>> events;
    Plan plan;
    for (std::size_t i=0;i<timeline.tracks.size();++i) {
        const auto &track=timeline.tracks[i];
        const auto kind=WfsProject::effectiveTrackKind(track);
        if (kind!="Video" && kind!="Audio" && kind!="Spectrum" && kind!="Overlay") continue;
        for (const auto &clip : track.clips) {
            if(kind!="Video" && kind!="Audio" && clip.effectType.empty())continue;
            const auto &r=clip.timing;
            if (TimelineClipRules::validate(r)!=TimelineClipRules::Error::None) continue;
            plan.end=std::max(plan.end,r.start+r.duration);
            if (kind!="Video" || !track.visible || !track.enabled) continue;
            events[r.start].push_back({i,&clip,true});
            events[r.start+r.duration].push_back({i,&clip,false});
        }
    }
    if (plan.end==0) return plan;
    events[0]; events[plan.end];
    std::map<Key,const WfsProject::Clip*> active;
    for (auto it=events.begin();it!=events.end();++it) {
        const Time start=it->first;
        // Removals before insertions, including exact adjoining clip edges.
        for (const auto &e : it->second)
            if (!e.starting) active.erase({e.track,e.clip->id});
        for (const auto &e : it->second)
            if (e.starting) active[{e.track,e.clip->id}]=e.clip;
        const auto next=std::next(it);
        if (next==events.end() || next->first<=start) continue;
        Segment segment;segment.start=start;segment.end=next->first;
        if (!active.empty()) {
            const auto &clip=*active.begin()->second;
            segment.clipId=clip.id;segment.path=clip.path;
            segment.sourceIn=clip.timing.sourceIn+start-clip.timing.start;
        }
        // Lower hidden-by-foreground boundaries must not interrupt playback.
        if (!plan.segments.empty()) {
            auto &last=plan.segments.back();
            if (last.end==segment.start && last.clipId==segment.clipId && last.path==segment.path &&
                (segment.clipId==0 || last.sourceAt(last.end)==segment.sourceIn)) {
                last.end=segment.end;continue;
            }
        }
        plan.segments.push_back(std::move(segment));
    }
    return plan;
}
} // namespace WfsVideoPlan
#endif
