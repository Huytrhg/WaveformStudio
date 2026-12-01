#ifndef WFS_TIMELINE_STANDBY_POLICY_H
#define WFS_TIMELINE_STANDBY_POLICY_H

#include <cstdint>

namespace WfsStandby {
// Initial frame acquisition still has the existing 1200ms deadline.
// Give a paused boundary seek more time before its one moving prime.
inline constexpr int primeAfterMs=400;
inline constexpr int stabilizationDeadlineMs=2600;
inline constexpr int exactQuietMs=60;
inline constexpr int settleGraceMs=120;
inline constexpr int pauseDeadlineMs=350;
inline constexpr int correctionDeadlineMs=700;
inline constexpr int maxCorrections=2;

enum class Stage { Acquire, PausePending, Settling, Correcting, Stable };
enum class Action { Wait, Ready, Correct, Fail };

inline bool canPause(bool busy,Stage stage,std::uint64_t ticket,std::uint64_t current) {
    return busy && stage==Stage::PausePending && ticket==current;
}
inline bool canCapture(bool boundary,Stage stage) {
    return !boundary || stage==Stage::Acquire || stage==Stage::Correcting;
}
inline bool expired(std::int64_t jobAgeMs) {
    return jobAgeMs<0 || jobAgeMs>=stabilizationDeadlineMs;
}
inline bool canCorrect(int attempts) {return attempts>=0 && attempts<maxCorrections;}
inline Action settle(bool paused,bool exact,std::int64_t exactAgeMs,
                     std::int64_t stageAgeMs,std::int64_t jobAgeMs,int attempts) {
    if(expired(jobAgeMs) || stageAgeMs<0)return Action::Fail;
    if(!paused)return stageAgeMs>=pauseDeadlineMs?Action::Fail:Action::Wait;
    if(exact)return exactAgeMs>=exactQuietMs?Action::Ready:Action::Wait;
    if(stageAgeMs<settleGraceMs)return Action::Wait;
    return canCorrect(attempts)?Action::Correct:Action::Fail;
}
inline Action correction(bool paused,std::int64_t stageAgeMs,
                         std::int64_t jobAgeMs,int attempts) {
    if(expired(jobAgeMs) || stageAgeMs<0)return Action::Fail;
    if(!paused && stageAgeMs>=pauseDeadlineMs)return Action::Fail;
    if(stageAgeMs<correctionDeadlineMs)return Action::Wait;
    return paused && canCorrect(attempts)?Action::Correct:Action::Fail;
}
} // namespace WfsStandby
#endif
