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
constexpr int PositionMax=10000; // 0..100% in hundredths of a percent
struct Key {
    int position=0,value=0,easing=0; // outgoing interpolation: linear, smooth, hold
    bool operator==(const Key &b)const{return position==b.position && value==b.value && easing==b.easing;}
};
using Curves=std::map<std::string,std::vector<Key>>;
struct Settings {
    Curves curves;
    std::int64_t fadeIn=0,fadeOut=0;
    int transition=0; // 0 fade through black, 1 horizontal wipe through black
    bool empty()const{return curves.empty() && fadeIn==0 && fadeOut==0 && transition==0;}
    bool operator==(const Settings &b)const{return curves==b.curves && fadeIn==b.fadeIn && fadeOut==b.fadeOut && transition==b.transition;}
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
inline bool validCurve(const std::vector<Key> &keys,int minimum,int maximum){
    if(keys.empty() || keys.size()>256)return false;
    int previous=-1;
    for(const auto &k:keys){
        if(k.position<=previous || k.position>PositionMax || k.value<minimum || k.value>maximum ||
           k.easing<0 || k.easing>2)return false;
        previous=k.position;
    }
    return true;
}
inline double fraction(std::int64_t local,std::int64_t duration){
    return duration>0?std::clamp(double(local)/double(duration),0.0,1.0):0.0;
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
    const double p=fraction(local,duration)*PositionMax;
    return {sample(s,"VideoX",p,0),sample(s,"VideoY",p,0),sample(s,"VideoScale",p,100),
        sample(s,"VideoRotation",p,0),sample(s,"VideoOpacity",p,100),
        transitionLevel(s,local,duration),s.transition};
}
}
#endif
