#ifndef WFS_ANIMATION_EDITOR_POLICY_H
#define WFS_ANIMATION_EDITOR_POLICY_H
#include "timelineanimation.h"

namespace WfsAnimationEditor {
using Time=std::int64_t;
using Position=WfsAnimation::Position;
inline int positionAt(Time local,Time duration){
    return int(std::llround(WfsAnimation::fraction(local,duration)*WfsAnimation::PositionMax));
}
// Keep the normalized end key at 100%, but seek to the last playable ms.
inline Time seekLocal(int p,Time duration){
    if(duration<=0)return 0;
    return std::min(duration-1,Time(std::llround(double(duration)*std::clamp(p,0,WfsAnimation::PositionMax)/WfsAnimation::PositionMax)));
}
inline Position positionAt(const WfsAnimation::Settings &s,Time local,Time duration){
    return Position(std::llround(WfsAnimation::samplePosition(s,local,duration)));
}
inline Time seekLocal(const WfsAnimation::Settings &s,Position p,Time duration){
    if(duration<=0)return 0;
    if(!s.anchored)return seekLocal(int(std::clamp<Position>(p,0,WfsAnimation::PositionMax)),duration);
    return std::min(duration-1,Time(std::llround(double(std::clamp<Position>(p,0,WfsAnimation::domainEnd(s,duration)))/WfsAnimation::TicksPerMs)));
}
inline const WfsAnimation::Key *exact(const WfsAnimation::Settings &s,const std::string &key,Position p){
    const auto it=s.curves.find(key);
    if(it==s.curves.end())return nullptr;
    const auto &keys=it->second;
    const auto k=std::lower_bound(keys.begin(),keys.end(),p,[](const auto &k,Position n){return k.position<n;});
    return k!=keys.end()&&k->position==p?&*k:nullptr;
}
inline Position neighbor(const WfsAnimation::Settings &s,const std::string &key,Position p,bool next,Position maximum=WfsAnimation::PositionMax){
    const auto it=s.curves.find(key);if(it==s.curves.end())return -1;
    const auto &keys=it->second;
    if(next){
        const auto k=std::upper_bound(keys.begin(),keys.end(),p,[](Position n,const auto &k){return n<k.position;});
        return k==keys.end()||k->position<0||k->position>maximum?-1:k->position;
    }
    const auto k=std::lower_bound(keys.begin(),keys.end(),p,[](const auto &k,Position n){return k.position<n;});
    return k==keys.begin()||std::prev(k)->position<0||std::prev(k)->position>maximum?-1:std::prev(k)->position;
}
inline bool put(WfsAnimation::Settings &s,const std::string &key,Position p,int value,int easing,int lo,int hi){
    if(p<0||p>(s.anchored?WfsAnimation::TimePositionLimit:WfsAnimation::PositionMax)||value<lo||value>hi||easing<0||easing>2)return false;
    auto it=s.curves.find(key);
    if(it==s.curves.end()){
        if(s.curves.size()>=128)return false;
        s.curves.emplace(key,std::vector<WfsAnimation::Key>{{p,value,easing}});return true;
    }
    auto &keys=it->second;
    const auto k=std::lower_bound(keys.begin(),keys.end(),p,[](const auto &k,Position n){return k.position<n;});
    if(k!=keys.end()&&k->position==p){*k={p,value,easing};return true;}
    if(keys.size()>=256)return false;
    keys.insert(k,{p,value,easing});return true;
}
inline bool erase(WfsAnimation::Settings &s,const std::string &key,Position p){
    auto it=s.curves.find(key);if(it==s.curves.end())return false;
    auto &keys=it->second;
    const auto k=std::lower_bound(keys.begin(),keys.end(),p,[](const auto &k,Position n){return k.position<n;});
    if(k==keys.end()||k->position!=p)return false;
    keys.erase(k);if(keys.empty())s.curves.erase(it);return true;
}
}
#endif
