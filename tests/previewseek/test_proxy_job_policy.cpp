#include "../../timelineproxyjobpolicy.h"
#include <cstdlib>
#include <iostream>
#include <random>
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
