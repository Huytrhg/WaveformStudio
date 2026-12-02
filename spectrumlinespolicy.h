#ifndef WFS_SPECTRUM_LINES_POLICY_H
#define WFS_SPECTRUM_LINES_POLICY_H

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include "spectrumlinesresponse.h"

namespace WfsLines {
inline constexpr double pi=3.1415926535897932384626433832795;
inline constexpr int minPoints=16,maxPoints=160;
inline constexpr double noAudioLevel=0.05;
struct Parameters {
    int points=64,bumps=2,amplitude=100;
    double moveSpeed=1.0,shapeSpeed=1.0,lag=0.12,glow=1.0;
};
inline double finiteClamp(double x,double lo,double hi,double fallback)
{
    return std::isfinite(x)?std::clamp(x,lo,hi):fallback;
}
inline Parameters normalized(Parameters s)
{
    s.points=std::clamp(s.points,minPoints,maxPoints);
    s.bumps=std::clamp(s.bumps,1,2);s.amplitude=std::clamp(s.amplitude,10,250);
    s.moveSpeed=finiteClamp(s.moveSpeed,0.1,10.0,1.0);
    s.shapeSpeed=finiteClamp(s.shapeSpeed,0.1,10.0,1.0);
    s.lag=finiteClamp(s.lag,0.0,1.0,0.12);s.glow=finiteClamp(s.glow,0.0,10.0,1.0);
    return s;
}
inline double prand(double seed)
{
    const double x=std::sin(seed*127.1+311.7)*43758.5453123;
    return x-std::floor(x);
}
inline double smoothstep(double x){return x*x*(3.0-2.0*x);}
struct Bump {double position=0,energy=0;};
struct Profile {
    std::array<Bump,2> bumps{};
    int count=0;
    double audio=0;
    double height(double f) const
    {
        double total=0;
        for(int k=0;k<count;++k){
            const double d=(f-bumps[k].position)/0.16;
            total+=bumps[k].energy*std::exp(-0.5*d*d);
        }
        return std::min(1.4,total)*audio;
    }
    double energy() const
    {
        double e=0;for(int k=0;k<count;++k)e=std::max(e,bumps[k].energy);
        return std::min(1.5,e*audio);
    }
};
// Cache only the two per-frame bump parameters, never a random walk or
// wall-clock animation state. The second color samples t+lag, not t-lag.
inline Profile profile(double t,double level,Parameters s={},bool audioReactive=false)
{
    s=normalized(s);t=finiteClamp(t,0.0,1.0e12,0.0);
    Profile p;p.count=s.bumps;
    p.audio=audioReactive?activityGain(level):0.35+1.1*finiteClamp(level,0.0,1.0,noAudioLevel);
    if(p.audio==0)return p;
    constexpr double amp[]={1.0,0.62};
    for(int k=0;k<p.count;++k){
        const double cp=t/((1.1+0.6*k)/s.moveSpeed),idx=std::floor(cp),phase=cp-idx;
        const double p0=0.12+0.76*prand(k*97.13+idx),p1=0.12+0.76*prand(k*97.13+idx+1.0);
        const double env=std::pow(std::min(1.0,phase/(0.09/s.shapeSpeed)),1.5)*std::exp(-phase*4.2*s.shapeSpeed);
        p.bumps[k]={p0+(p1-p0)*smoothstep(phase),env*amp[k]};
    }
    return p;
}
inline double bumpHeight(double f,double t,double level,Parameters s={}){return profile(t,level,s).height(f);}
inline double bumpEnergy(double t,double level,Parameters s={}){return profile(t,level,s).energy();}
struct Point {double x=0,y=0;};
struct Geometry {
    std::array<std::array<Point,maxPoints>,4> lines{}; // A top, B top, A bottom, B bottom
    int count=0;
    double lineWidth=0,glowBoost=1;
};
inline Geometry geometry(double left,double top,double width,double height,double xPercent,double yPercent,
                         double widthPercent,double t,double level,Parameters s={},double referenceWidth=0,bool audioReactive=false)
{
    Geometry g;
    if(!std::isfinite(width)||!std::isfinite(height)||width<=0||height<=0)return g;
    s=normalized(s);g.count=s.points;
    const double cx=left+width*xPercent/100.0,cy=top+height*yPercent/100.0;
    const double totalW=width*widthPercent/100.0,startX=cx-totalW/2.0;
    const double maxH=height*0.20*s.amplitude/100.0;
    const double unit=referenceWidth>0?width/referenceWidth:1.0;
    g.lineWidth=std::max(2.0*unit,totalW/s.points*0.16);
    const auto a=profile(t,level,s,audioReactive),b=profile(t+s.lag,level,s,audioReactive);
    g.glowBoost=1.0+a.energy()*1.6*s.glow;
    for(int i=0;i<g.count;++i){
        const double f=double(i)/(g.count-1),x=startX+f*totalW;
        // Exact shared baseline endpoints (avoid floating sin(pi) residue).
        const double edge=i==0||i==g.count-1?0.0:std::sin(pi*f);
        const double h1=edge*maxH*a.height(f),h2=edge*maxH*b.height(f);
        g.lines[0][i]={x,cy-h1};g.lines[1][i]={x,cy-h2};
        g.lines[2][i]={x,cy+h1};g.lines[3][i]={x,cy+h2};
    }
    return g;
}
// A truncated, normalized Gaussian for the painter's sampled shadow mask.
// The caller chooses the mask scale so sigma <= 4 pixels.
struct Kernel {std::array<double,25> weights{};int radius=0;};
inline Kernel gaussian(double sigma)
{
    Kernel k;
    if(!std::isfinite(sigma)||sigma<0.05){k.weights[0]=1;return k;}
    sigma=std::min(sigma,4.0);k.radius=int(std::ceil(3*sigma));double sum=0;
    for(int i=-k.radius;i<=k.radius;++i){const double w=std::exp(-0.5*(i/sigma)*(i/sigma));k.weights[i+k.radius]=w;sum+=w;}
    for(int i=0;i<=2*k.radius;++i)k.weights[i]/=sum;
    return k;
}
} // namespace WfsLines
#endif
