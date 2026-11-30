// Reproduce Qt's keyword macro context, including the previous shape regression.
#define emit
#define signals public
#define slots
#include "overlayvisualmath.h"
#undef slots
#undef signals
#undef emit
#include <cstdlib>
#include <iostream>
#include <vector>
using namespace WfsOverlayVisual;
int checks=0;
void check(bool ok){++checks;if(!ok){std::cerr<<"FAIL "<<checks<<'\n';std::exit(1);}}
bool near(double a,double b){return std::abs(a-b)<1e-9;}
// Reference formulas from the accepted Qt Export Bokeh loop, before sharing.
std::vector<BokehParticle> reference(double w,double h,const BokehMotion &s,double t,double energy){
    std::vector<BokehParticle> result;
    for(int i=0;i<s.count;++i){
        const double seedX=hash(i*7+1),seedY=hash(i*7+2),depth=hash(i*7+6);
        const double depthFactor=1.0+(depth-0.5)*(s.depth/100.0)*1.7;
        const double sizeVariance=(0.45+hash(i*7+3)*1.1)*depthFactor;
        const double velocity=(0.012+hash(i*7+4)*0.025)*(s.speed/50.0)*depthFactor;
        const double cycle=std::fmod(seedY+t*velocity,1.35),sway=std::sin(t*(0.22+depth*0.12)+i*2.3);
        double x=seedX,y=seedY;
        if(s.direction==0)y=1.15-cycle;else if(s.direction==1)y=cycle-0.15;
        else if(s.direction==2)x=cycle-0.15;else x=1.15-cycle;
        if(s.direction<2)x+=sway*0.022*depthFactor;else y+=sway*0.022*depthFactor;
        const double phase=t*(1.3+hash(i*7+8)*2.8)+hash(i*7+9)*6.28318530718;
        const double wave=0.5+0.5*std::sin(phase);
        const double twinkle=1.0-(s.twinkle/100.0)*0.58+(s.twinkle/100.0)*0.58*wave;
        const double radius=std::min(w,h)*(0.008+s.size*0.00035)*sizeVariance*(1.0+energy*0.28);
        const double alpha=std::clamp((s.opacity/100.0)*(0.55+energy*0.45)*(0.62+depth*0.38)*twinkle*(0.55+hash(i*7+5)*0.45),0.0,0.90);
        result.push_back({x*w-radius,y*h-radius,radius*2,alpha});
    }
    return result;
}
int main(){
    check(glowPose(640,360,100,50,100,0,0).strength==0);
    check(glowPose(0,360,100,50,100,1,0).strength==0);
    check(glowPose(640,360,0,50,100,1,0).strength==0);
    for(int opacity:{1,35,100})for(int sensitivity:{0,60,100})for(int speed:{0,25,100})
    for(double energy:{0.01,0.1,0.7,1.0})for(double time:{0.0,0.25,2.5,120.0,36000.0}){
        const auto p=glowPose(705,396,opacity,sensitivity,speed,energy,time);
        const double raw=std::clamp(energy*(0.25+sensitivity/50.0),0.0,1.0);
        const double expected=raw<=0.008?0:opacity/100.0*std::pow((raw-0.008)/(1-0.008),0.72);
        if(expected<=0.001){check(p.strength==0);continue;}
        check(near(p.strength,expected));check(near(p.diagonal,std::sqrt(705.0*705+396.0*396)));
        check(near(p.angleDegrees,std::fmod(time*(speed/100.0)*0.18,1.0)*360));
        check(near(p.cosAngle*p.cosAngle+p.sinAngle*p.sinAngle,1));
        for(double x:{-0.4,0.0,0.4})for(double y:{-0.3,0.0,0.3}){
            // Map texture -> CPU clockwise rotation -> GPU inverse rotation.
            const double dx=p.diagonal*(p.cosAngle*x-p.sinAngle*y),dy=p.diagonal*(p.sinAngle*x+p.cosAngle*y);
            check(near((p.cosAngle*dx+p.sinAngle*dy)/p.diagonal+0.5,x+0.5));
            check(near((-p.sinAngle*dx+p.cosAngle*dy)/p.diagonal+0.5,y+0.5));
        }
        for(double d:{0.0,0.3,1.0})for(double color:{0.0,0.5,1.0}){
            const double src=color*0.8039215686*p.strength;
            check(near(src*(1-d)+d,1-(1-src)*(1-d)));
        }
    }
    for(int direction=0;direction<4;++direction)for(int count:{4,28,100})
    for(int depth:{0,45,100})for(int speed:{0,35,100})for(int size:{1,35,100})
    for(int twinkle:{0,100})for(double time:{0.0,0.125,4.0,600.0})for(double energy:{0.0,0.6,1.0}){
        BokehMotion s{count,size,speed,55,depth,direction,twinkle};
        const auto old=reference(1920,1080,s,time,energy);std::vector<BokehParticle> now;
        forEachBokeh(1920,1080,s,time,energy,[&](BokehParticle p){now.push_back(p);});
        check(now.size()==old.size());
        for(std::size_t i=0;i<now.size();++i){const auto &a=now[i],&b=old[i];
            check(near(a.x,b.x)&&near(a.y,b.y)&&near(a.diameter,b.diameter)&&near(a.opacity,b.opacity));
            check(a.opacity>=0&&a.opacity<=0.9&&a.diameter>0);
        }
        std::size_t i=0;forEachBokeh(640,360,s,time,energy,[&](BokehParticle p){const auto &a=now[i++];
            check(near(p.x*3,a.x)&&near(p.y*3,a.y)&&near(p.diameter*3,a.diameter)&&p.opacity==a.opacity);
        });check(i==now.size());
    }
    BokehMotion s;s.count=1000;int count=0;forEachBokeh(640,360,s,0,0,[&](BokehParticle){++count;});check(count==100);
    s.opacity=0;count=0;forEachBokeh(640,360,s,0,0,[&](BokehParticle){++count;});check(count==0);
    std::cout<<"PASS "<<checks<<" overlay visual checks\n";
}
