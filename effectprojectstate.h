#ifndef WFSEFFECTPROJECTSTATE_H
#define WFSEFFECTPROJECTSTATE_H

#include <QJsonArray>
#include "timelineanimation.h"
#include <QJsonObject>
#include <QString>
#include <cmath>
#include <functional>
#include <vector>

// Project-wide effect configuration. No renderer or animation state is stored.
// Keys and ranges are independent of labels, widget order and selected page.
namespace WfsEffects {
struct IntSpec { const char *key; int minimum, maximum, initial; };
inline constexpr IntSpec integerSpecs[] = {
    {"ColumnCount", 8, 128, 64},
    {"HeightPercent", 10, 200, 100},
    {"SpectrumSensitivity", 0, 100, 50},
    {"ThicknessPercent", 10, 100, 75},
    {"SpectrumParticleSize", 1, 100, 35},
    {"GlowPercent", 0, 100, 0},
    {"GlowRadius", 0, 100, 50},
    {"GlowIntensity", 0, 100, 100},
    {"GradientSpeed", 0, 100, 0},
    {"CurveTravelSpeed", 0, 100, 35},
    {"CurveReleaseSpeed", 0, 100, 80},
    {"LinesPoints", 16, 160, 64},
    {"LinesBumpCount", 1, 2, 2},
    {"LinesAmplitude", 10, 250, 100},
    {"LinesMoveSpeed", 1, 100, 10},
    {"LinesShapeSpeed", 1, 100, 10},
    {"LinesLag", 0, 100, 12},
    {"LinesGlow", 0, 100, 10},
    {"LinesColorMode", 0, 1, 0}, // Two Colors / Gradient; optional for old projects.
    {"BokehCount", 4, 100, 28},
    {"BokehSize", 1, 100, 35},
    {"BokehSpeed", 0, 100, 35},
    {"BokehOpacity", 0, 100, 55},
    {"BokehBlur", 0, 100, 70},
    {"BokehGlow", 0, 100, 60},
    {"BokehDepth", 0, 100, 45},
    {"BokehTwinkle", 0, 100, 22},
    {"BokehAudioSmoothing", 0, 100, 65},
    {"BokehSensitivity", 0, 100, 60},
    {"AudioZoomAmount", 0, 100, 30},
    {"AudioZoomSensitivity", 0, 100, 60},
    {"AudioZoomSmoothing", 0, 100, 65},
    {"AudioShakeAmount", 0, 100, 20},
    {"AudioShakeSpeed", 0, 100, 50},
    {"AudioShakeHorizontal", 0, 100, 50},
    {"AudioShakeVertical", 0, 100, 50},
    {"AudioShakeSensitivity", 0, 100, 60},
    {"AudioShakeSmoothing", 0, 100, 70},
    {"ExposureZoomAmount", 0, 100, 20},
    {"ExposureBrightnessAmount", 0, 100, 25},
    {"ExposureSensitivity", 0, 100, 60},
    {"ExposureSmoothing", 0, 100, 70},
    {"EdgeGlowOpacity", 0, 100, 35},
    {"EdgeGlowSpread", 5, 20, 12},
    {"EdgeGlowGradientSpeed", 0, 100, 25},
    {"EdgeGlowSensitivity", 0, 100, 60},
    {"EdgeGlowSmoothing", 0, 100, 75},
    {"RainGlassCount", 1, 180, 70},
    {"RainGlassSize", 1, 100, 45},
    {"RainGlassSpeed", 0, 100, 55},
    {"RainGlassOpacity", 0, 100, 55},
    {"RainGlassStreakLength", 0, 100, 35},
    {"RainGlassSensitivity", 0, 100, 55},
    {"ParticleCount", 1, 180, 45},
    {"ParticleSize", 1, 100, 35},
    {"ParticleSpeed", 0, 100, 35},
    {"ParticleOpacity", 0, 100, 65},
    {"ParticleGlow", 0, 100, 60},
    {"ParticleTwinkle", 0, 100, 25},
    {"ParticleSensitivity", 0, 100, 55},
    {"PositionX", 0, 100, 50},
    {"PositionY", 0, 100, 78},
    {"ScalePercent", 20, 100, 72},
    {"OpacityPercent", 0, 100, 92},
    {"VisualMode", 0, 4, 1},
    {"ColorMode", 0, 1, 0},
    {"Interpolation", 0, 2, 1},
    {"BokehShape", 0, 2, 0},
    {"BokehDirection", 0, 3, 0},
    {"PeakHoldEnabled", 0, 1, 0},
    {"BokehEnabled", 0, 1, 0},
    {"BokehGradientEnabled", 0, 1, 0},
    {"BokehAudioReactive", 0, 1, 0},
    {"AudioZoomEnabled", 0, 1, 0},
    {"AudioShakeEnabled", 0, 1, 0},
    {"ExposurePulseEnabled", 0, 1, 0},
    {"EdgeGlowEnabled", 0, 1, 0},
    {"RainGlassEnabled", 0, 1, 0},
    {"RainGlassAudioReactive", 0, 1, 0},
    {"ParticlesEnabled", 0, 1, 0},
    {"ParticleRandomMotion", 0, 1, 0},
    {"ParticlesAudioReactive", 0, 1, 0},
};
inline QJsonArray defaultSpectrumGradient()
{
    return {QJsonObject{{"position",0.0},{"color","#ff00d5ff"}},
            QJsonObject{{"position",0.5},{"color","#ff376bff"}},
            QJsonObject{{"position",1.0},{"color","#ffd64dff"}}};
}
inline QJsonArray defaultEdgeGradient()
{
    return {QJsonObject{{"position",0.0},{"color","#ff00d5ff"}},
            QJsonObject{{"position",0.33},{"color","#ff376bff"}},
            QJsonObject{{"position",0.66},{"color","#ffd64dff"}},
            QJsonObject{{"position",1.0},{"color","#ff00d5ff"}}};
}
inline QJsonObject defaultProperties()
{
    QJsonObject o;
    for (const auto &spec : integerSpecs) o.insert(QString::fromLatin1(spec.key),spec.initial);
    o.insert("SolidColor","#ff35b8ff");
    o.insert("LinesColorA","#ffffffff");
    o.insert("LinesColorB","#ffffe600");
    o.insert("BokehColor","#ffa9d9ff");
    o.insert("BokehSecondaryColor","#ffe8a5ff");
    o.insert("SpectrumGradient",defaultSpectrumGradient());
    o.insert("EdgeGlowGradient",defaultEdgeGradient());
    return o;
}
// Backward-compatible defaults for the optional Spectrum extensions.
// Keep the established function name for existing readers/bindings.
// Explicit malformed values are still rejected, never repaired here.
inline QJsonObject withSpectrumSensitivityDefault(QJsonObject state)
{
    if(!state.contains("SpectrumSensitivity"))state.insert("SpectrumSensitivity",50);
    for(const auto &spec:integerSpecs){
        const auto key=QString::fromLatin1(spec.key);
        if(key.startsWith("Lines") && !state.contains(key))state.insert(key,spec.initial);
    }
    if(!state.contains("LinesColorA"))state.insert("LinesColorA","#ffffffff");
    if(!state.contains("LinesColorB"))state.insert("LinesColorB","#ffffe600");
    return state;
}
// Default-valued extensions need not be stored. Non-default Lines fields
// (or their animation curves) require the new reader.
inline QJsonObject propertiesForStorage(QJsonObject state)
{
    if(state.value("SpectrumSensitivity")==QJsonValue(50))state.remove("SpectrumSensitivity");
    for(const auto &spec:integerSpecs){
        const auto key=QString::fromLatin1(spec.key);
        if(key.startsWith("Lines") && state.value(key)==QJsonValue(spec.initial))state.remove(key);
    }
    if(state.value("LinesColorA")==QJsonValue(QStringLiteral("#ffffffff")))state.remove("LinesColorA");
    if(state.value("LinesColorB")==QJsonValue(QStringLiteral("#ffffe600")))state.remove("LinesColorB");
    return state;
}
inline bool validColor(const QJsonValue &v)
{
    if (!v.isString()) return false;
    const QString s = v.toString();
    if (s.size()!=9 || s.at(0)!=QLatin1Char('#')) return false;
    for (qsizetype i=1; i<s.size(); ++i) {
        const auto c=s.at(i).unicode();
        if (!((c>='0'&&c<='9')||(c>='a'&&c<='f')||(c>='A'&&c<='F'))) return false;
    }
    return true;
}
inline bool validGradient(const QJsonValue &v)
{
    if (!v.isArray()) return false;
    const auto a=v.toArray();
    if (a.size()<2 || a.size()>4096) return false;
    double previous=-1.0;
    for (const auto entry : a) {
        if (!entry.isObject()) return false;
        const auto stop=entry.toObject();
        const auto position=stop.value("position");
        if (stop.size()!=2 || !position.isDouble() || !validColor(stop.value("color"))) return false;
        const double p=position.toDouble();
        if (!std::isfinite(p) || p<0 || p>1 || p<previous) return false;
        previous=p;
    }
    return true;
}
inline bool validate(const QJsonObject &input, QString *error=nullptr)
{
    const auto o=withSpectrumSensitivityDefault(input);
    if (error) error->clear();
    const auto fail=[error](const QString &reason){if(error)*error=reason;return false;};
    if (o.size()!=qsizetype(sizeof(integerSpecs)/sizeof(integerSpecs[0])+7))
        return fail(QStringLiteral("Effect configuration has missing or unknown properties."));
    for (const auto &spec : integerSpecs) {
        const auto key=QString::fromLatin1(spec.key);
        const auto v=o.value(key);
        const double n=v.toDouble();
        if (!v.isDouble() || !std::isfinite(n) || std::floor(n)!=n || n<spec.minimum || n>spec.maximum)
            return fail(QStringLiteral("Invalid effect property: %1").arg(key));
    }
    for (const auto *key : {"SolidColor","LinesColorA","LinesColorB","BokehColor","BokehSecondaryColor"})
        if (!validColor(o.value(QString::fromLatin1(key))))
            return fail(QStringLiteral("Invalid effect color: %1").arg(QString::fromLatin1(key)));
    for (const auto *key : {"SpectrumGradient","EdgeGlowGradient"})
        if (!validGradient(o.value(QString::fromLatin1(key))))
            return fail(QStringLiteral("Invalid effect gradient: %1").arg(QString::fromLatin1(key)));
    return true;
}
// Each clip stores a full validated snapshot, but only its own group is applied.
inline QString groupForKey(const QString &key)
{
    if(key.startsWith("Bokeh"))return "Bokeh";
    if(key.startsWith("RainGlass"))return "RainGlass";
    if(key.startsWith("EdgeGlow"))return "Glow";
    if(key.startsWith("AudioZoom"))return "AudioZoom";
    if(key.startsWith("AudioShake"))return "AudioShake";
    if(key.startsWith("Exposure"))return "ExposurePulse";
    if(key.startsWith("Particle"))return "Particles";
    return "Spectrum";
}
inline QString enableKey(const QString &type)
{
    if(type=="Glow")return "EdgeGlowEnabled";
    if(type=="Spectrum")return {};
    return type+"Enabled";
}
inline bool animatable(const IntSpec &spec)
{
    const QString key=QString::fromLatin1(spec.key);
    return !(spec.minimum==0 && spec.maximum==1) && key!="VisualMode" && key!="ColorMode" &&
        key!="Interpolation" && key!="BokehShape" && key!="BokehDirection" && key!="LinesBumpCount" && key!="LinesPoints";
}
inline bool validateAnimation(const QString &type,const WfsAnimation::Settings &animation)
{
    if(type=="Video"){
        for(const auto &curve:animation.curves){
            const auto *spec=WfsAnimation::videoSpec(curve.first);
            if(!spec || !WfsAnimation::validCurve(curve.second,spec->minimum,spec->maximum,animation.anchored))return false;
        }
        return true;
    }
    if(animation.fadeIn || animation.fadeOut || animation.transition)return false;
    for(const auto &curve:animation.curves){
        bool ok=false;
        for(const auto &spec:integerSpecs)if(curve.first==spec.key && animatable(spec) &&
            groupForKey(QString::fromLatin1(spec.key))==type){
            ok=WfsAnimation::validCurve(curve.second,spec.minimum,spec.maximum,animation.anchored);break;
        }
        if(!ok)return false;
    }
    return true;
}
inline QJsonObject animatedProperties(QJsonObject base,const WfsAnimation::Settings &animation,
                                       std::int64_t local,std::int64_t duration)
{
    const double p=WfsAnimation::samplePosition(animation,local,duration);
    for(const auto &curve:animation.curves)
        base.insert(QString::fromStdString(curve.first),int(std::lround(WfsAnimation::sample(curve.second,p,0))));
    return base;
}
// The UI adapter reads actual properties and restores them through the existing
// setters/signals, so the saved configuration and Properties widgets agree.
class Bindings {
public:
    void add(const QString &key, std::function<QJsonValue()> get,
             std::function<void(const QJsonValue&)> set)
    { entries.push_back({key,std::move(get),std::move(set)}); }
    QJsonObject capture() const
    {
        QJsonObject state;
        for (const auto &e : entries) state.insert(e.key,e.get());
        return state;
    }
    void restore(const QJsonObject &state) const
    {
        const auto normalized=withSpectrumSensitivityDefault(state);
        for (const auto &e : entries) e.set(normalized.value(e.key));
    }
private:
    struct Entry { QString key; std::function<QJsonValue()> get; std::function<void(const QJsonValue&)> set; };
    std::vector<Entry> entries;
};
} // namespace WfsEffects
#endif
