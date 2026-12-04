#include "../../timelineproxybudgetpolicy.h"
#include <cstdlib>
#include <iostream>
#include <limits>
#include <random>
#include "../../timelineproxypolicy.h"
using namespace WfsProxyBudget;
static unsigned checks=0;
static void expect(bool ok,const char *why){
    ++checks;if(!ok){std::cerr<<"FAIL: "<<why<<'\n';std::exit(1);}
}
int main(){
    expect(classify(false,true,false,false,false,true,false)==Stop::Complete,"normal completion");
    expect(classify(false,true,false,false,false,true,true)==Stop::SizeLimit,"clean exit over cap");
    expect(classify(false,true,false,false,true,false,true)==Stop::SizeLimit,"killed solely for measured cap");
    expect(classify(false,true,false,false,true,false,false)==Stop::ProcessFailed,"no measured overshoot");
    expect(classify(false,true,false,false,false,false,true)==Stop::ProcessFailed,"nonzero exit alone cannot justify retry");
    expect(classify(false,true,true,false,true,false,true)==Stop::OutputRejected,"bad evidence wins over budget");
    expect(classify(false,true,false,true,true,false,true)==Stop::Timeout,"timeout wins over budget");
    expect(classify(true,true,true,true,true,false,true)==Stop::Cancelled,"cancellation wins");
    expect(classify(false,false,false,false,false,false,false)==Stop::StartFailed,"launch failed");
    expect(remaining(0)==600000 && remaining(599999)==1,"shared encode deadline");
    expect(!remaining(-1)&&!remaining(600000)&&!remaining(std::numeric_limits<Time>::max()),"no extension or overflow");
    expect(nextQuality(5,Stop::SizeLimit,23766,true,false)==9,"first adaptive step");
    expect(nextQuality(9,Stop::SizeLimit,40000,true,false)==15,"second adaptive step");
    expect(nextQuality(15,Stop::SizeLimit,40000,true,false)==20,"third adaptive step");
    expect(!nextQuality(20,Stop::SizeLimit,40000,true,false),"maximum four attempts");
    expect(!nextQuality(6,Stop::SizeLimit,100,true,false),"invalid quality");
    expect(!nextQuality(5,Stop::SizeLimit,600000,true,false),"no budget remaining");
    expect(!nextQuality(5,Stop::SizeLimit,100,false,false),"source replaced");
    expect(!nextQuality(5,Stop::SizeLimit,100,true,true),"cancel during retry");
    for(auto stop:{Stop::Complete,Stop::Cancelled,Stop::StartFailed,Stop::Timeout,Stop::OutputRejected,Stop::ProcessFailed})
        for(int q:{5,9,15,20})
            expect(!nextQuality(q,stop,100,true,false),"non-budget failures never retry");
    for(unsigned mask=0;mask<128;++mask){
        const bool c=mask&1,s=mask&2,r=mask&4,t=mask&8,k=mask&16,p=mask&32,b=mask&64;
        const auto actual=classify(c,s,r,t,k,p,b);
        const auto expected=c?Stop::Cancelled:!s?Stop::StartFailed:r?Stop::OutputRejected:t?Stop::Timeout:b&&(k||p)?Stop::SizeLimit:p?Stop::Complete:Stop::ProcessFailed;
        expect(actual==expected,"stop precedence matrix");
    }
    std::mt19937 rng(20261202u);
    for(int i=0;i<50000;++i){
        const Time age=Time(rng()%700001)-100;
        const int q=1+int(rng()%31);
        const auto stop=static_cast<Stop>(rng()%7);
        const bool same=rng()%2,cancel=rng()%2;
        const int next=nextQuality(q,stop,age,same,cancel);
        expect(next==0 || (stop==Stop::SizeLimit && same && !cancel && age>=0 && age<600000 && ((q==5&&next==9)||(q==9&&next==15)||(q==15&&next==20))),"bounded retry matrix");
        expect(remaining(age)==(age>=0&&age<600000?600000-age:0),"shared deadline matrix");
    }
    // Measured 4.2b.3 working set, including the exact index overhead.
    const Bytes packBytes[]={470814783,43458682,33918496,99196094,209848313,
                             279830469,66097052,322594625,423238499};
    const Bytes frameCounts[]={56561,928,1972,2639,3732,3906,1597,9508,8045};
    constexpr Bytes reserve=WfsProxy::sourceBytes+16+Bytes(WfsProxy::maxFrames)*32+
                            WfsProxy::maxFrameBytes;
    constexpr Bytes margin=64LL*1024*1024;
    std::vector<DiskEntry> active;
    for(std::size_t i=0;i<9;++i)
        active.push_back({packBytes[i]+16+32*frameCounts[i],true});
    auto p=planReserve(active,WfsProxy::diskBytes,reserve,expandedDiskBytes,margin);
    expect(p.total==1948997013LL+9*16+32*88888,"measured working set with indexes");
    expect(p.admission==Admission::DiskBudget && p.victims.empty() && p.reclaimBytes==0,
           "2GiB cannot admit another build; never sacrifice a project pack");
    p=planReserve(active,expandedDiskBytes,reserve,expandedDiskBytes,margin);
    expect(p.admission==Admission::Granted && p.victims.empty(),"4GiB opt-in admits measured set");
    p=planReserve(active,expandedDiskBytes,reserve,0,margin);
    expect(p.admission==Admission::FreeSpace && p.victims.empty(),"4GiB not a physical-space override");
    p=planReserve({{40,true},{20,false},{30,false}},100,40,100,0);
    expect(p.admission==Admission::Granted && p.victims==std::vector<std::size_t>{1,2} &&
           p.reclaimBytes==50,"oldest eligible entries only, skip oldest protected");
    p=planReserve({{40,true},{20,false},{30,false}},100,20,0,30);
    expect(p.admission==Admission::Granted && p.victims==std::vector<std::size_t>{1,2},
           "physical space can require more reclaim than logical budget");
    p=planReserve({{40,true},{20,false},{30,false}},100,20,0,31);
    expect(p.admission==Admission::FreeSpace && p.victims.empty() && p.reclaimBytes==0,
           "insufficient free space never returns a partial victim list");
    p=planReserve({{61,true},{100,false}},100,40,1000,0);
    expect(p.admission==Admission::DiskBudget && p.victims.empty(),"protected bytes exceed retained limit");
    p=planReserve({{40,true},{10,false},{50,false}},100,10,100,0);
    expect(p.admission==Admission::Granted && p.victims==std::vector<std::size_t>{1},
           "stop immediately when sufficient bytes reclaimed");
    expect(planReserve({},100,100,100,0).admission==Admission::Granted,"exact boundary");
    expect(planReserve({},100,101,1000,0).admission==Admission::DiskBudget,"reserve exceeds budget");
    expect(planReserve({{-1,false}},100,10,100,0).admission==Admission::Invalid,"negative inventory");
    const Bytes max=(std::numeric_limits<Bytes>::max)();
    expect(planReserve({{max,true},{1,false}},max,1,max,0).admission==Admission::Invalid,"inventory overflow");
    expect(planReserve({},max,max,max,1).admission==Admission::Invalid,"reserve plus margin overflow");
    expect(planReserve({},100,1,-1,0).admission==Admission::Invalid,"unknown physical free space");
    expect(planReserve({},100,1,100,-1).admission==Admission::Invalid,"invalid margin");
    // Randomized independent feasibility and oldest-first prefix oracle.
    for(int trial=0;trial<20000;++trial){
        std::vector<DiskEntry> entries;
        Bytes total=0,pinned=0;
        const unsigned count=rng()%20;
        for(unsigned j=0;j<count;++j){
            const Bytes bytes=rng()%101;
            const bool protect=rng()%2;
            entries.push_back({bytes,protect});total+=bytes;if(protect)pinned+=bytes;
        }
        const Bytes budget=1+rng()%1001,required=1+rng()%201,
                    free=rng()%501,headroom=rng()%101;
        const auto actual=planReserve(entries,budget,required,free,headroom);
        const bool logical=required<=budget && pinned<=budget-required;
        const bool physical=free+total-pinned>=required+headroom;
        const auto expected=!logical?Admission::DiskBudget:!physical?Admission::FreeSpace:Admission::Granted;
        expect(actual.admission==expected,"admission feasibility");
        expect(actual.total==total && actual.protectedBytes==pinned,"exact byte accounting");
        if(expected!=Admission::Granted){
            expect(actual.victims.empty() && actual.reclaimBytes==0,"denied plan is nondestructive");
            continue;
        }
        Bytes reclaimed=0;std::vector<std::size_t> victims;
        for(std::size_t i=0;i<entries.size() &&
            (total-reclaimed+required>budget || free+reclaimed<required+headroom);++i){
            if(entries[i].protectedSource || entries[i].bytes==0)continue;
            victims.push_back(i);reclaimed+=entries[i].bytes;
        }
        expect(actual.victims==victims && actual.reclaimBytes==reclaimed,"minimal oldest-first eligible prefix");
        expect(total-reclaimed+required<=budget && free+reclaimed>=required+headroom,"admitted plan satisfies both limits");
    }
    std::cout<<"PASS "<<checks<<" proxy budget policy checks\n";
}
