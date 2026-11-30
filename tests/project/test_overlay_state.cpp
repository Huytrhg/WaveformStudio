#include "timelineoverlaystate.h"
#include <cstdlib>
#include <iostream>
#include <vector>
using namespace WfsTimelineOverlay;
int checks=0;
void check(bool ok){++checks;if(!ok){std::cerr<<"FAIL "<<checks<<'\n';std::exit(1);}}
Bands flat(float v){Bands b{};b.fill(v);return b;}
int main(){
    check(energyOf(flat(0))==0);check(energyOf(flat(1))==1);
    check(std::abs(energyOf(flat(0.25f))-0.6)<1e-12);
    check(energyOf(flat(-1))==0);check(level(0.5,50)==0.625);
    const auto raw=[](Time at){Bands b{};for(std::size_t i=0;i<b.size();++i)b[i]=float((at/37+i*13)%101)/160;return b;};
    constexpr Time start=17,end=8000;
    for(int k=0;k<int(Kind::Count);++k){
        const auto kind=static_cast<Kind>(k);
        const auto settings=[](Time at){return Settings{int((at/97)%101),int((at/131)%101)};};
        Bank reference;std::vector<double> expected;
        for(Time i=sampleIndex(start);i<=sampleIndex(end);++i){
            const auto v=reference.evaluate(1,kind,start,std::max(start,sampleTime(i)),raw,settings);
            check(std::isfinite(v)&&v>=0&&v<=1);expected.push_back(v);
        }
        for(int fps:{24,25,30,50,60}){
            Bank bank;int calls=0;const auto sample=[&](Time t){++calls;return raw(t);};
            for(Time i=0;i*1000/fps<=end;++i){const Time t=i*1000/fps;if(t<start)continue;
                const double v=bank.evaluate(1,kind,start,t,sample,settings);
                check(v==expected[std::size_t(sampleIndex(t)-sampleIndex(start))]);
                const auto before=calls;check(bank.evaluate(1,kind,start,t,sample,settings)==v&&calls==before);
            }
            check(calls==int(expected.size()));
        }
        Bank irregular;for(Time t=start;t<=end;t+=17+t%13){
            check(irregular.evaluate(1,kind,start,t,raw,settings)==expected[std::size_t(sampleIndex(t)-sampleIndex(start))]);
        }
        Bank cold;int calls=0;const auto count=[&](Time t){++calls;return raw(t);};
        const double v=cold.evaluate(1,kind,start,60000,count,settings);check(calls==151);check(v>=0&&v<=1);
        cold.reset();calls=0;cold.evaluate(1,kind,start,start,count,settings);check(calls==1);
        const double first=cold.evaluate(1,kind,start,start,count,settings);check(calls==1);
        cold.evaluate(1,kind,start,1000,count,settings);check(cold.evaluate(1,kind,start,start,count,settings)==first);
        cold.retain({});calls=0;check(cold.evaluate(1,kind,start,start,count,settings)==first&&calls==1);
        State silent;silent.advance(kind,0,0,{});check(silent.value==0);
        for(Time i=1;i<200;++i){silent.advance(kind,1,sampleTime(i),{});check(silent.value>=0&&silent.value<=1);}
        const auto before=silent;silent.advance(kind,0,before.time,{});check(silent.value==before.value);
        for(Time i=200;i<500;++i)silent.advance(kind,0,sampleTime(i),{});
        check(silent.value<0.0001);
    }
    // Different overlay clips share raw cache, but not response histories.
    WfsTimelineSpectrum::Bank fft;Bank bank;int reads=0;
    auto sample=[&](Time at){return fft.rawAt(at,[&](Time t){++reads;return raw(t);});};
    auto slow=[](Time){return Settings{100,60};};auto fast=[](Time){return Settings{0,60};};
    const double a=bank.evaluate(1,Kind::Pulse,0,1000,sample,slow);
    const int count=reads;const double b=bank.evaluate(2,Kind::Pulse,0,1000,sample,fast);
    check(a!=b);check(reads==count);check(bank.evaluate(1,Kind::Pulse,0,1000,sample,slow)==a);
    const auto &s=fft.evaluate(3,0,1000,sample,[](Time){return WfsTimelineSpectrum::Response{};});
    check(s.time==1000);check(reads==count);
    // Clip-local clocks and background invalidation are independent of wall time.
    Frame x,y;x.set(Kind::Bokeh,1,1000,1200,0.3);y=x;
    check(x==y);check(x.at(Kind::Bokeh).seconds()==0.2);check(x.sameBackground(y));
    y.set(Kind::Bokeh,1,1000,1205,0.3);check(!(x==y));check(x.grid==y.grid);check(x.sameState(y));check(!x.sameBackground(y));
    y=x;y.set(Kind::Glow,2,1000,1200,0.5);check(x.sameBackground(y));check(!x.sameState(y));
    y=x;y.set(Kind::Zoom,3,1100,1200,0.4);check(y.at(Kind::Zoom).localMs==0);check(!x.sameBackground(y));
    y=x;y.set(Kind::Bokeh,4,1200,1200,0.3);check(y.at(Kind::Bokeh).localMs==0);check(!x.sameState(y));
    std::cout<<"PASS "<<checks<<" overlay state checks\n";
}
