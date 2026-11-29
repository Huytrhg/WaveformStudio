#ifndef WFS_TIMELINE_EXPORT_RULES_H
#define WFS_TIMELINE_EXPORT_RULES_H
#include <algorithm>
#include <cstdint>
#include <cmath>
namespace WfsExportRules {
using Time=std::int64_t;
inline bool validFps(int fps){return fps==24 || fps==25 || fps==30 || fps==50 || fps==60;}
inline Time frameCount(Time ms,int fps){return ms<=0 || !validFps(fps)?0:(ms*fps+999)/1000;}
inline Time frameTime(Time index,int fps){return index<0 || !validFps(fps)?0:index*1000/fps;}
inline Time firstFrame(Time ms,int fps){return frameCount(ms,fps);}
// A clean decoder EOF can be rounded short by one source/output frame, or
// the audio stream may outlast the video stream in a valid container.
// Allow up to one second of rounding tolerance, plus a probed video tail.
inline bool canHoldTail(Time missing,int fps,Time requestedEnd,Time videoEnd){
    if(missing<=0 || !validFps(fps) || requestedEnd<0)return false;
    const Time knownTail=videoEnd>0?std::max<Time>(0,requestedEnd-videoEnd):0;
    return missing<=frameCount(knownTail+1000,fps);
}
inline Time recoverySeek(Time sourceStart,Time videoEnd){
    const Time anchor=videoEnd>0?std::min(sourceStart,videoEnd):sourceStart;
    return std::max<Time>(0,anchor-1000);
}
inline Time sampleCount(Time frames,int fps){return frames<0 || !validFps(fps)?0:frames*(48000/fps);}
struct Size{int w=0,h=0;};
inline Size fit(int w,int h,double aspect){
    if(w<2 || h<2 || !std::isfinite(aspect) || aspect<=0)return {};
    if(aspect>=double(w)/h)return {w&~1,std::max(2,int(std::floor(w/aspect))&~1)};
    return {std::max(2,int(std::floor(h*aspect))&~1),h&~1};
}
}
#endif
