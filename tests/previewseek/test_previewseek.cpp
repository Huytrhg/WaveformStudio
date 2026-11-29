#include "../../timelinepreviewseek.h"
#include <cstdlib>
#include <iostream>
#include <limits>

using WfsPreviewSeek::Gate;
using WfsPreviewSeek::frameCovers;
static int checks=0;
static void expect(bool result,const char *message)
{
    ++checks;
    if(!result){std::cerr<<"FAIL: "<<message<<'\n';std::exit(1);}
}
int main()
{
    expect(frameCovers(0,0,33333,30),"first frame");
    expect(frameCovers(1000,1000000,1033333,30),"exact PTS");
    expect(frameCovers(1020,1000000,1033333,30),"target inside frame");
    expect(!frameCovers(0,15800000,15833333,30),"reported stale 15.8s scene at zero");
    expect(!frameCovers(1000,1100000,1133333,30),"100ms position tolerance is not frame tolerance");
    expect(frameCovers(1033,1033333,1066666,30),"rounded millisecond target");
    expect(!frameCovers(1040,1000000,1033333,30),"expired frame");
    expect(frameCovers(1200,1000000,1500000,0),"explicit VFR end wins over FPS");
    expect(frameCovers(1040,1000000,-1,23.976),"infer missing end with fractional FPS");
    expect(!frameCovers(1050,1000000,-1,23.976),"fractional FPS interval bounded");
    expect(frameCovers(1016,1000000,0,60),"60fps missing end");
    expect(!frameCovers(1025,1000000,0,60),"60fps late target");
    expect(frameCovers(1020,1000000,0,0),"unknown FPS uses bounded default");
    expect(frameCovers(1020,1000000,0,std::numeric_limits<double>::quiet_NaN()),"NaN FPS safe");
    expect(frameCovers(1020,1000000,0,std::numeric_limits<double>::infinity()),"infinite FPS safe");
    expect(frameCovers(1020,1000000,0,-5),"negative FPS safe");
    expect(frameCovers(1020,1000000,0,1000000),"implausible FPS safe");
    expect(!frameCovers(-1,0,33333,30),"negative target");
    expect(!frameCovers(1000,-1,-1,30),"unknown PTS not called timestamp match");
    expect(!frameCovers(std::numeric_limits<std::int64_t>::max(),0,33333,30),"large target does not overflow");
    expect(!frameCovers(0,std::numeric_limits<std::int64_t>::max(),-1,30),"large PTS does not overflow");

    using WfsPreviewSeek::shouldPrimePausedSeek;
    expect(!shouldPrimePausedSeek(false,false,-1),"unissued seek not primed");
    expect(!shouldPrimePausedSeek(false,false,249),"grace period");
    expect(shouldPrimePausedSeek(false,false,250),"paused seek priming after grace");
    expect(!shouldPrimePausedSeek(true,false,300),"user Play never triggers paused prime");
    expect(!shouldPrimePausedSeek(false,true,300),"no repeated prime");
    using WfsPreviewSeek::nextFrameNearSeek;
    expect(nextFrameNearSeek(8000,8033333,30),"next 30fps frame accepted");
    expect(!nextFrameNearSeek(8000,8100000,30),"far next frame refused");
    expect(!nextFrameNearSeek(8000,7900000,30),"preceding stale frame refused");
    expect(nextFrameNearSeek(2000,2016000,60),"next 60fps frame accepted only within cap");
    expect(!nextFrameNearSeek(2000,2100000,30),"100ms stale mismatch refused");
    Gate gate;
    auto id=gate.begin(0);
    expect(!gate.ready(0),"position alone before issue cannot finish");
    gate.issue(false);
    expect(!gate.ready(0),"position alone after issue cannot finish");
    gate.observe(id,true,15800000,15833333,30);
    expect(!gate.ready(0),"old scene does not complete seek");
    gate.observe(id,true,0,33333,30);
    expect(gate.ready(0),"matching received frame completes seek");
    expect(!gate.timestampFallback(),"known PTS tracked");
    expect(!gate.ready(150),"position still has to settle");
    expect(!gate.ready(-1),"negative player position rejected");
    gate.observe(id,false,-1,-1,0);
    expect(!gate.ready(0),"invalid frame revokes candidate");

    const auto old=id;id=gate.begin(8000);gate.issue(false);
    gate.observe(old,true,8000000,8033333,30);
    expect(!gate.ready(8000),"queued old-generation frame ignored even with matching PTS");
    gate.observe(id,true,8000000,8033333,30);
    expect(gate.ready(8000),"current request accepted");
    gate.observe(id,true,8033333,8066666,30);
    expect(gate.ready(8000),"new frame directly after target may satisfy paused seek");
    gate.observe(id,true,1000000,1033333,30);
    expect(!gate.ready(8000),"later wrong frame revokes earlier candidate");
    expect(gate.lastFramePtsUs()==1000000,"diagnostic tracks last PTS");
    gate.cancel();gate.observe(id,true,8000000,8033333,30);
    expect(!gate.ready(8000),"leave/gap cancel blocks late calls");

    id=gate.begin(5000);
    gate.observe(id,true,5000000,5033333,30);
    expect(!gate.ready(5000),"cached candidate does not skip issue phase");
    gate.issue(true);
    expect(gate.ready(5000),"valid unchanged-position cached frame needs no new callback");
    id=gate.begin(5000);gate.observe(id,true,0,33333,30);gate.issue(true);
    expect(!gate.ready(5000),"cached wrong PTS not rescued by equal player position");
    id=gate.begin(8000);gate.observe(id,true,8033333,8066666,30);gate.issue(false);
    expect(!gate.ready(8000),"pre-issue future frame cannot satisfy seek");
    gate.observe(id,true,8033333,8066666,30);
    expect(gate.ready(8000),"fresh near-future frame satisfies seek");

    id=gate.begin(2000);gate.observe(id,true,-1,-1,0);gate.issue(false);
    expect(!gate.ready(2000),"unknown PTS before a real seek cannot finish");
    gate.observe(id,true,-1,-1,0);
    expect(gate.ready(2000),"unknown PTS fresh receipt fallback");
    expect(gate.timestampFallback(),"fallback explicitly identified");
    expect(!gate.ready(2500),"fallback does not waive player position check");
    id=gate.begin(2000);gate.observe(id,true,-1,-1,0);gate.issue(true);
    expect(gate.ready(2000),"unchanged cached frame fallback avoids permanent wait");
    id=gate.begin(-1);gate.issue(true);gate.observe(id,true,0,33333,30);
    expect(!gate.ready(0),"invalid request disabled");

    // Rapid scrub simulation. A stale queued callback must not unlock a later seek.
    for(int i=0;i<1000;++i){
        const auto stale=id;id=gate.begin(i*37);gate.issue(false);
        gate.observe(stale,true,i*37000,i*37000+33333,30);
        expect(!gate.ready(i*37),"scrub stale callback");
        gate.observe(id,true,i*37000,i*37000+33333,30);
        expect(gate.ready(i*37),"scrub current callback");
    }
    std::cout<<"PASS: "<<checks<<" preview seek gate checks\n";
}
