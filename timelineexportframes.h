#ifndef WFS_TIMELINE_EXPORT_FRAMES_H
#define WFS_TIMELINE_EXPORT_FRAMES_H
#include "timelineeffectplan.h"
#include "timelinevisualsettings.h"
#include "timelinespectrumfft.h"
#include "timelineaudiorules.h"
#include "effectprojectstate.h"
#include "spectrumexportframes.h"
#include <QByteArray>
#include <QJsonDocument>
#include <QtEndian>
#include <complex>
#include <map>
namespace WfsTimelineExport {
using WfsTimelineFft::FftSize;
using WfsTimelineFft::Pi;
using WfsAudioRules::SampleRate;
inline QVector<float> spectrumFromPcm(const QByteArray &pcm){
    const auto values=WfsTimelineFft::bands(reinterpret_cast<const unsigned char*>(pcm.constData()),std::size_t(pcm.size()));
    return QVector<float>(values.begin(),values.end());
}
using WfsTimelineVisual::effectStops;
using WfsTimelineVisual::spectrumClipSettings;
inline int number(const QJsonObject &o,const char *key){return o.value(QString::fromLatin1(key)).toInt();}
inline BokehExportSettings bokehSettings(const QJsonObject &o){
    const auto n=[&](const char *k){return number(o,k);};
    BokehExportSettings s;s.enabled=true;s.audioReactive=n("BokehAudioReactive")!=0;
    s.count=n("BokehCount");s.size=n("BokehSize");s.speed=n("BokehSpeed");s.opacity=n("BokehOpacity");
    s.sensitivity=n("BokehSensitivity");s.color=QColor(o.value("BokehColor").toString());
    s.secondaryColor=QColor(o.value("BokehSecondaryColor").toString());s.gradientEnabled=n("BokehGradientEnabled")!=0;
    s.shape=n("BokehShape");s.blur=n("BokehBlur");s.glow=n("BokehGlow");s.depth=n("BokehDepth");
    s.direction=n("BokehDirection");s.twinkle=n("BokehTwinkle");s.audioSmoothing=n("BokehAudioSmoothing");
    return s;
}
inline EffectOverlaySettings overlaySettings(const QJsonObject &o,const std::string &type){
    const auto n=[&](const char *k){return number(o,k);};
    EffectOverlaySettings s;
    if(type=="RainGlass"){
        s.rainGlassEnabled=true;s.rainCount=n("RainGlassCount");s.rainSize=n("RainGlassSize");
        s.rainSpeed=n("RainGlassSpeed");s.rainOpacity=n("RainGlassOpacity");s.rainStreakLength=n("RainGlassStreakLength");
        s.rainAudioReactive=n("RainGlassAudioReactive")!=0;s.rainAudioSensitivity=n("RainGlassSensitivity");
    }else if(type=="Particles"){
        s.particlesEnabled=true;s.particleCount=n("ParticleCount");s.particleSize=n("ParticleSize");
        s.particleSpeed=n("ParticleSpeed");s.particleOpacity=n("ParticleOpacity");s.particleGlow=n("ParticleGlow");
        s.particleTwinkle=n("ParticleTwinkle");s.particleSensitivity=n("ParticleSensitivity");
        s.particlesAudioReactive=n("ParticlesAudioReactive")!=0;s.particleRandomMotion=n("ParticleRandomMotion")!=0;
    }else if(type=="Glow"){
        s.glowEnabled=true;s.glowOpacity=n("EdgeGlowOpacity");s.glowRadius=n("EdgeGlowSpread");
        s.glowSensitivity=n("EdgeGlowSensitivity");s.glowSmoothing=n("EdgeGlowSmoothing");
        s.glowGradientSpeed=n("EdgeGlowGradientSpeed");s.glowGradientStops=effectStops(o.value("EdgeGlowGradient"));
    }
    return s;
}
class FrameComposer {
public:
    FrameComposer(const QSize &size,int fps,const WfsProject::Timeline &t)
        :size_(size),fps_(fps),effects_(WfsEffectPlan::build(t)),bokeh_(nullptr,{},size,fps)
    {
        for(const auto &item:effects_.items){
            const auto props=QJsonDocument::fromJson(QByteArray::fromStdString(item.properties)).object();
            QString error;
            if(!WfsEffects::validate(props,&error) ||
               !WfsEffects::validateAnimation(QString::fromStdString(item.type),item.animation))
                throw QStringLiteral("Invalid effect clip properties: ")+error;
            snapshots_.emplace(item.id,props);
        }
        for(const auto &track:t.tracks)if(WfsProject::effectiveTrackKind(track)=="Video")
            for(const auto &clip:track.clips){
                if(!WfsEffects::validateAnimation(QStringLiteral("Video"),clip.animation))
                    throw QStringLiteral("Invalid video animation.");
                if(!clip.animation.empty())videos_.emplace(clip.id,clip);
            }
    }
    bool needsBands(qint64 pos) const {return !effects_.at(pos).empty();}
    qint64 directFrames() const{return directFrames_;}
    QImage compose(const QImage &source,std::uint64_t videoId,qint64 pos,const QVector<float> &bands,bool knownOpaque=false){
        struct Active{const WfsEffectPlan::Item *item;QJsonObject properties;};
        std::vector<Active> active;
        for(const auto *item:effects_.at(pos))active.push_back({item,WfsEffects::animatedProperties(
            snapshots_.at(item->id),item->animation,pos-item->start,item->end-item->start)});
        const auto find=[&](const char *type)->const Active*{
            for(const auto &a:active)if(a.item->type==type)return &a;
            return nullptr;
        };
        const auto n=[](const Active *a,const char *key,int fallback=0){return a?number(a->properties,key):fallback;};
        qreal sum=0;
        for(float v:bands)sum+=qreal(v)*v;
        const qreal energy=bands.isEmpty()?0.0:qBound(0.0,qSqrt(sum/bands.size())*2.4,1.0);
        const qreal baselineRate=energy>baseline_?0.035:0.012;
        baseline_+=(energy-baseline_)*response(baselineRate,20);
        const qreal onset=qMax(0.0,energy-previous_);previous_=energy;
        const qreal transient=qBound(0.0,qMax(0.0,energy-baseline_)*2.4+onset*2.0,1.0);
        const auto *zoom=find("AudioZoom"),*shake=find("AudioShake"),*pulse=find("ExposurePulse"),*glow=find("Glow");
        const auto motion=[&](qreal old,int smoothing,bool isShake){
            const qreal s=smoothing/100.0;
            const qreal rate=transient>old?(isShake?0.85-s*0.25:0.70-s*0.27):(isShake?0.42-s*0.31:0.26-s*0.20);
            return old+(transient-old)*response(rate,20);
        };
        zoomEnergy_=motion(zoomEnergy_,n(zoom,"AudioZoomSmoothing",65),false);
        shakeEnergy_=motion(shakeEnergy_,n(shake,"AudioShakeSmoothing",70),true);
        pulseEnergy_+=(energy-pulseEnergy_)*response(1-n(pulse,"ExposureSmoothing",70)/100.0*0.90,20);
        glowEnergy_+=(energy-glowEnergy_)*response(1-n(glow,"EdgeGlowSmoothing",75)/100.0*0.90,20);
        const auto level=[](qreal v,int sensitivity){return qBound(0.0,v*(0.25+sensitivity/50.0),1.0);};
        const auto video=videos_.find(videoId);
        const auto transform=video==videos_.end()?WfsAnimation::VideoFrame{}:
            WfsAnimation::videoAt(video->second.animation,pos-video->second.timing.start,video->second.timing.duration);
        if(active.empty()){
            spectra_.clear();bokehId_=0;
            if(knownOpaque && transform==WfsAnimation::VideoFrame{} && source.size()==size_ &&
               source.format()==QImage::Format_RGBA8888){
                ++directFrames_;return source; // Borrowed decoder bytes remain alive through encoder.send().
            }
        }
        QImage image(size_,QImage::Format_RGBA8888);
        if(image.isNull())throw QStringLiteral("Cannot allocate export frame.");
        image.fill(Qt::black);
        QPainter p(&image);p.setRenderHint(QPainter::Antialiasing);p.setRenderHint(QPainter::SmoothPixmapTransform);
        const QRectF canvas(QPointF(0,0),QSizeF(size_));
        QRectF target=canvas;
        if(!source.isNull()){
            const qreal fit=qMin(qreal(size_.width())/source.width(),qreal(size_.height())/source.height());
            const QSizeF fitted(source.width()*fit,source.height()*fit);
            target=QRectF(canvas.center()-QPointF(fitted.width()/2,fitted.height()/2),fitted);

            qreal scale=1;
            if(zoom)scale+=0.16*n(zoom,"AudioZoomAmount")/100.0*level(zoomEnergy_,n(zoom,"AudioZoomSensitivity"));
            if(pulse)scale+=0.10*n(pulse,"ExposureZoomAmount")/100.0*level(pulseEnergy_,n(pulse,"ExposureSensitivity"));
            const qreal shakeLevel=shake?level(shakeEnergy_,n(shake,"AudioShakeSensitivity"))*n(shake,"AudioShakeAmount")/100.0:0;
            const qreal phase=pos/1000.0*(1+n(shake,"AudioShakeSpeed")*0.22);
            const qreal dx=qSin(phase*6.28318530718)*target.width()*0.025*shakeLevel*n(shake,"AudioShakeHorizontal")/100.0;
            const qreal dy=qCos(phase*7.3)*target.height()*0.025*shakeLevel*n(shake,"AudioShakeVertical")/100.0;
            if(shakeLevel>0.001)scale=qMax(scale,1.055);
            p.save();p.setClipRect(transform==WfsAnimation::VideoFrame{}?target:canvas);
            if(transform.transition==1 && transform.level<1){
                QRectF reveal=canvas;reveal.setWidth(canvas.width()*transform.level);p.setClipRect(reveal,Qt::IntersectClip);
            }
            p.setOpacity(transform.opacity/100.0*(transform.transition==0?transform.level:1.0));
            p.translate(target.center().x()+dx+canvas.width()*transform.x/100.0,
                        target.center().y()+dy+canvas.height()*transform.y/100.0);
            p.rotate(transform.rotation);p.scale(scale*transform.scale/100.0,scale*transform.scale/100.0);
            p.translate(-target.center());p.drawImage(target,source);p.restore();
        }
        if(const auto *a=find("Bokeh")){
            if(bokehId_!=a->item->id){bokeh_.reset();bokehId_=a->item->id;}
            bokeh_.paintBokehLayer(p,target,bands,(pos-a->item->start)/1000.0,bokehSettings(a->properties));
        }else bokehId_=0;
        if(const auto *a=find("RainGlass"))ambient_.paintRainGlass(p,target,overlaySettings(a->properties,a->item->type),
            (pos-a->item->start)/1000.0,pulseEnergy_);
        if(const auto *a=find("Particles"))ambient_.paintParticles(p,target,overlaySettings(a->properties,a->item->type),
            (pos-a->item->start)/1000.0,pulseEnergy_);
        if(pulse && !source.isNull()){
            const qreal alpha=0.28*n(pulse,"ExposureBrightnessAmount")/100.0*level(pulseEnergy_,n(pulse,"ExposureSensitivity"));
            p.fillRect(target,QColor(255,255,255,qBound(0,qRound(alpha*255),72)));
        }
        if(glow)EffectOverlayRenderer::paintGlow(p,target,overlaySettings(glow->properties,glow->item->type),
            glowEnergy_,(pos-glow->item->start)/1000.0);
        // All Spectrum layers use the shared CPU renderer, bottom to top.
        std::set<std::uint64_t> present;
        for(auto it=active.rbegin();it!=active.rend();++it)if(it->item->type=="Spectrum"){
            present.insert(it->item->id);auto &memory=spectra_[it->item->id];
            const auto s=spectrumClipSettings(it->properties,pos-it->item->start);
            if(memory.bands.size()!=bands.size()){memory.bands=bands;memory.peaks=bands;memory.holds.fill(0,bands.size());}
            for(int i=0;i<bands.size();++i){
                const float delta=bands[i]-memory.bands[i];
                const qreal rate=delta>0?0.52:(s.mode==1?0.08+0.92*s.curveReleaseSpeed/100.0:0.32);
                memory.bands[i]+=float(delta*response(rate,30));
                if(bands[i]>=memory.peaks[i]){memory.peaks[i]=bands[i];memory.holds[i]=qMax(1,qRound(fps_*0.264));}
                else if(memory.holds[i]>0)--memory.holds[i];
                else memory.peaks[i]=qMax(memory.bands[i],memory.peaks[i]-float(0.008*30/fps_));
            }
            SpectrumRenderer::paint(p,canvas,memory.bands,s,s.peakHold?memory.peaks:QVector<float>{});
        }
        for(auto it=spectra_.begin();it!=spectra_.end();)if(!present.count(it->first))it=spectra_.erase(it);else ++it;
        p.end();return image;
    }
private:
    qreal response(qreal rate,int updatesPerSecond)const{return 1-std::pow(1-rate,double(updatesPerSecond)/fps_);}
    struct Memory{QVector<float> bands,peaks;QVector<int> holds;};
    QSize size_;int fps_;
    WfsEffectPlan::Plan effects_;
    std::map<std::uint64_t,QJsonObject> snapshots_;
    std::map<std::uint64_t,WfsProject::Clip> videos_;
    std::map<std::uint64_t,Memory> spectra_;
    SpectrumExportFrames bokeh_;EffectOverlayRenderer ambient_;
    std::uint64_t bokehId_=0;
    qint64 directFrames_=0;
    qreal baseline_=0,previous_=0,zoomEnergy_=0,shakeEnergy_=0,pulseEnergy_=0,glowEnergy_=0;
};
}
#endif
