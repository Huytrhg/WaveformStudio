#ifndef WFS_TIMELINE_OVERLAY_STATE_H
#define WFS_TIMELINE_OVERLAY_STATE_H
#include "timelinespectrumstate.h"
#include <array>
#include <map>
#include <set>
#include <cmath>
namespace WfsTimelineOverlay {
using WfsTimelineSpectrum::Time;
using WfsTimelineSpectrum::Bands;
using WfsTimelineSpectrum::sampleIndex;
using WfsTimelineSpectrum::sampleTime;
constexpr Time HistorySteps=WfsTimelineSpectrum::HistorySteps;
enum class Kind { Zoom,Shake,Pulse,Glow,Bokeh,Rain,Particles,Count };
struct Settings {int smoothing=70,sensitivity=60;};
inline double unit(double v){return std::clamp(v,0.0,1.0);}
inline double energyOf(const Bands &bands){
    double sum=0;for(float v:bands){const double x=unit(v);sum+=x*x;}
    return unit(std::sqrt(sum/bands.size())*2.4);
}
inline double response(double rate,double steps){return 1-std::pow(1-unit(rate),steps);}
inline double level(double energy,int sensitivity){
    return unit(energy*(0.25+std::clamp(sensitivity,0,100)/50.0));
}
struct State {
    Time time=-1;
    double baseline=0,previous=0,pulse=0,value=0;
    void advance(Kind kind,double raw,Time at,Settings settings){
        if(time>=at)return;
        const double seconds=time<0?1.0/WfsTimelineSpectrum::Rate:double(at-time)/1000.0;
        const double smooth=std::clamp(settings.smoothing,0,100)/100.0;
        const double energy=unit(raw);
        if(kind==Kind::Zoom || kind==Kind::Shake){
            baseline+=(energy-baseline)*response(energy>baseline?0.035:0.012,seconds*20);
            const double onset=std::max(0.0,energy-previous);previous=energy;
            const double target=unit(std::max(0.0,energy-baseline)*2.4+onset*2.0);
            const bool shake=kind==Kind::Shake;
            const double rate=target>value?(shake?0.85-smooth*0.25:0.70-smooth*0.27):
                (shake?0.42-smooth*0.31:0.26-smooth*0.20);
            value+=(target-value)*response(rate,seconds*20);
        }else if(kind==Kind::Bokeh){
            // Bokeh has its own broad-energy input, independent of Exposure.
            pulse+=(energy-pulse)*response(1-0.70*0.90,seconds*20);
            const double target=level(pulse,settings.sensitivity);
            const double rate=target>value?0.42-smooth*0.32:0.18-smooth*0.14;
            value+=(target-value)*response(rate,seconds*30);
        }else{
            value+=(energy-value)*response(1-smooth*0.90,seconds*20);
        }
        time=at;
    }
};
struct Value {
    std::uint64_t id=0;
    Time localMs=0;
    double energy=0;
    bool operator==(const Value &other)const{
        return id==other.id && localMs==other.localMs && energy==other.energy;
    }
    bool sameState(const Value &other)const{return id==other.id && energy==other.energy;}
    double seconds()const{return localMs/1000.0;}
};
struct Frame {
    std::array<Value,static_cast<std::size_t>(Kind::Count)> values{};
    Time grid=-1;
    Value &at(Kind k){return values[static_cast<std::size_t>(k)];}
    const Value &at(Kind k)const{return values[static_cast<std::size_t>(k)];}
    bool operator==(const Frame &other)const{return grid==other.grid && values==other.values;}
    bool sameState(const Frame &other)const{
        for(std::size_t i=0;i<values.size();++i)if(!values[i].sameState(other.values[i]))return false;
        return true;
    }
    bool sameBackground(const Frame &other)const{
        for(std::size_t i=0;i<values.size();++i)
            if(i!=static_cast<std::size_t>(Kind::Glow) && !(values[i]==other.values[i]))return false;
        return true;
    }
    void set(Kind kind,std::uint64_t id,Time start,Time pos,double energy){
        grid=sampleIndex(pos);
        at(kind)={id,(kind==Kind::Zoom || kind==Kind::Pulse)?0:std::max<Time>(0,pos-start),energy};
    }
};
// Per-clip state only. The caller provides the existing shared raw FFT cache;
// no second raw cache or new timer. A cold seek is a bounded approximation.
class Bank {
public:
    void reset(){states_.clear();}
    void retain(const std::set<std::uint64_t> &active){
        for(auto it=states_.begin();it!=states_.end();)
            if(!active.count(it->first))it=states_.erase(it);else ++it;
    }
    template<class Sample,class Properties> double evaluate(std::uint64_t id,Kind kind,Time start,Time pos,
                                                            Sample &&sample,Properties &&properties){
        const Time current=sampleIndex(pos),first=sampleIndex(start);
        auto &entry=states_[id];
        if(entry.start!=start || entry.kind!=kind || entry.index>current || current-entry.index>HistorySteps){
            entry=Entry{};entry.start=start;entry.kind=kind;
        }
        const Time from=entry.index<0?std::max(first,current-HistorySteps):entry.index+1;
        for(Time index=from;index<=current;++index){
            const Time at=std::max(start,sampleTime(index));
            entry.state.advance(kind,energyOf(sample(at)),at,properties(at));
            entry.index=index;
        }
        return entry.state.value;
    }
private:
    struct Entry{Time start=-1,index=-1;Kind kind=Kind::Count;State state;};
    std::map<std::uint64_t,Entry> states_;
};
}
#endif
