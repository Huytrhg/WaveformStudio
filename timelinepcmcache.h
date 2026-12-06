#ifndef WFS_TIMELINE_PCM_CACHE_H
#define WFS_TIMELINE_PCM_CACHE_H
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <list>
#include <map>
#include <string>
#include <utility>
namespace WfsPcmCache {
using Time=std::int64_t;
constexpr Time MiB=1024*1024, BytesPerFrame=4, BlockFrames=48000;
constexpr Time BlockBytes=BlockFrames*BytesPerFrame;
constexpr std::size_t BlockLimit=64;
constexpr Time PerSourceLimit=2*1024*MiB, DiskLimit=4*1024*MiB;
constexpr Time FreeReserve=512*MiB, StagingMargin=MiB;
// FFmpeg's -fs limit is approximate. Leave room for the final PCM packet;
// reject any decoded file larger than the published budget.
inline Time decodeBudget(Time used,Time available){
    if(used<0||used>=DiskLimit||available<=FreeReserve+StagingMargin)return 0;
    const Time n=std::min({PerSourceLimit,DiskLimit-used,available-FreeReserve-StagingMargin});
    return n-n%BytesPerFrame;
}
struct Stats {
    std::uint64_t requests=0,requestedBytes=0,requestFailures=0;
    std::uint64_t blockHits=0,blockMisses=0,readFailures=0,loadedBytes=0,evictions=0;
    Time residentBytes=0,peakResidentBytes=0;
};
// Each instance is confined to its owning thread. Immutable PCM sources
// have unique IDs for their lifetime.
// Fixed aligned blocks permit separate readers of the same source (playback,
// FFT, activity or repeated clips) to reuse different positions concurrently.
class Blocks {
    using Key=std::pair<std::uint64_t,Time>;
    struct Block { Key key; std::string bytes; };
    using List=std::list<Block>;
    List lru_;
    std::map<Key,List::iterator> index_;
    Stats stats_;
    const std::size_t limit_;
public:
    explicit Blocks(std::size_t limit=BlockLimit):limit_(std::clamp<std::size_t>(limit,1,BlockLimit)){}
    std::size_t limit()const{return limit_;}
    Blocks(const Blocks &)=delete;
    Blocks &operator=(const Blocks &)=delete;
    const Stats &stats()const{return stats_;}
    std::size_t size()const{return lru_.size();}
    void clear(){index_.clear();lru_.clear();stats_={};}
    // Loader(id, firstFrame, destination, byteCount) must fill the complete
    // block or return false. Failed blocks are never published. A failed
    // request may have written part of dest; the caller must discard it.
    template<class Loader>
    bool read(std::uint64_t id,Time sourceFrames,Time start,Time count,char *dest,Loader &&load){
        ++stats_.requests;
        if(sourceFrames<0||start<0||start>sourceFrames||count<0||count>sourceFrames-start||
           std::uint64_t(count)>std::numeric_limits<std::size_t>::max()/BytesPerFrame||(!dest&&count)){
            ++stats_.requestFailures;return false;
        }
        stats_.requestedBytes+=std::uint64_t(count)*BytesPerFrame;
        for(Time done=0;done<count;){
            const Time at=start+done,first=at-at%BlockFrames;
            const Time length=std::min(BlockFrames,sourceFrames-first);
            const auto bytes=std::size_t(length*BytesPerFrame);
            const Key key{id,first};
            auto found=index_.find(key);
            if(found==index_.end()){
                ++stats_.blockMisses;
                std::string data(bytes,'\0');
                if(!load(id,first,data.data(),bytes)){
                    ++stats_.readFailures;++stats_.requestFailures;return false;
                }
                stats_.loadedBytes+=bytes;
                if(lru_.size()>=limit_){
                    stats_.residentBytes-=Time(lru_.back().bytes.size());
                    index_.erase(lru_.back().key);lru_.pop_back();++stats_.evictions;
                }
                lru_.push_front({key,std::move(data)});
                found=index_.emplace(key,lru_.begin()).first;
                stats_.residentBytes+=Time(bytes);
                stats_.peakResidentBytes=std::max(stats_.peakResidentBytes,stats_.residentBytes);
            }else{
                ++stats_.blockHits;
                lru_.splice(lru_.begin(),lru_,found->second);
            }
            const auto &data=found->second->bytes;
            if(data.size()!=bytes){++stats_.requestFailures;return false;}
            const Time take=std::min(count-done,length-(at-first));
            std::memcpy(dest+std::size_t(done)*BytesPerFrame,data.data()+std::size_t((at-first)*BytesPerFrame),std::size_t(take*BytesPerFrame));
            done+=take;
        }
        return true;
    }
};
}
#endif
