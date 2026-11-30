#ifndef WFS_TIMELINE_OVERLAY_FRAMES_H
#define WFS_TIMELINE_OVERLAY_FRAMES_H
#include "timelineoverlaystate.h"
#include "timelineeffectplan.h"
#include "effectprojectstate.h"
namespace WfsTimelineOverlay {
inline Kind kindOf(const std::string &type){
    if(type=="AudioZoom")return Kind::Zoom;
    if(type=="AudioShake")return Kind::Shake;
    if(type=="ExposurePulse")return Kind::Pulse;
    if(type=="Glow")return Kind::Glow;
    if(type=="Bokeh")return Kind::Bokeh;
    if(type=="RainGlass")return Kind::Rain;
    if(type=="Particles")return Kind::Particles;
    return Kind::Count;
}
inline bool reactive(Kind kind,const QJsonObject &base){
    if(kind==Kind::Bokeh)return base.value("BokehAudioReactive").toInt()!=0;
    if(kind==Kind::Rain)return base.value("RainGlassAudioReactive").toInt()!=0;
    if(kind==Kind::Particles)return base.value("ParticlesAudioReactive").toInt()!=0;
    return kind!=Kind::Count;
}
inline Settings responseSettings(Kind kind,const QJsonObject &props){
    switch(kind){
    case Kind::Zoom:return {props.value("AudioZoomSmoothing").toInt(65),60};
    case Kind::Shake:return {props.value("AudioShakeSmoothing").toInt(70),60};
    case Kind::Pulse:return {props.value("ExposureSmoothing").toInt(70),60};
    case Kind::Glow:return {props.value("EdgeGlowSmoothing").toInt(75),60};
    case Kind::Bokeh:return {props.value("BokehAudioSmoothing").toInt(65),props.value("BokehSensitivity").toInt(60)};
    default:return {70,60};
    }
}
// Use exactly the active items selected by the existing effect plan. Do not
// change layer precedence or animate boolean flags.
template<class Sample,class Snapshot>
Frame frameAt(Bank &bank,const std::vector<const WfsEffectPlan::Item*> &active,
              Time pos,Sample &&sample,Snapshot &&snapshot,bool ready=true){
    Frame frame;
    if(!ready)return frame;
    std::set<std::uint64_t> retain;
    for(const auto *item:active){
        const Kind kind=kindOf(item->type);
        if(kind==Kind::Count)continue;
        const QJsonObject base=snapshot(item->id);
        double energy=0;
        if(reactive(kind,base)){
            retain.insert(item->id);
            energy=bank.evaluate(item->id,kind,item->start,pos,sample,[&](Time at){
                return responseSettings(kind,item->animation.curves.empty()?base:
                    WfsEffects::animatedProperties(base,item->animation,at-item->start,item->end-item->start));
            });
        }
        frame.set(kind,item->id,item->start,pos,energy);
    }
    bank.retain(retain);
    return frame;
}
}
#endif
