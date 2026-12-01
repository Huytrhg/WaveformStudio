#ifndef WFS_TIMELINE_CLOCK_COMPENSATION_H
#define WFS_TIMELINE_CLOCK_COMPENSATION_H

#include <algorithm>
#include <cstdint>
#include "timelineavclockdiagnostics.h"

namespace WfsClockCompensation {
using Time=WfsAVClock::Time;
inline constexpr double boostRate=1.05;
inline constexpr Time warmupMs=500,sampleMs=200,watchLimitMs=3000;
inline constexpr Time boostLimitMs=4000,sessionLimitMs=7000;
inline constexpr Time minStartRemainingMs=1500,stopBeforeCutMs=500;
inline constexpr Time startOffsetUs=75000,startLeadUs=35000;
inline constexpr Time stopOffsetUs=35000,stopLeadUs=0;
inline constexpr Time maxOffsetUs=250000,maxFrameDistanceUs=100000;

// Audio may lead a coarsely reported player position even when video is
// already ahead of it. Require a conservative lead past the committed
// frame END as well, not merely a positive audio-minus-player offset.
struct Evidence {
    bool valid=false;
    Time offsetUs=0,leadUs=0,sourceMs=-1,processedUs=-1;
};
inline Evidence evidence(bool healthy,Time anchorMs,Time processedUs,
                         Time timelineMs,Time sourceMs,Time startUs,Time endUs)
{
    if(!healthy)return {};
    const auto offset=WfsAVClock::audioMinusTimelineUs(anchorMs,processedUs,timelineMs);
    const auto distance=WfsAVClock::sourceOutsideFrameUs(sourceMs,startUs,endUs);
    const auto source=WfsAVClock::toUs(sourceMs);
    if(!offset || !distance || !source || *offset < -maxOffsetUs || *offset>maxOffsetUs ||
       *distance < -maxFrameDistanceUs || *distance>maxFrameDistanceUs ||
       endUs-startUs>maxFrameDistanceUs)return {};
    const Time ahead=std::max<Time>(0,endUs-*source);
    return {true,*offset,*offset-ahead,sourceMs,processedUs};
}

enum class Action { Wait, Start, Stop };
// One bounded correction episode per verified promotion. A monotonic
// elapsed clock is used ONLY for its budget, never as project time.
class Pulse {
public:
    void arm(){*this=Pulse{};active_=true;}
    void cancel(){active_=false;boosting_=false;}
    bool active() const{return active_;}
    bool boosting() const{return boosting_;}
    bool due(Time age) const {
        return active_ && age>=warmupMs &&
            (lastSample_<0 || (age>=lastSample_ && age-lastSample_>=sampleMs));
    }
    bool expired(Time age,Time remaining) const {
        return !active_ || age<0 || age>=sessionLimitMs || remaining<=stopBeforeCutMs ||
            (lastSample_>=0 && age<lastSample_) ||
            (boosting_ ? age-boostStart_>=boostLimitMs : age>=watchLimitMs);
    }
    Action observe(Time age,Time remaining,const Evidence &e){
        if(!active_)return Action::Wait;
        if(expired(age,remaining) || !e.valid)return finish();
        if(!due(age))return Action::Wait;
        if(lastSample_>=0 && (e.sourceMs<=lastSource_ || e.processedUs<=lastProcessed_))
            return finish();
        lastSample_=age;lastSource_=e.sourceMs;lastProcessed_=e.processedUs;
        if(boosting_){
            if(e.offsetUs<0)return finish();
            low_=(e.offsetUs<=stopOffsetUs || e.leadUs<=stopLeadUs)?low_+1:0;
            return low_>=2?finish():Action::Wait;
        }
        if(remaining<minStartRemainingMs)return finish();
        high_=(e.offsetUs>=startOffsetUs && e.leadUs>=startLeadUs)?high_+1:0;
        if(high_<3)return Action::Wait;
        boosting_=true;boostStart_=age;return Action::Start;
    }
private:
    Action finish(){cancel();return Action::Stop;}
    bool active_=false,boosting_=false;
    Time lastSample_=-1,lastSource_=-1,lastProcessed_=-1,boostStart_=-1;
    int high_=0,low_=0;
};
} // namespace WfsClockCompensation
#endif
