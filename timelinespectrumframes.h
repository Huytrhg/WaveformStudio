#ifndef WFS_TIMELINE_SPECTRUM_FRAMES_H
#define WFS_TIMELINE_SPECTRUM_FRAMES_H
#include "timelinespectrumstate.h"
#include "timelinevisualsettings.h"
#include "timelineeffectplan.h"
#include "effectprojectstate.h"
#include <functional>
namespace WfsTimelineSpectrum {
inline Bands fromVector(const QVector<float> &values){
    Bands result{};
    const auto n=std::min<std::size_t>(result.size(),std::size_t(values.size()));
    std::copy_n(values.begin(),n,result.begin());
    return result;
}
inline QVector<float> toVector(const Bands &values){
    return QVector<float>(values.begin(),values.end());
}
struct Layer {
    SpectrumRenderSettings settings;
    QVector<float> bands,peaks;
};
using LinesLevelAt=std::function<double(qint64,qint64,int)>;
template<class Sample>
Layer layerAt(Bank &bank,const WfsEffectPlan::Item &item,const QJsonObject &base,
              qint64 position,Sample &&sample,bool ready=true,const LinesLevelAt &linesLevelAt={}){
    const auto propertiesAt=[&](Time at){
        return item.animation.curves.empty()?base:WfsEffects::animatedProperties(
            base,item.animation,at-item.start,item.end-item.start);
    };
    Layer layer;
    layer.settings=WfsTimelineVisual::spectrumClipSettings(propertiesAt(position),position-item.start);
    if(!ready)return layer;
    if(layer.settings.mode==1){
        if(linesLevelAt)layer.settings.linesLevel=linesLevelAt(qint64(item.start),position,layer.settings.lines.points);
        // Lines does not consume the old FFT envelope or Peak Hold. Keep
        // real raw-band presence for the existing background/overlay routes.
        layer.bands=toVector(bank.rawAt(sampleTime(sampleIndex(position)),sample));
        layer.settings.peakHold=false;
        return layer;
    }
    const auto &state=bank.evaluate(item.id,item.start,position,sample,[&](Time at){
        const auto props=propertiesAt(at);
        return Response{props.value("VisualMode").toInt(),props.value("CurveReleaseSpeed").toInt(),
            props.value("SpectrumSensitivity").toInt(50)};
    });
    layer.bands=toVector(state.bands);
    if(layer.settings.peakHold)layer.peaks=toVector(state.peaks);
    return layer;
}
}
#endif
