#ifndef WFSTIMELINEEFFECTPLAN_H
#define WFSTIMELINEEFFECTPLAN_H
#include "projectrules.h"
#include "timelineintervalindex.h"
#include <map>
namespace WfsEffectPlan {
struct Item {
    std::uint64_t id=0;
    WfsProject::Time start=0,end=0;
    std::string type,properties;
    WfsAnimation::Settings animation;
};
struct Plan {
    // Timeline effects are always opt-in, even with an empty schedule.
    bool scheduled=true;
    std::vector<Item> items;
    WfsIntervals::Index index;
    std::vector<const Item*> at(WfsProject::Time time) const {
        std::vector<const Item*> active;
        if(time<0 || time>=WfsProject::MaxTime)return active;
        std::set<std::string> used;
        for(const auto n:index.overlap(time,time+1)){
            const auto &i=items[n];
            if(i.type=="Spectrum" || used.insert(i.type).second)active.push_back(&i);
        }
        return active;
    }
};
inline Plan build(const WfsProject::Timeline &timeline){
    Plan out;
    for(const auto &t:timeline.tracks)for(const auto &c:t.clips){
        if(c.effectType.empty())continue;
        if(!t.visible || !t.enabled || WfsProject::effectTrackKind(c.effectType)!=WfsProject::effectiveTrackKind(t))continue;
        out.items.push_back({c.id,c.timing.start,c.timing.start+c.timing.duration,c.effectType,c.effectJson,c.animation});
    }
    out.index.rebuild(out.items);
    return out;
}
}
#endif
