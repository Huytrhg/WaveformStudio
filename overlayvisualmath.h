#ifndef WFS_OVERLAY_VISUAL_MATH_H
#define WFS_OVERLAY_VISUAL_MATH_H
#include <algorithm>
#include <array>
#include <cmath>
namespace WfsOverlayVisual {
constexpr double Pi=3.14159265358979323846;
constexpr int GlowTextureSize=512,MaxBokehCount=100;
struct GlowPose {
    double strength=0,diagonal=0,angleDegrees=0,cosAngle=1,sinAngle=0;
};
inline GlowPose glowPose(double width,double height,int opacity,int sensitivity,int speed,double energy,double time){
    GlowPose p;
    if(width<=0 || height<=0 || opacity<=0)return p;
    const double raw=std::clamp(energy*(0.25+std::clamp(sensitivity,0,100)/50.0),0.0,1.0);
    if(raw<=0.008)return p;
    p.strength=std::clamp(opacity,0,100)/100.0*std::pow((raw-0.008)/(1.0-0.008),0.72);
    if(p.strength<=0.001)return {};
    p.diagonal=std::sqrt(width*width+height*height);
    p.angleDegrees=std::fmod(time*(std::clamp(speed,0,100)/100.0)*0.18,1.0)*360.0;
    const double radians=p.angleDegrees*Pi/180.0;
    p.cosAngle=std::cos(radians);p.sinAngle=std::sin(radians);
    return p;
}
struct BokehMotion {int count=28,size=35,speed=35,opacity=55,depth=45,direction=0,twinkle=22;};
struct BokehParticle {double x,y,diameter,opacity;};
inline double hash(int n){const double x=std::sin(n*127.1+78.233)*43758.5453;return x-std::floor(x);}
inline const std::array<std::array<double,9>,MaxBokehCount> &bokehSeeds(){
    // Stable seeds are independent of clip, time and settings. Compute once.
    static const auto seeds=[](){
        std::array<std::array<double,9>,MaxBokehCount> values{};
        for(int i=0;i<MaxBokehCount;++i)for(int j=0;j<9;++j)values[i][j]=hash(i*7+j+1);
        return values;
    }();
    return seeds;
}
template<class Visitor> void forEachBokeh(double width,double height,const BokehMotion &s,
                                          double time,double energy,Visitor &&visit){
    if(width<=0 || height<=0 || s.opacity<=0 || s.count<=0)return;
    const double minSide=std::min(width,height),speed=s.speed/50.0;
    energy=std::clamp(energy,0.0,1.0);
    const auto &seeds=bokehSeeds();
    for(int i=0;i<std::min(s.count,MaxBokehCount);++i){
        const auto &v=seeds[i];
        const double depth=v[5],depthFactor=1.0+(depth-0.5)*(s.depth/100.0)*1.7;
        const double sizeVariance=(0.45+v[2]*1.1)*depthFactor;
        const double velocity=(0.012+v[3]*0.025)*speed*depthFactor;
        const double cycle=std::fmod(v[1]+time*velocity,1.35);
        const double sway=std::sin(time*(0.22+depth*0.12)+i*2.3);
        double x=v[0],y=v[1];
        if(s.direction==0)y=1.15-cycle;else if(s.direction==1)y=cycle-0.15;
        else if(s.direction==2)x=cycle-0.15;else x=1.15-cycle;
        if(s.direction<2)x+=sway*0.022*depthFactor;else y+=sway*0.022*depthFactor;
        const double phase=time*(1.3+v[7]*2.8)+v[8]*6.28318530718;
        const double wave=0.5+0.5*std::sin(phase);
        const double twinkle=1.0-(s.twinkle/100.0)*0.58+(s.twinkle/100.0)*0.58*wave;
        const double radius=minSide*(0.008+s.size*0.00035)*sizeVariance*(1.0+energy*0.28);
        const double layerFade=0.62+depth*0.38;
        const double alpha=std::clamp((s.opacity/100.0)*(0.55+energy*0.45)*layerFade*twinkle*(0.55+v[4]*0.45),0.0,0.90);
        visit(BokehParticle{x*width-radius,y*height-radius,radius*2.0,alpha});
    }
}
}
#endif
