#ifndef WFS_TIMELINE_EXPORT_FRAMES_H
#define WFS_TIMELINE_EXPORT_FRAMES_H
#include "timelineeffectplan.h"
#include "timelineexportprofile.h"
#include "spectrumbarsoptimized.h"
#include "timelineexportcanvasanalysis.h"
#include "timelinevisualsettings.h"
#include "timelinespectrumframes.h"
#include "timelineoverlayframes.h"
#include <functional>
#include "timelinespectrumfft.h"
#include "timelineaudiorules.h"
#include "effectprojectstate.h"
#include "spectrumexportframes.h"
#include <QByteArray>
#include <QJsonDocument>
#include <QtEndian>
#include <complex>
#include <cstring>
#include <map>
#include <limits>
#include <optional>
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
    FrameComposer(const QSize &size,int fps,const WfsProject::Timeline &t,
                  WfsExportProfile::Recorder *profile=nullptr,bool enableFastPath=true,bool analyzeCanvas=false,
                  bool enableContiguousCopy=false,bool enableOptimizedBars=false)
        :size_(size),effects_(WfsEffectPlan::build(t)),bokeh_(nullptr,{},size,fps),profile_(profile),
         enableFastPath_(enableFastPath),canvasAnalysis_(analyzeCanvas),enableContiguousCopy_(enableContiguousCopy),
         enableOptimizedBars_(enableOptimizedBars && !analyzeCanvas)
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
    qint64 fastBackgroundFrames() const{return fastBackgroundFrames_;}
    qint64 canvasAllocations() const{return canvasAllocations_;}
    qint64 canvasReuses() const{return canvasReuses_;}
    quint64 canvasCopyBytes() const{return canvasCopyBytes_;}
    bool contiguousCopyEnabled() const{return enableContiguousCopy_;}
    qint64 contiguousCopyFrames() const{return contiguousCopyFrames_;}
    qint64 rowCopyFrames() const{return rowCopyFrames_;}
    quint64 contiguousCopyBytes() const{return contiguousCopyBytes_;}
    quint64 rowCopyBytes() const{return rowCopyBytes_;}
    const CanvasFormatAnalysis &canvasAnalysis()const{return canvasAnalysis_;}
    const WfsOptimizedBars::Renderer::Stats &optimizedBarsStats()const{return bars_.stats();}
    using SampleAt=std::function<QVector<float>(qint64)>;
    using BandSampleAt=std::function<WfsTimelineSpectrum::Bands(qint64)>;
    const WfsTimelineSpectrum::RawProfile &rawAnalysisProfile()const{return spectra_.rawProfile();}
    std::size_t rawAnalysisSize()const{return spectra_.rawSize();}
    // Keep the existing eager/constant-band entry point for reference tests
    // and callers which explicitly provide current-frame bands.
    QImage compose(const QImage &source,std::uint64_t videoId,qint64 pos,const QVector<float> &bands,
                   bool knownOpaque=false,const SampleAt &sampleAt={},
                   const WfsTimelineSpectrum::LinesLevelAt &linesLevelAt={}){
        return composeImpl(source,videoId,pos,knownOpaque,[&](WfsTimelineSpectrum::Time at){
            return WfsTimelineSpectrum::fromVector(at==pos || !sampleAt?bands:sampleAt(at));
        },linesLevelAt);
    }
    // Production asks for the exact required timestamp only on a raw-cache
    // miss. Output fps does not cause additional off-grid FFT windows.
    QImage composeSampled(const QImage &source,std::uint64_t videoId,qint64 pos,bool knownOpaque,
                          const BandSampleAt &sampleAt,const WfsTimelineSpectrum::LinesLevelAt &linesLevelAt={}){
        return composeImpl(source,videoId,pos,knownOpaque,sampleAt,linesLevelAt);
    }
private:
    template<class Sample>
    QImage composeImpl(const QImage &source,std::uint64_t videoId,qint64 pos,bool knownOpaque,
                       Sample &&sample,const WfsTimelineSpectrum::LinesLevelAt &linesLevelAt){
        using WfsExportProfile::Scope;
        using WfsExportProfile::Stage;
        Scope composeTiming(profile_,Stage::Compose);
        Scope stateTiming(profile_,Stage::EffectState);
        struct Active{const WfsEffectPlan::Item *item;QJsonObject properties;};
        std::vector<Active> active;
        const auto activeItems=effects_.at(pos);
        for(const auto *item:activeItems)active.push_back({item,WfsEffects::animatedProperties(
            snapshots_.at(item->id),item->animation,pos-item->start,item->end-item->start)});
        const auto find=[&](const char *type)->const Active*{
            for(const auto &a:active)if(a.item->type==type)return &a;
            return nullptr;
        };
        const auto n=[](const Active *a,const char *key,int fallback=0){return a?number(a->properties,key):fallback;};
        using Kind=WfsTimelineOverlay::Kind;
        // Both consumers share the same raw FFT cache as Spectrum. Only
        // selected reactive overlays evaluate history; static overlays only
        // need their clip-local time.
        const auto overlayFrame=WfsTimelineOverlay::frameAt(overlays_,activeItems,pos,
            [&](WfsTimelineSpectrum::Time at){return spectra_.rawAt(at,sample);},
            [&](std::uint64_t id){return snapshots_.at(id);});
        const auto *zoom=find("AudioZoom"),*shake=find("AudioShake"),*pulse=find("ExposurePulse"),*glow=find("Glow");
        const auto level=WfsTimelineOverlay::level;
        const auto video=videos_.find(videoId);
        const auto transform=video==videos_.end()?WfsAnimation::VideoFrame{}:
            WfsAnimation::videoAt(video->second.animation,pos-video->second.timing.start,video->second.timing.duration);
        if(active.empty()){
            spectra_.retain({});bokehId_=0;
            if(knownOpaque && transform==WfsAnimation::VideoFrame{} && source.size()==size_ &&
               source.format()==QImage::Format_RGBA8888){
                ++directFrames_;return source; // Borrowed decoder bytes remain alive through encoder.send().
            }
        }
        // Only bypass the background draw for an opaque, exact-size, untransformed
        // RGBA frame. Keep geometry-changing effects on the reference path.
        const bool fastBackground=enableFastPath_ && knownOpaque && !source.isNull() &&
            source.size()==size_ && source.format()==QImage::Format_RGBA8888 &&
            source.devicePixelRatio()==1.0 && transform==WfsAnimation::VideoFrame{} &&
            !zoom && !shake && !pulse;
        const bool probeFrame=canvasAnalysis_.enabled() && fastBackground && active.size()==1 &&
            active.front().item->type=="Spectrum" && number(active.front().properties,"VisualMode")==0 &&
            size_.width()>=2 && size_.height()>=2 && size_.width()<=1920 && size_.height()<=1080 &&
            canvasAnalysis_.select();
        stateTiming.finish();
        Scope canvasTiming(profile_,Stage::Canvas);
        // Preserve the same owned RGBA canvas and reference drawing path.
        // Separate storage, data preparation and QPainter setup in the
        // profile; do not conflate them with the nested Canvas total.
        {
            Scope storage(profile_,Stage::CanvasStorage);
            if(canvasBuffer_.isNull() || !canvasBuffer_.isDetached()){
                canvasBuffer_=QImage(size_,QImage::Format_RGBA8888);
                ++canvasAllocations_;
            }else ++canvasReuses_;
            if(canvasBuffer_.isNull())throw QStringLiteral("Cannot allocate export frame.");
        }
        if(fastBackground){
            Scope copy(profile_,Stage::CanvasCopy);
            // Existing fastBackground eligibility and exclusive owned storage
            // are unchanged. Contiguous copy additionally requires tightly
            // packed, exact-size storage on BOTH sides. Never copy padding or
            // paint into borrowed source/held decoder bytes.
            constexpr qsizetype maxBytes=(std::numeric_limits<qsizetype>::max)();
            const qsizetype width=size_.width(),height=size_.height();
            if(width<=0 || height<=0 || width>maxBytes/4)
                throw QStringLiteral("Invalid export canvas row size.");
            const qsizetype rowBytes=width*4;
            if(height>maxBytes/rowBytes)
                throw QStringLiteral("Export canvas byte count overflow.");
            const qsizetype frameBytes=rowBytes*height;
            const qsizetype srcStride=source.bytesPerLine(),dstStride=canvasBuffer_.bytesPerLine();
            if(srcStride<rowBytes || dstStride<rowBytes ||
               source.sizeInBytes()/height<srcStride || canvasBuffer_.sizeInBytes()/height<dstStride)
                throw QStringLiteral("Invalid export canvas storage layout.");
            const bool contiguous=enableContiguousCopy_ &&
                srcStride==rowBytes && dstStride==rowBytes &&
                source.sizeInBytes()==frameBytes && canvasBuffer_.sizeInBytes()==frameBytes;
            if(contiguous){
                Scope method(profile_,Stage::CanvasCopyContiguous);
                auto *dst=canvasBuffer_.bits();
                const auto *src=source.constBits();
                if(!dst || !src)throw QStringLiteral("Missing export canvas data.");
                std::memcpy(dst,src,std::size_t(frameBytes));
                ++contiguousCopyFrames_;contiguousCopyBytes_+=quint64(frameBytes);
            }else{
                Scope method(profile_,Stage::CanvasCopyRows);
                for(int y=0;y<size_.height();++y)
                    std::memcpy(canvasBuffer_.scanLine(y),source.constScanLine(y),std::size_t(rowBytes));
                ++rowCopyFrames_;rowCopyBytes_+=quint64(frameBytes);
            }
            ++fastBackgroundFrames_;canvasCopyBytes_+=quint64(frameBytes);
        }else{
            Scope fill(profile_,Stage::CanvasFill);
            canvasBuffer_.fill(Qt::black);
        }
        QImage &image=canvasBuffer_;
        Scope painterBegin(profile_,Stage::PainterBegin);
        QPainter p(&image);p.setRenderHint(QPainter::Antialiasing);p.setRenderHint(QPainter::SmoothPixmapTransform);
        const QRectF canvas(QPointF(0,0),QSizeF(size_));
        QRectF target=canvas;
        if(!p.isActive())throw QStringLiteral("Cannot begin export painter.");
        painterBegin.finish();
        canvasTiming.finish();
        if(!source.isNull() && !fastBackground){
            Scope timing(profile_,Stage::Video);
            const qreal fit=qMin(qreal(size_.width())/source.width(),qreal(size_.height())/source.height());
            const QSizeF fitted(source.width()*fit,source.height()*fit);
            target=QRectF(canvas.center()-QPointF(fitted.width()/2,fitted.height()/2),fitted);

            qreal scale=1;
            if(zoom)scale+=0.16*n(zoom,"AudioZoomAmount")/100.0*level(overlayFrame.at(Kind::Zoom).energy,n(zoom,"AudioZoomSensitivity"));
            if(pulse)scale+=0.10*n(pulse,"ExposureZoomAmount")/100.0*level(overlayFrame.at(Kind::Pulse).energy,n(pulse,"ExposureSensitivity"));
            const qreal shakeLevel=shake?level(overlayFrame.at(Kind::Shake).energy,n(shake,"AudioShakeSensitivity"))*n(shake,"AudioShakeAmount")/100.0:0;
            const qreal phase=overlayFrame.at(Kind::Shake).seconds()*(1+n(shake,"AudioShakeSpeed")*0.22);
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
            Scope timing(profile_,Stage::Bokeh);
            if(bokehId_!=a->item->id){bokeh_.reset();bokehId_=a->item->id;}
            // Timeline Bokeh always receives its already evaluated shared
            // energy (>=0); the legacy raw-vector fallback is not consumed.
            bokeh_.paintBokehLayer(p,target,{},overlayFrame.at(Kind::Bokeh).seconds(),
                bokehSettings(a->properties),overlayFrame.at(Kind::Bokeh).energy);
        }else bokehId_=0;
        if(const auto *a=find("RainGlass")){
            Scope timing(profile_,Stage::Rain);
            ambient_.paintRainGlass(p,target,overlaySettings(a->properties,a->item->type),
                overlayFrame.at(Kind::Rain).seconds(),overlayFrame.at(Kind::Rain).energy);
        }
        if(const auto *a=find("Particles")){
            Scope timing(profile_,Stage::Particles);
            ambient_.paintParticles(p,target,overlaySettings(a->properties,a->item->type),
                overlayFrame.at(Kind::Particles).seconds(),overlayFrame.at(Kind::Particles).energy);
        }
        if(pulse && !source.isNull()){
            Scope timing(profile_,Stage::Exposure);
            const qreal alpha=0.28*n(pulse,"ExposureBrightnessAmount")/100.0*level(overlayFrame.at(Kind::Pulse).energy,n(pulse,"ExposureSensitivity"));
            p.fillRect(target,QColor(255,255,255,qBound(0,qRound(alpha*255),72)));
        }
        if(glow){
            Scope timing(profile_,Stage::Glow);
            EffectOverlayRenderer::paintGlow(p,target,overlaySettings(glow->properties,glow->item->type),
                overlayFrame.at(Kind::Glow).energy,overlayFrame.at(Kind::Glow).seconds());
        }
        // Spectrum uses the same 30Hz project-time state as Timeline Preview,
        // independent of encoder FPS. Production supplies intermediate and
        // history FFT windows; synthetic callers without a sampler supply a
        // constant target for the current compose call.

        std::optional<WfsTimelineSpectrum::Layer> analysisLayer;
        std::set<std::uint64_t> present;
        for(auto it=active.rbegin();it!=active.rend();++it)if(it->item->type=="Spectrum"){
            present.insert(it->item->id);
            Scope state(profile_,Stage::SpectrumState);
            const auto layer=WfsTimelineSpectrum::layerAt(spectra_,*it->item,
                snapshots_.at(it->item->id),pos,sample,true,linesLevelAt);
            state.finish();
            Scope paint(profile_,WfsExportProfile::spectrumStage(layer.settings.mode));
            const auto peaks=layer.settings.peakHold?layer.peaks:QVector<float>{};
            if(enableOptimizedBars_ && layer.settings.mode==0)
                bars_.paint(p,canvas,layer.bands,layer.settings,peaks);
            else SpectrumRenderer::paint(p,canvas,layer.bands,layer.settings,peaks);
            paint.finish();
            if(probeFrame)analysisLayer=layer;
        }
        spectra_.retain(present);
        WfsExportProfile::timed(profile_,Stage::PainterEnd,[&]{p.end();});
        if(analysisLayer){
            Scope probe(profile_,Stage::CanvasAnalysis);
            canvasAnalysis_.sample(source,image,*analysisLayer);
        }
        return image;
    }
private:
    QSize size_;
    WfsEffectPlan::Plan effects_;
    std::map<std::uint64_t,QJsonObject> snapshots_;
    std::map<std::uint64_t,WfsProject::Clip> videos_;
    WfsTimelineSpectrum::Bank spectra_;
    WfsTimelineOverlay::Bank overlays_;
    SpectrumExportFrames bokeh_;EffectOverlayRenderer ambient_;
    std::uint64_t bokehId_=0;
    qint64 directFrames_=0;
    WfsExportProfile::Recorder *profile_=nullptr;
    bool enableFastPath_=true;
    qint64 fastBackgroundFrames_=0;
    QImage canvasBuffer_;
    qint64 canvasAllocations_=0,canvasReuses_=0;
    quint64 canvasCopyBytes_=0;
    CanvasFormatAnalysis canvasAnalysis_;
    bool enableContiguousCopy_=false;
    qint64 contiguousCopyFrames_=0,rowCopyFrames_=0;
    quint64 contiguousCopyBytes_=0,rowCopyBytes_=0;
    bool enableOptimizedBars_=false;
    WfsOptimizedBars::Renderer bars_;

};
}
#endif
