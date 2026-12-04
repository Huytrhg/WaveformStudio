#ifndef WFS_TIMELINE_ANIMATION_H
#define WFS_TIMELINE_ANIMATION_H
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <iterator>
#include <string>
#include <vector>
namespace WfsAnimation {
constexpr int PositionMax=10000; // legacy normalized coordinate
using Position=std::int64_t;
// 1/10000 ms ticks preserve every legacy p*duration exactly. Bounds are
// within exact JSON double integers; hidden keys can be negative.
constexpr Position TicksPerMs=10000,TimePositionLimit=1000000000000000LL;
struct Key {
    Position position=0;
    int value=0,easing=0; // outgoing interpolation: linear, smooth, hold
    bool operator==(const Key &b)const{return position==b.position && value==b.value && easing==b.easing;}
};
using Curves=std::map<std::string,std::vector<Key>>;
struct Settings {
    Curves curves;
    std::int64_t fadeIn=0,fadeOut=0;
    int transition=0; // 0 fade through black, 1 horizontal wipe through black
    bool anchored=false; // key positions are fixed clip-local ticks, not percentages
    bool empty()const{return curves.empty() && fadeIn==0 && fadeOut==0 && transition==0;}
    bool operator==(const Settings &b)const{return curves==b.curves && fadeIn==b.fadeIn && fadeOut==b.fadeOut && transition==b.transition &&
        (curves.empty() || anchored==b.anchored);}
    bool operator!=(const Settings &b)const{return !(*this==b);}
};
struct Spec{const char *key;int minimum,maximum,initial;};
inline constexpr Spec videoSpecs[]={
    {"VideoX",-100,100,0},{"VideoY",-100,100,0},{"VideoScale",10,300,100},
    {"VideoRotation",-180,180,0},{"VideoOpacity",0,100,100}
};
inline const Spec *videoSpec(const std::string &key){
    for(const auto &s:videoSpecs)if(key==s.key)return &s;
    return nullptr;
}
inline bool validCurve(const std::vector<Key> &keys,int minimum,int maximum,bool anchored=false){
    if(keys.empty() || keys.size()>256)return false;
    const Position lower=anchored?-TimePositionLimit:0,upper=anchored?TimePositionLimit:PositionMax;
    Position previous=lower-1;
    for(const auto &k:keys){
        if(k.position<=previous || k.position>upper || k.value<minimum || k.value>maximum ||
           k.easing<0 || k.easing>2)return false;
        previous=k.position;
    }
    return true;
}
inline double fraction(std::int64_t local,std::int64_t duration){
    return duration>0?std::clamp(double(local)/double(duration),0.0,1.0):0.0;
}
inline Position domainEnd(const Settings &s,std::int64_t duration){
    return s.anchored?std::max<std::int64_t>(0,duration)*TicksPerMs:PositionMax;
}
inline double samplePosition(const Settings &s,std::int64_t local,std::int64_t duration){
    if(s.anchored)return double(std::clamp<std::int64_t>(local,0,std::max<std::int64_t>(0,duration))*TicksPerMs);
    return duration>0?double(std::clamp<std::int64_t>(local,0,duration))*PositionMax/duration:0.0;
}
inline bool visibleKey(const Settings &s,const Key &key,std::int64_t duration){
    return key.position>=0 && key.position<=domainEnd(s,duration);
}
inline std::size_t visibleKeyCount(const Settings &s,const std::vector<Key> &keys,std::int64_t duration){
    const auto first=std::lower_bound(keys.begin(),keys.end(),Position(0),[](const Key &k,Position p){return k.position<p;});
    const auto last=std::upper_bound(first,keys.end(),domainEnd(s,duration),[](Position p,const Key &k){return p<k.position;});
    return std::size_t(last-first);
}
// Change the visible window without stretching the curve. Keep off-window
// keys for exact Smooth/Hold interpolation and reversible trim extension.
// Each split child owns its own value copy; no shared mutable animation.
inline bool reframe(Settings &s,std::int64_t oldDuration,std::int64_t headShift){
    if(s.curves.empty())return true;
    constexpr std::int64_t maxDuration=12LL*60*60*1000;
    if(oldDuration<=0||oldDuration>maxDuration||headShift < -maxDuration||headShift>maxDuration)return false;
    const Position shift=headShift*TicksPerMs;
    const auto mapped=[&](Position p){return (s.anchored?p:p*oldDuration)-shift;};
    for(const auto &curve:s.curves)for(const auto &key:curve.second){
        if(key.position < (s.anchored?-TimePositionLimit:0) || key.position > (s.anchored?TimePositionLimit:PositionMax))return false;
        const auto p=mapped(key.position);
        if(p < -TimePositionLimit || p>TimePositionLimit)return false;
    }
    for(auto &curve:s.curves)for(auto &key:curve.second)key.position=mapped(key.position);
    s.anchored=true;return true;
}
inline double sample(const std::vector<Key> &keys,double position,double fallback){
    if(keys.empty())return fallback;
    if(position<=keys.front().position)return keys.front().value;
    if(position>=keys.back().position)return keys.back().value;
    const auto next=std::upper_bound(keys.begin(),keys.end(),position,[](double p,const Key &k){return p<k.position;});
    const auto &a=*std::prev(next),&b=*next;
    double t=(position-a.position)/double(b.position-a.position);
    if(a.easing==2)t=0;
    else if(a.easing==1)t=t*t*(3-2*t);
    return a.value+(b.value-a.value)*t;
}
inline double sample(const Settings &s,const std::string &key,double position,double fallback){
    const auto it=s.curves.find(key);
    return it==s.curves.end()?fallback:sample(it->second,position,fallback);
}
inline double transitionLevel(const Settings &s,std::int64_t local,std::int64_t duration){
    if(duration<=0)return 0;
    const auto a=std::min(s.fadeIn,duration),b=std::min(s.fadeOut,duration);
    const double in=a>0?std::clamp(double(local)/a,0.0,1.0):1.0;
    const double out=b>0?std::clamp(double(duration-local)/b,0.0,1.0):1.0;
    return std::min(in,out);
}
struct VideoFrame {
    double x=0,y=0,scale=100,rotation=0,opacity=100,level=1;
    int transition=0;
    bool operator==(const VideoFrame &b)const{
        return x==b.x && y==b.y && scale==b.scale && rotation==b.rotation && opacity==b.opacity &&
            level==b.level && transition==b.transition;
    }
};
inline VideoFrame videoAt(const Settings &s,std::int64_t local,std::int64_t duration){
    const double p=samplePosition(s,local,duration);
    return {sample(s,"VideoX",p,0),sample(s,"VideoY",p,0),sample(s,"VideoScale",p,100),
        sample(s,"VideoRotation",p,0),sample(s,"VideoOpacity",p,100),
        transitionLevel(s,local,duration),s.transition};
}
}
#endif
