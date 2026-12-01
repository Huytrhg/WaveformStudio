#ifndef WFS_TIMELINE_AV_CLOCK_DIAGNOSTICS_H
#define WFS_TIMELINE_AV_CLOCK_DIAGNOSTICS_H

#include <cstdint>
#include <limits>
#include <optional>

// Read-only telemetry. None of these values control playback or audio.
namespace WfsAVClock {
using Time=std::int64_t;
inline constexpr Time sampleIntervalMs=1000;
inline constexpr Time maxTime=std::numeric_limits<Time>::max();
inline bool sampleDue(Time now,Time last,bool force=false) {
    return now>=0 && (force || last<0 || (now>=last && now-last>=sampleIntervalMs));
}
inline std::optional<Time> toUs(Time ms) {
    if(ms<0 || ms>maxTime/1000)return {};
    return ms*1000;
}
// Device processed time is an estimate, not actual acoustic output time.
inline std::optional<Time> audioProjectUs(Time anchorMs,Time processedUs) {
    const auto anchor=toUs(anchorMs);
    if(!anchor || processedUs<0 || processedUs>maxTime-*anchor)return {};
    return *anchor+processedUs;
}
inline std::optional<Time> audioMinusTimelineUs(Time anchorMs,Time processedUs,Time timelineMs) {
    const auto audio=audioProjectUs(anchorMs,processedUs),timeline=toUs(timelineMs);
    if(!audio || !timeline)return {};
    return *audio-*timeline;
}
// Signed distance to the committed frame interval: negative before start,
// positive after end, zero inside or on either edge. This is diagnostic
// distance only; zero at the exclusive end is NOT an exact-frame match.
inline std::optional<Time> sourceOutsideFrameUs(Time sourceMs,Time startUs,Time endUs) {
    const auto source=toUs(sourceMs);
    if(!source || startUs<0 || endUs<=startUs)return {};
    if(*source<startUs)return *source-startUs;
    if(*source>endUs)return *source-endUs;
    return Time(0);
}
} // namespace WfsAVClock
#endif
