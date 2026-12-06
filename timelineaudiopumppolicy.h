#ifndef WFS_TIMELINE_AUDIO_PUMP_POLICY_H
#define WFS_TIMELINE_AUDIO_PUMP_POLICY_H
#include <algorithm>
#include <cstdint>
namespace WfsAudioPump {
using Count=std::int64_t;
constexpr Count BytesPerFrame=4, FramesPerMs=48;
constexpr Count ChunkBytes=20*FramesPerMs*BytesPerFrame;
constexpr Count BufferBytes=300*FramesPerMs*BytesPerFrame;
constexpr Count TargetBytes=240*FramesPerMs*BytesPerFrame;
constexpr int IntervalMs=10, MaxWrites=16;
constexpr Count align(Count n){return n>0?n-n%BytesPerFrame:0;}
struct Plan { Count queued=0,target=0,generate=0,write=0; };
// Capacity and free space are the actual values reported by the sink.
// Generate whole PCM frames only. A short write retains its exact byte tail.
inline Plan plan(Count capacity,Count free,Count pending){
    Plan p;
    if(capacity<=0||free<0||free>capacity||pending<0||pending>ChunkBytes)return p;
    p.queued=capacity-free;p.target=align(std::min(capacity,TargetBytes));
    const Count room=std::max<Count>(0,std::min(free,p.target-p.queued));
    if(pending){p.write=std::min(room,pending);return p;}
    // For a backend that returns a small buffer, refill before it is empty.
    const Count chunk=align(std::min(ChunkBytes,std::max(BytesPerFrame,p.target/2)));
    if(chunk>0&&room>=chunk)p.generate=p.write=chunk;
    return p;
}
// The ledger tracks application bytes, not hardware/acoustic playback.
struct Ledger {
    Count generated=0,accepted=0;
    bool add(Count n){
        if(n<=0||n>ChunkBytes||n%BytesPerFrame||generated!=accepted)return false;
        generated+=n;return true;
    }
    bool accept(Count offered,Count n){
        if(offered<0||offered>generated-accepted||n<0||n>offered)return false;
        accepted+=n;return true;
    }
    Count pending()const{return generated-accepted;}
};
struct Intervals {
    Count calls=0,gaps=0,totalUs=0,maxUs=0,over40ms=0,over100ms=0,over200ms=0,last=-1;
    void newEpoch(){last=-1;}
    void observe(Count now){
        if(now<0)return;
        ++calls;
        if(last>=0&&now>=last){
            const auto gap=now-last;++gaps;totalUs+=gap;maxUs=std::max(maxUs,gap);
            over40ms+=gap>40000;over100ms+=gap>100000;over200ms+=gap>200000;
        }
        last=now;
    }
};
enum class State { Unknown, Active, Idle, Other };
// Initial Idle before the first Active is startup, not starvation.
// Polling and stateChanged use the same transition tracker.
struct IdleMonitor {
    Count changes=0,entries=0,totalUs=0,maxUs=0;
    State last=State::Unknown;
    bool activeSeen=false;
    Count since=-1;
    void observe(State state,Count now){
        if(now<0||state==last)return;
        if(since>=0){const auto d=std::max<Count>(0,now-since);totalUs+=d;maxUs=std::max(maxUs,d);since=-1;}
        ++changes;last=state;
        if(state==State::Active)activeSeen=true;
        if(state==State::Idle&&activeSeen){++entries;since=now;}
    }
    Count duration(Count now)const{return totalUs+(since>=0?std::max<Count>(0,now-since):0);}
    Count longest(Count now)const{return std::max(maxUs,since>=0?std::max<Count>(0,now-since):0);}
    void endEpoch(Count now){observe(State::Unknown,now);activeSeen=false;last=State::Unknown;since=-1;}
};
}
#endif
