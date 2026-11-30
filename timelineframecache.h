#ifndef WFS_TIMELINE_FRAME_CACHE_H
#define WFS_TIMELINE_FRAME_CACHE_H

#include <cstddef>
#include <cstdint>
#include <limits>
#include <list>
#include <string>
#include <utility>

namespace WfsFrameCache {
inline constexpr std::size_t maxImageBytes=128u*1024u*1024u;
inline constexpr std::size_t maxImages=240;
inline constexpr int scrubDelayMs=45;

struct Source {
    std::string path;
    std::int64_t size=0, modifiedMs=0;
    bool valid() const { return !path.empty() && size>0; }
    bool operator==(const Source &other) const {
        return path==other.path && size==other.size && modifiedMs==other.modifiedMs;
    }
};

// Only explicit, known half-open PTS intervals qualify for a cache hit.
// Never infer a missing end, use the nearest frame, or widen paused Seek.
inline bool covers(std::int64_t targetMs,std::int64_t startUs,std::int64_t endUs) {
    if(targetMs<0 || targetMs>std::numeric_limits<std::int64_t>::max()/1000 ||
       startUs<0 || endUs<=startUs)return false;
    const auto targetUs=targetMs*1000;
    return startUs<=targetUs && targetUs<endUs;
}

enum class SeekAction { Keep, Defer, DispatchPending, Dispatch };
inline SeekAction seekAction(bool coalesce,bool sameTarget,bool alreadyRequested,
                             bool pending,bool interruptMovingWait) {
    if(sameTarget && !interruptMovingWait){
        if(pending)return coalesce?SeekAction::Keep:SeekAction::DispatchPending;
        if(alreadyRequested)return SeekAction::Keep;
    }
    return coalesce?SeekAction::Defer:SeekAction::Dispatch;
}

// Small LRU of already converted source images. Payloads are immutable
// shared values (QImage in the UI); no decoder objects or composed effects.
// Byte budget counts image payloads, not the rest of the Preview pipeline.
template<class Image> class Cache {
public:
    struct Hit { Image image{}; std::int64_t startUs=-1,endUs=-1; };
    explicit Cache(std::size_t byteLimit=maxImageBytes,std::size_t countLimit=maxImages)
        : byteLimit_(byteLimit),countLimit_(countLimit) {}
    bool insert(const Source &source,std::int64_t startUs,std::int64_t endUs,
                const Image &image,std::size_t bytes) {
        if(!source.valid() || startUs<0 || endUs<=startUs || !bytes ||
           bytes>byteLimit_ || !countLimit_)return false;
        for(auto it=entries_.begin();it!=entries_.end();++it){
            if(it->source==source && it->startUs==startUs){
                used_-=it->bytes;entries_.erase(it);break;
            }
        }
        while(!entries_.empty() && (entries_.size()>=countLimit_ || used_>byteLimit_-bytes)){
            used_-=entries_.back().bytes;entries_.pop_back();
        }
        entries_.push_front({source,startUs,endUs,image,bytes});used_+=bytes;
        return true;
    }
    bool find(const Source &source,std::int64_t targetMs,Hit &hit) {
        hit=Hit{};
        if(!source.valid())return false;
        auto best=entries_.end();
        for(auto it=entries_.begin();it!=entries_.end();++it){
            if(it->source==source && covers(targetMs,it->startUs,it->endUs) &&
               (best==entries_.end() || it->startUs>best->startUs))best=it;
        }
        if(best==entries_.end())return false;
        hit={best->image,best->startUs,best->endUs};
        entries_.splice(entries_.begin(),entries_,best);
        return true;
    }
    void clear(){entries_.clear();used_=0;}
    std::size_t bytes() const {return used_;}
    std::size_t size() const {return entries_.size();}
private:
    struct Entry {Source source;std::int64_t startUs,endUs;Image image;std::size_t bytes;};
    std::list<Entry> entries_;
    std::size_t used_=0,byteLimit_,countLimit_;
};
} // namespace WfsFrameCache
#endif
