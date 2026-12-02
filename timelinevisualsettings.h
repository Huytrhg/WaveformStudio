#ifndef WFS_TIMELINE_VISUAL_SETTINGS_H
#define WFS_TIMELINE_VISUAL_SETTINGS_H
#include "spectrumrenderer.h"
#include <QJsonObject>
#include <QJsonArray>
#include <cmath>
namespace WfsTimelineVisual {
inline QVector<QPair<qreal,QColor>> effectStops(const QJsonValue &value)
{
    QVector<QPair<qreal,QColor>> stops;
    for(const auto v:value.toArray()){
        const auto s=v.toObject();stops.append({s.value("position").toDouble(),QColor(s.value("color").toString())});
    }
    return stops;
}
inline SpectrumRenderSettings spectrumClipSettings(const QJsonObject &o,qint64 time)
{
    const auto n=[&](const char *key){return o.value(QString::fromLatin1(key)).toInt();};
    SpectrumRenderSettings s;
    s.shapeReferenceWidth=WfsSpectrumShapes::TimelineReferenceWidth;
    s.mode=n("VisualMode");s.positionX=n("PositionX");s.positionY=n("PositionY");
    s.opacity=n("OpacityPercent");s.scale=n("ScalePercent");s.columns=n("ColumnCount");
    s.height=n("HeightPercent");s.thickness=n("ThicknessPercent");s.particleSize=n("SpectrumParticleSize");
    s.glow=n("GlowPercent");s.glowRadius=n("GlowRadius");s.glowIntensity=n("GlowIntensity");
    s.peakHold=n("PeakHoldEnabled")!=0;s.gradient=n("ColorMode")==0;s.interpolation=n("Interpolation");
    s.curveTravelSpeed=n("CurveTravelSpeed");s.curveReleaseSpeed=n("CurveReleaseSpeed");
    s.gradientPhase=std::fmod(time/1000.0*n("GradientSpeed")/100.0*0.45,2.0);
    s.curvePhase=std::fmod(time/1000.0*n("CurveTravelSpeed")/100.0*0.42,1.0);
    s.lines.points=o.value("LinesPoints").toInt(64);
    s.lines.bumps=o.value("LinesBumpCount").toInt(2);
    s.lines.amplitude=o.value("LinesAmplitude").toInt(100);
    s.lines.moveSpeed=o.value("LinesMoveSpeed").toInt(10)/10.0;
    s.lines.shapeSpeed=o.value("LinesShapeSpeed").toInt(10)/10.0;
    s.lines.lag=o.value("LinesLag").toInt(12)/100.0;
    s.lines.glow=o.value("LinesGlow").toInt(10)/10.0;
    s.linesGradient=o.value("LinesColorMode").toInt(0)==1;
    s.linesColorA=QColor(o.value("LinesColorA").toString(QStringLiteral("#ffffffff")));
    s.linesColorB=QColor(o.value("LinesColorB").toString(QStringLiteral("#ffffe600")));
    s.linesTime=time/1000.0;
    s.solidColor=QColor(o.value("SolidColor").toString());s.stops=effectStops(o.value("SpectrumGradient"));
    return s;
}

}
#endif
