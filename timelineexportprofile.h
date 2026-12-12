#ifndef WFS_TIMELINE_EXPORT_PROFILE_H
#define WFS_TIMELINE_EXPORT_PROFILE_H
#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>

namespace WfsExportProfile {
using Ns=std::uint64_t;
inline constexpr Ns NsPerMs=1000000;
inline constexpr std::size_t HistogramLimit=128;
enum class Stage:std::size_t {
    Render,Frame,EncoderStart,DecoderStart,Input,DecoderRead,DecoderConnect,
    DecoderWait,DecoderCopy,DecoderFinish,Bands,PcmRead,Fft,LinesActivity,
    Compose,EffectState,Canvas,Video,Bokeh,Rain,Particles,Exposure,Glow,
    SpectrumState,Bars,Lines,Circular,Filled,Dancing,OtherSpectrum,PainterEnd,
    EncoderSend,EncoderWrite,EncoderWait,EncoderDrain,Verify,
    CanvasStorage,CanvasCopy,CanvasFill,PainterBegin,CanvasAnalysis,
    CanvasCopyContiguous,CanvasCopyRows,CanvasCopyFitted,Count
};
inline constexpr std::array<const char*,std::size_t(Stage::Count)> Names={
    "render","frame","encoder-start","decoder-start","frame-input","decoder-read",
    "decoder-connect-wait","decoder-read-wait","decoder-socket-read","decoder-finish",
    "requested-bands","mixed-pcm-read","fft","lines-activity","compose","effect-state",
    "canvas-setup","video-draw","bokeh","rain","particles","exposure","edge-glow",
    "spectrum-state","spectrum-bars","spectrum-lines","spectrum-circular","spectrum-filled",
    "spectrum-dancing","spectrum-other","painter-end","encoder-send","encoder-write",
    "encoder-pipe-wait","encoder-drain","output-verify",
    "canvas-storage","canvas-copy","canvas-fill","painter-begin-setup","canvas-format-analysis",
    "canvas-copy-contiguous","canvas-copy-rows","canvas-copy-fitted"
};
inline Stage spectrumStage(int mode){
    switch(mode){case 0:return Stage::Bars;case 1:return Stage::Lines;case 2:return Stage::Circular;
    case 3:return Stage::Filled;case 4:return Stage::Dancing;default:return Stage::OtherSpectrum;}
}
struct Stats {
    Ns calls=0,total=0,self=0,max=0;
    std::array<Ns,HistogramLimit+1> histogram{};
    void add(Ns elapsed,Ns children){
        ++calls;total+=elapsed;self+=elapsed-std::min(elapsed,children);
        max=std::max(max,elapsed);++histogram[std::min<Ns>(elapsed/NsPerMs,HistogramLimit)];
    }
    // Inclusive call duration: upper end of a 1ms bucket; 129 means >=128ms.
    // No interpolation or fabricated precision in the overflow bucket.
    int p95UpperMs()const{
        if(!calls)return -1;
        const Ns rank=calls-calls/20;Ns seen=0;
        for(std::size_t i=0;i<histogram.size();++i){seen+=histogram[i];if(seen>=rank)return int(i+1);}
        return int(HistogramLimit+1);
    }
};
inline Ns steadyNs(){return Ns(std::chrono::duration_cast<std::chrono::nanoseconds>(
    std::chrono::steady_clock::now().time_since_epoch()).count());}
class Scope;
// One recorder per export worker, no locks, per-frame vectors or log I/O.
class Recorder {
public:
    using Clock=Ns(*)();
    explicit Recorder(Clock clock=steadyNs):clock_(clock){}
    Recorder(const Recorder&)=delete;Recorder& operator=(const Recorder&)=delete;
    const Stats &at(Stage s)const{return stats_[std::size_t(s)];}
    Ns selfTotal()const{Ns sum=0;for(const auto &s:stats_)sum+=s.self;return sum;}
private:
    friend class Scope;
    Clock clock_;
    Scope *active_=nullptr;
    std::array<Stats,std::size_t(Stage::Count)> stats_{};
};
class Scope {
public:
    Scope(Recorder *recorder,Stage stage):r_(recorder),stage_(stage){
        if(r_){parent_=r_->active_;start_=r_->clock_();r_->active_=this;}
    }
    Scope(const Scope&)=delete;Scope& operator=(const Scope&)=delete;
    ~Scope(){finish();}
    // Finish explicitly only after nested scopes have ended. Normal scope
    // destruction also records timings on exception/cancellation unwinding.
    void finish(){
        if(!r_)return;
        const auto end=r_->clock_();const Ns elapsed=end>=start_?end-start_:0;
        r_->stats_[std::size_t(stage_)].add(elapsed,children_);
        if(parent_)parent_->children_+=elapsed;
        r_->active_=parent_;r_=nullptr;
    }
private:
    Recorder *r_;Stage stage_;Scope *parent_=nullptr;Ns start_=0,children_=0;
};
template<class F> decltype(auto) timed(Recorder *recorder,Stage stage,F &&fn){
    Scope scope(recorder,stage);return fn();
}
} // namespace WfsExportProfile
#endif
