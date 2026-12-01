#ifndef WFS_TIMELINE_HANDOFF_POLICY_H
#define WFS_TIMELINE_HANDOFF_POLICY_H

#include <cstdint>
#include <limits>

namespace WfsHandoff {
inline constexpr int audioBridgeMs=250;
inline constexpr int pausedPrimeLimitMs=350;
inline constexpr int maxPausedPrimes=2;

// Only actual decoder evidence can authorize a promotion. Proxy/RAM image
// readiness alone never qualifies. The frame in the private sink must still
// match the image that was prepared, with a known exact half-open interval.
inline bool promotable(bool matchingRequest,bool paused,bool usableMedia,
                       std::int64_t targetMs,std::int64_t sourceEndMs,
                       std::int64_t playerMs,std::int64_t preparedStartUs,
                       std::int64_t preparedEndUs,std::int64_t sinkStartUs,
                       std::int64_t sinkEndUs)
{
    if(!matchingRequest || !paused || !usableMedia || targetMs<0 ||
       sourceEndMs<=targetMs || playerMs!=targetMs ||
       targetMs>std::numeric_limits<std::int64_t>::max()/1000 ||
       preparedStartUs<0 || preparedEndUs<=preparedStartUs ||
       preparedStartUs!=sinkStartUs || preparedEndUs!=sinkEndUs)return false;
    const auto targetUs=targetMs*1000;
    return preparedStartUs<=targetUs && targetUs<preparedEndUs;
}

// A successfully promoted decoder can briefly report non-playing/stalled
// while Play settles. Preserve the existing audio sink during this bounded
// startup interval only. A normal playing state uses the existing policy.
inline bool keepAudio(bool runningMedia,bool normalPlaying,std::int64_t bridgeAgeMs)
{
    return runningMedia && (normalPlaying || (bridgeAgeMs>=0 && bridgeAgeMs<audioBridgeMs));
}

// Paused seeks must not leave the decoder running behind a frozen timeline.
// A bounded prime may produce the target frame; if it misses, pause and
// reissue the exact seek. After the last prime there is no further Play;
// the original overall load deadline still applies.
inline bool primePaused(bool alreadyPriming,int attempts,std::int64_t seekAgeMs)
{
    return !alreadyPriming && attempts>=0 && attempts<maxPausedPrimes && seekAgeMs>=250;
}
inline bool stopPausedPrime(bool priming,std::int64_t primeAgeMs,
                            std::int64_t playerMs,std::int64_t targetMs,bool missed)
{
    if(!priming)return false;
    return missed || primeAgeMs>=pausedPrimeLimitMs ||
        (playerMs>=0 && targetMs>=0 && playerMs>targetMs && playerMs-targetMs>100);
}
} // namespace WfsHandoff
#endif
