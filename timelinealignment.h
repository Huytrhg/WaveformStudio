#ifndef WFS_TIMELINE_ALIGNMENT_H
#define WFS_TIMELINE_ALIGNMENT_H
#include <cstdint>
#include <vector>
#include <algorithm>
#include <cmath>
namespace WfsAlignment {
using Time=std::int64_t;
struct Edge {int track;std::uint64_t id;Time start,end;};
inline int pixel(Time time,double scale,int label=0){
    return int(std::lround(label+double(time)/1000.0*scale));
}
// Use the same independently rounded endpoints for painting and hit testing.
inline int clipWidth(Time start,Time end,double scale,int label=0){
    return std::max(1,pixel(end,scale,label)-pixel(start,scale,label));
}
struct Guide {Time time;bool exact;};
// Match each moving endpoint independently. Exact time wins; otherwise a
// coincident raster column is a visual match only, never a timing mutation.
inline std::vector<Guide> guides(Time start,Time end,int target,std::uint64_t id,
                                std::uint64_t partner,const std::vector<Edge> &edges,
                                double scale=0,int label=0){
    std::vector<Guide> out;
    for(Time moving:{start,end}){
        bool found=false,exact=false;
        for(const auto &edge:edges){
            if(edge.track==target || edge.id==id || (partner && edge.id==partner))continue;
            for(Time fixed:{edge.start,edge.end}){
                if(fixed==moving){found=true;exact=true;break;}
                if(scale>0 && pixel(fixed,scale,label)==pixel(moving,scale,label))found=true;
            }
            if(exact)break;
        }
        if(found){
            if(!out.empty() && out.back().time==moving)out.back().exact|=exact;
            else out.push_back({moving,exact});
        }
    }
    return out;
}
inline std::vector<Time> matches(Time start,Time end,int target,std::uint64_t id,
                                std::uint64_t partner,const std::vector<Edge> &edges){
    std::vector<Time> out;
    for(const auto &g:guides(start,end,target,id,partner,edges))out.push_back(g.time);
    return out;
}
}
#endif
