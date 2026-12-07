#ifndef WFS_SPECTRUM_LINES_RESPONSE_H
#define WFS_SPECTRUM_LINES_RESPONSE_H
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>

namespace WfsLines {
using ActivityTime=std::int64_t;
inline constexpr ActivityTime activityTickMs=20;
inline constexpr int activityHistory=5,activityCacheSize=128;
inline constexpr double activityFloorDb=-50.0,activityFullDb=-12.0;
inline constexpr int activityFrames(int rate){return rate>0?rate/50:0;}
inline double activityUnit(double v){return std::isfinite(v)?std::clamp(v,0.0,1.0):0.0;}
inline double activityFromRms(double rms)
{
    if(!std::isfinite(rms)||rms<=0)return 0;
    const double db=20*std::log10(rms);
    const double u=std::clamp((db-activityFloorDb)/(activityFullDb-activityFloorDb),0.0,1.0);
    return u*u*(3-2*u);
}
inline double activityGain(double level){return (0.35+1.1)*activityUnit(level);}
// Stereo power, not mono amplitude: opposite-phase channels still have
// energy. Divide by the complete window, including padded silent frames.
template<class Sample> double activityFromStereo(int frames,Sample &&sample)
{
    if(frames<=0)return 0;
    double sum=0;
    const auto safe=[](double v){return std::isfinite(v)?std::clamp(v,-1.0,1.0):0.0;};
    for(int i=0;i<frames;++i){
        const auto pair=sample(i);const double l=safe(pair.first),r=safe(pair.second);
        sum+=l*l+r*r;
    }
    return activityFromRms(std::sqrt(sum/(2.0*frames)));
}
inline double activityFromStereo16(const unsigned char *pcm,std::size_t bytes,int frames)
{
    if(!pcm||frames<=0)return 0;
    const auto read=[](const unsigned char *p){const int v=int(p[0])+(int(p[1])<<8);return v>=32768?v-65536:v;};
    const auto count=std::min<std::size_t>(std::size_t(frames),bytes/4);
    // Int16 power is exact integer arithmetic (including -32768). For
    // normal 20ms windows this is the same binary-exact sum as the old
    // normalized double loop. Keep the full requested denominator at EOF.
    std::uint64_t power=0;
    for(std::size_t i=0;i<count;++i){
        const int l=read(pcm+i*4),r=read(pcm+i*4+2);
        power+=std::uint64_t(l*l)+std::uint64_t(r*r);
    }
    return activityFromRms(std::sqrt((double(power)/1073741824.0)/(2.0*frames)));
}
struct ActivityProfile {
    std::uint64_t calls=0,reads=0;
    int lastReads=0;
    double lastLevel=0,lastMs=0,meanMs=0,maxMs=0;
};
// Clip-anchored 50 Hz grid. Short finite release, linearly interpolated
// from previous envelope to current envelope. No stateful attack/release
// across seeks; at most six 20ms PCM windows on a cold request. A missing
// current sample is flat, and readiness/region changes reset the cache.
class ActivityBank {
public:
    void reset(){entries_={};profile_={};}
    const ActivityProfile &profile() const{return profile_;}
    template<class Sample> double levelAt(ActivityTime start,ActivityTime position,Sample &&sample)
    {
        const auto begin=std::chrono::steady_clock::now();
        const auto before=profile_.reads;
        const auto finish=[&](double level){
            auto &p=profile_;++p.calls;p.lastReads=int(p.reads-before);p.lastLevel=level;
            p.lastMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();
            p.meanMs+=(p.lastMs-p.meanMs)/double(p.calls);p.maxMs=std::max(p.maxMs,p.lastMs);
            return level;
        };
        if(start<0||position<start||position>1000000000000LL)return finish(0);
        const auto elapsed=position-start,index=elapsed/activityTickMs;
        std::array<double,activityHistory+1> a{};
        for(int j=0;j<=activityHistory&&j<=index;++j){
            const auto v=raw(start+(index-j)*activityTickMs,sample);
            if(j==0&&!v)return finish(0);
            a[j]=v.value_or(0);
        }
        constexpr std::array<double,activityHistory> weights{1,.65,.4,.18,.06};
        double current=0,previous=0;
        for(int j=0;j<activityHistory;++j){
            current=std::max(current,a[j]*weights[j]);
            previous=std::max(previous,a[j+1]*weights[j]);
        }
        if(index==0)return finish(current);
        const double fraction=double(elapsed%activityTickMs)/activityTickMs;
        return finish(previous+(current-previous)*fraction);
    }
private:
    template<class Sample> std::optional<double> raw(ActivityTime at,Sample &sample)
    {
        // Fixed storage; a collision may cost another short PCM read, but
        // never changes the result or exceeds the six-window bound.
        const auto key=std::uint64_t(at);
        auto &entry=entries_[(key^(key>>7))%activityCacheSize];
        if(entry.at!=at){
            auto v=sample(at);++profile_.reads;
            if(v)v=activityUnit(*v);
            entry={at,v};
        }
        return entry.value;
    }
    struct Entry {ActivityTime at=-1;std::optional<double> value;};
    std::array<Entry,activityCacheSize> entries_{};
    ActivityProfile profile_;
};
} // namespace WfsLines
#endif
