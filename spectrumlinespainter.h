#ifndef WFS_SPECTRUM_LINES_PAINTER_H
#define WFS_SPECTRUM_LINES_PAINTER_H
#include "spectrumlinespolicy.h"
#include <QColor>
#include <QImage>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <vector>

namespace WfsLines {
// Rasterize just the stroke's support, with a bounded sampled Gaussian.
// Sigma is in canvas units; lower the mask resolution for wide halos
// rather than repeatedly blurring a full-size image. Core strokes remain
// full-resolution vector paths. Truncation at 3 sigma and mask sampling
// are intentional raster approximations to the reference Canvas shadow.
inline void shadow(QPainter &p,const QRectF &stage,const QPainterPath &path,
                   const QColor &color,double width,double sigma)
{
    if(sigma<=0.0||color.alpha()==0)return;
    const double pad=width*0.5+3.0*sigma+4.0;
    const QRectF roi=path.controlPointRect().adjusted(-pad,-pad,pad,pad)
        .intersected(stage.adjusted(-pad,-pad,pad,pad));
    if(roi.isEmpty())return;
    const double scale=std::min({1.0,4.0/sigma,640.0/roi.width(),360.0/roi.height()});
    const int w=std::clamp(int(std::ceil(roi.width()*scale)),1,640);
    const int h=std::clamp(int(std::ceil(roi.height()*scale)),1,360);
    struct Scratch {QImage mask,halo;std::vector<float> horizontal;};
    static thread_local Scratch scratch;
    const QSize size(w,h);
    if(scratch.mask.size()!=size)scratch.mask=QImage(size,QImage::Format_ARGB32_Premultiplied);
    if(scratch.halo.size()!=size)scratch.halo=QImage(size,QImage::Format_ARGB32_Premultiplied);
    if(scratch.mask.isNull()||scratch.halo.isNull())return;
    scratch.mask.fill(Qt::transparent);
    {
        QPainter mask(&scratch.mask);if(!mask.isActive())return;
        mask.setRenderHint(QPainter::Antialiasing,true);
        mask.scale(scale,scale);mask.translate(-roi.left(),-roi.top());
        mask.setBrush(Qt::NoBrush);
        mask.setPen(QPen(Qt::white,width,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        mask.drawPath(path);
    }
    const auto kernel=gaussian(sigma*scale);const int r=kernel.radius;
    scratch.horizontal.resize(std::size_t(w)*h);
    for(int y=0;y<h;++y){
        const auto *src=reinterpret_cast<const QRgb*>(scratch.mask.constScanLine(y));
        for(int x=0;x<w;++x){
            double sum=0;
            for(int j=std::max(-r,-x);j<=std::min(r,w-1-x);++j)
                sum+=kernel.weights[j+r]*qAlpha(src[x+j]);
            scratch.horizontal[std::size_t(y)*w+x]=float(sum);
        }
    }
    for(int y=0;y<h;++y){
        auto *dst=reinterpret_cast<QRgb*>(scratch.halo.scanLine(y));
        for(int x=0;x<w;++x){
            double sum=0;
            for(int j=std::max(-r,-y);j<=std::min(r,h-1-y);++j)
                sum+=kernel.weights[j+r]*scratch.horizontal[std::size_t(y+j)*w+x];
            const int a=std::clamp(int(std::lround(sum*color.alphaF())),0,255);
            dst[x]=qRgba((color.red()*a+127)/255,(color.green()*a+127)/255,
                         (color.blue()*a+127)/255,a);
        }
    }
    p.save();p.setRenderHint(QPainter::SmoothPixmapTransform,true);
    p.drawImage(QRectF(roi.topLeft(),QSizeF(w/scale,h/scale)),scratch.halo);p.restore();
}
inline QColor lighten(const QColor &color,double amount)
{
    const auto channel=[&](int v){return std::clamp(int(std::lround(v+(255-v)*amount)),0,255);};
    return QColor(channel(color.red()),channel(color.green()),channel(color.blue()),color.alpha());
}
inline void paint(QPainter &p,const QRectF &stage,const Geometry &g,
                  const QColor &a,const QColor &b,double referenceWidth)
{
    if(g.count<2)return;
    const double unit=referenceWidth>0?stage.width()/referenceWidth:1.0;
    p.setBrush(Qt::NoBrush);
    for(int k=0;k<4;++k){
        const auto &points=g.lines[k];const QColor color=k%2?b:a;
        if(color.alpha()==0)continue;
        QPainterPath path;path.moveTo(points[0].x,points[0].y);
        for(int i=1;i<g.count-1;++i)
            path.quadTo(QPointF(points[i].x,points[i].y),
                QPointF((points[i].x+points[i+1].x)*0.5,(points[i].y+points[i+1].y)*0.5));
        path.lineTo(points[g.count-1].x,points[g.count-1].y);
        const auto stroke=[&](double width,const QColor &c){
            p.setPen(QPen(c,width,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));p.drawPath(path);
        };
        shadow(p,stage,path,color,g.lineWidth,g.lineWidth*2.2*g.glowBoost/2.0);
        stroke(g.lineWidth,color);
        if(g.glowBoost>1.05){
            shadow(p,stage,path,color,g.lineWidth*1.05,g.lineWidth*3.4*g.glowBoost/2.0);
            stroke(g.lineWidth*1.05,color);
        }
        stroke(std::max(unit,g.lineWidth*0.4),g.glowBoost>1.05?
            lighten(color,std::min(0.85,(g.glowBoost-1.0)*0.7)):color);
    }
}
} // namespace WfsLines
#endif
