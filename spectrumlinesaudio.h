#ifndef WFS_SPECTRUM_LINES_AUDIO_H
#define WFS_SPECTRUM_LINES_AUDIO_H
#include "spectrumlinespolicy.h"
#include <complex>
#include <cstdint>
#include <map>
#include <list>
#include <optional>

namespace WfsLines {
using Time=std::int64_t;
inline constexpr int fftSize=2048,usableBins=768;
using Frequencies=std::array<double,usableBins>;
struct FftTables {
    std::array<double,fftSize> window{};
    std::array<int,fftSize> reverse{};
    std::array<std::complex<double>,fftSize> weights{};
    FftTables(){
        for(int i=0;i<fftSize;++i){
            window[i]=0.5-0.5*std::cos(2*pi*i/(fftSize-1));
            int rev=0;for(int bits=i,k=fftSize;k>1;k>>=1,bits>>=1)rev=(rev<<1)|(bits&1);
            reverse[i]=rev;
        }
        for(int n=2;n<=fftSize;n*=2)for(int j=0;j<n/2;++j)weights[n/2+j]=std::polar(1.0,-2*pi*j/n);
    }
};
// Unsmoothed byte-domain amplitudes; only the first 768 bins can ever
// contribute to L. Compute the full 2048-point transform in double.
template<class Mono> Frequencies frequencies(Mono &&sample)
{
    static const FftTables tables;
    std::array<std::complex<double>,fftSize> v{};
    for(int i=0;i<fftSize;++i)v[tables.reverse[i]]=finiteClamp(sample(i),-1.0,1.0,0.0)*tables.window[i];
    for(int n=2;n<=fftSize;n*=2)for(int i=0;i<fftSize;i+=n)for(int j=0;j<n/2;++j){
        const auto a=v[i+j],b=v[i+j+n/2]*tables.weights[n/2+j];v[i+j]=a+b;v[i+j+n/2]=a-b;
    }
    Frequencies f{};
    for(int i=0;i<usableBins;++i){
        const double db=20*std::log10(std::abs(v[i])/1024.0*6.0+1e-8);
        f[i]=255.0*std::clamp((db+100.0)/70.0,0.0,1.0);
    }
    return f;
}
inline Frequencies fromStereo16(const unsigned char *pcm,std::size_t bytes)
{
    const auto read=[](const unsigned char *p){const int v=int(p[0])+(int(p[1])<<8);return v>=32768?v-65536:v;};
    return frequencies([&](int i){return pcm && std::size_t(i)*4+4<=bytes?(read(pcm+i*4)+read(pcm+i*4+2))/65536.0:0.0;});
}
inline constexpr Time sampleRate=30,historySteps=150;
inline Time sampleIndex(Time ms){return ms<0?0:((ms+1)*sampleRate-1)/1000;}
inline Time sampleTime(Time i){return i*1000/sampleRate;}
// Fixed 30Hz response grid, independent of export FPS and paint order.
// Reconstruct from zero at clip start or the last 151 ticks. Omitted
// IIR contribution < 255*0.82^151; deterministic bounded random seeks.
// Missing audio is distinct from present but silent PCM. The owner clears
// raw samples on media/region changes and on newly completed PCM caches.
class LevelBank {
public:
    LevelBank()=default;
    LevelBank(const LevelBank &)=delete;
    LevelBank &operator=(const LevelBank &)=delete;
    void reset(){raw_.clear();recent_.clear();}
    std::size_t cachedSamples()const{return raw_.size();}
    template<class Sample> double levelAt(Time start,Time position,int count,Sample &&sample)
    {
        if(start<0||position<start||position>1000000000000LL)return noAudioLevel;
        count=std::clamp(count,minPoints,maxPoints);
        const auto current=sampleIndex(position),first=sampleIndex(start);
        const auto at=std::max(start,sampleTime(current));
        if(!rawAt(at,sample))return noAudioLevel;
        std::array<double,maxPoints> smooth{};
        for(Time i=std::max(first,current-historySteps);i<=current;++i){
            const auto &raw=rawAt(std::max(start,sampleTime(i)),sample);
            for(int k=0;k<count;++k)smooth[k]=0.82*smooth[k]+0.18*(raw?(*raw)[k*usableBins/count]:0.0);
        }
        double total=0;for(int k=0;k<count;++k)total+=std::round(smooth[k]);
        return total/(255.0*count);
    }
private:
    template<class Sample> const std::optional<Frequencies> &rawAt(Time at,Sample &sample)
    {
        auto it=raw_.find(at);
        if(it!=raw_.end()){
            recent_.splice(recent_.begin(),recent_,it->second.order);
            return it->second.value;
        }
        // LRU rather than chronological eviction: repeated backward seeks
        // must not keep recomputing an entire old FFT history.
        auto value=sample(at);
        if(raw_.size()>=256){raw_.erase(recent_.back());recent_.pop_back();}
        recent_.push_front(at);
        return raw_.emplace(at,Entry{std::move(value),recent_.begin()}).first->second.value;
    }
    struct Entry {std::optional<Frequencies> value;std::list<Time>::iterator order;};
    std::list<Time> recent_;
    std::map<Time,Entry> raw_;
};
} // namespace WfsLines
#endif
