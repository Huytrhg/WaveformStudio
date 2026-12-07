#include "timelinespectrumstate.h"
#include "timelineoverlaystate.h"
#include <cstdlib>
#include <iostream>
#include <random>
#include <vector>
namespace S=WfsTimelineSpectrum;
namespace O=WfsTimelineOverlay;
static unsigned checks=0;
static void check(bool ok,const char *why){++checks;if(!ok){std::cerr<<"FAIL "<<checks<<" "<<why<<'\n';std::exit(1);}}
static bool same(const S::State &a,const S::State &b){
    return a.bands==b.bands&&a.peaks==b.peaks&&a.holdUntil==b.holdUntil&&a.time==b.time;
}
static S::Bands signal(S::Time at,int generation=0){
    S::Bands a{};for(std::size_t i=0;i<a.size();++i)a[i]=float((at*7+i*13+generation*71)%1009)/1008;return a;
}
static void accounting(const S::Bank &b){
    const auto &p=b.rawProfile();
    check(b.rawSize()<=S::RawLimit&&p.requests==p.hits+p.misses&&p.misses==p.evictions+b.rawSize(),"bounded raw accounting");
}
int main(){
    S::Bank old,next;std::uint64_t eager=0,reused=0;
    const auto a=[&](S::Time t){++eager;return signal(t);};
    const auto b=[&](S::Time t){++reused;return signal(t);};
    const auto settings=[](S::Time t){return S::Response{int((t/500)%5),int(t%101),int((t/13)%101)};};
    // Recreate the observed nine history rebuilds using nearby seeks.
    for(int i=0;i<9;++i){
        const S::Time at=100000+i*100;old.reset();next.resetResponses();
        check(same(old.evaluate(1,17,at,a,settings),next.evaluate(1,17,at,b,settings)),"near seek parity");
        accounting(next);
    }
    check(eager==1359&&reused==175,"near seek avoids overlapping windows");
    std::cout<<"Nine nearby seeks: full reset "<<eager<<", retained raw "<<reused<<" provider calls\n";
    const auto e=next.rawEpoch();next.resetResponses();
    check(next.rawEpoch()==e&&next.responseResets()==10&&next.rawSize()>0,"response-only epoch");
    next.reset();check(next.rawEpoch()==e+1&&next.responseResets()==0&&next.rawSize()==0&&next.rawProfile().requests==0,"full reset");
    check(next.rawAt(100000,[](S::Time){return S::Bands{};})==S::Bands{},"changed audio not stale");
    S::Bank lru;std::uint64_t reads=0;
    const auto count=[&](S::Time t){++reads;return signal(t);};
    for(S::Time i=0;i<256;++i)lru.rawAt(i,count);
    lru.rawAt(0,count);lru.rawAt(256,count);
    check(reads==257&&lru.rawAt(0,count)==signal(0)&&reads==257,"recent old key retained");
    lru.rawAt(1,count);check(reads==258,"least recently used evicted");accounting(lru);
    // Start with a full future cache. An earlier 151-window history must
    // populate normally, rather than discard its new earlier timestamps.
    for(S::Time i=100000;i<100256;++i)lru.rawAt(i,count);
    lru.resetResponses();lru.evaluate(1,17,50000,count,settings);
    const auto before=reads;lru.resetResponses();lru.evaluate(1,17,50000,count,settings);
    check(reads==before,"backward seek history reusable");accounting(lru);
    // Multiple Spectrum states plus all seven overlay kinds, animated
    // response settings, non-grid clip starts, repeated backward and far
    // seeks. Compare to a fresh, full-reset reference at every position.
    S::Bank ref,bank;O::Bank refOverlay,overlay;
    std::mt19937 rng(20261207);int generation=0;
    std::uint64_t oldReads=0,newReads=0;
    const auto reference=[&](S::Time t){++oldReads;return signal(t,generation);};
    const auto candidate=[&](S::Time t){++newReads;return signal(t,generation);};
    for(int i=0;i<240;++i){
        if(i%40==0){++generation;bank.reset();}else bank.resetResponses();
        ref.reset();refOverlay.reset();overlay.reset();
        const S::Time at=60000+S::Time((i/12)%4)*300000+S::Time(rng()%3000);
        for(int k=0;k<5;++k){
            const auto response=[&](S::Time t){return S::Response{k,int((t/31+k)%101),int((t/13+k)%101)};};
            check(same(ref.evaluate(k+1,17+k*113,at,reference,response),
                       bank.evaluate(k+1,17+k*113,at,candidate,response)),"layer parity");
        }
        for(int k=0;k<int(O::Kind::Count);++k){
            const auto props=[&](S::Time t){return O::Settings{int((t/71+k)%101),int((t/97+k)%101)};};
            const auto kind=static_cast<O::Kind>(k);
            const auto oldSample=[&](S::Time t){return ref.rawAt(t,reference);};
            const auto newSample=[&](S::Time t){return bank.rawAt(t,candidate);};
            check(refOverlay.evaluate(100+k,kind,531+k*127,at,oldSample,props)==
                  overlay.evaluate(100+k,kind,531+k*127,at,newSample,props),"overlay parity");
        }
        accounting(ref);accounting(bank);
    }
    check(newReads<oldReads,"combined seek reuse");
    bank.reset();overlay.reset();check(bank.rawSize()==0&&bank.rawProfile().requests==0,"project reset");
    std::cout<<"Combined 240 seeks, five Spectrum and seven overlay states: full reset "<<oldReads<<", retained raw "<<newReads<<" provider calls\n";
    std::cout<<"PASS "<<checks<<" integrated analysis checks\n";
}
