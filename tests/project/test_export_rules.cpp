#include "timelineexportrules.h"
#include <cstdlib>
#include <iostream>
using namespace WfsExportRules;
int checks=0;
void check(bool ok,const char *why){++checks;if(!ok){std::cerr<<why<<"\n";std::exit(1);}}
int main(){
    check(!validFps(29) && frameCount(1000,0)==0,"invalid fps");
    check(frameCount(0,30)==0 && frameCount(1,30)==1,"tiny duration");
    check(frameCount(1001,30)==31,"ceil duration");
    check(sampleCount(30,30)==48000,"audio aligned");
    for(int fps:{24,25,30,50,60})for(Time ms=1;ms<10000;++ms){
        const auto n=frameCount(ms,fps);
        check(frameTime(n-1,fps)<ms && frameTime(n,fps)>=ms,"exclusive frame boundary");
        check(sampleCount(n,fps)*fps==n*48000,"integer PCM alignment");
    }
    for(int fps:{24,25,30,50,60}){
        check(canHoldTail(fps,fps,2000,-1),"one second clean EOF tolerance");
        check(!canHoldTail(fps+1,fps,2000,-1),"reject unexplained shortfall");
        check(canHoldTail(3*fps,fps,4000,1000),"known audio-only tail");
        check(!canHoldTail(5*fps,fps,4000,1000),"reject missing beyond known tail");
        check(!canHoldTail(0,fps,1000,1000),"no missing frames");
    }
    check(recoverySeek(1000,1000)==0 && recoverySeek(4200,4000)==3000,"recover near video end");
    check(recoverySeek(200,-1)==0 && recoverySeek(5000,-1)==4000,"unknown duration recovery");
    const auto wide=fit(1920,1080,2.35),portrait=fit(1920,1080,9.0/16),exact=fit(1920,1080,16.0/9);
    check(wide.w==1920 && wide.h<=1080 && wide.h%2==0,"wide fit");
    check(portrait.h==1080 && portrait.w<1920 && portrait.w%2==0,"portrait fit");
    check(exact.w==1920 && exact.h==1080,"exact fit");
    check(fit(1920,1080,0).w==0,"invalid aspect");
    std::cout<<checks<<" export timing checks passed\n";
}
