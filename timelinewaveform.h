#ifndef WFS_TIMELINE_WAVEFORM_H
#define WFS_TIMELINE_WAVEFORM_H
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <utility>
#include <vector>
namespace WfsWaveform {
using Frame=std::int64_t;
using Peak=std::uint16_t;
constexpr Frame FramesPerMs=48, BytesPerFrame=4, BinMs=5, BinFrames=BinMs*FramesPerMs;
constexpr Frame MaxMs=12LL*60*60*1000;
constexpr Peak FullScale=32768;
constexpr std::size_t Fanout=4;
struct Range {Frame begin=0,end=0;};
struct Result {bool valid=false;Peak peak=0;};
// Partition the complete clip into raster columns, including rounded/minimum
// width clips. Use source frames, not project positions or rounded ms bins.
// Floor/ceil conservatively include samples crossing a fractional boundary.
inline Range columnRange(Frame sourceMs,Frame durationMs,Frame width,Frame column){
    if(sourceMs<0||sourceMs>MaxMs||durationMs<=0||durationMs>MaxMs||
       width<=0||width>std::numeric_limits<int>::max()||column<0||column>=width)return {};
    const Frame duration=durationMs*FramesPerMs, source=sourceMs*FramesPerMs;
    return {source+duration*column/width,source+(duration*(column+1)+width-1)/width};
}
class Builder;
class Envelope {
    friend class Builder;
    Frame frames_=0;
    std::vector<std::vector<Peak>> levels_;
public:
    Frame frames()const{return frames_;}
    std::size_t bins()const{return levels_.empty()?0:levels_.front().size();}
    std::size_t levels()const{return levels_.size();}
    std::uint64_t payloadBytes()const{
        std::uint64_t bytes=0;for(const auto &level:levels_)bytes+=level.size()*sizeof(Peak);return bytes;
    }
    // Exact maximum of all base bins intersecting the half-open frame range.
    // At each level peel unaligned edges, then use coarser complete groups.
    // No PCM reads and no allocations in the query path.
    Result query(Range range,std::uint64_t *visited=nullptr)const{
        range.begin=std::max<Frame>(0,range.begin);range.end=std::min(frames_,range.end);
        if(range.begin>=range.end||levels_.empty())return {};
        auto lo=std::size_t(range.begin/BinFrames);
        auto hi=std::size_t((range.end+BinFrames-1)/BinFrames);
        Peak peak=0;
        for(const auto &level:levels_){
            auto take=[&](std::size_t i){peak=std::max(peak,level[i]);if(visited)++*visited;};
            while(lo<hi&&lo%Fanout)take(lo++);
            while(lo<hi&&hi%Fanout)take(--hi);
            if(lo==hi)break;
            lo/=Fanout;hi/=Fanout;
        }
        return {true,peak};
    }
};
using Ptr=std::shared_ptr<const Envelope>;
// Single pass over signed stereo Int16 little-endian PCM; integer magnitude
// preserves the asymmetric -32768 endpoint without overflow or float work.
class Builder {
    Frame expected_=0,frames_=0;
    std::vector<Peak> base_;
    Frame remaining_=BinFrames;
    Peak peak_=0;
    bool finished_=false;
    static Peak magnitude(const unsigned char *p){
        const unsigned v=unsigned(p[0])|(unsigned(p[1])<<8);
        return Peak(v>=32768?65536-v:v);
    }
public:
    explicit Builder(Frame frames):expected_(frames>0&&frames<=MaxMs*FramesPerMs?frames:0){
        base_.reserve(std::size_t((expected_+BinFrames-1)/BinFrames));
    }
    bool append(const unsigned char *data,std::size_t bytes){
        if(finished_||!expected_||bytes%BytesPerFrame||(!data&&bytes)||
           bytes/BytesPerFrame>std::uint64_t(expected_-frames_))return false;
        frames_+=Frame(bytes/BytesPerFrame);
        for(std::size_t i=0;i<bytes;i+=BytesPerFrame){
            peak_=std::max(peak_,std::max(magnitude(data+i),magnitude(data+i+2)));
            if(--remaining_==0){base_.push_back(peak_);peak_=0;remaining_=BinFrames;}
        }
        return true;
    }
    Frame frames()const{return frames_;}
    Ptr finish(){
        if(finished_||!expected_||frames_!=expected_)return {};
        finished_=true;
        if(remaining_!=BinFrames)base_.push_back(peak_);
        auto result=std::make_shared<Envelope>();result->frames_=frames_;
        result->levels_.push_back(std::move(base_));
        while(result->levels_.back().size()>1){
            const auto &prev=result->levels_.back();std::vector<Peak> next;
            next.reserve((prev.size()+Fanout-1)/Fanout);
            for(std::size_t i=0;i<prev.size();i+=Fanout){
                Peak p=0;for(std::size_t j=i;j<std::min(i+Fanout,prev.size());++j)p=std::max(p,prev[j]);
                next.push_back(p);
            }
            result->levels_.push_back(std::move(next));
        }
        return result;
    }
};
}
#endif
