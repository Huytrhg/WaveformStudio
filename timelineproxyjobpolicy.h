#ifndef WFS_TIMELINE_PROXY_JOB_POLICY_H
#define WFS_TIMELINE_PROXY_JOB_POLICY_H

#include <cstdint>
#include <limits>

namespace WfsProxyJobs {
using Time=std::int64_t;
inline constexpr Time idleDelayMs=750,pollMs=250,validateMs=2000;
enum class State { Missing, OutsideQueue, Ready, Preparing, Cancelling, Unavailable, Queued };
inline State state(bool valid,bool wanted,bool ready,bool working,bool cancelled,bool failed)
{
    if(!valid)return State::Missing;
    if(!wanted)return State::OutsideQueue;
    if(ready)return State::Ready;
    if(working)return cancelled?State::Cancelling:State::Preparing;
    return failed?State::Unavailable:State::Queued;
}
inline bool mayStart(bool busy,bool dirty,Time idleMs)
{
    return !busy && !dirty && idleMs>=idleDelayMs;
}
inline bool mayPublish(bool cancelled,bool wanted)
{
    return !cancelled && wanted;
}
// Lightweight readiness check, not a substitute for the exact index and
// JPEG validation already performed by the worker and frame reader.
inline bool residentFiles(bool sameSource,bool regularPack,bool regularIndex,
                          Time bytes,Time actualBytes,Time entries,Time indexBytes)
{
    return sameSource && regularPack && regularIndex && bytes>0 && bytes==actualBytes &&
        entries>0 && entries<=(std::numeric_limits<Time>::max()-16)/32 &&
        indexBytes==16+32*entries;
}
} // namespace WfsProxyJobs
#endif
