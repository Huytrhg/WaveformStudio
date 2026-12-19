#ifndef WFS_LAB_BOUNDED_SEND_H
#define WFS_LAB_BOUNDED_SEND_H
#include <algorithm>
#include <cstdint>
#include <stdexcept>

namespace WfsTransportLab {
// TEST ONLY: one outstanding chunk, and no borrowed bytes after send returns.
// Port::check throws on cancellation/child/socket failure; nowMs is monotonic.
using Count=std::int64_t;
inline constexpr Count QueueLimit=1024*1024;
struct Stats {Count bytes=0,writes=0,waits=0,peak=0,frames=0;};
template<class Port> void sendBounded(Port &port,const char *data,Count size,Count idleMs,Stats &stats){
    if(!data||size<=0||idleMs<=0)throw std::runtime_error("invalid send");
    const auto pending=[&]{
        const Count q=port.queued();
        if(q<0||q>QueueLimit)throw std::runtime_error("queue limit");
        stats.peak=std::max(stats.peak,q);return q;
    };
    port.check();
    if(pending()!=0)throw std::runtime_error("unexpected pending bytes");
    Count offset=0;
    while(offset<size){
        port.check();
        const Count request=std::min(QueueLimit,size-offset);
        const Count n=port.write(data+offset,request);
        if(n<=0||n>request)throw std::runtime_error("invalid write progress");
        offset+=n;stats.bytes+=n;++stats.writes;
        Count before=pending(),last=port.nowMs();
        while(before>0){
            port.check();
            const Count elapsed=port.nowMs()-last;
            if(elapsed>=idleMs)throw std::runtime_error("send idle timeout");
            port.wait(int(std::min<Count>(50,idleMs-elapsed)));++stats.waits;
            port.check();
            const Count after=pending();
            if(after>before)throw std::runtime_error("queue grew while draining");
            if(after<before)last=port.nowMs();
            before=after;
        }
        port.check();
    }
    ++stats.frames;
}
} // namespace WfsTransportLab
#endif
