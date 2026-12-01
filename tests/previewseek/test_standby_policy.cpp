#include "../../timelinestandbypolicy.h"
#include "../../timelinehandoffpolicy.h"
#include <cstdlib>
#include <iostream>
#include <random>

using namespace WfsStandby;
static unsigned checks=0;
static void expect(bool value,const char *message){
    ++checks;if(!value){std::cerr<<"FAIL: "<<message<<'\n';std::exit(1);}
}
int main(){
    // User trace: exact frame found at 526ms, decoder later overshot by
    // 133ms and the sink moved seven source frames forward.
    const auto exact=[](std::int64_t player,std::int64_t start,std::int64_t end){
        return WfsHandoff::promotable(true,true,true,11578,283980,player,
            11544867,11578234,start,end);
    };
    expect(exact(11578,11544867,11578234),"reported exact frame");
    expect(!exact(11711,11778433,11811800),"reported overshoot rejected");
    expect(!exact(11578,11778433,11811800),"clock alone insufficient");
    expect(!exact(11711,11544867,11578234),"image alone insufficient");
    expect(canPause(true,Stage::PausePending,7,7),"pause queued for current job");
    expect(!canPause(true,Stage::PausePending,7,8),"old job pause rejected");
    expect(!canPause(false,Stage::PausePending,7,7),"cancelled job pause rejected");
    expect(!canPause(true,Stage::Correcting,7,7),"queued pause cannot interrupt correction");
    expect(canCapture(true,Stage::Acquire)&&canCapture(true,Stage::Correcting),"capture allowed phases");
    expect(!canCapture(true,Stage::PausePending)&&!canCapture(true,Stage::Settling)&&!canCapture(true,Stage::Stable),"no candidate overwrite while settling");
    expect(settle(true,false,-1,119,645,0)==Action::Wait,"wait for pause to settle");
    expect(settle(true,false,-1,120,646,0)==Action::Correct,"correct reported overshoot");
    expect(correction(true,316,962,1)==Action::Wait,"paused decode within correction budget");
    expect(settle(true,true,0,0,962,1)==Action::Wait,"exact image not yet stable");
    expect(settle(true,true,59,59,1021,1)==Action::Wait,"quiet interval not complete");
    expect(settle(true,true,60,60,1022,1)==Action::Ready,"corrected decoder stable");
    expect(settle(true,false,-1,120,1142,1)==Action::Correct,"second correction after drift");
    expect(settle(true,false,-1,120,1262,2)==Action::Fail,"no third correction");
    expect(settle(false,false,-1,350,876,0)==Action::Fail,"pause deadline");
    expect(correction(true,700,1346,1)==Action::Correct,"bounded retry after missing image");
    expect(correction(true,700,2046,2)==Action::Fail,"retry exhausted");
    expect(settle(true,true,60,60,2600,0)==Action::Fail,"total deadline not extended");
    expect(correction(true,1,2600,1)==Action::Fail,"correction respects total deadline");
    expect(settle(true,true,60,60,-1,0)==Action::Fail,"invalid clock");
    expect(settle(true,true,60,60,2599,2)==Action::Ready,"valid late stabilization");
    for(int i=0;i<5;++i){
        const auto stage=static_cast<Stage>(i);
        expect(canCapture(false,stage),"scrub acquisition unchanged");
        for(int mask=0;mask<4;++mask)
            expect(canPause(mask&1,stage,9,(mask&2)?9:10)==(i==1&&mask==3),"queued pause lifecycle matrix");
    }
    std::mt19937 rng(20261201u);
    for(int i=0;i<50000;++i){
        const bool paused=rng()%2,frameExact=rng()%2;
        const auto age=std::int64_t(rng()%3002)-1;
        const auto stageAge=std::int64_t(rng()%802)-1;
        const auto quiet=std::int64_t(rng()%102)-1;
        const int attempts=int(rng()%5)-1;
        const auto a=settle(paused,frameExact,quiet,stageAge,age,attempts);
        const auto b=correction(paused,stageAge,age,attempts);
        expect(a!=Action::Ready || (paused&&frameExact&&quiet>=60&&age>=0&&age<2600&&stageAge>=0),"ready requires exact paused quiet evidence");
        expect(a!=Action::Correct || (paused&&!frameExact&&stageAge>=120&&attempts>=0&&attempts<2&&age>=0&&age<2600),"settle correction bounded");
        expect(b!=Action::Correct || (paused&&stageAge>=700&&attempts>=0&&attempts<2&&age>=0&&age<2600),"correction retry bounded");
        expect(b!=Action::Ready,"correction cannot authorize promotion");
        expect((age>=0&&age<2600&&stageAge>=0)||(a==Action::Fail&&b==Action::Fail),"invalid/expired clock fails closed");
    }
    std::cout<<"PASS "<<checks<<" standby policy checks\n";
}
