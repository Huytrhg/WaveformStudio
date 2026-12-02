#ifndef WFS_TIMELINE_RIPPLE_H
#define WFS_TIMELINE_RIPPLE_H

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <unordered_map>
#include <utility>
#include <vector>

namespace WfsRipple {
using Time=std::int64_t;
using Id=std::uint64_t;
struct Clip {Id id=0,linked=0;Time start=0,end=0;};
struct Track {bool locked=false;std::vector<Clip> clips;};
struct Gap {Time start=0,end=0;};
enum class Error {None,NoGap,InvalidTarget,InvalidTimeline,Locked,LinkedLocked,Overlap};
struct Change {Id id=0;Time start=0;bool remove=false;};
struct Plan {
    Error error=Error::InvalidTarget;
    Gap interval;
    std::vector<Change> changes;
    explicit operator bool()const{return error==Error::None;}
};

// Only an actual bounded empty interval between two clips is a gap.
// Clip order in the model need not be chronological. Half-open ranges.
inline std::optional<Gap> gapAt(const Track &track,Time at)
{
    Time before=-1,after=-1;
    for(const auto &c:track.clips){
        if(c.start<0||c.end<=c.start)return std::nullopt;
        if(c.start<=at&&at<c.end)return std::nullopt;
        if(c.end<=at)before=std::max(before,c.end);
        if(c.start>at&&(after<0||c.start<after))after=c.start;
    }
    if(before<0||after<0||before>=after)return std::nullopt;
    return Gap{before,after};
}

// Same-track ripple, plus exactly the linked partners of moved/removed
// clips. No unrelated track is shifted. Construct the complete edit and
// validate all resulting intervals before exposing any changes to the UI.
// A locked linked partner or destination collision rejects the whole edit.
inline Plan plan(const std::vector<Track> &tracks,std::size_t target,Id selected,Time at)
{
    const auto fail=[](Error error){return Plan{error,{}, {}};};
    if(target>=tracks.size())return fail(Error::InvalidTarget);
    if(tracks[target].locked)return fail(Error::Locked);
    struct Ref {std::size_t track;const Clip *clip;};
    std::unordered_map<Id,Ref> refs;
    const auto disjoint=[](std::vector<std::pair<Time,Time>> &ranges){
        std::sort(ranges.begin(),ranges.end());
        for(std::size_t i=1;i<ranges.size();++i)
            if(ranges[i].first<ranges[i-1].second)return false;
        return true;
    };
    for(std::size_t t=0;t<tracks.size();++t){
        std::vector<std::pair<Time,Time>> ranges;
        ranges.reserve(tracks[t].clips.size());
        for(const auto &c:tracks[t].clips){
            if(!c.id||c.start<0||c.end<=c.start||!refs.emplace(c.id,Ref{t,&c}).second)
                return fail(Error::InvalidTimeline);
            ranges.emplace_back(c.start,c.end);
        }
        if(!disjoint(ranges))return fail(Error::InvalidTimeline);
    }
    for(const auto &entry:refs){
        const auto &c=*entry.second.clip;
        if(!c.linked)continue;
        const auto p=refs.find(c.linked);
        if(p==refs.end()||p->second.track==entry.second.track||p->second.clip->linked!=c.id||
           p->second.clip->start!=c.start||p->second.clip->end!=c.end)
            return fail(Error::InvalidTimeline);
    }
    Gap interval;
    if(selected){
        const auto found=refs.find(selected);
        if(found==refs.end()||found->second.track!=target)return fail(Error::InvalidTarget);
        interval={found->second.clip->start,found->second.clip->end};
    }else{
        const auto gap=gapAt(tracks[target],at);
        if(!gap)return fail(Error::NoGap);
        interval=*gap;
    }
    const Time delta=interval.end-interval.start;
    std::unordered_map<Id,bool> actions; // true=remove, false=shift
    for(const auto &c:tracks[target].clips){
        const bool remove=selected&&c.id==selected;
        if(!remove&&c.start<interval.end)continue;
        actions.emplace(c.id,remove);
        if(c.linked){
            const auto partner=refs.find(c.linked);
            if(tracks[partner->second.track].locked)return fail(Error::LinkedLocked);
            actions.emplace(c.linked,remove);
        }
    }
    Plan result{Error::None,interval,{}};
    result.changes.reserve(actions.size());
    for(const auto &track:tracks){
        std::vector<std::pair<Time,Time>> ranges;
        ranges.reserve(track.clips.size());
        for(const auto &c:track.clips){
            const auto action=actions.find(c.id);
            if(action==actions.end()){ranges.emplace_back(c.start,c.end);continue;}
            if(action->second){result.changes.push_back({c.id,c.start,true});continue;}
            if(c.start<delta)return fail(Error::InvalidTimeline);
            ranges.emplace_back(c.start-delta,c.end-delta);
            result.changes.push_back({c.id,c.start-delta,false});
        }
        if(!disjoint(ranges))return fail(Error::Overlap);
    }
    return result;
}
} // namespace WfsRipple
#endif
