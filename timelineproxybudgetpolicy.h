#ifndef WFS_TIMELINE_PROXY_BUDGET_POLICY_H
#define WFS_TIMELINE_PROXY_BUDGET_POLICY_H

#include <cstdint>
#include <cstddef>
#include <limits>
#include <vector>

namespace WfsProxyBudget {
using Time=std::int64_t;
inline constexpr Time encodeBudgetMs=600000;
inline constexpr int defaultQuality=5;
inline constexpr std::int64_t expandedDiskBytes=4LL*1024*1024*1024;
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
// One initial attempt, at most three stronger quantizers. No retry on a
// PTS/layout/process failure, changed source, cancellation or timeout.
inline int nextQuality(int current,Stop stop,Time elapsed,bool sameSource,bool cancelled)
{
    if(stop!=Stop::SizeLimit || !sameSource || cancelled || !remaining(elapsed))return 0;
    return current==defaultQuality?9:current==9?15:current==15?20:0;
}
// The caller supplies an oldest-first, validated inventory. Planning is
// side-effect free: never return a partially feasible deletion list.
// All byte counts include index overhead. Physical free space is a
// preflight estimate until the caller rechecks after actual deletion.
using Bytes=std::int64_t;
struct DiskEntry { Bytes bytes=0; bool protectedSource=false; };
enum class Admission { Granted, Invalid, DiskBudget, FreeSpace };
struct DiskPlan {
    Admission admission=Admission::Invalid;
    Bytes total=0,protectedBytes=0,reclaimBytes=0;
    std::vector<std::size_t> victims;
};
inline DiskPlan planReserve(const std::vector<DiskEntry> &entries,Bytes budget,
                            Bytes reserve,Bytes freeBytes,Bytes freeMargin)
{
    DiskPlan plan;
    constexpr auto max=(std::numeric_limits<Bytes>::max)();
    if(budget<=0 || reserve<=0 || freeBytes<0 || freeMargin<0 ||
       reserve>max-freeMargin)return plan;
    for(const auto &entry:entries){
        if(entry.bytes<0 || entry.bytes>max-plan.total)return DiskPlan{};
        plan.total+=entry.bytes;
        if(entry.protectedSource)plan.protectedBytes+=entry.bytes;
    }
    if(reserve>budget || plan.protectedBytes>budget-reserve){
        plan.admission=Admission::DiskBudget;return plan;
    }
    const auto retained=budget-reserve;
    const auto requiredFree=reserve+freeMargin;
    const Bytes logicalNeed=plan.total>retained?plan.total-retained:0;
    const Bytes physicalNeed=freeBytes<requiredFree?requiredFree-freeBytes:0;
    const auto need=logicalNeed>physicalNeed?logicalNeed:physicalNeed;
    // Protected entries are never victims, even if older than all others.
    // Check both constraints BEFORE returning any deletion list.
    if(plan.total-plan.protectedBytes<need){
        plan.admission=plan.total-plan.protectedBytes<logicalNeed?
            Admission::DiskBudget:Admission::FreeSpace;
        return plan;
    }
    for(std::size_t i=0;i<entries.size() && plan.reclaimBytes<need;++i){
        const auto &entry=entries[i];
        if(entry.protectedSource || entry.bytes==0)continue;
        plan.victims.push_back(i);plan.reclaimBytes+=entry.bytes;
    }
    plan.admission=Admission::Granted;
    return plan;
}
} // namespace WfsProxyBudget
#endif
