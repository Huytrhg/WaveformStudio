#include "timelineexportframes.h"
#include "spectrumlinesaudio.h" // reference algorithm fixtures
#include <QtTest/QtTest>
#include <QImage>
#include <QColor>
#include <QElapsedTimer>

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
    void preparedBokehSyntheticParity_data(){
        QTest::addColumn<QSize>("size");
        QTest::newRow("320x180")<<QSize(320,180);
        QTest::newRow("1280x720")<<QSize(1280,720);
        QTest::newRow("1920x1080")<<QSize(1920,1080);
        QTest::newRow("3840x2160")<<QSize(3840,2160);
    }
    void preparedBokehSyntheticParity(){
        QFETCH(QSize,size);
        const auto result=WfsBokehPreparedPaint::verify(size,[]{return false;});
        qInfo().noquote()<<"WFS-FINAL bokeh-parity"<<size<<result.summary();
        QVERIFY2(result.passed(),qPrintable(result.summary()));
        QCOMPARE(result.fallbackExact,3);
    }
    void preparedBokehCancelledPreflight(){
        const auto cancelled=WfsBokehPreparedPaint::verify(QSize(320,180),[]{return true;});
        QCOMPARE(cancelled.status,QStringLiteral("cancelled"));QCOMPARE(cancelled.compared,0);
    }
    void preparedBokehExactComparator(){
        QImage a(32,16,QImage::Format_RGBA8888);
        a.fill(Qt::transparent);QImage b=a.copy();
        QVERIFY(WfsBokehPreparedPaint::pixelDifference(a,b).isEmpty());
        // Even RGB under zero alpha must differ; no visual-only tolerance.
        b.scanLine(7)[4*11+1]=1;
        const auto diff=WfsBokehPreparedPaint::pixelDifference(a,b);
        QVERIFY2(diff.contains("x=11,y=7"),qPrintable(diff));
        WfsBokehPreparedPaint::copyPixels(a,b);
        QVERIFY(WfsBokehPreparedPaint::pixelDifference(a,b).isEmpty());
        b.setDevicePixelRatio(2);
        QVERIFY(!WfsBokehPreparedPaint::pixelDifference(a,b).isEmpty());
    }
    void preparedBokehComposerParity(){
        const QSize size(320,180);
        QImage full(size,QImage::Format_RGBA8888);full.fill(QColor(21,91,157));
        QImage wide(QSize(320,100),QImage::Format_RGBA8888);wide.fill(QColor(91,32,143));
        QImage portrait(QSize(100,180),QImage::Format_RGBA8888);portrait.fill(QColor(132,61,19));
        const auto fullSaved=full.copy(),wideSaved=wide.copy(),portraitSaved=portrait.copy();
        const QVector<float> bands(64,0.6f);
        for(int mode=0;mode<5;++mode){
            auto doc=WfsProject::emptyDocument();
            doc.timeline.tracks[2].clips={spectrum(1,0,2000,mode)};
            WfsProject::Clip clip;clip.id=2;clip.name="Bokeh";clip.effectType="Bokeh";clip.timing={0,2000,0,0};
            auto props=WfsEffects::defaultProperties();props["BokehCount"]=100;props["BokehSize"]=12;
            props["BokehShape"]=mode%3;props["BokehDirection"]=mode%4;
            props["BokehAudioReactive"]=1;props["BokehGradientEnabled"]=mode%2;
            props["BokehTwinkle"]=mode%2?0:22;
            clip.effectJson=QJsonDocument(props).toJson(QJsonDocument::Compact).toStdString();
            doc.timeline.tracks[3].clips={clip};
            FrameComposer ref(size,30,doc.timeline,nullptr,true,false,true,false,true,false),
                opt(size,30,doc.timeline,nullptr,true,false,true,false,true,true);
            for(int i=0;i<12;++i){
                const QImage &source=i<4?full:i<8?wide:portrait;
                const qint64 at=10+i*91;
                QCOMPARE(opt.compose(source,0,at,bands,true),ref.compose(source,0,at,bands,true));
            }
            const auto &renderer=opt.preparedBokehStats();
            QVERIFY(renderer.consistent());
            QCOMPARE(qulonglong(renderer.stats().guarded),qulonglong(12));
            QCOMPARE(qulonglong(renderer.motionStats().prepared),qulonglong(9));
            QVERIFY(renderer.stats().culled>0);
            QCOMPARE(full,fullSaved);QCOMPARE(wide,wideSaved);QCOMPARE(portrait,portraitSaved);
        }
    }
    void preparedBokehRasterBenchmark(){
        if(!qEnvironmentVariableIsSet("WFS_LAB_BOKEH_BENCH"))QSKIP("Optional offscreen raster A/B; set WFS_LAB_BOKEH_BENCH=1.");
        const QSize size(1920,1080);
        const auto parity=WfsBokehPreparedPaint::verify(size,[]{return false;});
        QVERIFY2(parity.passed(),qPrintable(parity.summary()));
        constexpr int frames=120;
        for(int count:{28,100})for(int twinkle:{0,22}){
            BokehExportSettings s;s.enabled=true;s.count=count;s.twinkle=twinkle;
            auto measure=[&](bool optimized){
                QImage image(size,QImage::Format_RGBA8888),sprite;
                WfsBokehPreparedPaint::Renderer renderer;
                if(image.isNull())return -1.0;
                qint64 ns=0;
                for(int i=-8;i<frames;++i){
                    image.fill(QColor(31,61,107));
                    QPainter painter(&image);
                    if(!painter.isActive())return -1.0;
                    painter.setRenderHint(QPainter::Antialiasing,true);
                    painter.setRenderHint(QPainter::SmoothPixmapTransform,true);
                    const QRectF area(0,0,size.width(),size.height());
                    const qreal t=qreal(i+8)/30.0,energy=qreal((i+8)%101)/100.0;
                    QElapsedTimer clock;clock.start();
                    if(optimized)renderer.paint(painter,area,s,t,energy,sprite);
                    else WfsBokehVisual::paint(painter,area,s,t,energy,sprite);
                    if(i>=0)ns+=clock.nsecsElapsed();
                    painter.end();
                }
                if(sprite.isNull()||!renderer.consistent())return -1.0;
                return double(ns)/frames/1000000.0;
            };
            std::array<double,7> reference{},prepared{};
            for(int i=0;i<7;++i){
                if(i%2==0){reference[i]=measure(false);prepared[i]=measure(true);}
                else{prepared[i]=measure(true);reference[i]=measure(false);}
                QVERIFY(reference[i]>0&&prepared[i]>0);
            }
            std::sort(reference.begin(),reference.end());std::sort(prepared.begin(),prepared.end());
            qInfo().noquote()<<"WFS-LAB bokeh-raster"<<"count="<<count<<"twinkle="<<twinkle
                <<"frames="<<frames<<"referenceMedianMs="<<reference[3]<<"preparedMedianMs="<<prepared[3]
                <<"referenceRangeMs="<<reference.front()<<reference.back()
                <<"preparedRangeMs="<<prepared.front()<<prepared.back();
        }
    }
    void disposableBackgroundSyntheticParity(){
        for(const QSize size:{QSize(320,180),QSize(1280,720),QSize(1920,1080)})
            for(bool fitted:{false,true}){
                const auto result=verifyDisposableBackground(size,fitted,[]{return false;});
                QVERIFY2(result.passed(),qPrintable(result.summary()));
            }
        const auto cancelled=verifyDisposableBackground(QSize(320,180),false,[]{return true;});
        QCOMPARE(cancelled.status,QStringLiteral("cancelled"));QCOMPARE(cancelled.compared,0);
    }
    void disposableBackgroundAllModes(){
        using namespace WfsExportProfile;
        const QSize size(320,180);
        QImage original(size,QImage::Format_RGBA8888);original.fill(QColor(13,91,177));
        const FrameComposer::BandSampleAt sample=[](qint64 at){
            QVector<float> bands(64);
            for(int i=0;i<64;++i)bands[i]=float((at/11+i*17)%101)/100;
            return WfsTimelineSpectrum::fromVector(bands);
        };
        const WfsTimelineSpectrum::LinesLevelAt activity=[](qint64,qint64,int){return 0.5;};
        for(int mode=0;mode<5;++mode){
            auto doc=WfsProject::emptyDocument();doc.timeline.tracks[2].clips={spectrum(1,0,2000,mode)};
            Recorder detail;
            FrameComposer ref(size,30,doc.timeline),candidate(size,30,doc.timeline,&detail);
            for(qint64 at:{100,200,300,400}){
                QByteArray raw(reinterpret_cast<const char*>(original.constBits()),original.sizeInBytes());
                QImage source(reinterpret_cast<uchar*>(raw.data()),size.width(),size.height(),size.width()*4,QImage::Format_RGBA8888);
                const auto actual=candidate.composeDisposableSampled(source,0,at,true,sample,activity);
                QCOMPARE(actual,ref.composeSampled(original,0,at,true,sample,activity));
                QVERIFY(actual.constBits()==reinterpret_cast<const uchar*>(raw.constData()));
            }
            QCOMPARE(candidate.disposableBackgroundFrames(),qint64(4));
            QCOMPARE(candidate.disposableDetachedFrames(),qint64(0));
            QCOMPARE(candidate.canvasAllocations()+candidate.canvasReuses(),qint64(0));
            QCOMPARE(detail.at(Stage::CanvasCopy).calls,Ns(0));
            QCOMPARE(detail.selfTotal(),detail.at(Stage::Compose).total);
        }
    }
    void fittedBackgroundSyntheticParity(){
        for(const QSize size:{QSize(320,180),QSize(1280,720),QSize(1920,1080),QSize(3840,2160)}){
            const auto result=verifyFittedBackground(size,[]{return false;});
            QVERIFY2(result.passed(),qPrintable(result.summary()));
        }
        const auto cancelled=verifyFittedBackground(QSize(320,180),[]{return true;});
        QCOMPARE(cancelled.status,QStringLiteral("cancelled"));QCOMPARE(cancelled.compared,0);
    }
    // Qualify the promoted route without changing its production painter.
    // All Spectrum modes plus explicit alpha/geometry fallback cases.
    void fittedBackgroundAllModesAndFallbacks(){
        const QSize size(320,180);
        QImage wide(QSize(320,100),QImage::Format_RGBA8888);
        QImage portrait(QSize(100,180),QImage::Format_RGBA8888);
        for(auto *src:{&wide,&portrait})
            for(int y=0;y<src->height();++y)for(int x=0;x<src->width();++x)
                src->setPixelColor(x,y,QColor((x*7+y)%256,(x+y*11)%256,(x*3+y*5)%256));
        const auto wideSaved=wide.copy(),portraitSaved=portrait.copy();
        QImage alpha=wide.copy();alpha.fill(QColor(120,90,150,128));
        QImage fractional(QSize(319,180),QImage::Format_RGBA8888);fractional.fill(Qt::green);
        QImage smaller(QSize(160,90),QImage::Format_RGBA8888);smaller.fill(Qt::blue);
        QImage highDpi=portrait;highDpi.setDevicePixelRatio(2.0);
        const QVector<float> bands(64,0.65f);
        for(int mode=0;mode<5;++mode){
            auto doc=WfsProject::emptyDocument();
            doc.timeline.tracks[2].clips={spectrum(1,0,2000,mode)};
            WfsProject::Clip video;video.id=2;video.name="Video";video.path="fixture.mp4";
            video.timing={0,2000,0,2000};
            video.animation.curves["VideoScale"]={{0,75,0},{10000,75,0}};
            video.animation.curves["VideoRotation"]={{0,15,0},{10000,15,0}};
            video.animation.curves["VideoOpacity"]={{0,72,0},{10000,72,0}};
            doc.timeline.tracks[0].clips={video};
            FrameComposer ref(size,30,doc.timeline,nullptr,true,false,true,false,false),
                opt(size,30,doc.timeline,nullptr,true,false,true,false,true);
            const auto compare=[&](const QImage &src,std::uint64_t id,qint64 at,bool opaque,bool fitted){
                const auto before=opt.fittedBackgroundFrames();
                const auto expected=ref.compose(src,id,at,bands,opaque);
                const auto actual=opt.compose(src,id,at,bands,opaque);
                QCOMPARE(actual,expected);
                QCOMPARE(opt.fittedBackgroundFrames()-before,qint64(fitted?1:0));
            };
            compare(wide,0,100,true,true);
            compare(portrait,0,200,true,true);
            compare(alpha,0,300,false,false);
            compare(wide,2,400,true,false);
            compare(fractional,0,500,true,false);
            compare(smaller,0,600,true,false);
            compare(highDpi,0,700,true,false);
            compare(QImage(),0,800,false,false);
            QCOMPARE(opt.fittedBackgroundFrames(),qint64(2));
            QCOMPARE(wide,wideSaved);QCOMPARE(portrait,portraitSaved);
        }
    }
    void fittedBackgroundOwnershipAndCounters(){
        using namespace WfsExportProfile;
        const QSize size(320,180);
        auto doc=WfsProject::emptyDocument();
        doc.timeline.tracks[2].clips={spectrum(1,0,2000,0)};
        Recorder detail;
        FrameComposer ref(size,30,doc.timeline,nullptr,true,false,true,false,false),
            opt(size,30,doc.timeline,&detail,true,false,true,false,true);
        QImage wide(QSize(320,100),QImage::Format_RGBA8888);wide.fill(QColor(101,50,230));
        QImage portrait(QSize(100,180),QImage::Format_RGBA8888);portrait.fill(QColor(211,42,13));
        const auto wideSaved=wide.copy(),portraitSaved=portrait.copy();
        const QVector<float> bands(64,0.7f);
        const auto first=opt.compose(wide,0,100,bands,true);
        QCOMPARE(first,ref.compose(wide,0,100,bands,true));
        const auto saved=first.copy();
        for(qint64 at:{200,300,400}){
            const auto &src=at==300?wide:portrait;
            QCOMPARE(opt.compose(src,0,at,bands,true),ref.compose(src,0,at,bands,true));
            QCOMPARE(first,saved);QCOMPARE(wide,wideSaved);QCOMPARE(portrait,portraitSaved);
        }
        QCOMPARE(opt.fittedBackgroundFrames(),qint64(4));
        QCOMPARE(opt.fastBackgroundFrames(),qint64(0));
        QCOMPARE(detail.at(Stage::CanvasFill).calls,Ns(0));
        QCOMPARE(detail.at(Stage::Video).calls,Ns(0));
        QCOMPARE(detail.at(Stage::CanvasCopyFitted).calls,Ns(4));
        QCOMPARE(quint64(opt.fittedWrites().videoBytes+opt.fittedWrites().blackBytes),quint64(4)*320*180*4);
        QCOMPARE(detail.selfTotal(),detail.at(Stage::Compose).total);
    }

    void optimizedBarsSyntheticParity(){
        for(const QSize size:{QSize(320,180),QSize(1280,720),QSize(1920,1080)}){
            const auto result=WfsOptimizedBars::verify(size,[]{return false;});
            QVERIFY2(result.passed(),qPrintable(result.summary()));
        }
        const auto cancelled=WfsOptimizedBars::verify(QSize(320,180),[]{return true;});
        QCOMPARE(cancelled.status,QStringLiteral("cancelled"));QCOMPARE(cancelled.compared,0);
    }
    void optimizedBarsComposerParity(){
        const QSize size(320,180);
        QImage source(size,QImage::Format_RGBA8888);source.fill(QColor(14,105,190));
        auto doc=WfsProject::emptyDocument();
        auto clip=spectrum(1,17,2000,0);
        auto props=QJsonDocument::fromJson(QByteArray::fromStdString(clip.effectJson)).object();
        props["GlowPercent"]=80;props["PeakHoldEnabled"]=1;props["GradientSpeed"]=55;
        props["ColorMode"]=0;props["ColumnCount"]=128;
        clip.effectJson=QJsonDocument(props).toJson(QJsonDocument::Compact).toStdString();
        doc.timeline.tracks[2].clips={clip};
        WfsExportProfile::Recorder detail;
        FrameComposer ref(size,30,doc.timeline),opt(size,30,doc.timeline,&detail,true,false,false,true);
        const FrameComposer::SampleAt sample=[](qint64 at){
            QVector<float> out(64);for(int i=0;i<64;++i)out[i]=float((at*7+i*13)%101)/100;
            return out;
        };
        for(qint64 at=0;at<2200;at+=33){
            const auto bands=sample(at);
            QCOMPARE(opt.compose(source,0,at,bands,true,sample),ref.compose(source,0,at,bands,true,sample));
        }
        const auto &stats=opt.optimizedBarsStats();
        QVERIFY(stats.consistent());QVERIFY(stats.layoutHits>0);
        QCOMPARE(stats.calls,quint64(detail.at(WfsExportProfile::Stage::Bars).calls));
        QCOMPARE(ref.optimizedBarsStats().calls,quint64(0));
    }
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
    void demandDrivenAnalysisMatchesEagerFrames(){
        const QSize size(192,108);
        QImage source(size,QImage::Format_RGBA8888);source.fill(Qt::darkCyan);
        const FrameComposer::SampleAt vectorSample=[](qint64 at){
            QVector<float> out(64);for(int i=0;i<64;++i)out[i]=float((at*7+i*13)%1009)/1008;
            return out;
        };
        const WfsTimelineSpectrum::LinesLevelAt activity=[](qint64,qint64 at,int){return double(at%101)/100;};
        for(int mode=0;mode<5;++mode)for(int fps:{24,30,60}){
            auto doc=WfsProject::emptyDocument();
            doc.timeline.tracks[2].clips={spectrum(1,17,1200,mode)};
            FrameComposer eager(size,fps,doc.timeline),lazy(size,fps,doc.timeline);
            quint64 calls=0;
            const FrameComposer::BandSampleAt sample=[&](qint64 at){
                ++calls;return WfsTimelineSpectrum::fromVector(vectorSample(at));
            };
            for(qint64 frame=0;frame*1000/fps<1400;++frame){
                const qint64 at=frame*1000/fps;
                QCOMPARE(lazy.composeSampled(source,0,at,true,sample,activity),
                         eager.compose(source,0,at,vectorSample(at),true,vectorSample,activity));
            }
            const auto &raw=lazy.rawAnalysisProfile();
            QCOMPARE(qulonglong(raw.misses),qulonglong(calls));
            QCOMPARE(qulonglong(raw.requests),qulonglong(raw.hits+raw.misses));
        }
        auto doc=WfsProject::emptyDocument();FrameComposer noEffect(size,60,doc.timeline);
        int calls=0;const FrameComposer::BandSampleAt sample=[&](qint64){++calls;return WfsTimelineSpectrum::Bands{};};
        QCOMPARE(noEffect.composeSampled(source,0,0,true,sample),source);QCOMPARE(calls,0);
    }
    void demandDrivenOverlayParity(){
        const QSize size(160,90);
        QImage source(size,QImage::Format_RGBA8888);
        for(int y=0;y<source.height();++y)for(int x=0;x<source.width();++x)
            source.setPixelColor(x,y,QColor(x%255,y%255,(x+y)%255));
        const FrameComposer::SampleAt vectors=[](qint64 at){
            QVector<float> out(64);for(int i=0;i<64;++i)out[i]=float((at*7+i*13)%1009)/1008;
            return out;
        };
        for(const auto *type:{"AudioZoom","AudioShake","ExposurePulse","Glow","Bokeh","RainGlass","Particles"}){
            for(bool reactive:{false,true}){
                auto doc=WfsProject::emptyDocument();
                auto clip=spectrum(1,17,1200,0);
                clip.effectType=type;clip.name=type;
                auto props=WfsEffects::defaultProperties();
                props["BokehAudioReactive"]=int(reactive);props["RainGlassAudioReactive"]=int(reactive);
                props["ParticlesAudioReactive"]=int(reactive);
                props["BokehCount"]=4;props["RainGlassCount"]=4;props["ParticleCount"]=4;
                clip.effectJson=QJsonDocument(props).toJson(QJsonDocument::Compact).toStdString();
                doc.timeline.tracks[3].clips={clip};
                FrameComposer eager(size,60,doc.timeline),lazy(size,60,doc.timeline);
                quint64 calls=0;
                const FrameComposer::BandSampleAt sample=[&](qint64 at){
                    ++calls;return WfsTimelineSpectrum::fromVector(vectors(at));
                };
                for(qint64 frame=0;frame<80;++frame){
                    const qint64 at=frame*1000/60;
                    QCOMPARE(lazy.composeSampled(source,0,at,true,sample),
                             eager.compose(source,0,at,vectors(at),true,vectors));
                }
                QCOMPARE(qulonglong(lazy.rawAnalysisProfile().misses),qulonglong(calls));
                const auto kind=WfsTimelineOverlay::kindOf(type);
                if(!WfsTimelineOverlay::reactive(kind,props))QCOMPARE(calls,quint64(0));
            }
        }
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
    void canvasBreakdownAndOwnership(){
        using namespace WfsExportProfile;
        const QSize size(160,90);
        auto doc=WfsProject::emptyDocument();
        doc.timeline.tracks[2].clips={spectrum(1,0,1000,0)};
        QImage source(size,QImage::Format_RGBA8888);source.fill(QColor(13,67,193));
        Recorder recorder;
        FrameComposer composer(size,30,doc.timeline,&recorder);
        const QVector<float> bands(64,0.6f);
        const auto first=composer.compose(source,0,0,bands,true);
        const auto saved=first.copy();
        // Retaining the first image forces a fresh canvas, but the third
        // render can reuse the second allocation after its result is released.
        composer.compose(source,0,100,bands,true);
        composer.compose(source,0,200,bands,true);
        QCOMPARE(first,saved);
        QCOMPARE(composer.canvasAllocations(),qint64(2));
        QCOMPARE(composer.canvasReuses(),qint64(1));
        QCOMPARE(composer.canvasCopyBytes(),quint64(size.width())*size.height()*4*3);
        composer.compose(QImage(),0,300,bands,false);
        composer.compose(source,0,1200,{},true); // direct bypass
        QCOMPARE(composer.canvasAllocations()+composer.canvasReuses(),qint64(4));
        QCOMPARE(composer.directFrames(),qint64(1));
        QCOMPARE(recorder.at(Stage::Canvas).calls,Ns(4));
        QCOMPARE(recorder.at(Stage::CanvasStorage).calls,Ns(4));
        QCOMPARE(recorder.at(Stage::CanvasCopy).calls,Ns(3));
        QCOMPARE(recorder.at(Stage::CanvasFill).calls,Ns(1));
        QCOMPARE(recorder.at(Stage::PainterBegin).calls,Ns(4));
        QCOMPARE(recorder.at(Stage::PainterEnd).calls,Ns(4));
        QCOMPARE(recorder.at(Stage::CanvasAnalysis).calls,Ns(0));
        QCOMPARE(recorder.at(Stage::Canvas).total,recorder.at(Stage::Canvas).self+
            recorder.at(Stage::CanvasStorage).total+recorder.at(Stage::CanvasCopy).total+
            recorder.at(Stage::CanvasFill).total+recorder.at(Stage::PainterBegin).total);
        QCOMPARE(recorder.selfTotal(),recorder.at(Stage::Compose).total);
    }
    void contiguousCopyParityAndFallback(){
        using namespace WfsExportProfile;
        const QSize size(160,90);
        const qsizetype rowBytes=qsizetype(size.width())*4;
        const qsizetype stride=rowBytes+32;
        QImage original(size,QImage::Format_RGBA8888);
        for(int y=0;y<size.height();++y)
            for(int x=0;x<size.width();++x)
                original.setPixelColor(x,y,QColor((x*7+y)%256,(y*11+x)%256,(x*3+y*5)%256));
        const QImage originalSnapshot=original.copy();
        // Use the same read-only borrowed view as the decoder.
        const QImage source(original.constBits(),size.width(),size.height(),
                            original.bytesPerLine(),QImage::Format_RGBA8888);
        QByteArray paddedBytes(stride*size.height(),char(0x6b));
        for(int y=0;y<size.height();++y)
            std::memcpy(paddedBytes.data()+y*stride,source.constScanLine(y),std::size_t(rowBytes));
        const QByteArray paddedSnapshot(paddedBytes.constData(),paddedBytes.size());
        const QImage padded(reinterpret_cast<const uchar*>(paddedBytes.constData()),
                           size.width(),size.height(),stride,QImage::Format_RGBA8888);
        QVERIFY(!padded.isNull());QCOMPARE(padded.bytesPerLine(),stride);
        QImage next(size,QImage::Format_RGBA8888);next.fill(QColor(201,37,8));
        QImage alpha=source.copy();alpha.setPixelColor(10,10,QColor(200,80,30,128));
        const QImage small=source.scaled(80,45);
        const QVector<float> bands(64,0.65f);
        for(int mode=0;mode<5;++mode){
            auto doc=WfsProject::emptyDocument();
            doc.timeline.tracks[2].clips={spectrum(1,0,1000,mode)};
            Recorder recorder;
            FrameComposer rows(size,30,doc.timeline),
                contiguous(size,30,doc.timeline,&recorder,true,false,true);
            const auto first=contiguous.compose(source,0,100,bands,true);
            QCOMPARE(first,rows.compose(source,0,100,bands,true));
            QVERIFY(first.constBits()!=source.constBits());
            const auto saved=first.copy();
            // Repeat the decoder view as a held frame; effect state advances
            // normally, and the retained output must not be modified.
            for(qint64 at:{200,300})
                QCOMPARE(contiguous.compose(source,0,at,bands,true),
                         rows.compose(source,0,at,bands,true));
            QCOMPARE(contiguous.compose(padded,0,400,bands,true),
                     rows.compose(padded,0,400,bands,true));
            QCOMPARE(contiguous.compose(next,0,500,bands,true),
                     rows.compose(next,0,500,bands,true));
            QCOMPARE(first,saved);QCOMPARE(original,originalSnapshot);
            QCOMPARE(paddedBytes,paddedSnapshot);
            QCOMPARE(contiguous.compose(QImage(),0,600,bands,false),
                     rows.compose(QImage(),0,600,bands,false));
            QCOMPARE(contiguous.compose(alpha,0,700,bands,false),
                     rows.compose(alpha,0,700,bands,false));
            QCOMPARE(contiguous.compose(small,0,800,bands,true),
                     rows.compose(small,0,800,bands,true));
            const auto direct=contiguous.compose(source,0,1200,{},true);
            QCOMPARE(direct,rows.compose(source,0,1200,{},true));
            QVERIFY(direct.constBits()==source.constBits());
            const quint64 bytes=quint64(rowBytes)*quint64(size.height());
            QCOMPARE(rows.contiguousCopyFrames(),qint64(0));
            QCOMPARE(rows.rowCopyFrames(),qint64(5));
            QCOMPARE(contiguous.fastBackgroundFrames(),qint64(5));
            QCOMPARE(contiguous.contiguousCopyFrames(),qint64(4));
            QCOMPARE(contiguous.rowCopyFrames(),qint64(1));
            QCOMPARE(contiguous.contiguousCopyBytes(),bytes*4);
            QCOMPARE(contiguous.rowCopyBytes(),bytes);
            QCOMPARE(contiguous.canvasCopyBytes(),bytes*5);
            QCOMPARE(contiguous.directFrames(),qint64(1));
            QCOMPARE(contiguous.canvasAllocations()+contiguous.canvasReuses(),qint64(8));
            QCOMPARE(recorder.at(Stage::CanvasCopy).calls,Ns(5));
            QCOMPARE(recorder.at(Stage::CanvasCopyContiguous).calls,Ns(4));
            QCOMPARE(recorder.at(Stage::CanvasCopyRows).calls,Ns(1));
            QCOMPARE(recorder.at(Stage::CanvasFill).calls,Ns(3));
            QCOMPARE(recorder.at(Stage::CanvasCopy).total,recorder.at(Stage::CanvasCopy).self+
                recorder.at(Stage::CanvasCopyContiguous).total+recorder.at(Stage::CanvasCopyRows).total);
            QCOMPARE(recorder.selfTotal(),recorder.at(Stage::Compose).total);
        }
        // Animated geometry must still use the original QPainter path.
        auto transformed=WfsProject::emptyDocument();
        WfsProject::Clip video;video.id=2;video.name="Video";video.path="test.mp4";
        video.color="#ff9988aa";video.timing={0,1000,0,1000};
        video.animation.curves["VideoScale"]={{0,100,0},{10000,50,0}};
        transformed.timeline.tracks[0].clips={video};
        transformed.timeline.tracks[2].clips={spectrum(1,0,1000,0)};
        FrameComposer normal(size,30,transformed.timeline),
            candidate(size,30,transformed.timeline,nullptr,true,false,true);
        QCOMPARE(candidate.compose(source,2,500,bands,true),normal.compose(source,2,500,bands,true));
        QCOMPARE(candidate.fastBackgroundFrames(),qint64(0));
        QCOMPARE(candidate.contiguousCopyFrames(),qint64(0));
        QCOMPARE(candidate.rowCopyFrames(),qint64(0));
    }
    void canvasFormatProbeDoesNotChangeOutput(){
        using namespace WfsExportProfile;
        const QSize size(96,54);
        auto doc=WfsProject::emptyDocument();
        auto clip=spectrum(1,0,10000,0);
        auto props=QJsonDocument::fromJson(QByteArray::fromStdString(clip.effectJson)).object();
        props["OpacityPercent"]=73;props["PeakHoldEnabled"]=1;
        clip.effectJson=QJsonDocument(props).toJson(QJsonDocument::Compact).toStdString();
        doc.timeline.tracks[2].clips={clip};
        QImage original(size,QImage::Format_RGBA8888);
        for(int y=0;y<size.height();++y)
            for(int x=0;x<size.width();++x)
                original.setPixelColor(x,y,QColor((x*7+y)%256,(y*11+x)%256,(x*3+y*5)%256));
        const auto snapshot=original.copy();
        const QImage source(original.constBits(),size.width(),size.height(),
                            original.bytesPerLine(),QImage::Format_RGBA8888);
        const QVector<float> bands(64,0.6f);
        const FrameComposer::SampleAt sample=[](qint64 at){
            QVector<float> b(64);
            for(int i=0;i<b.size();++i)b[i]=float((at/31+i*17)%101)/100;
            return b;
        };
        Recorder recorder;
        FrameComposer cpu(size,30,doc.timeline),probe(size,30,doc.timeline,&recorder,true,true);
        // 121 eligible frames => first warm-up and one timed sample.
        for(int i=0;i<121;++i){
            const qint64 at=qint64(i)*33;
            QCOMPARE(probe.compose(source,0,at,bands,true,sample),
                     cpu.compose(source,0,at,bands,true,sample));
        }
        QCOMPARE(original,snapshot);
        const auto &analysis=probe.canvasAnalysis();
        QCOMPARE(analysis.eligible(),quint64(121));
        QCOMPARE(analysis.selected(),quint64(2));
        QCOMPARE(analysis.valid(),quint64(2));
        QCOMPARE(analysis.skipped(),quint64(0));
        for(int i=0;i<CanvasFormatAnalysis::Variants;++i){
            const auto &s=analysis.result(i);
            QCOMPARE(s.completed,quint64(2));
            QCOMPARE(s.failed,quint64(0));
            QCOMPARE(s.timed,quint64(1));
            QCOMPARE(s.alphaMismatch,quint64(0));
            QCOMPARE(s.pixels,quint64(size.width())*size.height()*2);
            if(i==0)QCOMPARE(s.different,quint64(0));
        }
        QVERIFY(analysis.summary().contains("Canvas analysis control: PASS"));
        QCOMPARE(recorder.at(Stage::CanvasAnalysis).calls,Ns(2));
        QCOMPARE(recorder.at(Stage::SpectrumState).calls,Ns(121));
        QCOMPARE(recorder.selfTotal(),recorder.at(Stage::Compose).total);

        // Even a wrong opaque metadata hint may not authorize the probe's
        // byte-compatible premultiplied/RGBX reinterpretation.
        CanvasFormatAnalysis unsafe(true);
        WfsTimelineSpectrum::Layer layer;
        layer.settings.mode=0;layer.bands=bands;
        QImage alpha=original.copy();alpha.setPixelColor(0,0,QColor(13,67,193,128));
        QVERIFY(unsafe.select());
        unsafe.sample(alpha,original,layer);
        QCOMPARE(unsafe.selected(),quint64(1));
        QCOMPARE(unsafe.skipped(),quint64(1));
        QCOMPARE(unsafe.valid(),quint64(0));
        for(int i=0;i<CanvasFormatAnalysis::Variants;++i)QCOMPARE(unsafe.result(i).completed,quint64(0));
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
