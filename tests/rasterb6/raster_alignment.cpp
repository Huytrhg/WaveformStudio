// Public QPainter reproduction independent of any WaveformStudio header.
#include "dispatch_check.h"
#include <QGuiApplication>
#include <QImage>
#include <QPainter>
#include <QRgba64>
#include <QElapsedTimer>
#include <array>
#include <cstdint>
#include <cstring>
#include <random>
#include <algorithm>

int main(int argc, char **argv) {
    QGuiApplication app(argc, argv);
    if (!normalAvx2()) return 2;
    std::mt19937 random(0x574653);
    unsigned cases=0, mismatches=0, changed=0;
    for (int sample=0; sample<64; ++sample) {
        const unsigned sa=1000+random()%63000, da=1000+random()%63000;
        const QRgba64 sv=QRgba64::fromRgba64(random()%(sa+1),random()%(sa+1),random()%(sa+1),sa);
        const QRgba64 dv=QRgba64::fromRgba64(random()%(da+1),random()%(da+1),random()%(da+1),da);
        for (int width : {1,3,4,5,7,16,17,65}) {
            QImage source(width,1,QImage::Format_RGBA64_Premultiplied);
            if (source.isNull()) return 2;
            std::fill_n(reinterpret_cast<QRgba64*>(source.scanLine(0)),width,sv);
            for (qreal opacity : {0.13,0.27,0.5,0.73,0.91}) {
                QRgba64 first{};
                for (int offset=0;offset<4;++offset) {
                    alignas(32) std::array<QRgba64,80> data;
                    data.fill(dv);
                    auto *bits=reinterpret_cast<uchar*>(data.data()+offset);
                    QImage dest(bits,width,1,qsizetype(width)*8,QImage::Format_RGBA64_Premultiplied);
                    if (dest.isNull()) return 2;
                    {
                        QPainter p(&dest);
                        if (!p.isActive()) return 2;
                        p.setCompositionMode(QPainter::CompositionMode_Source);
                        p.setOpacity(opacity);
                        p.drawImage(QPoint(0,0),source);
                    }
                    if (dest.constBits()!=bits) return 2;
                    const auto *pixels=reinterpret_cast<const QRgba64*>(dest.constBits());
                    if (!offset) first=pixels[0];
                    bool exact=true;
                    for (int x=0;x<width;++x) {
                        if (std::memcmp(&first,&pixels[x],8)!=0) {
                            if (mismatches<6 && exact)
                                std::cout << "WFS-B6 mismatch sample=" << sample << " width=" << width
                                          << " opacity=" << opacity << " offset=" << offset*8
                                          << " x=" << x << " first=0x" << std::hex << quint64(first)
                                          << " actual=0x" << quint64(pixels[x]) << std::dec << '\n';
                            exact=false;
                        }
                    }
                    for (int x=0;x<offset;++x) if (quint64(data[x])!=quint64(dv)) return 2;
                    for (int x=offset+width;x<int(data.size());++x)
                        if (quint64(data[x])!=quint64(dv)) return 2;
                    ++cases;
                    if (!exact) ++mismatches;
                    if (quint64(pixels[0])!=quint64(dv)) ++changed;
                }
            }
        }
    }
    if (cases!=10240 || !changed) return 2;
    std::cout << "WFS-B6 raster cases=" << cases << " mismatches=" << mismatches
              << " changed=" << changed << std::endl;
    // Informational microbenchmark only. This is not an Export benchmark.
    QImage src(1920,1080,QImage::Format_RGBA64_Premultiplied);
    QImage dst(src.size(),src.format());
    if (src.isNull() || dst.isNull()) return 2;
    src.fill(QColor(110,85,240,170));
    dst.fill(QColor(19,120,230,190));
    auto draw=[&](){
        QPainter p(&dst);
        if (!p.isActive()) return false;
        p.setCompositionMode(QPainter::CompositionMode_Source);
        p.setOpacity(0.43);
        p.drawImage(QPoint(0,0),src);
        return true;
    };
    for (int i=0;i<5;++i) if (!draw()) return 2;
    QElapsedTimer timer; timer.start();
    for (int i=0;i<60;++i) if (!draw()) return 2;
    std::cout << "WFS-B6 source microbenchmark msPerFrame=" << timer.nsecsElapsed()/60000000.0
              << " frames=60 resolution=1920x1080" << std::endl;
    return mismatches ? 1 : 0;
}
