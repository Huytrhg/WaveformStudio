#ifndef WFS_TIMELINE_RECOVERY_POLICY_H
#define WFS_TIMELINE_RECOVERY_POLICY_H

#include <algorithm>
#include <cstdint>

namespace WfsRecovery {
using Time=std::int64_t;
// Keep the existing 3s lookahead. Reserve time for the cut and count
// closing/opening the decoder against the single fresh-attempt budget.
inline constexpr Time lookaheadMs=3000,cutGuardMs=150;
inline constexpr Time minFreshBudgetMs=1100,maxFreshBudgetMs=2600;

// remainingMs is the latest outgoing project clock distance, NOT a
// guaranteed wall-time deadline. Allow for the existing 1.05x catch-up.
inline Time freshBudget(bool boundary,bool reused,bool attempted,
                        Time firstAgeMs,Time remainingMs)
{
    if(!boundary || !reused || attempted || firstAgeMs<0 ||
       firstAgeMs>=lookaheadMs-cutGuardMs || remainingMs<=0)return 0;
    const Time remainingWall=std::min(remainingMs,lookaheadMs)*100/105;
    const Time budget=std::min({maxFreshBudgetMs,
        lookaheadMs-cutGuardMs-firstAgeMs,remainingWall-cutGuardMs});
    return budget>=minFreshBudgetMs?budget:0;
}
inline bool exhausted(Time ageMs,Time budgetMs)
{
    return ageMs<0 || budgetMs<minFreshBudgetMs || ageMs>=budgetMs;
}
} // namespace WfsRecovery
#endif
