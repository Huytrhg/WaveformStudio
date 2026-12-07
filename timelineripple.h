#ifndef WFS_TIMELINE_RIPPLE_H
#define WFS_TIMELINE_RIPPLE_H

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <map>
#include <unordered_set>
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

// Multi-clip Delete/Ripple Delete. Close the removal set over reciprocal
// links first. For each affected track, ripple only over removed intervals.
// A surviving linked pair uses the union of both tracks' removed intervals,
// so the same time span is never subtracted twice and A/V stays in sync.
// Unselected tracks do not ripple except for their affected linked partners.
// Reject an impossible placement rather than moving unrelated clips.
inline Plan planSelection(const std::vector<Track> &tracks,const std::vector<Id> &selected,bool ripple)
{
    const auto fail=[](Error e){return Plan{e,{}, {}};};
    if(selected.empty())return fail(Error::InvalidTarget);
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
    std::unordered_set<Id> removed;
    for(const auto id:selected){
        const auto p=refs.find(id);
        if(p==refs.end())return fail(Error::InvalidTarget);
        removed.insert(id);
        if(p->second.clip->linked)removed.insert(p->second.clip->linked);
    }
    std::vector<std::vector<Gap>> intervals(tracks.size());
    for(std::size_t t=0;t<tracks.size();++t)for(const auto &c:tracks[t].clips){
        if(!removed.count(c.id))continue;
        if(tracks[t].locked)return fail(c.linked?Error::LinkedLocked:Error::Locked);
        if(ripple)intervals[t].push_back({c.start,c.end});
    }
    // Prefix lengths of merged intervals; query O(log n). Cache per
    // track and per unordered pair of tracks, not per surviving clip.
    struct Prefix {
        std::vector<Gap> merged;
        std::vector<Time> sums{0};
        explicit Prefix(std::vector<Gap> ranges){
            std::sort(ranges.begin(),ranges.end(),[](const Gap &a,const Gap &b){return a.start<b.start;});
            for(const auto &g:ranges){
                if(!merged.empty() && g.start<=merged.back().end)
                    merged.back().end=std::max(merged.back().end,g.end);
                else merged.push_back(g);
            }
            for(const auto &g:merged)sums.push_back(sums.back()+(g.end-g.start));
        }
        Time before(Time at)const{
            const auto i=std::upper_bound(merged.begin(),merged.end(),at,
                [](Time value,const Gap &g){return value<g.end;});
            return sums[std::size_t(i-merged.begin())];
        }
    };
    std::vector<Prefix> local;
    local.reserve(tracks.size());
    for(const auto &v:intervals)local.emplace_back(v);
    std::map<std::pair<std::size_t,std::size_t>,Prefix> paired;
    const auto deltaFor=[&](std::size_t t,const Clip &c)->Time{
        if(!ripple)return 0;
        if(!c.linked)return local[t].before(c.start);
        const auto other=refs.at(c.linked).track;
        if(intervals[other].empty())return local[t].before(c.start);
        if(intervals[t].empty())return local[other].before(c.start);
        const auto key=std::make_pair(std::min(t,other),std::max(t,other));
        auto p=paired.find(key);
        if(p==paired.end()){
            auto combined=intervals[t];
            combined.insert(combined.end(),intervals[other].begin(),intervals[other].end());
            p=paired.emplace(key,Prefix(std::move(combined))).first;
        }
        return p->second.before(c.start);
    };
    Plan result{Error::None,{}, {}};
    for(std::size_t t=0;t<tracks.size();++t){
        struct Range {Time original,start,end;};
        std::vector<Range> ranges;
        for(const auto &c:tracks[t].clips){
            if(removed.count(c.id)){result.changes.push_back({c.id,c.start,true});continue;}
            const Time delta=deltaFor(t,c);
            if(delta>c.start)return fail(Error::InvalidTimeline);
            if(delta && tracks[t].locked)return fail(c.linked?Error::LinkedLocked:Error::Locked);
            ranges.push_back({c.start,c.start-delta,c.end-delta});
            if(delta)result.changes.push_back({c.id,c.start-delta,false});
        }
        // Keep original chronological order as well as disjointness:
        // a linked survivor must not leap over an unrelated earlier clip.
        std::sort(ranges.begin(),ranges.end(),[](const Range &a,const Range &b){return a.original<b.original;});
        for(std::size_t i=1;i<ranges.size();++i)
            if(ranges[i].start<ranges[i-1].end)return fail(Error::Overlap);
    }
    return result;
}
} // namespace WfsRipple
#endif
