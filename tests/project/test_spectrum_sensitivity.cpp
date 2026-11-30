#include "timelinespectrumstate.h"
#include <cstdlib>
#include <iostream>
#include <vector>
using namespace WfsTimelineSpectrum;
int checks=0;
void check(bool ok){++checks;if(!ok){std::cerr<<"FAILED check "<<checks<<'\n';std::exit(1);}}
Bands flat(float v){Bands a{};a.fill(v);return a;}
// Original a506d35 response without the new time multiplier.
void legacyAdvance(State &s,const Bands &raw,Time at,Response settings){
    if(s.time<0){s.bands=s.peaks=raw;s.holdUntil.fill(at+HoldMs);s.time=at;return;}
    if(at<=s.time)return;
    const double steps=double(at-s.time)*Rate/1000.0;
    const double attack=settings.mode==4?0.34:0.52;
    const double release=settings.mode==4?0.22:(settings.mode==1?
        0.08+0.92*std::clamp(settings.release,0,100)/100.0:0.32);
    const double up=1-std::pow(1-attack,steps),down=1-std::pow(1-release,steps);
    for(std::size_t i=0;i<s.bands.size();++i){
        const float delta=raw[i]-s.bands[i];
        s.bands[i]+=float(delta*(delta>0?up:down));
        if(raw[i]>=s.peaks[i]){s.peaks[i]=raw[i];s.holdUntil[i]=at+HoldMs;}
        else if(at>s.holdUntil[i]){
            const Time decay=at-std::max(s.time,s.holdUntil[i]);
            s.peaks[i]=std::max(s.bands[i],s.peaks[i]-float(PeakDecayPerSecond*decay/1000.0));
        }
    }
    s.time=at;
}
int main(){
    check(responseSpeed(-1)==0.5);check(responseSpeed(0)==0.5);
    check(responseSpeed(50)==1);check(responseSpeed(100)==2);check(responseSpeed(101)==2);
    for(int v=1;v<=100;++v)check(responseSpeed(v)>responseSpeed(v-1));
    const auto raw=[](Time at){Bands values{};for(std::size_t i=0;i<values.size();++i)values[i]=float((at/37+int(i)*13)%101)/100;return values;};
    for(int mode=0;mode<=4;++mode)for(int release:{0,80,100}){
        State neutral,legacy;
        for(Time i=0;i<600;++i){
            const Time at=sampleTime(i);const auto values=raw(at);
            neutral.advance(values,at,{mode,release,50});legacyAdvance(legacy,values,at,{mode,release});
            check(neutral.bands==legacy.bands);check(neutral.peaks==legacy.peaks);
            check(neutral.holdUntil==legacy.holdUntil);check(neutral.time==legacy.time);
        }
        State slow,normal,fast;
        slow.advance(flat(0),0,{mode,release,0});normal.advance(flat(0),0,{mode,release,50});fast.advance(flat(0),0,{mode,release,100});
        slow.advance(flat(0.6f),33,{mode,release,0});normal.advance(flat(0.6f),33,{mode,release,50});fast.advance(flat(0.6f),33,{mode,release,100});
        check(0<slow.bands[0]&&slow.bands[0]<normal.bands[0]&&normal.bands[0]<fast.bands[0]&&fast.bands[0]<0.6f);
        check(slow.holdUntil==fast.holdUntil);check(slow.peaks==fast.peaks);
        for(Time i=2;i<=600;++i){const auto at=sampleTime(i);slow.advance(flat(0.6f),at,{mode,release,0});normal.advance(flat(0.6f),at,{mode,release,50});fast.advance(flat(0.6f),at,{mode,release,100});}
        for(const auto &s:{slow,normal,fast})check(std::abs(s.bands[0]-0.6f)<0.00001f);
        const Time falling=sampleTime(601);
        slow.advance(flat(0.1f),falling,{mode,release,0});normal.advance(flat(0.1f),falling,{mode,release,50});fast.advance(flat(0.1f),falling,{mode,release,100});
        // Instantaneous Lines release remains instantaneous at every setting.
        if(mode==1&&release==100){for(const auto &s:{slow,normal,fast})check(std::abs(s.bands[0]-0.1f)<0.000001f);}
        else check(slow.bands[0]>normal.bands[0]&&normal.bands[0]>fast.bands[0]);
        for(const auto &s:{slow,normal,fast}){check(s.bands[0]>=0.09999f&&s.bands[0]<=0.60001f);check(s.holdUntil==slow.holdUntil);}
        const auto paused=slow;slow.advance(flat(1),falling,{mode,release,100});check(slow.bands==paused.bands&&slow.peaks==paused.peaks);
    }
    // Non-neutral and animated sensitivity preserve cross-FPS parity and sampling count.
    for(int sensitivity:{0,25,50,75,100,-1}){
        auto settings=[&](Time at){return Response{0,80,sensitivity<0?int((at/37)%101):sensitivity};};
        Bank reference;std::vector<State> expected;int calls=0;
        const auto count=[&](Time at){++calls;return raw(at);};
        constexpr Time start=17,end=8000;
        for(Time i=sampleIndex(start);i<=sampleIndex(end);++i)expected.push_back(reference.evaluate(1,start,std::max(start,sampleTime(i)),count,settings));
        const int expectedCalls=calls;
        for(int fps:{24,25,30,50,60}){
            Bank consumer;calls=0;
            for(Time i=0;i*1000/fps<=end;++i){const Time at=i*1000/fps;if(at<start)continue;
                const auto s=consumer.evaluate(1,start,at,count,settings);const auto &ref=expected[std::size_t(sampleIndex(at)-sampleIndex(start))];
                check(s.bands==ref.bands&&s.peaks==ref.peaks&&s.holdUntil==ref.holdUntil);}
            check(calls==expectedCalls);
        }
        Bank preview;calls=0;
        for(Time at=start;at<=end;at+=17+(at%13)){
            const auto s=preview.evaluate(1,start,at,count,settings);const auto &ref=expected[std::size_t(sampleIndex(at)-sampleIndex(start))];
            check(s.bands==ref.bands&&s.peaks==ref.peaks);}
        const auto final=preview.evaluate(1,start,end,count,settings);check(final.bands==expected.back().bands);check(calls==expectedCalls);
    }
    Bank layers;int calls=0;auto onset=[&](Time at){++calls;return flat(at==0?0.0f:0.6f);};
    const auto slow=[](Time){return Response{0,80,0};};const auto fast=[](Time){return Response{0,80,100};};
    const auto a=layers.evaluate(1,0,33,onset,slow);const auto b=layers.evaluate(2,0,33,onset,fast);
    check(a.bands[0]<b.bands[0]);check(calls==2);
    check(layers.evaluate(1,0,33,onset,slow).bands==a.bands);check(calls==2);
    // The slowest release has a bounded cold-seek approximation, not exact full history.
    for(int mode=0;mode<=4;++mode){
        auto settings=[&](Time){return Response{mode,0,0};};Bank seq,seek;
        for(Time i=0;i<=600;++i)seq.evaluate(1,0,sampleTime(i),raw,settings);
        const auto a=seq.evaluate(1,0,20000,raw,settings),b=seek.evaluate(1,0,20000,raw,settings);
        for(std::size_t i=0;i<a.bands.size();++i)check(std::abs(a.bands[i]-b.bands[i])<0.003f);
    }
    std::cout<<"PASS: "<<checks<<" Spectrum sensitivity checks\n";
}
