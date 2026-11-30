#include "timelinespectrumstate.h"
#include <cstdlib>
#include <iostream>
#include <cmath>
#include <vector>
using namespace WfsTimelineSpectrum;
int checks=0;
void check(bool ok){++checks;if(!ok){std::cerr<<"FAILED check "<<checks<<'\n';std::exit(1);}}
Bands flat(float v){Bands a{};a.fill(v);return a;}
int main(){
    for(Time i=0;i<10000;++i){check(sampleIndex(sampleTime(i))==i);if(i)check(sampleIndex(sampleTime(i)-1)==i-1);}
    auto bars=[](Time){return Response{0,80};};
    auto particles=[](Time){return Response{4,80};};
    auto raw=[](Time t){Bands b{};for(std::size_t i=0;i<b.size();++i)b[i]=float((t/37+int(i)*13)%101)/100;return b;};
    // Non-grid clip start. Independent reference and output/preview schedules.
    constexpr Time start=17,end=8000;
    Bank reference;
    std::vector<State> expected;
    for(Time i=sampleIndex(start);i<=sampleIndex(end);++i)
        expected.push_back(reference.evaluate(1,start,std::max(start,sampleTime(i)),raw,bars));
    for(int fps:{24,25,30,50,60}){
        Bank consumer;
        for(Time frame=0;frame*1000/fps<=end;++frame){
            const Time t=frame*1000/fps;if(t<start)continue;
            const auto state=consumer.evaluate(1,start,t,raw,bars);
            const auto &ref=expected[std::size_t(sampleIndex(t)-sampleIndex(start))];
            check(state.bands==ref.bands);check(state.peaks==ref.peaks);check(state.time==ref.time);
        }
    }
    Bank preview;for(Time t=start;t<=end;t+=17+(t%13)){
        const auto state=preview.evaluate(1,start,t,raw,bars);
        const auto &ref=expected[std::size_t(sampleIndex(t)-sampleIndex(start))];
        check(state.bands==ref.bands);check(state.peaks==ref.peaks);
    }
    // Cold seeks are bounded warm-ups, not exact full-history replays.
    for(auto settings:{Response{0,80},Response{1,0},Response{4,80}}){
        const auto mode=[&](Time){return settings;};Bank seq,seek;
        for(Time i=0;i<=600;++i)seq.evaluate(1,0,sampleTime(i),raw,mode);
        const auto a=seq.evaluate(1,0,20000,raw,mode),b=seek.evaluate(1,0,20000,raw,mode);
        for(std::size_t i=0;i<a.bands.size();++i)check(std::abs(a.bands[i]-b.bands[i])<0.00001f);
    }
    int calls=0;auto count=[&](Time t){++calls;return raw(t);};Bank bank;
    const auto p=bank.evaluate(5,0,50000,count,bars);check(calls==151);const auto q=bank.evaluate(5,0,50000,count,bars);check(p.bands==q.bands&&p.peaks==q.peaks&&calls==151);
    bank.evaluate(6,0,50000,count,particles);check(calls==151);check(bank.evaluate(6,0,50000,count,particles).bands!=p.bands);
    bank.retain({6});bank.evaluate(5,50000,50000,count,bars);check(bank.evaluate(5,50000,50000,count,bars).bands==raw(50000));
    bank.reset();calls=0;bank.evaluate(5,17,17,count,bars);check(calls==1);check(bank.evaluate(5,17,17,count,bars).bands==raw(17));
    bank.evaluate(5,17,1000,count,bars);const auto backward=bank.evaluate(5,17,17,count,bars);check(backward.bands==raw(17));
    bank.reset();bank.rawAt(0,[](Time){return flat(1);});bank.reset();check(bank.rawAt(0,[](Time){return flat(0);})==flat(0));
    bank.reset();calls=0;for(Time t=0;t<300;++t)bank.rawAt(t,count);check(calls==300);bank.rawAt(0,count);check(calls==301);
    State hold;hold.advance(flat(1),0,{0,80});hold.advance(flat(0),264,{0,80});check(hold.peaks[0]==1);hold.advance(flat(0),364,{0,80});check(std::abs(hold.peaks[0]-0.976f)<1e-5f);
    State bar,particle;bar.advance(flat(0),0,{0,80});particle.advance(flat(0),0,{4,80});bar.advance(flat(1),33,{0,80});particle.advance(flat(1),33,{4,80});check(bar.bands[0]>particle.bands[0]);
    State line;line.advance(flat(1),0,{1,100});line.advance(flat(0),33,{1,100});check(line.bands[0]==0);
    std::cout<<"PASS: "<<checks<<" Spectrum state checks\n";
}
