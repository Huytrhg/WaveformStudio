#ifndef WFS_SPECTRUM_LINES_PAINTER_H
#define WFS_SPECTRUM_LINES_PAINTER_H
#include "spectrumlinespolicy.h"
#include "spectrumlinesblur.h"
#include <QBrush>
#include <QColor>
#include <QImage>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <array>
#include <vector>

namespace WfsLines {
using Gradient=std::array<QColor,49>;

inline QColor lighten(const QColor &color,double amount)
{
    const auto channel=[&](int v){return std::clamp(int(std::lround(v+(255-v)*amount)),0,255);};
    return QColor(channel(color.red()),channel(color.green()),channel(color.blue()),color.alpha());
}
struct StrokeStyle {
    QBrush core,mask,bright;
    QColor solid;
    const Gradient *gradient=nullptr;
    bool visible=false;
};
inline StrokeStyle style(const QColor &color,const Gradient *gradient,double x0,double x1,double amount)
{
    StrokeStyle s;s.solid=color;s.gradient=gradient;
    if(!gradient){
        s.visible=color.alpha()>0;
        s.core=QBrush(color);s.mask=QBrush(QColor(255,255,255,color.alpha()));
        s.bright=QBrush(lighten(color,amount));return s;
    }
    QLinearGradient core(x0,0,x1,0),mask(x0,0,x1,0),bright(x0,0,x1,0);
    for(std::size_t i=0;i<gradient->size();++i){
        const auto c=(*gradient)[i];const double f=double(i)/(gradient->size()-1);
        s.visible=s.visible||c.alpha()>0;
        core.setColorAt(f,c);mask.setColorAt(f,QColor(255,255,255,c.alpha()));
        bright.setColorAt(f,lighten(c,amount));
    }
    s.core=QBrush(core);s.mask=QBrush(mask);s.bright=QBrush(bright);return s;
}
inline QRgb tintAt(const StrokeStyle &s,double f)
{
    if(!s.gradient)return s.solid.rgb();
    const auto &colors=*s.gradient;const double at=std::clamp(f,0.0,1.0)*(colors.size()-1);
    const auto lo=std::size_t(at),hi=std::min(lo+1,colors.size()-1);
    const auto &a=colors[lo],&b=colors[hi];const double u=at-lo;
    const auto mix=[&](int x,int y){return int(std::lround(x+(y-x)*u));};
    return qRgb(mix(a.red(),b.red()),mix(a.green(),b.green()),mix(a.blue(),b.blue()));
}
struct Halo {
    QImage pixels;
    QRect active;
    QRectF target;
};
struct HaloBuffers {
    QImage mask;
    std::vector<WfsLinesBlur::Pixel> alpha,scratch;
    std::vector<std::uint32_t> sums;
    std::array<QRgb,WfsLinesBlur::MaxWidth> tint{};
    std::array<std::array<Halo,2>,2> upper;
};
// Grow in buckets, never shrink on a changing waveform's bounding box.
// Only active ROI pixels are rendered/read. Scratch is per consumer thread.
inline bool ensureImage(QImage &image,int w,int h)
{
    if(image.isNull()||image.width()<w||image.height()<h){
        const int width=std::min(WfsLinesBlur::MaxWidth,((std::max(w,image.width())+31)/32)*32);
        const int height=std::min(WfsLinesBlur::MaxHeight,((std::max(h,image.height())+31)/32)*32);
        image=QImage(width,height,QImage::Format_ARGB32_Premultiplied);
    }
    return !image.isNull();
}
inline QRectF mirrored(const QRectF &r,double cy){return QRectF(r.left(),2*cy-r.bottom(),r.width(),r.height());}
inline void prepareShadow(HaloBuffers &b,Halo &halo,const QRectF &stage,const QPainterPath &path,
                          const StrokeStyle &s,double width,double sigma,double cy,double x0,double x1)
{
    halo.active=QRect();
    if(!s.visible||sigma<=0||!std::isfinite(sigma))return;
    const QRectF bounds=path.controlPointRect().adjusted(-width*0.5,-width*0.5,width*0.5,width*0.5);
    if(bounds.isEmpty())return;
    // Reserve both sides for the full sampled kernel support and AA.
    // Use an uncropped upper ROI: even an off-stage upper curve can have
    // an on-stage reflected lower halo.
    constexpr double margin=28.0;
    const double scale=std::min({1.0,4.0/sigma,
        (WfsLinesBlur::MaxWidth-margin)/bounds.width(),
        (WfsLinesBlur::MaxHeight-margin)/bounds.height()});
    if(!std::isfinite(scale)||scale<=0)return;
    const auto kernel=WfsLinesBlur::plan(sigma*scale);
    const double pad=(kernel.support+2)/scale;
    const QRectF roi=bounds.adjusted(-pad,-pad,pad,pad);
    const int w=std::clamp(int(std::ceil(roi.width()*scale)),1,WfsLinesBlur::MaxWidth);
    const int h=std::clamp(int(std::ceil(roi.height()*scale)),1,WfsLinesBlur::MaxHeight);
    const QRectF target(roi.topLeft(),QSizeF(w/scale,h/scale));
    if(!stage.intersects(target)&&!stage.intersects(mirrored(target,cy)))return;
    if(!ensureImage(b.mask,w,h)||!ensureImage(halo.pixels,w,h))return;
    for(int y=0;y<h;++y)std::fill_n(reinterpret_cast<QRgb*>(b.mask.scanLine(y)),w,QRgb(0));
    {
        QPainter mask(&b.mask);if(!mask.isActive())return;
        mask.setClipRect(QRect(0,0,w,h));mask.setRenderHint(QPainter::Antialiasing,true);
        mask.scale(scale,scale);mask.translate(-roi.left(),-roi.top());
        mask.setBrush(Qt::NoBrush);
        mask.setPen(QPen(s.mask,width,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        mask.drawPath(path);
    }
    b.alpha.resize(std::size_t(w)*h);
    for(int y=0;y<h;++y){
        const auto *src=reinterpret_cast<const QRgb*>(b.mask.constScanLine(y));
        for(int x=0;x<w;++x)b.alpha[std::size_t(y)*w+x]=WfsLinesBlur::Pixel(qAlpha(src[x])*257);
    }
    if(!WfsLinesBlur::blur(b.alpha,b.scratch,w,h,kernel,b.sums))return;
    // Blur coverage only, then tint horizontally. With Gradient this
    // approximates a colored shadow without blurring three RGB planes.
    for(int x=0;x<w;++x)b.tint[x]=tintAt(s,(roi.left()+(x+0.5)/scale-x0)/std::max(1e-9,x1-x0));
    for(int y=0;y<h;++y){
        auto *dst=reinterpret_cast<QRgb*>(halo.pixels.scanLine(y));
        for(int x=0;x<w;++x){
            const int a=(b.alpha[std::size_t(y)*w+x]+128)/257;
            const QRgb c=b.tint[x];
            dst[x]=qRgba((qRed(c)*a+127)/255,(qGreen(c)*a+127)/255,(qBlue(c)*a+127)/255,a);
        }
        // Guard bilinear sampling at the active source rectangle edge.
        if(w<halo.pixels.width())dst[w]=0;
    }
    if(h<halo.pixels.height())std::fill_n(reinterpret_cast<QRgb*>(halo.pixels.scanLine(h)),
        std::min(w+1,halo.pixels.width()),QRgb(0));
    halo.target=target;halo.active=QRect(0,0,w,h);
}
inline void drawShadow(QPainter &p,const Halo &halo,bool lower,double cy)
{
    if(halo.active.isEmpty())return;
    p.save();p.setRenderHint(QPainter::SmoothPixmapTransform,true);
    if(lower){p.translate(0,2*cy);p.scale(1,-1);}
    p.drawImage(halo.target,halo.pixels,QRectF(halo.active));p.restore();
}
inline void paint(QPainter &p,const QRectF &stage,const Geometry &g,
                  const QColor &a,const QColor &b,double referenceWidth,const Gradient *gradient=nullptr)
{
    if(g.count<2)return;
    const double unit=referenceWidth>0?stage.width()/referenceWidth:1.0;
    const double cy=g.lines[0][0].y,x0=g.lines[0][0].x,x1=g.lines[0][g.count-1].x;
    const double bright=g.glowBoost>1.05?std::min(0.85,(g.glowBoost-1.0)*0.7):0.0;
    const bool second=g.glowBoost>1.05;
    const std::array<StrokeStyle,2> styles={style(a,gradient,x0,x1,bright),style(b,gradient,x0,x1,bright)};
    static thread_local HaloBuffers buffers;
    for(auto &pair:buffers.upper)for(auto &halo:pair)halo.active=QRect();
    p.setBrush(Qt::NoBrush);
    for(int k=0;k<4;++k){
        const auto &points=g.lines[k];const auto &s=styles[k%2];
        if(!s.visible)continue;
        QPainterPath path;path.moveTo(points[0].x,points[0].y);
        for(int i=1;i<g.count-1;++i)
            path.quadTo(QPointF(points[i].x,points[i].y),
                QPointF((points[i].x+points[i+1].x)*0.5,(points[i].y+points[i+1].y)*0.5));
        path.lineTo(points[g.count-1].x,points[g.count-1].y);
        const auto stroke=[&](double width,const QBrush &brush){
            p.setPen(QPen(brush,width,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));p.drawPath(path);
        };
        auto &halos=buffers.upper[k%2];const bool lower=k>=2;
        // Exactly the same A-top, B-top, A-bottom, B-bottom paint order.
        // Reflected lower halos reuse upper coverage; vector cores are
        // always drawn at full target resolution.
        if(!lower)prepareShadow(buffers,halos[0],stage,path,s,g.lineWidth,g.lineWidth*2.2*g.glowBoost/2.0,cy,x0,x1);
        drawShadow(p,halos[0],lower,cy);stroke(g.lineWidth,s.core);
        if(second){
            if(!lower)prepareShadow(buffers,halos[1],stage,path,s,g.lineWidth*1.05,g.lineWidth*3.4*g.glowBoost/2.0,cy,x0,x1);
            drawShadow(p,halos[1],lower,cy);stroke(g.lineWidth*1.05,s.core);
        }
        stroke(std::max(unit,g.lineWidth*0.4),s.bright);
    }
}
} // namespace WfsLines
#endif
