#include "timelineexportframes.h"
#include "timelineexportgpu.h"
#include "spectrumlinesaudio.h" // reference algorithm fixtures
#include <QtTest/QtTest>
#include <QImage>
#include <QColor>

using namespace WfsTimelineExport;
class TimelineExportFramesTest : public QObject {
    Q_OBJECT
private:
    static WfsProject::Clip spectrum(std::uint64_t id,WfsProject::Time start,WfsProject::Time duration,int mode){
        WfsProject::Clip clip;clip.id=id;clip.name="Spectrum";clip.effectType="Spectrum";clip.color="#ff9988aa";
        clip.timing={start,duration,0,0};
        auto props=WfsEffects::defaultProperties();props["VisualMode"]=mode;
        props["PositionY"]=50;props["OpacityPercent"]=100;props["ColorMode"]=1;props["SolidColor"]="#ff00ff00";
        clip.effectJson=QJsonDocument(props).toJson(QJsonDocument::Compact).toStdString();return clip;
    }
    static bool differs(const QImage &a,const QImage &b){return a!=b;}
private slots:
    void profileDoesNotChangeFrames(){
        using namespace WfsExportProfile;
        const QSize size(320,180);
        QImage source(size,QImage::Format_RGBA8888);source.fill(Qt::red);
        const QVector<float> bands(64,0.65f);
        for(int mode=0;mode<5;++mode){
            auto doc=WfsProject::emptyDocument();
            doc.timeline.tracks[2].clips={spectrum(1,17,3000,mode)};
            Recorder recorder;
            FrameComposer normal(size,30,doc.timeline),measured(size,30,doc.timeline,&recorder);
            const FrameComposer::SampleAt sample=[&](qint64 at){
                QVector<float> values(64);for(int i=0;i<64;++i)values[i]=float((at/37+i*13)%101)/100;
                return values;
            };
            const WfsTimelineSpectrum::LinesLevelAt activity=[](qint64,qint64,int){return 0.5;};
            for(qint64 at:{100,500,1200,2000}){
                QCOMPARE(measured.compose(source,0,at,bands,true,sample,activity),
                         normal.compose(source,0,at,bands,true,sample,activity));
            }
            QCOMPARE(recorder.at(Stage::Compose).calls,Ns(4));
            QCOMPARE(recorder.at(spectrumStage(mode)).calls,Ns(4));
            QCOMPARE(recorder.selfTotal(),recorder.at(Stage::Compose).total);
        }
        auto doc=WfsProject::emptyDocument();Recorder recorder;
        FrameComposer measured(size,30,doc.timeline,&recorder);
        const auto direct=measured.compose(source,0,0,{},true);
        QVERIFY(direct.constBits()==source.constBits());
        QCOMPARE(recorder.at(Stage::Canvas).calls,Ns(0));
        const auto gap=measured.compose(QImage(),0,0,{});
        QCOMPARE(gap.pixelColor(10,10),QColor(Qt::black));
        QCOMPARE(recorder.at(Stage::Canvas).calls,Ns(1));
    }
    void fastBackgroundParityAndOwnership(){
        using namespace WfsExportProfile;
        const QSize size(160,90);
        QImage original(size,QImage::Format_RGBA8888);
        for(int y=0;y<size.height();++y)for(int x=0;x<size.width();++x)
            original.setPixelColor(x,y,QColor(x%255,y%255,(x+y)%255));
        const QImage snapshot=original.copy();
        // Match the export worker's read-only view of borrowed decoder storage.
        const QImage source(original.constBits(),size.width(),size.height(),
                            original.bytesPerLine(),QImage::Format_RGBA8888);
        for(int mode=0;mode<5;++mode){
            auto doc=WfsProject::emptyDocument();
            doc.timeline.tracks[2].clips={spectrum(1,0,3000,mode)};
            Recorder recorder;
            FrameComposer fast(size,30,doc.timeline,&recorder),reference(size,30,doc.timeline,nullptr,false);
            const QVector<float> bands(64,0.65f);
            const auto first=fast.compose(source,0,100,bands,true);
            QCOMPARE(first,reference.compose(source,0,100,bands,true));
            QVERIFY(first.constBits()!=source.constBits());
            const auto retained=first.copy();
            for(qint64 at:{200,300,400}){
                QCOMPARE(fast.compose(source,0,at,bands,true),
                         reference.compose(source,0,at,bands,true));
                QCOMPARE(source,snapshot);
                QCOMPARE(first,retained);
            }
            QCOMPARE(fast.fastBackgroundFrames(),qint64(4));
            QCOMPARE(recorder.at(Stage::Video).calls,Ns(0));
            QCOMPARE(recorder.selfTotal(),recorder.at(Stage::Compose).total);
            const auto alpha=source.copy();
            QCOMPARE(fast.compose(alpha,0,500,bands,false),
                     reference.compose(alpha,0,500,bands,false));
            QCOMPARE(fast.compose(source.scaled(80,45),0,600,bands,true),
                     reference.compose(source.scaled(80,45),0,600,bands,true));
            QCOMPARE(fast.compose(QImage(),0,700,bands,false),
                     reference.compose(QImage(),0,700,bands,false));
            QCOMPARE(fast.fastBackgroundFrames(),qint64(4));
        }
    }
    void gpuBarsRoutingAndFallback(){
        using namespace WfsExportProfile;
        const QSize size(160,90);
        QImage original(size,QImage::Format_RGBA8888);original.fill(QColor(17,49,193));
        const QImage snapshot=original.copy();
        const QImage source(original.constBits(),size.width(),size.height(),
                            original.bytesPerLine(),QImage::Format_RGBA8888);
        const QVector<float> bands(64,0.7f);
        const FrameComposer::SampleAt sample=[](qint64 at){
            QVector<float> result(64);
            for(int i=0;i<64;++i)result[i]=float((at/37+i*13)%101)/100;
            return result;
        };
        auto doc=WfsProject::emptyDocument();
        doc.timeline.tracks[2].clips={spectrum(1,0,1000,0),spectrum(2,1000,1000,1)};
        Recorder recorder;int attempts=0;
        FrameComposer::GpuBars fake=[&](const QImage &input,const WfsTimelineSpectrum::Layer &layer)->QImage{
            if(++attempts==2)return {}; // fail after one successful frame
            QImage result=input.copy();QPainter p(&result);
            p.setRenderHint(QPainter::Antialiasing);p.setRenderHint(QPainter::SmoothPixmapTransform);
            SpectrumRenderer::paint(p,QRectF(result.rect()),layer.bands,layer.settings,
                                    layer.settings.peakHold?layer.peaks:QVector<float>{});
            p.end();return result;
        };
        FrameComposer candidate(size,30,doc.timeline,&recorder,true,fake);
        FrameComposer cpu(size,30,doc.timeline);
        const auto first=candidate.compose(source,0,100,bands,true,sample);
        QCOMPARE(first,cpu.compose(source,0,100,bands,true,sample));
        const auto retained=first.copy();
        // Failure must fall back using the same layer, and disable future GPU
        // attempts without altering FFT state, source, or retained output.
        for(qint64 at:{200,300,1200,2200}){
            QCOMPARE(candidate.compose(source,0,at,bands,true,sample),
                     cpu.compose(source,0,at,bands,true,sample));
            QCOMPARE(first,retained);QCOMPARE(original,snapshot);
        }
        QCOMPARE(attempts,2);
        QCOMPARE(candidate.gpuCandidates(),qint64(3));
        QCOMPARE(candidate.gpuFrames(),qint64(1));
        QCOMPARE(candidate.gpuFailedFrames(),qint64(1));
        QCOMPARE(candidate.gpuSkippedAfterFailure(),qint64(1));
        QCOMPARE(candidate.gpuIneligibleFrames(),qint64(1));
        QCOMPARE(candidate.fastBackgroundFrames(),qint64(3));
        QCOMPARE(candidate.directFrames(),qint64(1));
        QCOMPARE(recorder.at(Stage::GpuCompose).calls,Ns(2));
        QCOMPARE(recorder.at(Stage::SpectrumState).calls,Ns(4));
        QCOMPARE(recorder.selfTotal(),recorder.at(Stage::Compose).total);

        // An otherwise eligible Bars clip on a gap, non-opaque source or
        // different size must not attempt the GPU.
        Recorder bypassProfile;int bypassAttempts=0;
        FrameComposer bypass(size,30,doc.timeline,&bypassProfile,true,
            [&](const QImage &,const WfsTimelineSpectrum::Layer &)->QImage{++bypassAttempts;return {};});
        FrameComposer bypassCpu(size,30,doc.timeline);
        const QImage smaller=source.scaled(80,45);
        QCOMPARE(bypass.compose(QImage(),0,100,bands,false,sample),
                 bypassCpu.compose(QImage(),0,100,bands,false,sample));
        QCOMPARE(bypass.compose(source,0,200,bands,false,sample),
                 bypassCpu.compose(source,0,200,bands,false,sample));
        QCOMPARE(bypass.compose(smaller,0,300,bands,true,sample),
                 bypassCpu.compose(smaller,0,300,bands,true,sample));
        QCOMPARE(bypassAttempts,0);QCOMPARE(bypass.gpuIneligibleFrames(),qint64(3));
        QCOMPARE(bypassProfile.at(Stage::GpuCompose).calls,Ns(0));
    }
    void gpuBarsHardwareReadback(){
#ifndef Q_OS_WIN
        QSKIP("D3D11 hardware test is Windows only.");
#else
        using namespace WfsExportProfile;
        Recorder recorder;
        GpuBarsCompositor gpu(&recorder,true);
        const QSize size(160,90);
        const QColor background(17,49,193);
        QImage source(size,QImage::Format_RGBA8888);source.fill(background);
        const auto snapshot=source.copy();
        WfsTimelineSpectrum::Layer layer;
        layer.settings.mode=0;layer.settings.columns=8;layer.settings.scale=80;
        layer.settings.positionY=75;layer.settings.opacity=100;layer.settings.gradient=false;
        layer.settings.solidColor=QColor(0,255,0);layer.settings.glow=0;layer.settings.peakHold=false;
        layer.bands=QVector<float>(64,0.7f);
        const auto first=timed(&recorder,Stage::GpuCompose,[&]{return gpu.render(source,layer);});
        if(!gpu.hardwareDevice())QSKIP(qPrintable(gpu.error()));
        QVERIFY2(!first.isNull(),qPrintable(gpu.error()));
        QCOMPARE(first.format(),QImage::Format_RGBA8888);
        QCOMPARE(first.size(),size);QCOMPARE(first.pixelColor(0,0),background);
        QCOMPARE(source,snapshot);QVERIFY(first.constBits()!=source.constBits());
        QPoint center;
        bool found=false;
        SpectrumRenderer::forEachShape(QRectF(source.rect()),layer.bands,layer.settings,{},
            [&](const QRectF &bounds,const QColor &,qreal,WfsSpectrumShapes::Role role){
                if(!found && role==WfsSpectrumShapes::Role::Bar){center=bounds.center().toPoint();found=true;}
            });
        QVERIFY(found);QCOMPARE(first.pixelColor(center),QColor(0,255,0));
        QCOMPARE(gpu.stats().validationFrames,quint64(1));
        QCOMPARE(gpu.stats().alphaMismatch,quint64(0));
        QCOMPARE(gpu.stats().outsideMismatch,quint64(0));
        QVERIFY(gpu.stats().validationPixels>0);
        QVERIFY(double(gpu.stats().rgbAbsSum)/(3.0*gpu.stats().validationPixels)<2.0);
        const auto saved=first.copy();
        source.fill(QColor(201,37,8));
        const auto second=timed(&recorder,Stage::GpuCompose,[&]{return gpu.render(source,layer);});
        QVERIFY2(!second.isNull(),qPrintable(gpu.error()));
        QCOMPARE(second.pixelColor(0,0),QColor(201,37,8));
        QCOMPARE(first,saved);QCOMPARE(gpu.stats().success,quint64(2));
        QCOMPARE(gpu.stats().resourceBuilds,quint64(1));QCOMPARE(gpu.stats().resourceReuses,quint64(1));
        QCOMPARE(gpu.stats().uploadBytes,quint64(size.width())*size.height()*4*2);
        QCOMPARE(gpu.stats().readbackBytes,gpu.stats().uploadBytes);
        QCOMPARE(recorder.selfTotal(),recorder.at(Stage::GpuCompose).total);
#endif
    }
    void defaultNoSpectrum(){
        auto doc=WfsProject::emptyDocument();const QSize size(160,90);
        FrameComposer composer(size,30,doc.timeline);QImage source(size,QImage::Format_RGBA8888);source.fill(Qt::red);
        QVERIFY(!composer.needsBands(0));
        const auto frame=composer.compose(source,0,0,QVector<float>(64,0.8f));
        QCOMPARE(frame.size(),size);QCOMPARE(frame.pixelColor(80,45),QColor(Qt::red));
        const auto gap=composer.compose(QImage(),0,0,{});
        QCOMPARE(gap.pixelColor(80,45),QColor(Qt::black));
    }
    void directFrameSafety(){
        auto doc=WfsProject::emptyDocument();const QSize size(160,90);
        FrameComposer composer(size,30,doc.timeline);
        QImage source(size,QImage::Format_RGBA8888);source.fill(Qt::red);
        const auto direct=composer.compose(source,0,0,{},true);
        QVERIFY(direct.constBits()==source.constBits());QCOMPARE(composer.directFrames(),qint64(1));
        source.fill(QColor(255,0,0,0));
        const auto alpha=composer.compose(source,0,0,{},false);
        QCOMPARE(alpha.pixelColor(80,45),QColor(Qt::black));QCOMPARE(composer.directFrames(),qint64(1));
    }
    void scheduledAndHiddenSpectrum(){
        auto doc=WfsProject::emptyDocument();const QSize size(160,90);QImage source(size,QImage::Format_RGBA8888);source.fill(Qt::black);
        doc.timeline.tracks[2].clips={spectrum(1,1000,1000,0)};
        FrameComposer composer(size,30,doc.timeline);
        const QVector<float> bands(64,0.8f);
        const auto before=composer.compose(source,0,999,bands);
        const auto active=composer.compose(source,0,1000,bands);
        const auto after=composer.compose(source,0,2000,bands);
        QVERIFY(!composer.needsBands(999));QVERIFY(composer.needsBands(1000));QVERIFY(!composer.needsBands(2000));
        QVERIFY(differs(active,before));QCOMPARE(before,after);
        doc.timeline.tracks[2].visible=false;FrameComposer hidden(size,30,doc.timeline);
        QVERIFY(!hidden.needsBands(1000));QCOMPARE(hidden.compose(source,0,1000,bands),before);
    }
    void transformAndTransition(){
        auto doc=WfsProject::emptyDocument();WfsProject::Clip c;
        c.id=1;c.name="Video";c.path="test.mp4";c.color="#ff9988aa";c.timing={0,1000,0,1000};
        c.animation.fadeIn=500;c.animation.curves["VideoScale"]={{0,100,0},{10000,50,0}};
        doc.timeline.tracks[0].clips={c};
        const QSize size(160,90);QImage source(size,QImage::Format_RGBA8888);source.fill(Qt::red);
        FrameComposer composer(size,30,doc.timeline);
        const auto first=composer.compose(source,1,0,{}),half=composer.compose(source,1,250,{}),
            full=composer.compose(source,1,500,{});
        QCOMPARE(first.pixelColor(80,45),QColor(Qt::black));
        QVERIFY(half.pixelColor(80,45).red()>100 && half.pixelColor(80,45).red()<160);
        QCOMPARE(full.pixelColor(80,45),QColor(Qt::red));QCOMPARE(full.pixelColor(0,0),QColor(Qt::black));
        doc.timeline.tracks[0].clips[0].animation.transition=1;
        FrameComposer wipe(size,30,doc.timeline);const auto frame=wipe.compose(source,1,250,{});
        QVERIFY(frame.pixelColor(50,45).red()>200);QCOMPARE(frame.pixelColor(110,45),QColor(Qt::black));
    }
    void spectrumTimeGridParity_data(){
        QTest::addColumn<int>("sensitivity");
        for(int value:{0,50,100})QTest::newRow(qPrintable(QString::number(value)))<<value;
    }
    void spectrumTimeGridParity(){
        QFETCH(int,sensitivity);
        auto doc=WfsProject::emptyDocument();const QSize size(160,90);
        auto clip=spectrum(1,17,3000,0);
        auto props=QJsonDocument::fromJson(QByteArray::fromStdString(clip.effectJson)).object();
        props["PeakHoldEnabled"]=1;props["SpectrumSensitivity"]=sensitivity;
        clip.effectJson=QJsonDocument(props).toJson(QJsonDocument::Compact).toStdString();
        doc.timeline.tracks[2].clips={clip};
        QImage source(size,QImage::Format_RGBA8888);source.fill(Qt::black);
        const FrameComposer::SampleAt sample=[](qint64 t){
            QVector<float> values(64);
            for(int i=0;i<64;++i)values[i]=float((t/37+i*13)%101)/100;
            return values;
        };
        QImage reference;
        for(int fps:{24,25,30,50,60}){
            FrameComposer composer(size,fps,doc.timeline);
            QImage frame;
            for(qint64 i=0;i<=fps*2;++i){
                const qint64 t=i*1000/fps;
                frame=composer.compose(source,0,t,sample(t),false,sample);
            }
            QVERIFY(!frame.isNull());
            if(reference.isNull())reference=frame;else QCOMPARE(frame,reference);
        }
    }
    void overlayTimeGridParity_data(){
        QTest::addColumn<QString>("type");
        for(const auto *type:{"AudioZoom","AudioShake","ExposurePulse","Glow","Bokeh","RainGlass","Particles"})
            QTest::newRow(type)<<QString::fromLatin1(type);
    }
    void overlayTimeGridParity(){
        QFETCH(QString,type);
        auto doc=WfsProject::emptyDocument();const QSize size(160,90);
        auto clip=spectrum(1,17,3000,0);
        clip.effectType=type.toStdString();clip.name=clip.effectType;
        auto props=WfsEffects::defaultProperties();
        props["BokehAudioReactive"]=1;props["RainGlassAudioReactive"]=1;props["ParticlesAudioReactive"]=1;
        props["AudioZoomAmount"]=100;props["AudioShakeAmount"]=100;props["ExposureBrightnessAmount"]=100;
        props["BokehCount"]=4;props["RainGlassCount"]=4;props["ParticleCount"]=4;
        clip.effectJson=QJsonDocument(props).toJson(QJsonDocument::Compact).toStdString();
        doc.timeline.tracks[3].clips={clip};
        QImage source(size,QImage::Format_RGBA8888);
        for(int y=0;y<source.height();++y)for(int x=0;x<source.width();++x)
            source.setPixelColor(x,y,QColor(x%255,y%255,(x+y)%255));
        const FrameComposer::SampleAt sample=[](qint64 t){
            QVector<float> values(64);for(int i=0;i<64;++i)values[i]=float((t/37+i*13)%101)/160;
            return values;
        };
        QImage reference;
        for(int fps:{24,25,30,50,60}){
            FrameComposer composer(size,fps,doc.timeline);
            QImage frame;
            for(qint64 i=0;i<=fps*2;++i){
                const qint64 t=i*1000/fps;
                frame=composer.compose(source,0,t,sample(t),false,sample);
            }
            QVERIFY(!frame.isNull());
            if(reference.isNull())reference=frame;else QCOMPARE(frame,reference);
            // A repeated timestamp must not advance any overlay envelope.
            QCOMPARE(composer.compose(source,0,2000,sample(2000),false,sample),frame);
            QCOMPARE(composer.compose(source,0,4000,sample(4000),false,sample),source);
        }
    }
    void sharedShapeAdapter_data(){
        QTest::addColumn<int>("mode");
        QTest::newRow("Bars")<<0;QTest::newRow("Dancing Particles")<<4;
    }
    void sharedShapeAdapter(){
        QFETCH(int,mode);
        auto props=WfsEffects::defaultProperties();props["VisualMode"]=mode;
        props["ColumnCount"]=64;props["GlowPercent"]=75;props["PeakHoldEnabled"]=1;
        props["OpacityPercent"]=80;props["SpectrumParticleSize"]=65;
        const auto settings=WfsTimelineVisual::spectrumClipSettings(props,1250);
        QCOMPARE(settings.shapeReferenceWidth,qreal(1920));
        QVector<float> bands(64),peaks(64);
        for(int i=0;i<64;++i){bands[i]=float((i*37)%101)/100;peaks[i]=qMin(1.0f,bands[i]+0.1f);}
        struct Primitive{QRectF rect;QColor color;qreal radius;WfsSpectrumShapes::Role role;};
        const auto shapes=[&](const QRectF &stage){
            QVector<Primitive> result;
            SpectrumRenderer::forEachShape(stage,bands,settings,peaks,
                [&](const QRectF &r,const QColor &c,qreal radius,WfsSpectrumShapes::Role role){
                    result.push_back({r,c,radius,role});
                });
            return result;
        };
        const auto hd=shapes(QRectF(0,0,1920,1080)),small=shapes(QRectF(0,0,640,360));
        QCOMPARE(hd.size(),small.size());QCOMPARE(hd.size(),qsizetype(64*(mode==4?3:6)));
        for(qsizetype i=0;i<hd.size();++i){
            QCOMPARE(hd[i].color,small[i].color);QVERIFY(hd[i].role==small[i].role);
            QVERIFY(qAbs(hd[i].rect.x()/3-small[i].rect.x())<1e-8);
            QVERIFY(qAbs(hd[i].rect.y()/3-small[i].rect.y())<1e-8);
            QVERIFY(qAbs(hd[i].rect.width()/3-small[i].rect.width())<1e-8);
            QVERIFY(qAbs(hd[i].rect.height()/3-small[i].rect.height())<1e-8);
            QVERIFY(qAbs(hd[i].radius/3-small[i].radius)<1e-8);
        }
        QImage frame(640,360,QImage::Format_ARGB32_Premultiplied);frame.fill(Qt::transparent);
        QPainter p(&frame);SpectrumRenderer::paint(p,QRectF(frame.rect()),bands,settings,peaks);p.end();
        bool any=false;for(int y=0;y<frame.height()&&!any;++y)for(int x=0;x<frame.width();++x)
            if(qAlpha(frame.pixel(x,y))>0){any=true;break;}
        QVERIFY(any);
    }
    void spectrumSoftGlowStrength(){
        const QSize size(640,360);
        const QVector<float> bands(64,0.8f);
        QImage transparent(size,QImage::Format_ARGB32_Premultiplied);
        transparent.fill(Qt::transparent);
        for(int mode:{3}){
            SpectrumRenderSettings s;
            s.mode=mode;s.positionY=50;s.opacity=100;s.gradient=false;
            s.solidColor=Qt::white;s.glowRadius=0;s.glowIntensity=100;s.curvePhase=0.25;
            s.glow=0;
            const QImage core=SpectrumRenderer::renderOverlay(size,bands,s);
            QVERIFY(!core.isNull());QVERIFY(core!=transparent);
            qint64 previous=-1;
            QImage low;
            for(int glow:{0,3,10,50,100}){
                s.glow=glow;
                const QImage frame=SpectrumRenderer::renderOverlay(size,bands,s);
                QVERIFY(!frame.isNull());
                qint64 outsideAlpha=0;
                for(int y=0;y<size.height();++y)
                    for(int x=0;x<size.width();++x)
                        if(qAlpha(core.pixel(x,y))==0)outsideAlpha+=qAlpha(frame.pixel(x,y));
                QVERIFY(outsideAlpha>=previous);
                if(glow==0)QCOMPARE(outsideAlpha,qint64(0));
                if(glow==3){QVERIFY(outsideAlpha>0);low=frame;}
                if(glow==100)QVERIFY(outsideAlpha>previous);
                previous=outsideAlpha;
            }
            s.glow=100;s.glowIntensity=0;
            QCOMPARE(SpectrumRenderer::renderOverlay(size,bands,s),core);
            s.glowIntensity=100;s.opacity=0;
            QCOMPARE(SpectrumRenderer::renderOverlay(size,bands,s),transparent);
            s.opacity=100;s.glow=3;
            // Resize/reuse scratch with different content, then replay exactly.
            const auto other=SpectrumRenderer::renderOverlay(QSize(321,181),QVector<float>(64,0.2f),s);
            QVERIFY(!other.isNull());
            QCOMPARE(SpectrumRenderer::renderOverlay(size,bands,s),low);
        }
    }
    void linesBumpRenderer(){
        const QSize size(320,180);
        const QVector<float> bands(64,0.8f);
        SpectrumRenderSettings s;s.mode=1;s.positionY=50;s.opacity=100;
        s.linesTime=0.1;s.linesLevel=0.5;
        const auto first=SpectrumRenderer::renderOverlay(size,bands,s);
        QVERIFY(!first.isNull());
        s.glow=100;s.glowRadius=100;s.glowIntensity=100;s.gradient=false;s.solidColor=Qt::red;
        QCOMPARE(SpectrumRenderer::renderOverlay(size,bands,s),first);
        s.linesTime=0.5;
        QVERIFY(SpectrumRenderer::renderOverlay(size,bands,s)!=first);
        s.linesTime=0.1;s.lines.glow=0;
        QVERIFY(SpectrumRenderer::renderOverlay(size,bands,s)!=first);
        s.lines.glow=1;s.linesColorB=Qt::green;
        QVERIFY(SpectrumRenderer::renderOverlay(size,bands,s)!=first);
        s.linesColorB=QColor(0xffe600);
        SpectrumRenderer::renderOverlay(QSize(321,181),bands,s);
        QCOMPARE(SpectrumRenderer::renderOverlay(size,bands,s),first);
        s.opacity=0;QImage transparent(size,QImage::Format_ARGB32_Premultiplied);transparent.fill(Qt::transparent);
        QCOMPARE(SpectrumRenderer::renderOverlay(size,bands,s),transparent);
    }
    void linesSilenceAndLegacyHistoryBypass(){
        const QSize size(320,180);const QVector<float> bands(64,0.8f);
        SpectrumRenderSettings s;s.mode=1;s.positionY=50;s.opacity=100;
        s.linesTime=0.1;s.linesLevel=0;
        const auto flat=SpectrumRenderer::renderOverlay(size,bands,s);
        QVERIFY(!flat.isNull());s.linesTime=0.5;
        QCOMPARE(SpectrumRenderer::renderOverlay(size,bands,s),flat);
        s.linesTime=0.1;s.linesLevel=1;
        QVERIFY(SpectrumRenderer::renderOverlay(size,bands,s)!=flat);
        auto doc=WfsProject::emptyDocument();doc.timeline.tracks[2].clips={spectrum(1,0,10000,1)};
        const auto plan=WfsEffectPlan::build(doc.timeline);
        QVERIFY(plan.items.size()==1);
        const auto &item=plan.items.front();
        const auto props=QJsonDocument::fromJson(QByteArray::fromStdString(item.properties)).object();
        WfsTimelineSpectrum::Bank bank;int calls=0;
        const auto layer=WfsTimelineSpectrum::layerAt(bank,item,props,9000,[&](WfsTimelineSpectrum::Time){
            ++calls;return WfsTimelineSpectrum::fromVector(bands);
        },true,[](qint64,qint64,int){return 0.0;});
        QCOMPARE(calls,1);QCOMPARE(layer.settings.linesLevel,0.0);QVERIFY(!layer.bands.isEmpty());
    }
    void linesGradientAndScratchReuse(){
        const QSize size(640,360);const QVector<float> bands(64,0.8f);
        SpectrumRenderSettings s;s.mode=1;s.positionY=50;s.opacity=100;
        s.linesTime=0.1;s.linesLevel=0.5;
        const auto dual=SpectrumRenderer::renderOverlay(size,bands,s);
        s.linesGradient=true;s.gradient=false; // independent of common ColorMode
        s.stops={{0,Qt::red},{0.5,Qt::green},{1,Qt::blue}};
        const auto gradient=SpectrumRenderer::renderOverlay(size,bands,s);
        QVERIFY(!gradient.isNull());QVERIFY(gradient!=dual);
        s.linesColorA=Qt::transparent;s.linesColorB=Qt::transparent;
        QCOMPARE(SpectrumRenderer::renderOverlay(size,bands,s),gradient);
        s.gradientPhase=0.5;QVERIFY(SpectrumRenderer::renderOverlay(size,bands,s)!=gradient);
        s.gradientPhase=0;
        // Vary size, phase, ROI and all-transparent gradient before replay.
        s.lines.glow=10;s.linesTime=2.5;s.positionY=95;
        QVERIFY(!SpectrumRenderer::renderOverlay(QSize(1920,1080),bands,s).isNull());
        s.lines.glow=1;s.linesTime=0.1;s.positionY=50;
        QCOMPARE(SpectrumRenderer::renderOverlay(size,bands,s),gradient);
        s.stops={{0,Qt::transparent},{1,Qt::transparent}};
        QImage clear(size,QImage::Format_ARGB32_Premultiplied);clear.fill(Qt::transparent);
        QCOMPARE(SpectrumRenderer::renderOverlay(size,bands,s),clear);
        s.linesGradient=false;s.linesColorA=QColor(0xffffff);s.linesColorB=QColor(0xffe600);
        QCOMPARE(SpectrumRenderer::renderOverlay(size,bands,s),dual);
    }
    void linesTimelineTimeParity_data(){
        QTest::addColumn<int>("colorMode");
        QTest::newRow("Two colors")<<0;QTest::newRow("Gradient")<<1;
    }
    void linesTimelineTimeParity(){
        QFETCH(int,colorMode);
        auto doc=WfsProject::emptyDocument();const QSize size(160,90);
        auto clip=spectrum(1,17,3000,1);
        auto props=QJsonDocument::fromJson(QByteArray::fromStdString(clip.effectJson)).object();
        props["LinesPoints"]=64;props["LinesAmplitude"]=135;props["LinesColorB"]="#ff00ffaa";
        props["LinesColorMode"]=colorMode;props["GradientSpeed"]=50;
        clip.effectJson=QJsonDocument(props).toJson(QJsonDocument::Compact).toStdString();
        doc.timeline.tracks[2].clips={clip};
        QImage source(size,QImage::Format_RGBA8888);source.fill(Qt::black);
        const auto bands=[](qint64){return QVector<float>(64,0.4f);};
        const auto freq=[](WfsLines::Time t)->std::optional<WfsLines::Frequencies>{
            WfsLines::Frequencies f;for(int i=0;i<WfsLines::usableBins;++i)f[i]=double((t+i*7)%256);
            return f;
        };
        QImage reference;
        for(int fps:{24,30,60}){
            FrameComposer composer(size,fps,doc.timeline);WfsLines::LevelBank levels;
            const WfsTimelineSpectrum::LinesLevelAt level=[&](qint64 start,qint64 pos,int points){
                return levels.levelAt(start,pos,points,freq);
            };
            // Different visitation patterns, same timeline timestamp.
            composer.compose(source,0,1000,bands(1000),false,bands,level);
            composer.compose(source,0,1000+1000/fps,bands(1000),false,bands,level);
            const auto at=composer.compose(source,0,2000,bands(2000),false,bands,level);
            if(reference.isNull())reference=at;else QCOMPARE(at,reference);
            composer.compose(source,0,500,bands(500),false,bands,level);
            QCOMPARE(composer.compose(source,0,2000,bands(2000),false,bands,level),reference);
        }
    }
    void sharedGlowTexture(){
        EffectOverlaySettings settings;settings.glowEnabled=true;settings.glowOpacity=100;
        settings.glowRadius=20;settings.glowSensitivity=100;settings.glowGradientSpeed=100;
        settings.glowGradientStops={{0.0,Qt::red},{0.12,Qt::green},{0.23,Qt::blue},
                                    {0.48,Qt::yellow},{0.72,Qt::cyan},{1.0,Qt::red}};
        const QRectF area(20,10,160,90);
        const auto silent=EffectOverlayRenderer::prepareGlow(area,settings,0,0);
        QVERIFY(silent.texture.isNull());
        const auto first=EffectOverlayRenderer::prepareGlow(area,settings,0.5,0);
        QVERIFY(!first.texture.isNull());QCOMPARE(first.texture.size(),QSize(512,512));
        QCOMPARE(first.texture.format(),QImage::Format_ARGB32_Premultiplied);
        QCOMPARE(qAlpha(first.texture.pixel(256,256)),0);
        const auto second=EffectOverlayRenderer::prepareGlow(area,settings,0.8,2);
        QCOMPARE(first.texture.cacheKey(),second.texture.cacheKey());
        QVERIFY(first.pose.angleDegrees!=second.pose.angleDegrees);
        const auto scaled=EffectOverlayRenderer::prepareGlow(QRectF(0,0,320,180),settings,0.5,0);
        QCOMPARE(first.texture.cacheKey(),scaled.texture.cacheKey());
        settings.glowGradientStops[1].second=Qt::magenta;
        const auto changed=EffectOverlayRenderer::prepareGlow(area,settings,0.5,0);
        QVERIFY(changed.texture.cacheKey()!=first.texture.cacheKey());
        QVERIFY(changed.texture!=first.texture);
        QImage canvas(200,110,QImage::Format_ARGB32_Premultiplied);canvas.fill(Qt::black);
        QPainter p(&canvas);EffectOverlayRenderer::paintGlow(p,area,settings,0.5,2);p.end();
        QCOMPARE(canvas.pixelColor(0,0),QColor(Qt::black));QCOMPARE(canvas.pixelColor(100,55),QColor(Qt::black));
        QVERIFY(canvas.pixelColor(21,11)!=QColor(Qt::black));
    }
    void sharedBokehSprite(){
        BokehExportSettings s;s.enabled=true;s.count=100;s.opacity=100;
        for(int shape:{0,1,2})for(bool gradient:{false,true}){
            s.shape=shape;s.gradientEnabled=gradient;QImage sprite;
            QImage first(320,180,QImage::Format_ARGB32_Premultiplied);first.fill(Qt::black);
            QPainter p(&first);WfsBokehVisual::paint(p,QRectF(first.rect()),s,2.0,0.6,sprite);p.end();
            QVERIFY(!sprite.isNull());QCOMPARE(sprite.size(),QSize(128,128));const auto key=sprite.cacheKey();
            QImage repeated(first.size(),first.format());repeated.fill(Qt::black);
            QPainter r(&repeated);WfsBokehVisual::paint(r,QRectF(repeated.rect()),s,2.0,0.6,sprite);r.end();
            QCOMPARE(sprite.cacheKey(),key);QCOMPARE(first,repeated);
            QImage black(first.size(),first.format());black.fill(Qt::black);QVERIFY(first!=black);
        }
    }
    void silentAndMixedFft(){
        QByteArray pcm(FftSize*4,'\0');
        const auto silent=spectrumFromPcm(pcm);QCOMPARE(silent.size(),64);
        for(float value:silent)QCOMPARE(value,0.0f);
        auto *raw=reinterpret_cast<uchar*>(pcm.data());
        for(int i=0;i<FftSize;++i){
            const qint16 value=qint16(18000*std::sin(2*Pi*440*i/SampleRate));
            qToLittleEndian<qint16>(value,raw+i*4);qToLittleEndian<qint16>(value,raw+i*4+2);
        }
        const auto tone=spectrumFromPcm(pcm);
        QVERIFY(*std::max_element(tone.begin(),tone.end())>0.0f);
        for(float value:tone)QVERIFY(value>=0.0f && value<=1.0f);
    }
};
QTEST_MAIN(TimelineExportFramesTest)
#include "tst_timeline_export_frames.moc"
