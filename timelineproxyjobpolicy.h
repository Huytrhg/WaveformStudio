#ifndef WFS_TIMELINE_PROXY_JOB_POLICY_H
#define WFS_TIMELINE_PROXY_JOB_POLICY_H

#include <cstdint>
#include <limits>

namespace WfsProxyJobs {
using Time=std::int64_t;
inline constexpr Time idleDelayMs=750,pollMs=250,validateMs=2000;
enum class State { Missing, OutsideQueue, Ready, Preparing, Cancelling, Unavailable, Queued };
// Diagnostic classification of the existing busy predicate. This must not
// grant new permission to prepare proxies during foreground work.
struct Blockers {
    bool timelineExport=false,sourceExport=false,windowProcess=false,sourceAnalysis=false;
    bool timelineRunning=false,playerPlaying=false,timelineWaiting=false,seekTimer=false;
    bool sourceSeeking=false,gesture=false,mediaImport=false,audioCache=false,modal=false;
};
inline const char *busyReason(const Blockers &b)
{
    if(b.timelineExport)return "timeline-export";
    if(b.sourceExport)return "source-export";
    if(b.mediaImport)return "media-import";
    if(b.timelineRunning)return "timeline-playback";
    if(b.playerPlaying)return "player-playing";
    if(b.timelineWaiting)return "timeline-frame-wait";
    if(b.seekTimer)return "timeline-seek";
    if(b.sourceSeeking)return "source-seek";
    if(b.gesture)return "timeline-gesture";
    if(b.sourceAnalysis)return "source-analysis";
    if(b.audioCache)return "audio-cache";
    if(b.windowProcess)return "foreground-process";
    if(b.modal)return "modal-dialog";
    return nullptr;
}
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
// Delays measure continuous idle, not wall time since cancellation.
// Saturate at the fourth foreground interruption. Lifecycle resets
// and sources leaving the bounded desired queue do not accumulate debt.
inline constexpr unsigned maxInterruptions=4;
inline unsigned nextInterruptions(unsigned count)
{
    return count>=maxInterruptions?maxInterruptions:count+1;
}
inline Time retryIdleMs(unsigned interruptions)
{
    return interruptions==0?idleDelayMs:interruptions==1?3000:
           interruptions==2?6000:interruptions==3?12000:15000;
}
inline bool mayRetry(bool allowStart,Time idleMs,unsigned interruptions)
{
    return allowStart && idleMs>=retryIdleMs(interruptions);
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
