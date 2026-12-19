#ifndef WFS_BOKEH_PREPARED_MOTION_H
#define WFS_BOKEH_PREPARED_MOTION_H
#include "overlayvisualmath.h"
#include <cstdint>
namespace WfsBokehPrepared {
using WfsOverlayVisual::BokehMotion;
using WfsOverlayVisual::BokehParticle;
// Only bounded finite inputs from the validated Timeline UI are eligible.
// Unexpected values keep the exact old visitor (including its count cap).
inline bool eligible(double w,double h,const BokehMotion &s,double t,double energy){
    return std::isfinite(w)&&std::isfinite(h)&&w>=1&&h>=1&&w<=16384&&h<=16384&&
        std::isfinite(t)&&std::abs(t)<=86400&&std::isfinite(energy)&&
        s.count>0&&s.count<=WfsOverlayVisual::MaxBokehCount&&s.size>=0&&s.size<=100&&
        s.speed>=0&&s.speed<=100&&s.opacity>0&&s.opacity<=100&&s.depth>=0&&s.depth<=100&&
        s.direction>=0&&s.direction<=3&&s.twinkle>=0&&s.twinkle<=100;
}
inline bool same(const BokehMotion &a,const BokehMotion &b){
    return a.count==b.count&&a.size==b.size&&a.speed==b.speed&&a.opacity==b.opacity&&
        a.depth==b.depth&&a.direction==b.direction&&a.twinkle==b.twinkle;
}
struct Stats {
    std::uint64_t calls=0,prepared=0,builds=0,hits=0,reference=0;
    bool consistent()const{return calls==prepared+reference&&prepared==builds+hits;}
};
// One bounded cache per Timeline export. A changed key uses Reference on
// its first frame, so animated keys that never repeat do not rebuild arrays.
// Reuse only constants: time/energy, order and floating-point operation
// order for the varying terms remain identical to forEachBokeh.
class Motion {
public:
    const Stats &stats()const{return stats_;}
    template<class Visitor> void visit(double w,double h,const BokehMotion &s,double t,double energy,Visitor &&visitor){
        ++stats_.calls;
        if(!eligible(w,h,s,t,energy)){
            haveKey_=ready_=false;++stats_.reference;
            WfsOverlayVisual::forEachBokeh(w,h,s,t,energy,visitor);return;
        }
        if(!haveKey_||w!=w_||h!=h_||!same(s,key_)){
            w_=w;h_=h;key_=s;haveKey_=true;ready_=false;++stats_.reference;
            WfsOverlayVisual::forEachBokeh(w,h,s,t,energy,visitor);return;
        }
        if(!ready_){
            build(w,h,s);ready_=true;++stats_.builds;
        }else ++stats_.hits;
        ++stats_.prepared;
        energy=std::clamp(energy,0.0,1.0);
        const double alphaBase=(s.opacity/100.0)*(0.55+energy*0.45);
        for(int i=0;i<s.count;++i){
            const auto &p=items_[std::size_t(i)];
            const double cycle=std::fmod(p.y+t*p.velocity,1.35);
            const double sway=std::sin(t*p.swayFrequency+p.swayOffset);
            double x=p.x,y=p.y;
            if(s.direction==0)y=1.15-cycle;else if(s.direction==1)y=cycle-0.15;
            else if(s.direction==2)x=cycle-0.15;else x=1.15-cycle;
            if(s.direction<2)x+=sway*0.022*p.depthFactor;else y+=sway*0.022*p.depthFactor;
            // For finite bounded phase, zero twinkle is exactly one.
            double twinkle=1.0;
            if(s.twinkle!=0){
                const double phase=t*p.phaseFrequency+p.phaseOffset;
                const double wave=0.5+0.5*std::sin(phase);
                twinkle=1.0-(s.twinkle/100.0)*0.58+(s.twinkle/100.0)*0.58*wave;
            }
            const double radius=p.radiusBase*(1.0+energy*0.28);
            const double alpha=std::clamp(alphaBase*p.layerFade*twinkle*p.alphaTail,0.0,0.90);
            visitor(BokehParticle{x*w-radius,y*h-radius,radius*2.0,alpha});
        }
    }
private:
    struct Item {double x,y,depthFactor,velocity,swayFrequency,swayOffset,phaseFrequency,phaseOffset,radiusBase,layerFade,alphaTail;};
    void build(double w,double h,const BokehMotion &s){
        const auto &seeds=WfsOverlayVisual::bokehSeeds();
        const double minSide=std::min(w,h),speed=s.speed/50.0;
        for(int i=0;i<s.count;++i){
            const auto &v=seeds[std::size_t(i)];const double depth=v[5];
            const double depthFactor=1.0+(depth-0.5)*(s.depth/100.0)*1.7;
            const double sizeVariance=(0.45+v[2]*1.1)*depthFactor;
            items_[std::size_t(i)]={v[0],v[1],depthFactor,(0.012+v[3]*0.025)*speed*depthFactor,
                0.22+depth*0.12,i*2.3,1.3+v[7]*2.8,v[8]*6.28318530718,
                minSide*(0.008+s.size*0.00035)*sizeVariance,0.62+depth*0.38,0.55+v[4]*0.45};
        }
    }
    std::array<Item,WfsOverlayVisual::MaxBokehCount> items_{};
    BokehMotion key_{};double w_=0,h_=0;bool haveKey_=false,ready_=false;Stats stats_{};
};
// Painter-specific safety is checked by the caller: identity device
// transform, SourceOver, unit DPR, bounded area. Leave a full two-pixel
// margin at every clip edge; never cull touching/subpixel edge sprites.
inline bool outside(double w,double h,const BokehParticle &p){
    if(!std::isfinite(w)||!std::isfinite(h)||w<=0||h<=0||
       !std::isfinite(p.x)||!std::isfinite(p.y)||!std::isfinite(p.diameter)||p.diameter<=0)return false;
    constexpr double margin=2.0;
    return p.x+p.diameter < -margin || p.y+p.diameter < -margin ||
        p.x>w+margin || p.y>h+margin;
}
} // namespace WfsBokehPrepared
#endif
