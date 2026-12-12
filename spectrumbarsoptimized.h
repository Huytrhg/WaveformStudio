#ifndef WFS_SPECTRUM_BARS_OPTIMIZED_H
#define WFS_SPECTRUM_BARS_OPTIMIZED_H

#include "spectrumrenderer.h"
#include <QBrush>
#include <QElapsedTimer>
#include <array>
#include <functional>

namespace WfsOptimizedBars {
// Timeline-export only. Cache immutable layout/brushes, not pixels or
// animation/FFT state. One instance per FrameComposer; no preview globals.
class Renderer {
public:
    struct Stats {
        quint64 calls=0,empty=0,layoutHits=0,layoutMisses=0,paletteHits=0,paletteMisses=0,shapes=0;
        bool consistent()const{
            return layoutHits+layoutMisses+empty==calls &&
                paletteHits+paletteMisses+empty==calls;
        }
    };
    const Stats &stats()const{return stats_;}
    void paint(QPainter &p,const QRectF &stage,const QVector<float> &bands,
               const SpectrumRenderSettings &s,const QVector<float> &peaks={}){
        if(s.mode!=0){SpectrumRenderer::paint(p,stage,bands,s,peaks);return;}
        ++stats_.calls;
        if(bands.isEmpty()||stage.width()<2||stage.height()<2){++stats_.empty;return;}
        WfsSpectrumShapes::Settings geom;
        geom.mode=0;geom.positionX=s.positionX;geom.positionY=s.positionY;
        geom.scale=s.scale;geom.columns=s.columns;geom.height=s.height;geom.thickness=s.thickness;
        geom.glow=s.glow;geom.glowRadius=s.glowRadius;geom.glowIntensity=s.glowIntensity;
        geom.peakHold=s.peakHold;geom.referenceWidth=s.shapeReferenceWidth;
        if(layout_.prepare({stage.left(),stage.top(),stage.width(),stage.height()},geom,
                           int(bands.size()),int(peaks.size())))++stats_.layoutHits;
        else ++stats_.layoutMisses;
        preparePalette(s);
        // Same painter state, ordered shapes, alpha, clipping and raster
        // primitives as SpectrumRenderer::paint. No approximation/batching,
        // no transparent-primitive elision, no reordered halo blending.
        p.save();p.setRenderHint(QPainter::Antialiasing);p.setClipRect(stage);
        p.setOpacity(qBound(0,s.opacity,100)/100.0);
        p.setPen(Qt::NoPen);
        int previousBand=-1,halo=0;
        quint64 drawn=0;
        using WfsSpectrumShapes::Role;
        layout_.forEachBar(bands.constData(),peaks.constData(),[&](const WfsSpectrumShapes::Shape &shape){
            if(shape.band!=previousBand){previousBand=shape.band;halo=0;}
            const auto &brushes=brushes_[std::size_t(shape.band)];
            const QRectF r(shape.x,shape.y,shape.width,shape.height);
            p.setBrush(shape.role==Role::BarHalo?brushes.halos[std::size_t(halo++)]:brushes.core);
            if(shape.role==Role::Peak)p.drawRect(r);
            else p.drawRoundedRect(r,shape.radius,shape.radius,Qt::AbsoluteSize);
            ++drawn;
        });
        p.restore();stats_.shapes+=drawn;
    }
private:
    struct Brushes {QBrush core;std::array<QBrush,4> halos;};
    void preparePalette(const SpectrumRenderSettings &s){
        const bool gradient=s.gradient&&!s.stops.isEmpty();
        const int count=layout_.columns(),halos=layout_.halos();
        const qreal phase=gradient?s.gradientPhase:0;
        const bool colorMatch=gradient==gradient_ &&
            (gradient?(phase==phase_ && s.interpolation==interpolation_ && s.stops==stops_):
                      s.solidColor==solid_);
        if(paletteValid_ && count==paletteCount_ && halos==haloCount_ &&
           layout_.haloAlphas()==haloAlphas_ && colorMatch){
            ++stats_.paletteHits;return;
        }
        ++stats_.paletteMisses;
        paletteValid_=true;gradient_=gradient;phase_=phase;interpolation_=s.interpolation;
        solid_=s.solidColor;stops_=gradient?s.stops:QVector<QPair<qreal,QColor>>{};
        paletteCount_=count;haloCount_=halos;haloAlphas_=layout_.haloAlphas();
        for(int i=0;i<count;++i){
            // Preserve the exact existing interpolation (including QColor's
            // rounding/spec and reflected time-varying gradient phase).
            const QColor color=SpectrumRenderer::bandColor(i,count,s);
            auto &brush=brushes_[std::size_t(i)];
            brush.core=QBrush(color);
            for(int j=0;j<halos;++j){
                QColor tinted=color;tinted.setAlphaF(haloAlphas_[std::size_t(j)]);
                brush.halos[std::size_t(j)]=QBrush(tinted);
            }
        }
    }
    WfsSpectrumShapes::CachedBarsLayout layout_;
    std::array<Brushes,WfsSpectrumShapes::MaxColumns> brushes_{};
    bool paletteValid_=false,gradient_=false;
    int paletteCount_=0,haloCount_=0,interpolation_=0;
    qreal phase_=0;
    QColor solid_;
    QVector<QPair<qreal,QColor>> stops_;
    std::array<double,4> haloAlphas_{};
    Stats stats_;
};
struct ParityResult {
    QString status=QStringLiteral("not-run");
    int compared=0,exact=0,failedCase=-1;
    bool passed()const{return status==QStringLiteral("pass")&&compared==32&&exact==compared;}
    QString summary()const{
        return QStringLiteral("status=%1 | exact=%2/%3 | failedCase=%4")
            .arg(status).arg(exact).arg(compared).arg(failedCase);
    }
};
// Small, deterministic preflight at the actual output resolution. Not a
// timing benchmark; never publishes these pixels. Exact byte comparison
// including alpha. Repeated and changed keys exercise hit/miss paths.
inline ParityResult verify(const QSize &size,const std::function<bool()> &cancelled){
    ParityResult r;
    if(size.width()<2||size.height()<2||size.width()>3840||size.height()>2160){
        r.status=QStringLiteral("unsupported-size");return r;
    }
    Renderer candidate;
    for(int i=0;i<32;++i){
        if(cancelled()){r.status=QStringLiteral("cancelled");return r;}
        const int group=i/4,k=i%4;
        SpectrumRenderSettings s;
        s.shapeReferenceWidth=WfsSpectrumShapes::TimelineReferenceWidth;
        s.columns=group==1?128:group==3?8:group==2?96:64;
        s.gradient=group!=0;s.interpolation=group==3?2:group==6?0:1;
        s.gradientPhase=group==2||group==3?(-0.7+k*0.71):0.25;
        s.glow=group==0?0:group==3?3:group==4?100:75;
        s.glowRadius=group==4?100:50;
        s.glowIntensity=group==3?7:100;
        s.peakHold=group!=0;
        s.opacity=group==4?(k==0?0:100):73;
        s.solidColor=QColor(24,210,151,205);
        s.stops={{0.0,QColor(18,31,220,245)},{0.4,QColor(219,80,60,173)},{1.0,QColor(210,250,51)}};
        if(group==5){
            s.positionX=k%2?100:0;s.positionY=k<2?0:100;
            s.scale=20;s.height=1;s.thickness=12;
        }
        if(group==6){
            s.stops[1].second=QColor(50+k*45,110,170,150+k*20);
            s.shapeReferenceWidth=k%2?0:1920.0;
        }
        if(group==7){s.scale=50+k*10;s.height=50+k*20;s.thickness=20+k*20;}
        const int n=group==5?(k==0?1:k==1?7:64):group==7&&k==3?0:64;
        QVector<float> bands(n),peaks(group==5&&k==2?0:n);
        for(int j=0;j<n;++j)bands[j]=k==0?0.f:float((j*37+k*19)%101)/100.f;
        for(int j=0;j<peaks.size();++j)peaks[j]=std::min(1.0f,bands[j]+0.15f);
        QImage a(size,QImage::Format_RGBA8888);
        if(a.isNull()){r.status=QStringLiteral("allocation-failed");return r;}
        a.fill(QColor(21+i,47,109,255));
        {QPainter bg(&a);
         if(!bg.isActive()){r.status=QStringLiteral("painter-failed");return r;}
         bg.fillRect(QRect(0,size.height()/3,size.width(),size.height()/3),QColor(177,70,31));
         bg.fillRect(QRect(size.width()/3,0,size.width()/3,size.height()),QColor(38,149,200));}
        QImage b=a.copy();
        if(b.isNull()){r.status=QStringLiteral("allocation-failed");return r;}
        const QRectF stage(QPointF(0,0),QSizeF(size));
        {QPainter ref(&a),opt(&b);
         if(!ref.isActive()||!opt.isActive()){r.status=QStringLiteral("painter-failed");return r;}
         ref.setRenderHint(QPainter::SmoothPixmapTransform);opt.setRenderHint(QPainter::SmoothPixmapTransform);
         SpectrumRenderer::paint(ref,stage,bands,s,peaks);candidate.paint(opt,stage,bands,s,peaks);
         // Same painter, a second differently styled overlapping Bars layer.
         if(group==7 && k==2){
             s.gradient=false;s.opacity=46;s.glow=15;s.positionX=48;s.columns=47;
             SpectrumRenderer::paint(ref,stage,bands,s,peaks);candidate.paint(opt,stage,bands,s,peaks);
         }}
        ++r.compared;
        bool identical=true;
        for(int y=0;y<size.height();++y)
            if(std::memcmp(a.constScanLine(y),b.constScanLine(y),std::size_t(size.width())*4)!=0){identical=false;break;}
        if(!identical){r.status=QStringLiteral("pixel-mismatch");r.failedCase=i;return r;}
        ++r.exact;
    }
    r.status=candidate.stats().consistent()&&candidate.stats().layoutHits>0&&candidate.stats().paletteHits>0?
        QStringLiteral("pass"):QStringLiteral("cache-accounting-failed");
    return r;
}
} // namespace WfsOptimizedBars
#endif
