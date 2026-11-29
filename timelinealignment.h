#ifndef WFS_TIMELINE_ALIGNMENT_H
#define WFS_TIMELINE_ALIGNMENT_H
#include <cstdint>
#include <vector>
#include <algorithm>
namespace WfsAlignment {
using Time=std::int64_t;
struct Edge {int track;std::uint64_t id;Time start,end;};
// Exact millisecond matches only; the linked partner moves with the clip and
// must never act as its own stationary guide.
inline std::vector<Time> matches(Time start,Time end,int target,std::uint64_t id,
                                  std::uint64_t partner,const std::vector<Edge> &edges){
    std::vector<Time> out;
    for(const auto &edge:edges){
        if(edge.track==target || edge.id==id || (partner && edge.id==partner))continue;
        if(edge.start==start || edge.end==start)out.push_back(start);
        if(edge.start==end || edge.end==end)out.push_back(end);
        if(out.size()>=2 && out.front()!=out.back())break;
    }
    std::sort(out.begin(),out.end());out.erase(std::unique(out.begin(),out.end()),out.end());
    return out;
}
}
#endif
