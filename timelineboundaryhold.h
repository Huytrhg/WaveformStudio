#ifndef WFS_TIMELINE_BOUNDARY_HOLD_H
#define WFS_TIMELINE_BOUNDARY_HOLD_H

#include <cstdint>

namespace WfsBoundaryHold {
inline constexpr int maxHoldMs = 400;
// A presentation-only bridge for an automatic video-to-video transition.
// Explicit seeks, gaps, end of Timeline and paused playback never start it.
inline constexpr bool eligible(bool naturalBoundary, bool running,
                               bool outgoingMedia, bool incomingMedia) {
    return naturalBoundary && running && outgoingMedia && incomingMedia;
}
inline constexpr bool visible(bool blank, bool hasSnapshot, std::int64_t elapsedMs) {
    return blank && hasSnapshot && elapsedMs >= 0 && elapsedMs < maxHoldMs;
}
} // namespace WfsBoundaryHold
#endif
