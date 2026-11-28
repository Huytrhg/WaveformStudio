#include "timelineaudiorules.h"
#include <iostream>
#include <cstdlib>
using namespace WfsProject;
using namespace WfsAudioRules;
int checks=0;
void check(bool ok,const char *why){++checks;if(!ok){std::cerr<<why<<"\n";std::exit(1);}}
int main(){
    auto t=emptyDocument().timeline;
    Clip v;v.id=1;v.name="V";v.path="v.mp4";v.color="#ffffff";v.timing={0,10000,0,10000};
    Clip a=v;a.id=2;a.path="a.wav";a.timing={1000,2000,500,4000};a.fadeIn=500;a.fadeOut=500;
    t.tracks[0].clips={v};t.tracks[1].clips={a};t.tracks[1].volume=50;
    auto p=WfsVideoPlan::build(t);auto mix=build(t,p);
    check(mix.size()==2,"mix video and audio");
    const auto r=mix.back();
    check(r.sourceIn==500 && r.start==1000 && r.end==3000,"source range");
    check(gainAtFrame(r,1000*48)==0,"fade in starts silent");
    check(gainAtFrame(r,1250*48)==0.25f,"half fade volume");
    check(gainAtFrame(r,1500*48)==0.5f,"track gain");
    check(gainAtFrame(r,3000*48-1)==0,"fade out ends silent");
    check(gainAtFrame(r,3000*48)==0,"end exclusive");
    t.tracks[1].solo=true;check(build(t,p).size()==1,"solo suppresses video");
    t.tracks[1].enabled=false;check(build(t,p).empty(),"muted solo silent");
    t.tracks[1].solo=false;t.tracks[1].enabled=true;t.tracks[0].clips[0].audioDetached=true;
    check(build(t,p).size()==1,"detached video silent");
    check(toPcm(2)==32767 && toPcm(-2)==-32767,"saturating mix");
    for(int i=0;i<500;++i)check(gainAtFrame(r,(1000+i)*48)>=0 && gainAtFrame(r,(1000+i)*48)<=0.5f,"bounded fade");
    std::cout<<checks<<" audio rules checks passed\n";
}
