#ifndef WFS_TIMELINE_VIEW_POLICY_H
#define WFS_TIMELINE_VIEW_POLICY_H

#include "timelinecliprules.h"
#include <algorithm>
#include <cmath>
#include <string>

namespace WfsTimelineView {
using Time=TimelineClipRules::Time;
constexpr Time maxTime=TimelineClipRules::MaxTimeMs;
constexpr double legacyMinZoom=12.0;
constexpr double maxZoom=240.0;
// At the 12-hour project limit, even one available pixel can be fitted.
// The interactive lower bound is normally much larger (viewport/clip end).
constexpr double minZoom=1000.0/double(maxTime);
constexpr int fitMargin=16;
inline bool validZoom(double scale)
{
    return std::isfinite(scale) && scale>=minZoom && scale<=maxZoom;
}
inline double fitZoom(Time end,int viewportWidth,int labelWidth)
{
    if(end<=0 || end>maxTime || labelWidth<0 ||
       viewportWidth<=labelWidth || viewportWidth-labelWidth<=fitMargin)return 0;
    return std::clamp(double(viewportWidth-labelWidth-fitMargin)*1000.0/double(end),
                      minZoom,maxZoom);
}
inline double zoomBy(double current,double factor,double fit)
{
    if(!validZoom(current) || !std::isfinite(factor) || factor<=0)return current;
    const auto floor=validZoom(fit)?std::min(legacyMinZoom,fit):legacyMinZoom;
    // Preserve a saved overview below today's floor; never zoom IN on '-'.
    return std::clamp(current*factor,std::min(current,floor),maxZoom);
}
// Choose a readable interval in time, not a fixed number of ticks per clip.
// Whole seconds/minutes/hours, stable while scrolling.
inline Time rulerStep(double scale,int spacing)
{
    constexpr Time steps[]={1000,2000,5000,10000,15000,30000,60000,120000,
        300000,600000,900000,1800000,3600000,7200000,10800000,21600000,maxTime};
    if(!validZoom(scale))return maxTime;
    for(const auto step:steps)
        if(double(step)*scale/1000.0>=std::max(1,spacing))return step;
    return maxTime;
}
inline std::string rulerLabel(Time time,Time step)
{
    if(step>=3600000)return std::to_string(time/3600000)+"h";
    if(step>=60000)return std::to_string(time/60000)+"m";
    const auto seconds=time/1000;
    if(seconds<60)return std::to_string(seconds)+"s";
    return std::to_string(seconds/60)+":"+(seconds%60<10?"0":"")+std::to_string(seconds%60);
}
inline Time snapThreshold(double scale)
{
    // At overview scale, an 8px snap radius must not become minutes.
    return std::llround(8000.0/std::max(legacyMinZoom,scale));
}
// Page-like follow: no continuous per-frame scrolling. Move only when the
// playhead reaches the right margin or is off the left side of the viewport.
inline int followScroll(int relativeX,int viewportWidth,int current,int maximum)
{
    if(viewportWidth<2 || maximum<=0)return current;
    const int margin=std::min(8,viewportWidth/8);
    if(relativeX>=0 && relativeX<viewportWidth-margin)return current;
    const auto target=std::int64_t(current)+relativeX-viewportWidth/5;
    return int(std::clamp<std::int64_t>(target,0,maximum));
}
} // namespace WfsTimelineView
#endif
