#include "timelineanimation.h"
#include <iostream>
#include <cstdlib>
using namespace WfsAnimation;
int checks=0;
void check(bool ok,const char *why){++checks;if(!ok){std::cerr<<why<<"\n";std::exit(1);}}
bool near(double a,double b){return std::abs(a-b)<1e-9;}
int main(){
    Settings s;
    check(s.empty() && videoAt(s,0,1000)==VideoFrame{},"legacy identity");
    s.curves["VideoX"]={{0,-100,0},{10000,100,0}};
    check(validCurve(s.curves["VideoX"],-100,100),"valid sorted curve");
    check(!validCurve({{0,0,0},{0,10,0}},0,100),"duplicate position");
    check(!validCurve({{-1,0,0}},0,100),"negative position");
    check(!validCurve({{10001,0,0}},0,100),"invalid position");
    check(!validCurve({{0,101,0}},0,100),"value range");
    check(!validCurve({{0,0,3}},0,100),"invalid easing");
    check(!validCurve({},0,100),"empty curve");
    check(!validCurve(std::vector<Key>(257),0,100),"key limit");
    check(near(videoAt(s,500,1000).x,0),"linear midpoint");
    check(near(videoAt(s,1000,2000).x,0),"normalized retime");
    check(near(videoAt(s,-1,1000).x,-100) && near(videoAt(s,1200,1000).x,100),"clamped sampling");
    s.curves["VideoScale"]={{5000,175,1}};
    check(near(videoAt(s,0,1000).scale,175),"single constant key");
    s.curves["VideoOpacity"]={{0,0,1},{10000,100,0}};
    check(near(videoAt(s,250,1000).opacity,15.625),"smooth curve");
    s.curves["VideoRotation"]={{0,-90,2},{5000,90,0},{10000,180,0}};
    check(near(videoAt(s,499,1000).rotation,-90),"hold");
    check(near(videoAt(s,500,1000).rotation,90),"hold boundary");
    check(near(videoAt(s,750,1000).rotation,135),"next segment");
    s.fadeIn=200;s.fadeOut=300;
    check(near(transitionLevel(s,0,1000),0),"fade start");
    check(near(transitionLevel(s,100,1000),.5),"fade half");
    check(near(transitionLevel(s,500,1000),1),"fade middle");
    check(near(transitionLevel(s,850,1000),.5),"fade out");
    check(near(transitionLevel(s,1000,1000),0),"fade end");
    s.transition=1;check(videoAt(s,100,1000).transition==1,"wipe selection");
    s.fadeIn=2000;s.fadeOut=2000;
    check(near(transitionLevel(s,500,1000),.5),"overlap clamps");
    for(int i=0;i<=1000;++i){
        const auto frame=videoAt(s,i,1000);
        check(near(frame.x,-100+200*i/1000.0),"linear sweep");
        check(frame.opacity>=0 && frame.opacity<=100 && frame.level>=0 && frame.level<=1,"bounded samples");
    }
    std::cout<<checks<<" animation checks passed\n";
}
