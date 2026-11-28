#ifndef WFSTIMELINEAUDIORULES_H
#define WFSTIMELINEAUDIORULES_H
#include "timelinevideoplan.h"
#include <cmath>
#include <map>
namespace WfsAudioRules {
using Time=WfsProject::Time;
constexpr int SampleRate=48000, Channels=2, BytesPerFrame=4, FramesPerMs=48;
struct Region {
    Time start=0,end=0,sourceIn=0,clipStart=0,clipDuration=0,fadeIn=0,fadeOut=0;
    int volume=100;
    std::string path;
    bool operator==(const Region &r) const {
        return start==r.start && end==r.end && sourceIn==r.sourceIn && clipStart==r.clipStart &&
            clipDuration==r.clipDuration && fadeIn==r.fadeIn && fadeOut==r.fadeOut &&
            volume==r.volume && path==r.path;
    }
};
inline std::vector<Region> build(const WfsProject::Timeline &t,const WfsVideoPlan::Plan &video)
{
    bool solo=false;
    std::map<std::uint64_t,std::pair<const WfsProject::Clip*,const WfsProject::Track*>> lookup;
    for(const auto &track:t.tracks){
        if(WfsProject::effectiveTrackKind(track)=="Audio" && track.solo)solo=true;
        for(const auto &clip:track.clips)lookup[clip.id]={&clip,&track};
    }
    std::vector<Region> out;
    const auto append=[&](const WfsProject::Clip &c,const WfsProject::Track &track,Time start,Time end,Time in){
        if(c.path.empty() || track.volume==0)return;
        out.push_back({start,end,in,c.timing.start,c.timing.duration,c.fadeIn,c.fadeOut,track.volume,c.path});
    };
    if(!solo)for(const auto &s:video.segments){
        const auto it=lookup.find(s.clipId);
        if(it==lookup.end())continue;
        const auto &c=*it->second.first;const auto &track=*it->second.second;
        if(!c.audioDetached)append(c,track,s.start,s.end,s.sourceIn);
    }
    for(const auto &track:t.tracks){
        if(WfsProject::effectiveTrackKind(track)!="Audio" || !track.enabled || (solo && !track.solo))continue;
        for(const auto &c:track.clips)
            append(c,track,c.timing.start,c.timing.start+c.timing.duration,c.timing.sourceIn);
    }
    return out;
}
inline float gainAtFrame(const Region &r,Time frame)
{
    if(frame<r.start*FramesPerMs || frame>=r.end*FramesPerMs)return 0;
    const Time local=frame-r.clipStart*FramesPerMs;
    const Time remaining=r.clipDuration*FramesPerMs-1-local;
    const Time fadeIn=std::min(r.fadeIn,r.clipDuration)*FramesPerMs;
    const Time fadeOut=std::min(r.fadeOut,r.clipDuration)*FramesPerMs;
    float gain=float(r.volume)/100.0f;
    if(fadeIn>0)gain*=std::clamp(float(local)/float(fadeIn),0.0f,1.0f);
    if(fadeOut>0)gain*=std::clamp(float(remaining)/float(fadeOut),0.0f,1.0f);
    return gain;
}
inline std::int16_t toPcm(float sample)
{
    return std::int16_t(std::lround(std::clamp(sample,-1.0f,1.0f)*32767.0f));
}
}
#endif
