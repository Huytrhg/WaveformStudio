#include "../../timelineproxyjobpolicy.h"
#include <cstdlib>
#include <iostream>
#include <random>
#include <cstring>
using namespace WfsProxyJobs;
static unsigned checks=0;
static void expect(bool ok,const char *why){
    ++checks;if(!ok){std::cerr<<"FAIL: "<<why<<'\n';std::exit(1);}
}
int main(){
    expect(!mayStart(false,false,749)&&mayStart(false,false,750),"idle gate");
    expect(!mayStart(true,false,10000),"foreground busy");
    expect(!mayStart(false,true,10000),"source list not refreshed");
    expect(!mayStart(false,false,-1),"idle timer invalid");
    expect(mayPublish(false,true)&&!mayPublish(true,true)&&!mayPublish(false,false),"discard obsolete result");
    expect(state(true,true,false,false,false,false)==State::Queued,"new request");
    expect(state(true,true,false,true,false,false)==State::Preparing,"active worker");
    expect(state(true,true,false,true,true,false)==State::Cancelling,"cooperative cancellation");
    expect(state(true,true,true,false,false,false)==State::Ready,"validated result");
    expect(state(true,true,false,false,false,true)==State::Unavailable,"failure not queued");
    expect(state(true,false,true,true,false,true)==State::OutsideQueue,"not managed");
    expect(state(false,true,true,false,false,false)==State::Missing,"missing original");
    expect(residentFiles(true,true,true,200,200,3,112),"matching pack and index");
    expect(!residentFiles(false,true,true,200,200,3,112),"source replaced");
    expect(!residentFiles(true,false,true,200,200,3,112),"evicted pack");
    expect(!residentFiles(true,true,false,200,200,3,112),"evicted index");
    expect(!residentFiles(true,true,true,200,199,3,112),"pack size changed");
    expect(!residentFiles(true,true,true,200,200,3,111),"index size changed");
    expect(!residentFiles(true,true,true,0,0,3,112),"empty pack");
    expect(!residentFiles(true,true,true,200,200,0,16),"empty index");
    expect(!residentFiles(true,true,true,200,200,std::numeric_limits<Time>::max(),16),"index arithmetic overflow");
    for(unsigned mask=0;mask<64;++mask){
        bool v=mask&1,w=mask&2,r=mask&4,a=mask&8,c=mask&16,f=mask&32;
        const auto expected=!v?State::Missing:!w?State::OutsideQueue:r?State::Ready:a?(c?State::Cancelling:State::Preparing):f?State::Unavailable:State::Queued;
        expect(state(v,w,r,a,c,f)==expected,"state precedence");
    }
    // Exhaust every combination of the old busy predicate, including
    // the processBusy split. Diagnostics may never permit extra work.
    const char *reasons[]={
        "timeline-export","source-export","media-import","timeline-playback",
        "player-playing","timeline-frame-wait","timeline-seek","source-seek",
        "timeline-gesture","source-analysis","audio-cache","foreground-process","modal-dialog"};
    for(unsigned mask=0;mask<(1u<<13);++mask){
        Blockers b;
        // Use a separate expected OR so reason changes cannot hide a
        // permission regression. Verify deterministic precedence too.
        const char *expected=nullptr;
        for(unsigned i=0;i<13;++i){
            if(mask&(1u<<i)){
                if(!expected)expected=reasons[i];
            }
        }
        b.timelineExport=bool(mask&1u);b.sourceExport=bool(mask&2u);
        b.mediaImport=bool(mask&4u);b.timelineRunning=bool(mask&8u);
        b.playerPlaying=bool(mask&16u);b.timelineWaiting=bool(mask&32u);
        b.seekTimer=bool(mask&64u);b.sourceSeeking=bool(mask&128u);
        b.gesture=bool(mask&256u);b.sourceAnalysis=bool(mask&512u);
        b.audioCache=bool(mask&1024u);b.windowProcess=bool(mask&2048u);
        b.modal=bool(mask&4096u);
        const auto reason=busyReason(b);
        expect(bool(reason)==(mask!=0),"busy classification preserves old OR");
        expect((!reason&&!expected)||(reason&&expected&&std::strcmp(reason,expected)==0),
               "busy reason precedence");
        expect(mayStart(reason!=nullptr,false,750)==(mask==0),"classified idle gate");
    }
    const Time delays[]={750,3000,6000,12000,15000};
    for(unsigned count=0;count<=100;++count){
        const auto expected=delays[count<4?count:4];
        expect(retryIdleMs(count)==expected,"retry delay sequence and cap");
        expect(nextInterruptions(count)==(count<4?count+1:4),"bounded interrupt count");
        expect(!mayRetry(true,expected-1,count),"not before continuous idle deadline");
        expect(mayRetry(true,expected,count),"eligible exactly at deadline");
        expect(!mayRetry(false,expected+10000,count),"foreground gate always wins");
        expect(!mayRetry(true,-1,count),"invalid idle clock");
    }
    expect(nextInterruptions(std::numeric_limits<unsigned>::max())==4,"no overflow");
    expect(!mayRetry(true,750,1)&&mayRetry(true,750,0),"cooling source cannot block new source");
    expect(!mayRetry(true,2999,1)&&mayRetry(true,3000,1),"fresh continuous idle after interruption");
    std::mt19937 rng(20261201u);
    for(int i=0;i<50000;++i){
        const Time idle=Time(rng()%3001)-1,bytes=1+rng()%536870912,entries=1+rng()%120000;
        const bool busy=rng()%2,dirty=rng()%2,cancelled=rng()%2,wanted=rng()%2,source=rng()%2,pack=rng()%2,index=rng()%2,packSize=rng()%2,indexSize=rng()%2;
        expect(mayStart(busy,dirty,idle)==(!busy&&!dirty&&idle>=750),"idle matrix");
        expect(mayPublish(cancelled,wanted)==(!cancelled&&wanted),"publication matrix");
        expect(residentFiles(source,pack,index,bytes,bytes-(packSize?0:1),entries,16+32*entries-(indexSize?0:1))==(source&&pack&&index&&packSize&&indexSize),"resident matrix");
    }
    std::cout<<"PASS "<<checks<<" proxy job policy checks\n";
}
