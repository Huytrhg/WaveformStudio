#include "../../timelineclockcompensation.h"
#include <cstdlib>
#include <iostream>
#include <random>
using namespace WfsClockCompensation;
static unsigned checks=0;
static void expect(bool ok,const char *message){
    ++checks;if(!ok){std::cerr<<"FAIL: "<<message<<'\n';std::exit(1);}
}
static Evidence sample(Time offset,Time lead,Time source){return {true,offset,lead,source,source*1000};}
int main(){
    // Real pre-fix log: run 1, after second promotion, timeline 34717ms,
    // source 23556ms, processed 34490000us, frame [23590233,23623600).
    const auto logged=evidence(true,388,34490000,34717,23556,23590233,23623600);
    expect(logged.valid && logged.offsetUs==161000 && logged.leadUs==93400,"reported post-cut offset");
    const auto first=evidence(true,388,15650000,15947,3903,3970633,4004000);
    expect(first.valid && first.offsetUs==91000 && first.leadUs==-10000,"reported coarse player position not necessarily video lag");
    expect(!evidence(false,388,34490000,34717,23556,23590233,23623600).valid,"unhealthy clock");
    expect(!evidence(true,0,-1,0,0,0,33333).valid,"missing audio");
    expect(!evidence(true,0,0,0,0,-1,-1).valid,"unknown frame");
    expect(!evidence(true,0,300000,0,0,0,33333).valid,"outside correction envelope");
    expect(!evidence(true,0,0,0,0,100001,133334).valid,"implausible frame");
    expect(!evidence(true,0,0,0,0,0,100001).valid,"long frame ambiguous");
    expect(!evidence(true,WfsAVClock::maxTime,0,0,0,0,33333).valid,"overflow rejected");
    Pulse p;p.arm();
    expect(!p.due(499)&&p.due(500),"warmup");
    expect(p.observe(500,10000,sample(120000,80000,1000))==Action::Wait,"first evidence");
    expect(p.observe(699,10000,sample(120000,80000,1199))==Action::Wait,"sample throttle");
    expect(p.observe(700,10000,sample(120000,80000,1200))==Action::Wait,"second evidence");
    expect(p.observe(900,10000,sample(120000,80000,1400))==Action::Start && p.boosting(),"third evidence starts one pulse");
    expect(p.observe(1100,10000,sample(32000,1000,1610))==Action::Wait,"one low sample insufficient");
    expect(p.observe(1300,10000,sample(31000,0,1820))==Action::Stop && !p.active(),"two low samples restore");
    expect(p.observe(1500,10000,sample(200000,160000,2020))==Action::Wait,"cannot restart completed pulse");
    auto start=[&]{p.arm();p.observe(500,10000,sample(150000,100000,1000));p.observe(700,10000,sample(150000,100000,1200));return p.observe(900,10000,sample(150000,100000,1400));};
    expect(start()==Action::Start,"restart only by arm");
    expect(p.expired(4900,10000)&&!p.expired(4899,10000),"four second limit");
    expect(p.observe(1100,10000,sample(-1000,-30000,1610))==Action::Stop,"negative raw offset stops");
    expect(start()==Action::Start,"new promotion");
    expect(p.observe(1100,10000,{})==Action::Stop,"lost clock stops");
    expect(start()==Action::Start,"new promotion");
    expect(p.observe(1100,500,sample(120000,80000,1610))==Action::Stop,"restore before cut");
    expect(start()==Action::Start,"new promotion");
    expect(p.observe(1100,10000,sample(120000,80000,1400))==Action::Stop,"no source progress");
    p.arm();expect(p.observe(500,1499,sample(120000,80000,1000))==Action::Stop,"short segment");
    p.arm();expect(p.expired(3000,10000)&&!p.expired(2999,10000),"watch deadline");
    p.arm();for(int age=500;age<=1100;age+=200)expect(p.observe(age,10000,sample(90000,1000,age))==Action::Wait,"coarse clock alone cannot trigger");
    p.cancel();expect(!p.active()&&!p.boosting(),"explicit cancellation");
    std::mt19937 rng(20261201u);
    for(int i=0;i<50000;++i){
        const Time t=rng()%1000000,src=rng()%1000000;
        const Time offset=Time(rng()%600001)-300000;
        const Time ahead=Time(rng()%200001)-100000;
        const Time startUs=src*1000+ahead,endUs=startUs+33333;
        const auto e=evidence(true,0,t*1000+offset,t,src,startUs,endUs);
        if(e.valid){expect(e.offsetUs==offset && e.leadUs==offset-std::max<Time>(0,endUs-src*1000),"conservative lead matrix");}
        else expect(true,"invalid sample allowed");
        const auto c=sample(offset,offset-33333,1000);
        p.arm();p.observe(500,10000,c);p.observe(700,10000,sample(offset,offset-33333,1200));
        const auto a=p.observe(900,10000,sample(offset,offset-33333,1400));
        expect((a==Action::Start)==(offset>=startOffsetUs&&offset-33333>=startLeadUs),"start threshold matrix");
        expect(!p.boosting() || p.expired(4900,10000),"bounded boost matrix");
    }
    std::cout<<"PASS "<<checks<<" boundary compensation checks\n";
}
