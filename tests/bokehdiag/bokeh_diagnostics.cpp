// Diagnostic-only executable. Calls the unmodified production painters.
// No tolerance, excluded case, CPU feature override or production route change.
#include "bokehpreparedpaint.h"
#include <QGuiApplication>
#include <QCryptographicHash>
#include <QByteArrayView>
#include <QDataStream>
#include <QIODevice>
#include <QPicture>
#include <iostream>
#include <vector>
#include <stdexcept>

#if defined(_MSC_VER)
#define WFS_DIAG_NOINLINE __declspec(noinline)
#else
#define WFS_DIAG_NOINLINE __attribute__((noinline))
#endif

namespace {
using Particle = WfsOverlayVisual::BokehParticle;
using Renderer = WfsBokehPreparedPaint::Renderer;
using WfsBokehPreparedPaint::pixelDifference;
using WfsBokehPreparedPaint::copyPixels;

QByteArray digest(const QImage &image) {
    QCryptographicHash hash(QCryptographicHash::Sha256);
    for (int y = 0; y < image.height(); ++y)
        hash.addData(QByteArrayView(reinterpret_cast<const char *>(image.constScanLine(y)), image.width()*4));
    return hash.result().toHex();
}
QByteArray commands(const QPicture &picture) {
    return QByteArray(picture.data(), int(picture.size()));
}
void configure(QPainter &p, QPainter::CompositionMode mode) {
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    p.setCompositionMode(mode);
}
// A single shared call site for each route. Frozen commands remove motion
// evaluation from the repeated raster draws; this does not alter production.
WFS_DIAG_NOINLINE void draw(QPainter &p, int route, Renderer &renderer,
    const QRectF &area, const BokehExportSettings &s, qreal time, qreal energy,
    QImage &sprite, const std::vector<Particle> &frozen) {
    if (route == 0) {
        WfsBokehVisual::paint(p, area, s, time, energy, sprite);
    } else if (route == 1) {
        renderer.paint(p, area, s, time, energy, sprite);
    } else {
        p.save();
        p.setClipRect(area);
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);
        for (const auto &v : frozen) {
            p.setOpacity(v.opacity);
            p.drawImage(QRectF(area.left()+v.x, area.top()+v.y, v.diameter, v.diameter), sprite);
        }
        p.restore();
    }
}
int fixture(const QSize &size, QImage::Format format, QPainter::CompositionMode mode) {
    BokehExportSettings s;
    s.enabled = true; s.count = 100; s.opacity = 75; s.size = 12;
    s.twinkle = 0; s.direction = 0; s.shape = 0; s.gradientEnabled = false;
    s.blur = 70; s.glow = 60;
    s.color = QColor(169,217,255); s.secondaryColor = QColor(232,165,255);
    const qreal time = 0.25 + 10*1.73, energy = 0.0;
    const QRectF area(QPointF(0,0), QSizeF(size));
    QImage initial(size, format);
    if (initial.isNull()) throw std::runtime_error("initial allocation failed");
    initial.fill(QColor(19,43,97,255));
    {
        QPainter p(&initial);
        if (!p.isActive()) throw std::runtime_error("background painter failed");
        p.fillRect(QRect(0,0,size.width()/3,size.height()), QColor(71,143,29));
        p.fillRect(QRect(size.width()/2,size.height()/3,size.width()/2,size.height()/3), QColor(191,23,63));
    }
    QImage canvas = initial.copy();
    QImage sprite = WfsBokehVisual::createSprite(s);
    if (canvas.isNull() || sprite.isNull()) throw std::runtime_error("canvas/sprite allocation failed");
    const auto spriteHash = digest(sprite);
    const auto *storage = canvas.constBits();
    std::vector<Particle> frozen;
    WfsOverlayVisual::forEachBokeh(area.width(),area.height(),WfsBokehVisual::motion(s),time,energy,
        [&](const Particle &v) { frozen.push_back(v); });
    QByteArray motionBytes;
    QDataStream motionStream(&motionBytes, QIODevice::WriteOnly);
    for (const auto &v : frozen) motionStream << v.x << v.y << v.diameter << v.opacity;
    Renderer renderer;
    std::cout << "WFS-B3 fixture size=" << size.width() << 'x' << size.height()
              << " format=" << int(format) << " composition=" << int(mode)
              << " stride=" << canvas.bytesPerLine() << " particles=" << frozen.size()
              << " motionSha=" << QCryptographicHash::hash(motionBytes,QCryptographicHash::Sha256).toHex().constData()
              << " spriteSha=" << spriteHash.constData() << std::endl;
    auto render = [&](int route) {
        copyPixels(initial, canvas);
        if (canvas.constBits() != storage || !pixelDifference(initial,canvas).isEmpty())
            throw std::runtime_error("pristine restore/storage mismatch");
        {
            QPainter p(&canvas);
            if (!p.isActive()) throw std::runtime_error("painter failed");
            configure(p,mode);
            draw(p,route,renderer,area,s,time,energy,sprite,frozen);
        }
        if (canvas.constBits() != storage || digest(sprite) != spriteHash)
            throw std::runtime_error("destination storage/sprite changed");
    };
    int failures = 0;
    auto compare = [&](const char *name, const QImage &expected) {
        const auto difference = pixelDifference(expected,canvas);
        std::cout << "WFS-B3 " << name << " exact=" << difference.isEmpty()
                  << " detail=" << difference.toStdString() << std::endl;
        if (!difference.isEmpty()) ++failures;
    };
    render(0);
    const QImage reference = canvas.copy();
    if (reference.isNull()) throw std::runtime_error("reference snapshot failed");
    for (int repeat=0; repeat<3; ++repeat) { render(0); compare("reference/reference",reference); }
    render(1); compare("reference/candidate",reference);
    const QImage candidate = canvas.copy();
    if (candidate.isNull()) throw std::runtime_error("candidate snapshot failed");
    for (int repeat=0; repeat<3; ++repeat) { render(1); compare("candidate/candidate",candidate); }
    render(2); compare("reference/frozen",reference);
    const QImage frozenResult = canvas.copy();
    if (frozenResult.isNull()) throw std::runtime_error("frozen snapshot failed");
    for (int repeat=0; repeat<3; ++repeat) { render(2); compare("frozen/frozen",frozenResult); }
    // Serialized QPicture commands are independent diagnostic evidence only:
    // they use a recording paint device, not the production raster device.
    QByteArray referenceCommands;
    for (int route : {0,0,1,2}) {
        QPicture picture;
        {
            QPainter p(&picture);
            if (!p.isActive()) throw std::runtime_error("recording painter failed");
            configure(p,mode);
            draw(p,route,renderer,area,s,time,energy,sprite,frozen);
        }
        const auto data = commands(picture);
        if (referenceCommands.isEmpty()) referenceCommands = data;
        std::cout << "WFS-B3 recorded route=" << route << " exact=" << (data == referenceCommands)
                  << " bytes=" << data.size() << " sha="
                  << QCryptographicHash::hash(data,QCryptographicHash::Sha256).toHex().constData() << std::endl;
    }
    return failures;
}
}
int main(int argc, char **argv) {
    QGuiApplication app(argc,argv);
    std::cout << "WFS-B3 Qt=" << qVersion() << " reference repeatability diagnosis" << std::endl;
    int failures=0;
    try {
        for (const QSize size : {QSize(320,180),QSize(1280,720),QSize(1920,1080),QSize(3840,2160)}) {
            const auto parity=WfsBokehPreparedPaint::verify(size,[]{return false;});
            std::cout << "WFS-B3 original parity " << size.width() << 'x' << size.height()
                      << ' ' << parity.summary().toStdString() << std::endl;
            if (!parity.passed()) ++failures;
        }
        for (const QSize size : {QSize(1920,1080),QSize(3840,2160)})
            for (const auto format : {QImage::Format_RGBA8888,QImage::Format_ARGB32_Premultiplied})
                for (const auto mode : {QPainter::CompositionMode_Source,QPainter::CompositionMode_SourceOver})
                    failures += fixture(size,format,mode);
    } catch (const std::exception &e) {
        std::cerr << "WFS-B3 diagnostic setup failed: " << e.what() << std::endl;
        return 2;
    }
    std::cout << "WFS-B3 exact failures=" << failures << std::endl;
    return failures ? 1 : 0;
}
