#ifndef WFS_BOKEH_PREPARED_PAINT_H
#define WFS_BOKEH_PREPARED_PAINT_H
#include "bokehvisuals.h"
#include "bokehpreparedmotion.h"
#include <QPaintEngine>
#include <QByteArray>
#include <QTransform>
#include <QString>
#include <cstring>
#include <functional>
namespace WfsBokehPreparedPaint {
struct Stats {
    std::uint64_t calls=0,empty=0,guarded=0,fallback=0,particles=0,drawn=0,culled=0;
};
class Renderer {
public:
    const Stats &stats()const{return stats_;}
    const WfsBokehPrepared::Stats &motionStats()const{return motion_.stats();}
    bool consistent()const{
        return stats_.calls==stats_.empty+stats_.guarded+stats_.fallback &&
            stats_.particles==stats_.drawn+stats_.culled &&
            motion_.stats().calls==stats_.guarded && motion_.stats().consistent();
    }
    void paint(QPainter &p,const QRectF &area,const BokehExportSettings &s,qreal time,qreal energy,QImage &sprite){
        ++stats_.calls;
        if(!s.enabled||area.isEmpty()||s.opacity<=0||s.count<=0){++stats_.empty;return;}
        const auto settings=WfsBokehVisual::motion(s);
        // Exact pixel preflight is required for the Timeline route. Also
        // independently guard the actual painter; never assume device-space
        // identity from the caller's world transform alone.
        if(!p.isActive()||!p.device()||!p.paintEngine()||p.paintEngine()->type()!=QPaintEngine::Raster||
           p.device()->devicePixelRatioF()!=1.0||!p.deviceTransform().isIdentity()||
           p.compositionMode()!=QPainter::CompositionMode_SourceOver||
           (!sprite.isNull()&&sprite.devicePixelRatio()!=1.0)||
           !std::isfinite(area.left())||!std::isfinite(area.top())||
           std::abs(area.left())>16384||std::abs(area.top())>16384||
           !WfsBokehPrepared::eligible(area.width(),area.height(),settings,time,energy)){
            ++stats_.fallback;WfsBokehVisual::paint(p,area,s,time,energy,sprite);return;
        }
        if(sprite.isNull())sprite=WfsBokehVisual::createSprite(s);
        if(sprite.isNull()){++stats_.empty;return;}
        ++stats_.guarded;
        p.save();p.setClipRect(area);p.setRenderHint(QPainter::SmoothPixmapTransform,true);
        motion_.visit(area.width(),area.height(),settings,time,energy,[&](const WfsOverlayVisual::BokehParticle &particle){
            ++stats_.particles;
            if(WfsBokehPrepared::outside(area.width(),area.height(),particle)){
                ++stats_.culled;return;
            }
            ++stats_.drawn;
            p.setOpacity(particle.opacity);
            p.drawImage(QRectF(area.left()+particle.x,area.top()+particle.y,
                               particle.diameter,particle.diameter),sprite);
        });
        p.restore();
    }
private:
    WfsBokehPrepared::Motion motion_;Stats stats_{};
};
// Exact comparison of all four stored bytes, including alpha and RGB
// under transparent pixels. No color conversion or tolerance is applied.
inline QString pixelDifference(const QImage &a,const QImage &b){
    if(a.isNull()||b.isNull()||a.size()!=b.size()||a.format()!=b.format()||
       a.depth()!=32||b.depth()!=32||a.devicePixelRatio()!=b.devicePixelRatio())
        return QStringLiteral("image-layout-mismatch");
    const auto rowBytes=std::size_t(a.width())*4;
    for(int y=0;y<a.height();++y){
        const auto *ar=a.constScanLine(y),*br=b.constScanLine(y);
        if(std::memcmp(ar,br,rowBytes)==0)continue;
        for(int x=0;x<a.width();++x){
            if(std::memcmp(ar+4*x,br+4*x,4)==0)continue;
            return QStringLiteral("x=%1,y=%2,left=%3,right=%4")
                .arg(x).arg(y)
                .arg(QString::fromLatin1(QByteArray(reinterpret_cast<const char*>(ar+4*x),4).toHex()))
                .arg(QString::fromLatin1(QByteArray(reinterpret_cast<const char*>(br+4*x),4).toHex()));
        }
    }
    return {};
}
inline void copyPixels(const QImage &source,QImage &dest){
    // Only called on the preflight's same-size, same-format 32-bit canvases.
    for(int y=0;y<source.height();++y)
        std::memcpy(dest.scanLine(y),source.constScanLine(y),std::size_t(source.width())*4);
}
struct Parity {
    static constexpr int Cases=12;
    QString status=QStringLiteral("not-run");
    int compared=0,exact=0,failedCase=-1;
    int fallbackExact=0,referenceCrossCanvasDifferences=0;
    QString detail,firstReferenceDifference;
    std::uint64_t guarded=0,prepared=0,culled=0,fallback=0;
    bool passed()const{return status==QStringLiteral("pass")&&compared==Cases&&exact==Cases&&
        guarded==9&&prepared==5&&fallback==3&&fallbackExact==3&&culled>0;}
    QString summary()const{
        auto result=QStringLiteral("status=%1 | exact=%2/%3 | guarded=%4/9 | prepared=%5/5 | fallback=%6/3 | culled=%7 | failedCase=%8")
            .arg(status).arg(exact).arg(compared).arg(qulonglong(guarded)).arg(qulonglong(prepared))
            .arg(qulonglong(fallback)).arg(qulonglong(culled)).arg(failedCase);
        result+=QStringLiteral(" | fallback exact replay=%1/3 | reference cross-canvas differences=%2")
            .arg(fallbackExact).arg(referenceCrossCanvasDifferences);
        if(!detail.isEmpty())result+=QStringLiteral(" | detail=")+detail;
        if(!firstReferenceDifference.isEmpty())result+=QStringLiteral(" | first reference difference=")+firstReferenceDifference;
        return result;
    }
};
// Test the actual production paint functions, at the requested output
// resolution. Three shapes, both sprite palettes, twinkle on/off, fractional
// fitted clips, opaque/alpha backgrounds, all directions, and three guarded
// Reference cases. No decoder, GPU, preview or encoder side effects.
inline Parity verify(const QSize &size,const std::function<bool()> &cancelled){
    Parity r;const int w=size.width(),h=size.height();
    if(w<32||h<32||w>3840||h>2160){r.status=QStringLiteral("unsupported-size");return r;}
    Renderer candidate;QImage refSprite,optSprite;int previousGroup=-1;
    for(int i=0;i<Parity::Cases;++i){
        if(cancelled()){r.status=QStringLiteral("cancelled");return r;}
        const int group=i<3?0:i<5?1:i<7?2:i<9?3:4;
        if(group!=previousGroup){refSprite=QImage();optSprite=QImage();previousGroup=group;}
        BokehExportSettings s;s.enabled=true;s.count=100;s.opacity=75;s.size=group>=2?12:35;
        s.shape=group==1?1:group==2?2:0;s.direction=group<4?group:0;
        s.twinkle=group>=2?0:22;s.gradientEnabled=group%2!=0;
        s.blur=group==1?0:70;s.glow=group==2?100:60;
        s.color=QColor(169,217,255);s.secondaryColor=QColor(232,165,255);
        QRectF area(0,0,w,h);
        if(group==1)area=QRectF(0.25,h*0.19+0.125,w-0.5,h*0.62-0.25);
        if(group==2)area=QRectF(w*0.31+0.25,0.125,w*0.38-0.5,h-0.25);
        QImage ref(size,QImage::Format_RGBA8888);
        if(ref.isNull()){r.status=QStringLiteral("allocation-failed");return r;}
        ref.fill(QColor(19,43,97,group==1?117:255));
        {
            QPainter bg(&ref);if(!bg.isActive()){r.status=QStringLiteral("painter-failed");return r;}
            bg.fillRect(QRect(0,0,w/3,h),QColor(71,143,29));
            bg.fillRect(QRect(w/2,h/3,w/2,h/3),QColor(191,23,63));
        }
        QImage actual=ref.copy();
        if(actual.isNull()){r.status=QStringLiteral("allocation-failed");return r;}
        if(i==11){ref.setDevicePixelRatio(2.0);actual.setDevicePixelRatio(2.0);}
        // Fallback cases must delegate to the reference painter. Preserve
        // their pristine bytes for a reference-only replay into the very same
        // destination storage. Independent QPainter raster canvases are
        // not assumed interchangeable for non-SourceOver composition.
        QImage initial;
        if(i>=9){
            initial=actual.copy();
            if(initial.isNull()){r.status=QStringLiteral("allocation-failed");return r;}
        }
        const qreal time=0.25+i*1.73,energy=qreal(i%5)/4.0;
        const auto configure=[&](QPainter &p){
            p.setRenderHint(QPainter::Antialiasing,true);
            p.setRenderHint(QPainter::SmoothPixmapTransform,true);
            if(i==9)p.translate(1.25,2.5);
            if(i==10)p.setCompositionMode(QPainter::CompositionMode_Source);
        };
        {
            QPainter p(&ref);if(!p.isActive()){r.status=QStringLiteral("painter-failed");return r;}
            configure(p);WfsBokehVisual::paint(p,area,s,time,energy,refSprite);
        }
        {
            QPainter p(&actual);if(!p.isActive()){r.status=QStringLiteral("painter-failed");return r;}
            configure(p);candidate.paint(p,area,s,time,energy,optSprite);
        }
        ++r.compared;r.guarded=candidate.stats().guarded;r.fallback=candidate.stats().fallback;
        r.prepared=candidate.motionStats().prepared;r.culled=candidate.stats().culled;
        if(refSprite.isNull()||optSprite.isNull()||!candidate.consistent()||
           r.guarded!=std::uint64_t(std::min(i+1,9))||r.fallback!=std::uint64_t(std::max(0,i-8))){
            r.status=QStringLiteral("route-mismatch");r.failedCase=i;return r;
        }
        const auto spriteDifference=pixelDifference(refSprite,optSprite);
        if(!spriteDifference.isEmpty()){
            r.status=QStringLiteral("sprite-mismatch");r.failedCase=i;r.detail=spriteDifference;return r;
        }
        const auto independentDifference=pixelDifference(ref,actual);
        if(i<9){
            // All nine eligible/optimized cases still require the original
            // independent-canvas, byte-exact result. Never replay to pardon
            // an optimized-route mismatch.
            if(!independentDifference.isEmpty()){
                r.status=QStringLiteral("pixel-mismatch");r.failedCase=i;r.detail=independentDifference;return r;
            }
        }else{
            // These cases used the actual Reference function, not optimized
            // motion/culling. Establish the reference result on the same
            // address, format, stride and sprite cache as the candidate.
            // Keep the candidate output in the existing reference canvas;
            // one additional pristine snapshot is sufficient.
            const auto *storage=actual.constBits();
            copyPixels(actual,ref);
            copyPixels(initial,actual);
            if(actual.constBits()!=storage||!pixelDifference(initial,actual).isEmpty()){
                r.status=QStringLiteral("fallback-replay-setup-failed");r.failedCase=i;return r;
            }
            {
                QPainter p(&actual);if(!p.isActive()){r.status=QStringLiteral("painter-failed");return r;}
                configure(p);WfsBokehVisual::paint(p,area,s,time,energy,optSprite);
            }
            if(actual.constBits()!=storage){
                r.status=QStringLiteral("fallback-replay-storage-changed");r.failedCase=i;return r;
            }
            const auto replayDifference=pixelDifference(ref,actual);
            if(!replayDifference.isEmpty()){
                r.status=QStringLiteral("fallback-pixel-mismatch");r.failedCase=i;r.detail=replayDifference;return r;
            }
            ++r.fallbackExact;
            if(!independentDifference.isEmpty()){
                // Proven exact fallback on the candidate's own canvas. The
                // independently painted Reference canvas differed from this
                // Reference-only replay. Report that fact, not a guessed
                // Qt/CPU/alpha/allocator root cause.
                ++r.referenceCrossCanvasDifferences;
                if(r.firstReferenceDifference.isEmpty())
                    r.firstReferenceDifference=QStringLiteral("case=%1,%2").arg(i).arg(independentDifference);
            }
        }
        ++r.exact;
    }
    r.status=QStringLiteral("pass");
    if(!r.passed())r.status=QStringLiteral("route-mismatch");
    return r;
}
} // namespace WfsBokehPreparedPaint
#endif
