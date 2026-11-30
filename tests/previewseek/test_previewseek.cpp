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

    // Model a foreground ending at timeline 12s, revealing a background
    // starting at timeline 9s: the new decoder seeks to source 3s, not zero.
    id=gate.begin(3000);gate.issue(false);
    gate.observe(id,true,3000000,3033333,30);
    expect(gate.readyForPlayback(3000,20000),"exact running handoff");
    gate.observe(id,true,3166667,3200000,30);
    expect(!gate.ready(3170),"old gate stalls when running decoder passes seek target");
    expect(gate.readyForPlayback(3170,20000),"fresh frame matches running player after target");
    expect(!gate.playbackWindowMissed(3170,20000),"bounded catch-up does not need retry");
    expect(!gate.readyForPlayback(3170,3160),"cannot cross next clip boundary");
    expect(gate.playbackWindowMissed(3170,3160),"passed boundary needs retry");
    gate.observe(id,true,3290000,3323333,30);
    expect(!gate.readyForPlayback(3290,20000),"large forward jump rejected");
    expect(gate.playbackWindowMissed(3290,20000),"large forward jump requests retry");
    const auto missed=id;id=gate.begin(3000);gate.issue(false);
    gate.observe(missed,true,3166667,3200000,30);
    expect(!gate.readyForPlayback(3170,20000),"retry rejects old generation");
    gate.observe(id,true,3000000,3033333,30);
    expect(gate.readyForPlayback(3000,20000),"retry can recover exact target");

    id=gate.begin(3000);gate.observe(id,true,3166667,3200000,30);gate.issue(false);
    expect(!gate.readyForPlayback(3170,20000),"pre-issue forward frame cannot unlock running seek");
    gate.observe(id,true,-1,-1,0);
    expect(!gate.readyForPlayback(3170,20000),"unknown PTS cannot broaden running window");
    expect(gate.readyForPlayback(3000,20000),"legacy unknown PTS fallback unchanged");
    gate.observe(id,true,1000000,1033333,30);
    expect(!gate.readyForPlayback(3170,20000),"old scene rejected");
    gate.observe(id,true,3250000,3283333,30);
    expect(gate.readyForPlayback(3250,20000),"inclusive bounded forward edge");
    expect(!gate.readyForPlayback(3251,20000),"one ms beyond forward limit rejected");
    expect(gate.playbackWindowMissed(3251,20000),"position overshoot requests retry");
    gate.observe(id,true,3200000,3233333,30);
    expect(!gate.readyForPlayback(3050,20000),"forward PTS must correspond to current position");
    gate.observe(id,true,3033333,3066666,30);
    expect(!gate.readyForPlayback(3000,3030),"future PTS outside very short segment rejected");
    expect(gate.playbackWindowMissed(3000,3030),"future PTS past segment requires retry");
    gate.cancel();
    expect(!gate.playbackWindowMissed(9000,10000),"cancel prevents recovery action");
    expect(!gate.readyForPlayback(3000,20000),"cancel prevents release");

    // Frames skipped or coalesced while waiting: all frame rates recover only
    // inside the bounded window and only for a matching, fresh committed image.
    for(int fps : {24,25,30,50,60})for(int target : {0,1000,3000,15000})
        for(int delay=0;delay<=400;++delay){
            const auto stale=id;id=gate.begin(target);gate.issue(false);
            const auto pos=target+delay;
            const auto pts=std::int64_t(pos)*1000;
            const auto frameEnd=pts+1000000/fps;
            gate.observe(stale,true,pts,frameEnd,fps);
            expect(!gate.readyForPlayback(pos,target+1000),"stale generation never releases");
            gate.observe(id,true,pts,frameEnd,fps);
            expect(gate.readyForPlayback(pos,target+1000)==(delay<=WfsPreviewSeek::playbackCatchUpMs),"bounded running match");
            expect(gate.playbackWindowMissed(pos,target+1000)==(delay>WfsPreviewSeek::playbackCatchUpMs),"bounded retry threshold");
            expect(!gate.readyForPlayback(pos,pos),"no acceptance at half-open end");
            if(delay>100)expect(!gate.ready(pos),"paused position tolerance unchanged");
        }

    // Regression from the 2026-11-30 Windows report. Exact source target
    // 1614ms; actual 60fps frame 1600000..1616667; backend clock may be ahead.
    using WfsPreviewSeek::RunningWaitAction;
    using WfsPreviewSeek::runningWaitAction;
    expect(runningWaitAction(false,80,-1,false,0)==RunningWaitAction::Wait,"do not prime at the old 80ms grace");
    expect(runningWaitAction(false,253,-1,false,0)==RunningWaitAction::Wait,"allow observed cold paused seek to commit");
    expect(runningWaitAction(false,349,-1,false,0)==RunningWaitAction::Wait,"last exact seek grace ms");
    expect(runningWaitAction(false,350,-1,false,0)==RunningWaitAction::Prime,"prime only after grace");
    id=gate.begin(1614);gate.issue(false);
    gate.observe(id,true,1600000,1616667,60);
    expect(gate.ready(1614)&&gate.readyForPlayback(1614,267306),"reported paused target frame accepted unchanged");
    expect(!gate.readyForPlayback(1813,267306),"old target frame too far behind moving decoder");
    // Synthetic pairing of the nearby committed frame and reported player
    // position: frame and player need not describe the same 16.7ms interval.
    gate.observe(id,true,1766667,1783334,60);
    expect(!gate.ready(1813),"paused gate still refuses moving position");
    expect(!frameCovers(1813,1766667,1783334,60),"previous running gate missed this paced frame");
    expect(gate.readyForPlayback(1813,267306),"bounded lag accepts current committed frame");
    expect(!gate.readyForPlayback(1865,267306),"250ms forward cap unchanged");
    expect(!gate.readyForPlayback(1813,1813),"half-open source end unchanged");
    gate.observe(id,true,1800000,1816667,60);
    expect(!gate.readyForPlayback(1933,267306),"reported retry case outside window");
    expect(gate.playbackWindowMissed(1933,267306),"overshoot requests recovery");
    expect(runningWaitAction(true,500,150,true,0)==RunningWaitAction::Wait,"retry grace starts at actual prime");
    expect(runningWaitAction(true,600,250,true,0)==RunningWaitAction::Retry,"first recovery");
    expect(runningWaitAction(true,600,250,true,1)==RunningWaitAction::Retry,"second recovery");
    expect(runningWaitAction(true,600,250,true,2)==RunningWaitAction::PauseAtBoundary,"exhaustion stops decoder instead of playing behind Loading");
    expect(runningWaitAction(true,600,250,false,2)==RunningWaitAction::Wait,"no spurious exhaustion without a miss");
    gate.observe(id,true,3400000,3416667,60);
    expect(!gate.readyForPlayback(3416,267306),"cannot jump seconds into clip");
    const auto oldAttempt=id;id=gate.begin(1614);gate.issue(false);
    gate.observe(oldAttempt,true,1600000,1616667,60);
    expect(!gate.ready(1614),"exhausted attempt cannot release fallback paused seek");
    gate.observe(id,true,1600000,1616667,60);
    expect(gate.ready(1614),"fallback exact paused seek can recover");

    // Model all nearby frame/clock offsets at representative frame rates.
    // Only post-issue frames within the original source window qualify;
    // paused matching still uses the original strict tolerance.
    for(int fps : {24,25,30,50,60})for(int offset=0;offset<=250;++offset)
        for(int lag=0;lag<=150;++lag){
            const int target=1000, pos=target+offset;
            const auto pts=std::int64_t(pos-lag)*1000;
            const auto end=pts+1000000/fps;
            id=gate.begin(target);gate.issue(false);gate.observe(id,true,pts,end,fps);
            const bool strict=gate.ready(pos);
            const bool eligible=pts>=target*1000LL || frameCovers(target,pts,end,fps);
            const bool near=frameCovers(pos,pts,end,fps) || (std::int64_t(pos)*1000-end<=100000);
            expect(gate.readyForPlayback(pos,target+1000)==(strict || (eligible&&near)),"bounded paced-frame matrix");
            if(offset>100)expect(!strict,"paused tolerance preserved");
        }
    id=gate.begin(1000);gate.issue(false);gate.observe(id,true,1070000,1080000,60);
    expect(gate.readyForPlayback(1180,5000),"100ms lag measured from frame end accepted");
    expect(!gate.readyForPlayback(1181,5000),"101ms lag refused");
    id=gate.begin(1000);gate.observe(id,true,1100000,1116667,60);gate.issue(false);
    expect(!gate.readyForPlayback(1150,5000),"pre-issue lagging frame refused");
    gate.observe(id,true,-1,-1,60);
    expect(!gate.readyForPlayback(1150,5000),"unknown timestamps do not gain lag fallback");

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
