#ifndef WFS_BOKEH_VISUALS_H
#define WFS_BOKEH_VISUALS_H
#include "overlayvisualmath.h"
#include <QColor>
#include <QImage>
#include <QPainter>
#include <QPainterPath>
#include <QPolygonF>
#include <QRectF>
#include <QRadialGradient>
#include <QtMath>

// Export-side snapshot of the Preview Bokeh controls. Animation is evaluated
// from output-frame time so the result is deterministic and independent of Preview.
struct BokehExportSettings {
    bool enabled = false;
    bool audioReactive = false;
    int count = 28, size = 35, speed = 35;
    int opacity = 55, sensitivity = 60;
    QColor color = QColor("#A9D9FF");
    QColor secondaryColor = QColor("#E8A5FF");
    bool gradientEnabled = false;
    int shape = 0, blur = 70, glow = 60;
    int depth = 45, direction = 0;
    int twinkle = 22, audioSmoothing = 65;
    int pulseSmoothing = 70;
};

namespace WfsBokehVisual {
inline QImage createSprite(const BokehExportSettings &s)
    {
        constexpr int diameter = 128;
        QImage sprite(diameter, diameter, QImage::Format_ARGB32_Premultiplied);
        if(sprite.isNull())return {};
        sprite.fill(Qt::transparent);
        QPainter painter(&sprite);
        painter.setRenderHint(QPainter::Antialiasing, true);
        const QPointF center(diameter / 2.0, diameter / 2.0);
        const qreal radius = diameter / 2.0;
        QPainterPath shape;
        if (s.shape == 1) {
            QPolygonF polygon;
            for (int i = 0; i < 6; ++i) {
                const qreal angle = qDegreesToRadians(i * 60.0 - 30.0);
                polygon << QPointF(center.x() + radius * 0.91 * qCos(angle),
                                   center.y() + radius * 0.91 * qSin(angle));
            }
            shape.addPolygon(polygon);
            shape.closeSubpath();
        } else if (s.shape == 2) {
            shape.moveTo(center.x(), center.y() + radius * 0.72);
            shape.cubicTo(center.x() - radius * 1.12, center.y() + radius * 0.05,
                          center.x() - radius * 0.82, center.y() - radius * 0.88,
                          center.x(), center.y() - radius * 0.38);
            shape.cubicTo(center.x() + radius * 0.82, center.y() - radius * 0.88,
                          center.x() + radius * 1.12, center.y() + radius * 0.05,
                          center.x(), center.y() + radius * 0.72);
        } else {
            shape.addEllipse(QRectF(2, 2, diameter - 4, diameter - 4));
        }
        QRadialGradient glow(center, radius);
        const qreal blur = s.blur / 100.0;
        const qreal glowAmount = s.glow / 100.0;
        QColor inner = s.color;
        inner.setAlpha(qBound(0, qRound(225 * (0.65 + glowAmount * 0.35)), 255));
        QColor outer = s.gradientEnabled
            ? s.secondaryColor : s.color;
        outer.setAlpha(qBound(0, qRound(150 * (0.4 + glowAmount * 0.6)), 255));
        QColor edge = outer;
        edge.setAlpha(qRound((1.0 - blur) * 65));
        QColor clear = outer;
        clear.setAlpha(0);
        glow.setColorAt(0.0, inner);
        glow.setColorAt(0.18 + (1.0 - blur) * 0.30, outer);
        glow.setColorAt(0.78 + (1.0 - blur) * 0.15, edge);
        glow.setColorAt(1.0, clear);
        painter.setPen(Qt::NoPen);
        painter.fillPath(shape, glow);
        painter.end();
        return sprite;
    }

inline WfsOverlayVisual::BokehMotion motion(const BokehExportSettings &s){
    return {s.count,s.size,s.speed,s.opacity,s.depth,s.direction,s.twinkle};
}
inline void paint(QPainter &p,const QRectF &area,const BokehExportSettings &s,
                  qreal time,qreal energy,QImage &sprite){
    if(!s.enabled || area.isEmpty() || s.opacity<=0 || s.count<=0)return;
    if(sprite.isNull())sprite=createSprite(s);
    if(sprite.isNull())return;
    p.save();p.setClipRect(area);p.setRenderHint(QPainter::SmoothPixmapTransform,true);
    WfsOverlayVisual::forEachBokeh(area.width(),area.height(),motion(s),time,energy,
        [&](const WfsOverlayVisual::BokehParticle &particle){
            p.setOpacity(particle.opacity);
            p.drawImage(QRectF(area.left()+particle.x,area.top()+particle.y,
                               particle.diameter,particle.diameter),sprite);
        });
    p.restore();
}
}
#endif
