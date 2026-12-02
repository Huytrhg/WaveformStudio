#include "../../timelinegappolicy.h"
#include <cstdlib>
#include <iostream>
#include <limits>
#include <random>
#include <string>
#include <vector>
using namespace WfsGap;
// Pure stand-ins for VideoPlan's half-open segments and at() interface.
struct Segment {
    Time start=0,end=0,sourceIn=0;
    std::uint64_t clipId=0;
    std::string path;
    Time sourceAt(Time p)const{return sourceIn+p-start;}
};
struct Plan {
    std::vector<Segment> segments;
    const Segment *at(Time p)const{
        for(const auto &s:segments)if(s.start<=p && p<s.end)return &s;
        return nullptr;
    }
};
static unsigned checks=0;
static void expect(bool ok,const char *why){++checks;if(!ok){std::cerr<<"FAIL: "<<why<<'\n';std::exit(1);}}
int main(){
    Plan p{{{51172,60022,6750,1,"a"},{60022,60705,0,0,""},{60705,91778,38109,2,"b"}}};
    const auto &a=p.segments[0],&gap=p.segments[1],&b=p.segments[2];
    expect(genuine(gap)&&!genuine(a),"true gap classification");
    expect(nextVideo(p,a,false)==&b,"look across reported 683ms gap");
    expect(nextVideo(p,gap,true)==&b,"same exact target from gap");
    expect(remaining(59365,b.start)==1340,"reported start has 1340ms to incoming");
    expect(remaining(60022,b.start)==683,"remaining after entry");
    expect(remaining(60705,b.start)==0,"no recovery at cut");
    expect(enterContinuously(true,true,true,60022,60022,&gap),"natural gap entry keeps audio");
    expect(!enterContinuously(false,true,true,60022,60022,&gap),"paused entry");
    expect(!enterContinuously(true,false,true,60022,60022,&gap),"manual seek");
    expect(!enterContinuously(true,true,false,60022,60022,&gap),"edit pending");
    expect(!enterContinuously(true,true,true,60022,60023,&gap),"not scheduled edge");
    expect(!enterContinuously(true,true,true,60022,60022,&b),"not a genuine gap");
    expect(!enterContinuously<Segment>(true,true,true,60022,60022,nullptr),"end of timeline");
    expect(!nextVideo(p,b,false),"no video after end");
    Plan missing=p;missing.segments[1].clipId=3;
    expect(!genuine(missing.segments[1]),"unresolved clip is not gap");
    expect(!nextVideo(missing,missing.segments[0],false)&&!nextVideo(missing,missing.segments[1],true),"never skip missing clip");
    Plan failed=p;failed.segments[1].clipId=3;failed.segments[1].path="unreadable";
    expect(!nextVideo(failed,failed.segments[1],true),"error-induced gap not eligible");
    Plan trailing{{a,gap}};
    expect(!nextVideo(trailing,trailing.segments[0],false)&&!nextVideo(trailing,trailing.segments[1],true),"trailing black");
    Plan same=p;same.segments[2].path="a";same.segments[2].sourceIn=15600;
    expect(nextVideo(same,same.segments[0],false)==&same.segments[2],"same file after gap needs seek");
    Plan adjacent{{a,{60022,91778,38109,2,"b"}}};
    expect(nextVideo(adjacent,adjacent.segments[0],false)==&adjacent.segments[1],"adjoining distinct source unchanged");
    adjacent.segments[1].path="a";adjacent.segments[1].sourceIn=15600;
    expect(!nextVideo(adjacent,adjacent.segments[0],false),"contiguous same source unchanged");
    adjacent.segments[1].sourceIn=15000;
    expect(nextVideo(adjacent,adjacent.segments[0],false)==&adjacent.segments[1],"same file discontinuity unchanged");
    expect(remaining(-1,10)==0&&remaining(10,9)==0&&remaining(0,std::numeric_limits<Time>::max())==std::numeric_limits<Time>::max(),"bounded arithmetic");
    std::mt19937 rng(20261202);
    for(int i=0;i<50000;++i){
        const Time cut=1+rng()%1000000,g=1+rng()%10000,src=rng()%100000;
        const bool isGap=rng()%2;
        Plan plan{{{0,cut,src,1,"a"},{cut,cut+g,0,isGap?0u:2u,""},{cut+g,cut+g+500,src+cut,3,"a"}}};
        const auto &s=plan.segments[0],&mid=plan.segments[1],&target=plan.segments[2];
        expect(nextVideo(plan,s,false)==(isGap?&target:nullptr),"media lookahead matrix");
        expect(nextVideo(plan,mid,true)==(isGap?&target:nullptr),"gap lookahead matrix");
        const bool run=rng()%2,natural=rng()%2,stable=rng()%2,exact=rng()%2;
        expect(enterContinuously(run,natural,stable,cut,cut+(exact?0:1),&mid)==(isGap&&run&&natural&&stable&&exact),"entry matrix");
        const Time live=cut+rng()%(g+2);
        expect(remaining(live,target.start)==(live<target.start?target.start-live:0),"recovery distance matrix");
    }
    std::cout<<"PASS "<<checks<<" gap policy checks\n";
}
