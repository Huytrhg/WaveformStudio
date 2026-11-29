#ifndef WFS_TIMELINE_INTERVAL_INDEX_H
#define WFS_TIMELINE_INTERVAL_INDEX_H
#include <algorithm>
#include <cstdint>
#include <limits>
#include <vector>
namespace WfsIntervals {
using Time=std::int64_t;
// Immutable index of half-open ranges. Entries retain original ordering
// so audio summation and top-track effect priority do not change.
class Index {
    struct Entry {Time start,end;std::size_t original;};
    std::vector<Entry> entries_;
    std::vector<Time> maxEnd_;
    void buildNode(std::size_t node,std::size_t lo,std::size_t hi){
        if(hi-lo==1){maxEnd_[node]=entries_[lo].end;return;}
        const auto mid=lo+(hi-lo)/2;
        buildNode(node*2,lo,mid);buildNode(node*2+1,mid,hi);
        maxEnd_[node]=std::max(maxEnd_[node*2],maxEnd_[node*2+1]);
    }
    void visit(std::size_t node,std::size_t lo,std::size_t hi,Time begin,Time end,
               std::vector<std::size_t> &out)const{
        if(entries_[lo].start>=end || maxEnd_[node]<=begin)return;
        if(hi-lo==1){out.push_back(entries_[lo].original);return;}
        const auto mid=lo+(hi-lo)/2;
        visit(node*2,lo,mid,begin,end,out);visit(node*2+1,mid,hi,begin,end,out);
    }
public:
    template<class Range> void rebuild(const std::vector<Range> &ranges,Time units=1){
        entries_.clear();maxEnd_.clear();entries_.reserve(ranges.size());
        for(std::size_t i=0;i<ranges.size();++i)
            if(ranges[i].start<ranges[i].end)entries_.push_back({ranges[i].start*units,ranges[i].end*units,i});
        std::sort(entries_.begin(),entries_.end(),[](const auto &a,const auto &b){
            return a.start<b.start || (a.start==b.start && a.original<b.original);
        });
        if(!entries_.empty()){maxEnd_.resize(4*entries_.size());buildNode(1,0,entries_.size());}
    }
    std::vector<std::size_t> overlap(Time begin,Time end)const{
        std::vector<std::size_t> out;
        if(begin>=end || entries_.empty())return out;
        visit(1,0,entries_.size(),begin,end,out);
        std::sort(out.begin(),out.end());return out;
    }
};
}
#endif
