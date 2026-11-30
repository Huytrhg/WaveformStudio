#ifndef WFS_TIMELINE_PRELOAD_POLICY_H
#define WFS_TIMELINE_PRELOAD_POLICY_H

#include "timelineframecache.h"

namespace WfsPreload {
inline constexpr int lookaheadMs=3000;
inline constexpr int scrubTimeoutMs=450;
inline constexpr int boundaryTimeoutMs=1200;
inline constexpr int primeAfterMs=250;
inline constexpr int boundaryImageMs=400;

enum class Purpose { None, Scrub, Boundary };
struct Request {
    Purpose purpose=Purpose::None;
    WfsFrameCache::Source source;
    std::int64_t timelineMs=-1,sourceMs=-1;
    bool valid() const {return purpose!=Purpose::None && source.valid() && timelineMs>=0 && sourceMs>=0;}
    bool operator==(const Request &other) const {
        return purpose==other.purpose && source==other.source && timelineMs==other.timelineMs && sourceMs==other.sourceMs;
    }
};
// One in-flight job, latest desired job replaces the queued one. A failed
// job is not retried endlessly while the requested position is unchanged.
inline bool shouldStart(const Request &wanted,const Request &attempted,bool busy) {
    return !busy && wanted.valid() && !(wanted==attempted);
}
inline bool exactImageFor(const Request &request,const WfsFrameCache::Source &source,
                          std::int64_t targetMs,std::int64_t startUs,std::int64_t endUs) {
    return request.valid() && request.source==source &&
           WfsFrameCache::covers(targetMs,startUs,endUs);
}
inline bool inLookahead(std::int64_t position,std::int64_t boundary) {
    return position>=0 && boundary>position && boundary-position<=lookaheadMs;
}
inline bool continuousCut(bool playingMedia,const WfsFrameCache::Source &outgoing,
                          const WfsFrameCache::Source &incoming,
                          std::int64_t outgoingSourceEnd,std::int64_t incomingSourceIn,
                          std::int64_t mappedPosition,std::int64_t start,std::int64_t end) {
    return playingMedia && outgoing.valid() && outgoing==incoming &&
           outgoingSourceEnd==incomingSourceIn && start<=mappedPosition && mappedPosition<end;
}
// A refresh of a paused video plan does not require another decoder seek
// if the mapped source and current committed image are demonstrably exact.
inline bool keepPausedFrame(bool pausedMedia,bool pending,
                            const WfsFrameCache::Source &oldSource,
                            const WfsFrameCache::Source &newSource,
                            std::int64_t oldTarget,std::int64_t newTarget,
                            std::int64_t playerMs,std::int64_t startUs,std::int64_t endUs) {
    return pausedMedia && !pending && oldSource.valid() && oldSource==newSource &&
           oldTarget==newTarget && playerMs==newTarget &&
           WfsFrameCache::covers(newTarget,startUs,endUs);
}
} // namespace WfsPreload
#endif
