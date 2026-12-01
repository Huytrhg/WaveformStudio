#include "../../timelinehandoffpolicy.h"
#include <cstdlib>
#include <iostream>
#include <limits>

using namespace WfsHandoff;
static unsigned checks=0;
static void expect(bool ok,const char *label){
    ++checks;if(!ok){std::cerr<<"FAIL: "<<label<<'\n';std::exit(1);}
}
int main(){
    expect(promotable(true,true,true,1614,267306,1614,1600000,1616667,1600000,1616667),"reported overlap frame");
    expect(!promotable(false,true,true,1614,267306,1614,1600000,1616667,1600000,1616667),"wrong request");
    expect(!promotable(true,false,true,1614,267306,1614,1600000,1616667,1600000,1616667),"moving decoder");
    expect(!promotable(true,true,false,1614,267306,1614,1600000,1616667,1600000,1616667),"invalid backend");
    expect(!promotable(true,true,true,1614,267306,1615,1600000,1616667,1600000,1616667),"position moved");
    expect(!promotable(true,true,true,1614,267306,1614,1600000,1616667,1616667,1633333),"sink changed after prepare");
    expect(!promotable(true,true,true,1614,1614,1614,1600000,1616667,1600000,1616667),"exclusive segment end");
    expect(!promotable(true,true,true,1614,267306,1614,-1,-1,-1,-1),"unknown PTS");
    expect(!promotable(true,true,true,std::numeric_limits<std::int64_t>::max()-1,std::numeric_limits<std::int64_t>::max(),std::numeric_limits<std::int64_t>::max()-1,0,1000,0,1000),"overflow guard");
    expect(!promotable(true,true,true,1617,267306,1617,1600000,1616667,1600000,1616667),"outside prepared interval");
    for(int fps:{24,25,30,50,60})for(int t=0;t<10000;++t){
        const auto us=std::int64_t(t)*1000;
        const auto frame=us*fps/1000000;
        const auto start=frame*1000000/fps,end=(frame+1)*1000000/fps;
        expect(promotable(true,true,true,t,t+1000,t,start,end,start,end)==(start<=us&&us<end),"exact interval matrix");
        expect(!promotable(true,true,true,t,t+1000,t+1,start,end,start,end),"clock identity matrix");
        expect(!promotable(true,true,true,t,t+1000,t,start,end,start+1,end+1),"sink identity matrix");
        expect(!promotable(false,true,true,t,t+1000,t,start,end,start,end),"request identity matrix");
        expect(!promotable(true,true,true,t,t,t,start,end,start,end),"end bound matrix");
    }
    for(int age=-1;age<=500;++age)for(int mask=0;mask<4;++mask){
        const bool running=mask&1,normal=mask&2;
        expect(keepAudio(running,normal,age)==(running&&(normal||(age>=0&&age<250))),"audio grace matrix");
        expect(primePaused(running,normal?2:0,age)==(!running&&!normal&&age>=250),"prime attempts matrix");
        expect(stopPausedPrime(running,age,1614,1614,normal)==(running&&(normal||age>=350)),"prime timeout matrix");
    }
    expect(stopPausedPrime(true,20,1715,1614,false),"moving decoder overshoot");
    expect(!stopPausedPrime(true,20,1714,1614,false),"100ms old tolerance preserved");
    expect(!primePaused(false,2,10000),"no endless paused prime");
    std::cout<<"PASS "<<checks<<" handoff policy checks\n";
}
