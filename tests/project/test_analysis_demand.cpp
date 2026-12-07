#include "timelinespectrumstate.h"
#include "spectrumlinesresponse.h"
#include <cstdlib>
#include <iostream>
#include <random>
using namespace WfsTimelineSpectrum;
static unsigned checks=0;
static void check(bool ok,const char *why){++checks;if(!ok){std::cerr<<"FAIL "<<checks<<" "<<why<<'\n';std::exit(1);}}
static Bands signal(Time at){Bands a{};for(std::size_t i=0;i<a.size();++i)a[i]=float((at*7+i*13)%1009)/1008;return a;}
static bool same(const State &a,const State &b){return a.bands==b.bands&&a.peaks==b.peaks&&a.holdUntil==b.holdUntil&&a.time==b.time;}
int main(){
    // Model the old eager export sampler and the new demand-only sampler.
    // Both use exactly the same state and raw cache; only provider calls differ.
    for(int fps:{24,25,30,50,60}){
        Bank old,newBank;std::uint64_t eager=0,lazy=0;
        const auto eagerRead=[&](Time at){++eager;return signal(at);};
        const auto lazyRead=[&](Time at){++lazy;return signal(at);};
        for(Time frame=0;frame<fps*20;++frame){
            const Time pos=frame*1000/fps;
            if(pos<17)continue;
            const auto current=eagerRead(pos);
            const auto before=[&](Time at){return at==pos?current:eagerRead(at);};
            const auto settings=[](Time at){return Response{int((at/500)%5),int(at%101),int((at/13)%101)};};
            check(same(old.evaluate(1,17,pos,before,settings),newBank.evaluate(1,17,pos,lazyRead,settings)),"animated state parity");
            if(pos>=537){
                check(same(old.evaluate(2,537,pos,before,settings),newBank.evaluate(2,537,pos,lazyRead,settings)),"overlap parity");
            }
            const auto grid=sampleTime(sampleIndex(pos));
            check(old.rawAt(grid,before)==newBank.rawAt(grid,lazyRead),"Lines raw presence parity");
            check(newBank.rawSize()<=RawLimit,"bounded cache");
        }
        const auto &p=newBank.rawProfile();check(p.requests==p.hits+p.misses&&p.misses==lazy,"demand accounting");
        check(p.misses==p.evictions+newBank.rawSize(),"cache occupancy accounting");
        check(lazy<=eager,"no extra FFT reads");
        std::cout<<fps<<" fps mixed sample schedule: eager "<<eager<<", demand "<<lazy<<'\n';
    }
    Bank bank;std::uint64_t calls=0;
    const auto read=[&](Time at){++calls;return signal(at);};
    // Static effects have no raw requests. No call to the provider is needed.
    for(int i=0;i<300;++i)bank.retain({});
    check(calls==0&&bank.rawSize()==0,"static bypass");
    for(Time t=0;t<300;++t)check(bank.rawAt(t,read)==signal(t),"capacity fill");
    check(bank.rawProfile().evictions==44&&bank.rawSize()==256,"same timestamp eviction");
    const auto epoch=bank.rawEpoch();bank.reset();
    check(bank.rawEpoch()==epoch+1&&bank.rawProfile().requests==0&&bank.rawSize()==0,"reset generation");
    check(bank.rawAt(1,[](Time){return Bands{};})==Bands{},"new audio data after reset");
    std::mt19937 rng(42);
    for(int i=0;i<500;++i){
        const Time start=17,pos=start+rng()%600000;Bank a,b;
        const auto current=signal(pos);const auto before=[&](Time at){return at==pos?current:signal(at);};
        const auto settings=[](Time){return Response{0,80,50};};
        check(same(a.evaluate(1,start,pos,before,settings),b.evaluate(1,start,pos,signal,settings)),"cold seek parity");
        check(b.rawProfile().misses<=151,"bounded history");
    }
    std::cout<<"PASS "<<checks<<" demand/state checks\n";
}
