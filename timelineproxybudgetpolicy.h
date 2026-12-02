#ifndef WFS_TIMELINE_PROXY_BUDGET_POLICY_H
#define WFS_TIMELINE_PROXY_BUDGET_POLICY_H

#include <cstdint>

namespace WfsProxyBudget {
using Time=std::int64_t;
inline constexpr Time encodeBudgetMs=600000;
inline constexpr int defaultQuality=5;
enum class Stop { Complete, Cancelled, StartFailed, Timeout, OutputRejected, ProcessFailed, SizeLimit };

// SizeLimit requires a measured overshoot, not an estimated average,
// and a clean exit or an explicit size-triggered stop of the process.
// Invalid evidence/cancellation/timeouts always take precedence.
inline Stop classify(bool cancelled,bool started,bool rejected,bool timedOut,
                     bool stoppedForSize,bool processOk,bool overBudget)
{
    if(cancelled)return Stop::Cancelled;
    if(!started)return Stop::StartFailed;
    if(rejected)return Stop::OutputRejected;
    if(timedOut)return Stop::Timeout;
    if(overBudget && (stoppedForSize || processOk))return Stop::SizeLimit;
    return processOk?Stop::Complete:Stop::ProcessFailed;
}
inline Time remaining(Time elapsed)
{
    return elapsed>=0 && elapsed<encodeBudgetMs?encodeBudgetMs-elapsed:0;
}
// One initial attempt, at most two stronger quantizers. No retry on a
// PTS/layout/process failure, changed source, cancellation or timeout.
inline int nextQuality(int current,Stop stop,Time elapsed,bool sameSource,bool cancelled)
{
    if(stop!=Stop::SizeLimit || !sameSource || cancelled || !remaining(elapsed))return 0;
    return current==defaultQuality?9:current==9?15:0;
}
} // namespace WfsProxyBudget
#endif
