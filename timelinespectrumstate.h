#ifndef WFS_TIMELINE_SPECTRUM_STATE_H
#define WFS_TIMELINE_SPECTRUM_STATE_H
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <set>
namespace WfsTimelineSpectrum {
using Time=std::int64_t;
using Bands=std::array<float,64>;
constexpr Time Rate=30,HistorySteps=150;
constexpr Time HoldMs=264;
constexpr double PeakDecayPerSecond=0.24;
inline Time sampleIndex(Time ms){return ms<0?0:((ms+1)*Rate-1)/1000;}
inline Time sampleTime(Time index){return index*1000/Rate;}
// Scale elapsed response time, not raw FFT amplitude or render height.
// 50 preserves the accepted response exactly; 0 is half-speed, 100 double.
inline double responseSpeed(int sensitivity){
    const int value=std::clamp(sensitivity,0,100);
    return value<=50?0.5+double(value)/100.0:1.0+double(value-50)/50.0;
}
struct Response {int mode=0,release=80,sensitivity=50;};
struct State {
    Bands bands{},peaks{};
    std::array<Time,64> holdUntil{};
    Time time=-1;
    void advance(const Bands &raw,Time at,Response settings){
        if(time<0){bands=peaks=raw;holdUntil.fill(at+HoldMs);time=at;return;}
        if(at<=time)return;
        const double steps=double(at-time)*Rate/1000.0*responseSpeed(settings.sensitivity);
        const double attack=settings.mode==4?0.34:0.52;
        const double release=settings.mode==4?0.22:(settings.mode==1?
            0.08+0.92*std::clamp(settings.release,0,100)/100.0:0.32);
        const double up=1-std::pow(1-attack,steps),down=1-std::pow(1-release,steps);
        for(std::size_t i=0;i<bands.size();++i){
            const float delta=raw[i]-bands[i];
            bands[i]+=float(delta*(delta>0?up:down));
            if(raw[i]>=peaks[i]){peaks[i]=raw[i];holdUntil[i]=at+HoldMs;}
            else if(at>holdUntil[i]){
                const Time decay=at-std::max(time,holdUntil[i]);
                peaks[i]=std::max(bands[i],peaks[i]-float(PeakDecayPerSecond*decay/1000.0));
            }
        }
        time=at;
    }
};
// One bank per Timeline consumer. Raw samples are shared between layers, but
// response/peak history is owned by clip ID. No unbounded project-size cache.
inline constexpr std::size_t RawLimit=256;
struct RawProfile {std::uint64_t requests=0,hits=0,misses=0,evictions=0;};
class Bank {
public:
    // A position-only seek must reconstruct response/hold history, but raw
    // bands depend only on the immutable mixed PCM and exact sample time.
    void resetResponses(){states_.clear();++responseResets_;}
    void reset(){states_.clear();raw_.clear();profile_={};responseResets_=0;++epoch_;}
    std::uint64_t responseResets()const{return responseResets_;}
    const RawProfile &rawProfile()const{return profile_;}
    std::uint64_t rawEpoch()const{return epoch_;}
    std::size_t rawSize()const{return raw_.size();}
    void retain(const std::set<std::uint64_t> &active){
        for(auto it=states_.begin();it!=states_.end();)
            if(!active.count(it->first))it=states_.erase(it);else ++it;
    }
    template<class Sample> Bands rawAt(Time at,Sample &&sample){
        ++profile_.requests;
        const auto found=raw_.find(at);
        if(found!=raw_.end()){
            ++profile_.hits;found->second.lastUse=profile_.requests;return found->second.values;
        }
        const Bands values=sample(at);++profile_.misses;
        raw_.emplace(at,RawEntry{values,profile_.requests});
        // Timestamp eviction thrashes on a backward seek into an older
        // interval. Use bounded LRU; at most 257 entries are examined only
        // on insertion at capacity. Keep value semantics and no second map.
        if(raw_.size()>RawLimit){
            const auto oldest=std::min_element(raw_.begin(),raw_.end(),[](const auto &a,const auto &b){
                return a.second.lastUse<b.second.lastUse;
            });
            raw_.erase(oldest);++profile_.evictions;
        }
        return values;
    }
    template<class Sample,class Settings> const State &evaluate(std::uint64_t id,Time start,Time position,
                                                                Sample &&sample,Settings &&settings){
        const Time current=sampleIndex(position),first=sampleIndex(start);
        auto &entry=states_[id];
        if(entry.start!=start || entry.index>current || current-entry.index>HistorySteps){
            entry=Entry{};entry.start=start;
        }
        const Time from=entry.index<0?std::max(first,current-HistorySteps):entry.index+1;
        for(Time index=from;index<=current;++index){
            const Time at=std::max(start,sampleTime(index));
            entry.state.advance(rawAt(at,sample),at,settings(at));
            entry.index=index;
        }
        return entry.state;
    }
private:
    struct Entry {Time start=-1,index=-1;State state;};
    std::map<std::uint64_t,Entry> states_;
    struct RawEntry {Bands values;std::uint64_t lastUse=0;};
    std::map<Time,RawEntry> raw_;
    RawProfile profile_;
    std::uint64_t epoch_=0,responseResets_=0;
};
}
#endif
