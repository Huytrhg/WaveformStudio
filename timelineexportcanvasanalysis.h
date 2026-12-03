#ifndef WFS_TIMELINE_EXPORT_CANVAS_ANALYSIS_H
#define WFS_TIMELINE_EXPORT_CANVAS_ANALYSIS_H

#include "timelinespectrumframes.h"
#include "timelineexportprofile.h"
#include <QImage>
#include <QPainter>
#include <QString>
#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <new>

namespace WfsTimelineExport {
// OPT-3.5c: sampled diagnostic only. Production RGBA and the encoder
// contract never change. Compare the very same already-evaluated Bars layer
// on an opaque background; never touch borrowed decoder storage.
class CanvasFormatAnalysis {
public:
    static constexpr int Variants=4;
    static constexpr int MaxSamples=8;
    static constexpr int Interval=120;
    enum Phase {Storage,Input,Begin,Paint,End,Output,Total,PhaseCount};
    struct Result {
        quint64 completed=0,failed=0,timed=0,pixels=0,different=0,over1=0,alphaMismatch=0,rgbAbsSum=0;
        int maxError=0;
        std::array<WfsExportProfile::Ns,PhaseCount> elapsed{};
    };
    explicit CanvasFormatAnalysis(bool enabled=false):enabled_(enabled){}
    bool enabled()const{return enabled_;}
    bool select(){
        if(!enabled_)return false;
        ++eligible_;
        return selected_<MaxSamples && (eligible_-1)%Interval==0;
    }
    quint64 eligible()const{return eligible_;}
    quint64 selected()const{return selected_;}
    quint64 valid()const{return valid_;}
    quint64 skipped()const{return skipped_;}
    const Result &result(int index)const{return results_[std::size_t(index)];}

    void sample(const QImage &source,const QImage &reference,const WfsTimelineSpectrum::Layer &layer){
        ++selected_;
        // All byte-layout shortcuts require actual opaque pixels, not just
        // an opaque metadata hint. Check both images outside timed phases.
        if(source.size()!=reference.size() || source.isNull() ||
           source.width()>1920 || source.height()>1080 ||
           source.format()!=QImage::Format_RGBA8888 || reference.format()!=QImage::Format_RGBA8888 ||
           source.devicePixelRatio()!=1.0 || reference.devicePixelRatio()!=1.0 ||
           layer.settings.mode!=0 || !opaque(source) || !opaque(reference)){
            ++skipped_;return;
        }
        const bool warmup=valid_==0;
        const int rotation=int(valid_%Variants);
        ++valid_;
        for(int offset=0;offset<Variants;++offset){
            const int index=(rotation+offset)%Variants;
            try{
                if(!measure(index,source,reference,layer,warmup))++results_[index].failed;
            }catch(const std::bad_alloc &){
                ++results_[index].failed;
            }
        }
    }

    QString summary()const{
        QString out=QStringLiteral(
            "\nOPT-3.5c canvas analysis | mode: %1 | eligible: %2 | selected: %3 | valid: %4 | skipped: %5")
            .arg(enabled_?QStringLiteral("sampled diagnostics"):QStringLiteral("off"))
            .arg(eligible_).arg(selected_).arg(valid_).arg(skipped_);
        if(!enabled_)return out;
        out+=QStringLiteral(
            "\nProbe only; production RGBA output unchanged. First valid sample is warm-up (quality counted, timing excluded)."
            "\nTiming excludes pixel comparison and final temporary destruction; ARGB32 premultiplied includes both Qt conversions/allocations."
            "\nFormat | complete | failed | timed | storage | input copy/convert | begin | paint | end | output retag/convert | total (mean ms)"
            "\n");
        for(int i=0;i<Variants;++i){
            const auto &s=results_[i];
            out+=QStringLiteral("%1 | %2 | %3 | %4").arg(QString::fromLatin1(Names[i]))
                .arg(s.completed).arg(s.failed).arg(s.timed);
            for(const auto n:s.elapsed)
                out+=QStringLiteral(" | ")+(s.timed?QString::number(double(n)/s.timed/WfsExportProfile::NsPerMs,'f',3):QStringLiteral("-"));
            out+=QLatin1Char('\n');
        }
        out+=QStringLiteral("Format | compared pixels | different pixels | max channel delta >1 pixels | RGB MAE | max RGB channel delta | alpha mismatch\n");
        for(int i=0;i<Variants;++i){
            const auto &s=results_[i];
            out+=QStringLiteral("%1 | %2 | %3 | %4 | %5 | %6 | %7\n")
                .arg(QString::fromLatin1(Names[i])).arg(s.pixels).arg(s.different).arg(s.over1)
                .arg(s.pixels?QString::number(double(s.rgbAbsSum)/(3.0*s.pixels),'f',6):QStringLiteral("-"))
                .arg(s.maxError).arg(s.alphaMismatch);
        }
        const auto &control=results_[0];
        bool complete=valid_>0 && selected_==valid_+skipped_;
        for(const auto &s:results_)
            complete=complete && s.completed==valid_ && s.failed==0 && s.timed+1==s.completed;
        out+=QStringLiteral("Canvas analysis control: %1 | sample accounting: %2")
            .arg(!control.completed?QStringLiteral("NO SAMPLES"):
                 control.completed==valid_ && !control.failed && !control.different && !control.alphaMismatch?
                 QStringLiteral("PASS"):QStringLiteral("CHECK PIXELS"))
            .arg(!valid_?QStringLiteral("NO SAMPLES"):complete?QStringLiteral("PASS"):QStringLiteral("CHECK COUNTERS"));
        return out;
    }

private:
    using Ns=WfsExportProfile::Ns;
    static constexpr std::array<QImage::Format,Variants> Formats={
        QImage::Format_RGBA8888,QImage::Format_RGBX8888,
        QImage::Format_RGBA8888_Premultiplied,QImage::Format_ARGB32_Premultiplied};
    static constexpr std::array<const char*,Variants> Names={
        "RGBA8888 control","RGBX8888","RGBA8888 premultiplied","ARGB32 premultiplied"};
    static bool opaque(const QImage &image){
        for(int y=0;y<image.height();++y){
            const uchar *row=image.constScanLine(y);
            for(int x=0;x<image.width();++x)
                if(row[std::size_t(x)*4+3]!=255)return false;
        }
        return true;
    }
    static void compare(const QImage &candidate,const QImage &reference,Result &s){
        const std::size_t bytes=std::size_t(reference.width())*4;
        s.pixels+=quint64(reference.width())*quint64(reference.height());
        for(int y=0;y<reference.height();++y){
            const auto *a=candidate.constScanLine(y),*b=reference.constScanLine(y);
            if(std::memcmp(a,b,bytes)==0)continue;
            for(int x=0;x<reference.width();++x,a+=4,b+=4){
                const int r=std::abs(int(a[0])-int(b[0])),g=std::abs(int(a[1])-int(b[1])),
                    bl=std::abs(int(a[2])-int(b[2]));
                const int m=std::max({r,g,bl});
                const bool alpha=a[3]!=b[3];
                s.different+=m!=0 || alpha;s.over1+=m>1;s.alphaMismatch+=alpha;
                s.rgbAbsSum+=quint64(r+g+bl);s.maxError=std::max(s.maxError,m);
            }
        }
    }
    bool measure(int index,const QImage &source,const QImage &reference,
                 const WfsTimelineSpectrum::Layer &layer,bool warmup){
        const auto format=Formats[index];
        const bool convert=index==3;
        auto &s=results_[index];
        // Three byte-compatible scratch canvases, reused after warm-up.
        // ARGB32 uses Qt's allocating input/output conversions and charges
        // their full costs. This is not a hypothetical BGRA transport test.
        QImage converted,output;
        QImage &canvas=convert?converted:scratch_[index];
        std::array<Ns,PhaseCount> times{};
        const Ns start=WfsExportProfile::steadyNs();Ns last=start;
        const auto mark=[&](Phase phase){
            const auto now=WfsExportProfile::steadyNs();times[phase]=now-last;last=now;
        };
        if(!convert){
            if(canvas.size()!=source.size() || !canvas.isDetached())
                canvas=QImage(source.size(),format);
            else if(canvas.format()!=format && !canvas.reinterpretAsFormat(format))return false;
            if(canvas.isNull())return false;
        }
        mark(Storage);
        if(convert)canvas=source.convertToFormat(format);
        else{
            const auto bytes=std::size_t(source.width())*4;
            for(int y=0;y<source.height();++y)
                std::memcpy(canvas.scanLine(y),source.constScanLine(y),bytes);
        }
        if(canvas.isNull() || canvas.format()!=format)return false;
        mark(Input);
        QPainter painter;
        if(!painter.begin(&canvas))return false;
        painter.setRenderHint(QPainter::Antialiasing);painter.setRenderHint(QPainter::SmoothPixmapTransform);
        const QRectF rect(QPointF(0,0),QSizeF(source.size()));
        mark(Begin);
        SpectrumRenderer::paint(painter,rect,layer.bands,layer.settings,
            layer.settings.peakHold?layer.peaks:QVector<float>{});
        mark(Paint);
        if(!painter.end())return false;
        mark(End);
        if(convert)output=canvas.convertToFormat(QImage::Format_RGBA8888);
        else if(format!=QImage::Format_RGBA8888 &&
                !canvas.reinterpretAsFormat(QImage::Format_RGBA8888))return false;
        const QImage &result=convert?output:canvas;
        if(result.isNull() || result.size()!=reference.size() || result.format()!=QImage::Format_RGBA8888)return false;
        mark(Output);times[Total]=last-start;
        // Only opaque output can be losslessly retagged. Any unexpected
        // alpha change is visible in the comparison and disqualifies it.
        compare(result,reference,s);
        ++s.completed;
        if(!warmup){
            ++s.timed;
            for(int i=0;i<PhaseCount;++i)s.elapsed[i]+=times[i];
        }
        return true;
    }
    bool enabled_=false;
    quint64 eligible_=0,selected_=0,valid_=0,skipped_=0;
    std::array<QImage,3> scratch_{};
    std::array<Result,Variants> results_{};
};
} // namespace WfsTimelineExport
#endif
