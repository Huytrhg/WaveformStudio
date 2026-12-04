#ifndef WFS_TIMELINE_PAINT_POLICY_H
#define WFS_TIMELINE_PAINT_POLICY_H
#include "timelinealignment.h"
#include "timelineintervalindex.h"
#include <utility>

namespace WfsTimelinePaint {
// Half-open spans, in raster columns (or tick indices for the ruler).
using Position=std::int64_t;
struct Span {Position start,end;};
inline std::vector<Span> mergeSpans(std::vector<Span> spans){
    spans.erase(std::remove_if(spans.begin(),spans.end(),[](const Span &s){return s.start>=s.end;}),spans.end());
    std::sort(spans.begin(),spans.end(),[](const Span &a,const Span &b){
        return a.start<b.start || (a.start==b.start && a.end<b.end);
    });
    std::vector<Span> merged;
    for(const auto &s:spans){
        if(merged.empty() || s.start>merged.back().end)merged.push_back(s);
        else merged.back().end=std::max(merged.back().end,s.end);
    }
    return merged;
}
// Match the existing clip rectangle, including minimum one-pixel width,
// rounded endpoints, and the exact two-pixel paint intersection margin.
inline Span clipSpan(Position start,Position end,double scale,int label){
    const Position left=WfsAlignment::pixel(start,scale,label);
    const Position width=WfsAlignment::clipWidth(start,end,scale,label);
    return {left-2,left+width+2};
}
class ClipIndex {
    WfsIntervals::Index index_;
public:
    void rebuild(const std::vector<Span> &spans){index_.rebuild(spans);}
    std::vector<std::size_t> candidates(const std::vector<Span> &dirty)const{
        std::vector<std::size_t> out;
        for(const auto &s:dirty){
            const auto hits=index_.overlap(s.start,s.end);
            out.insert(out.end(),hits.begin(),hits.end());
        }
        // Preserve the model's existing z-order and draw a clip once even
        // if old/new playhead strips both intersect it.
        std::sort(out.begin(),out.end());
        out.erase(std::unique(out.begin(),out.end()),out.end());
        return out;
    }
};
}
#endif
