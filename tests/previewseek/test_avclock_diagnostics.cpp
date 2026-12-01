#include "../../timelineavclockdiagnostics.h"
#include <cstdlib>
#include <iostream>
#include <random>

using namespace WfsAVClock;
static unsigned checks=0;
static void expect(bool ok,const char *message){
    ++checks;if(!ok){std::cerr<<"FAIL: "<<message<<'\n';std::exit(1);}
}
int main(){
    expect(sampleDue(0,-1),"first sample");
    expect(!sampleDue(999,0),"periodic throttled");
    expect(sampleDue(1000,0),"periodic due");
    expect(sampleDue(10,0,true),"forced cut sample");
    expect(!sampleDue(-1,0,true),"invalid clock");
    expect(!sampleDue(0,1000),"regressed sample clock");
    expect(toUs(0)==0 && toUs(11578)==11578000,"ms to us");
    expect(!toUs(-1) && !toUs(maxTime),"invalid conversion");
    expect(audioProjectUs(15025,80000)==15105000,"audio anchored across cut");
    expect(!audioProjectUs(maxTime/1000,1000),"audio sum overflow");
    expect(!audioProjectUs(-1,0) && !audioProjectUs(0,-1),"missing sink data");
    expect(audioMinusTimelineUs(15025,80000,15100)==5000,"audio leads timeline");
    expect(audioMinusTimelineUs(15025,80000,15120)==-15000,"audio lags timeline");
    expect(!audioMinusTimelineUs(-1,0,15025),"missing audio not zero drift");
    expect(!audioMinusTimelineUs(0,0,-1),"invalid timeline");
    expect(sourceOutsideFrameUs(11578,11544867,11578234)==0,"reported exact frame");
    expect(sourceOutsideFrameUs(11578,11778433,11811800)==-200433,"reported future frame");
    expect(sourceOutsideFrameUs(11711,11544867,11578234)==132766,"reported stale frame");
    expect(sourceOutsideFrameUs(33,0,33000)==0,"distance at exclusive end");
    expect(!sourceOutsideFrameUs(0,-1,-1),"unknown timestamps not zero lag");
    expect(!sourceOutsideFrameUs(0,10,10),"empty interval");
    expect(!sourceOutsideFrameUs(maxTime,0,1000),"source conversion overflow");
    std::mt19937 rng(20261201u);
    for(int i=0;i<50000;++i){
        const Time anchor=rng()%100000000,processed=rng()%10000000,timeline=rng()%100000000;
        const Time source=rng()%1000000,start=rng()%1000000000,end=start+1+rng()%100000;
        const Time now=rng()%50000,last=rng()%50000;
        const bool force=rng()%2;
        expect(audioProjectUs(anchor,processed)==anchor*1000+processed,"audio clock matrix");
        expect(audioMinusTimelineUs(anchor,processed,timeline)==anchor*1000+processed-timeline*1000,"signed drift matrix");
        const Time t=source*1000;
        expect(sourceOutsideFrameUs(source,start,end)==(t<start?t-start:t>end?t-end:0),"frame interval matrix");
        expect(sampleDue(now,last,force)==(force||now-last>=1000),"sampling matrix");
    }
    std::cout<<"PASS "<<checks<<" AV clock diagnostic checks\n";
}
