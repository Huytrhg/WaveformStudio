#include "../../timelinepreloadpolicy.h"
#include <cstdlib>
#include <iostream>
#include <limits>

using namespace WfsPreload;
static unsigned checks=0;
static void expect(bool value,const char *message){
    ++checks;
    if(!value){std::cerr<<"FAIL: "<<message<<'\n';std::exit(1);}
}
int main(){
    const WfsFrameCache::Source a{"a.mp4",1000,1},b{"b.mp4",1000,1},changed{"a.mp4",1000,2};
    const Request none{},first{Purpose::Scrub,a,4875,4875},latest{Purpose::Scrub,b,5625,271},
        cut{Purpose::Boundary,b,28467,1614};
    expect(!shouldStart(none,none,false),"no empty job");
    expect(shouldStart(first,none,false),"first scrub starts");
    expect(!shouldStart(latest,first,true),"do not interrupt in-flight request on every move");
    expect(shouldStart(latest,first,false),"latest request follows completed job");
    expect(!shouldStart(latest,latest,false),"no retry of same failed job");
    expect(shouldStart(cut,latest,false),"boundary distinct job");
    expect(exactImageFor(cut,b,1614,1600000,1616667),"reported overlap source offset");
    expect(!exactImageFor(cut,a,1614,1600000,1616667),"different source rejected");
    expect(!exactImageFor(cut,b,1617,1600000,1616667),"next frame not substituted");
    expect(!exactImageFor(cut,b,1614,1600000,-1),"unknown end rejected");
    expect(exactImageFor(latest,b,271,266667,283334),"reported 60fps seek");
    expect(!exactImageFor(latest,b,292,266667,283334),"stale scrub position rejected");
    expect(!exactImageFor(first,changed,4875,4866667,4900000),"changed file rejected");
    expect(inLookahead(25467,28467)&&!inLookahead(25466,28467),"lookahead boundary");
    expect(!inLookahead(28467,28467)&&!inLookahead(-1,10),"not future cut");
    expect(inLookahead(std::numeric_limits<std::int64_t>::max()-1,std::numeric_limits<std::int64_t>::max()),"large valid range");
    expect(keepPausedFrame(true,false,a,a,4875,4875,4875,4866667,4900000),"reported redundant exact seek");
    expect(!keepPausedFrame(true,false,a,b,4875,4875,4875,4866667,4900000),"changed source");
    expect(!keepPausedFrame(true,false,a,changed,4875,4875,4875,4866667,4900000),"changed file identity");
    expect(!keepPausedFrame(true,false,a,a,4875,4958,4958,4933333,4966666),"changed mapping");
    expect(!keepPausedFrame(true,true,a,a,4875,4875,4875,4866667,4900000),"pending request");
    expect(!keepPausedFrame(false,false,a,a,4875,4875,4875,4866667,4900000),"running not eligible");
    expect(!keepPausedFrame(true,false,a,a,4875,4875,4874,4866667,4900000),"player not exact");
    expect(continuousCut(true,a,a,5000,5000,10000,10000,11000),"contiguous same source cut");
    expect(!continuousCut(true,a,b,5000,5000,10000,10000,11000),"different source cut");
    expect(!continuousCut(true,a,a,5000,4000,10000,10000,11000),"source discontinuity");
    expect(!continuousCut(true,a,a,5000,5000,11000,10000,11000),"do not skip short next segment");
    expect(!continuousCut(false,a,a,5000,5000,10000,10000,11000),"not running");
    for(int fps:{24,25,30,50,60})for(int t=0;t<10000;++t){
        const std::int64_t start=(std::int64_t(t)*1000*fps/1000000)*1000000/fps;
        const std::int64_t end=(std::int64_t(t)*1000*fps/1000000+1)*1000000/fps;
        const Request req{Purpose::Scrub,a,t,t};
        const bool covers=start<=t*1000LL && t*1000LL<end;
        expect(exactImageFor(req,a,t,start,end)==covers,"interval matrix");
        expect(!exactImageFor(req,b,t,start,end),"source matrix");
        expect(keepPausedFrame(true,false,a,a,t,t,t,start,end)==covers,"reuse matrix");
        expect(!keepPausedFrame(true,false,a,a,t,t,t+1,start,end),"player mismatch matrix");
        expect(shouldStart(req,none,false)&&!shouldStart(req,req,false)&&!shouldStart(req,none,true),"single job matrix");
    }
    std::cout<<"PASS "<<checks<<" preload policy checks\n";
}
