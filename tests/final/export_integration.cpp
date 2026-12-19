// OPT-5 Final: test the actual production worker, not a parallel exporter.
// Include the implementation in this test translation unit to reach the
// internal Options/Control/execute without adding a production test API.
// No GUI dialog is invoked; the worker, decoder, compositor, encoder,
// output validation, cancellation gate and QSaveFile are real.
#include "timelineexport.cpp"
#include <QCryptographicHash>
#include <QThread>
#include <future>
#include <cstdio>
#include <iostream>

using namespace WfsTimelineExport;
namespace {
void require(bool ok,const QString &message){
    if(!ok)throw message;
}
QByteArray digest(const QString &path){
    QFile f(path);require(f.open(QIODevice::ReadOnly),"Cannot read fixture/output: "+path);
    QCryptographicHash hash(QCryptographicHash::Sha256);
    require(hash.addData(&f),"Cannot hash fixture/output");
    return hash.result().toHex();
}
void fixture(const QString &ffmpeg,const QString &path,const QString &size,const QString &duration){
    Control c(0);Process p(c);
    p.start(ffmpeg,{"-hide_banner","-loglevel","error","-nostdin","-y","-xerror",
        "-f","lavfi","-i","testsrc2=size="+size+":rate=30:duration="+duration,
        "-f","lavfi","-i","sine=frequency=440:sample_rate=48000:duration=2",
        "-map","0:v:0","-map","1:a:0","-c:v","libx264","-preset","ultrafast","-threads:v","1",
        "-pix_fmt","yuv420p","-c:a","aac","-ac","2","-ar","48000",path});
    p.finish(60000);
    require(QFileInfo(path).size()>0,"Empty fixture");
}
WfsProject::Clip video(std::uint64_t id,const QString &path,qint64 start){
    WfsProject::Clip c;c.id=id;c.name="Fixture video";c.color="#ff345b78";
    c.path=path.toUtf8().toStdString();c.timing={start,1000,0,2000};return c;
}
WfsProject::Clip effect(std::uint64_t id,const char *type,qint64 start,qint64 length,const QJsonObject &props){
    WfsProject::Clip c;c.id=id;c.name=type;c.effectType=type;c.color="#ff59478a";
    c.timing={start,length,0,0};c.effectJson=QJsonDocument(props).toJson(QJsonDocument::Compact).toStdString();
    return c;
}
Timeline makeTimeline(const QString &full,const QString &wide,const QString &portrait){
    auto doc=WfsProject::emptyDocument();
    // 30 full-size, 6 gap, 30 wide (24 fresh + 6 held),
    // 30 portrait and 30 animated full-size frames at 30fps.
    auto animated=video(4,full,3200);
    animated.animation.curves["VideoScale"]={{0,75,0},{10000,75,0}};
    animated.animation.curves["VideoRotation"]={{0,15,0},{10000,15,0}};
    animated.animation.curves["VideoOpacity"]={{0,72,0},{10000,72,0}};
    doc.timeline.tracks[0].clips={video(1,full,0),video(2,wide,1200),video(3,portrait,2200),animated};
    for(int mode=0;mode<5;++mode){
        auto props=WfsEffects::defaultProperties();props["VisualMode"]=mode;
        props["GlowPercent"]=20;props["OpacityPercent"]=80;
        props["PositionY"]=65;props["GradientSpeed"]=25;
        doc.timeline.tracks[2].clips.push_back(effect(10+mode,"Spectrum",mode*840,840,props));
    }
    auto bokeh=WfsEffects::defaultProperties();bokeh["BokehCount"]=28;bokeh["BokehAudioReactive"]=1;
    bokeh["BokehGradientEnabled"]=1;bokeh["BokehShape"]=2;
    doc.timeline.tracks[3].clips={effect(20,"Bokeh",0,4200,bokeh)};
    auto glow=WfsEffects::defaultProperties();glow["EdgeGlowOpacity"]=30;
    WfsProject::Track overlay;overlay.name="Overlay 2";overlay.kind="Overlay";overlay.color="#ff805a35";
    overlay.clips={effect(21,"Glow",0,4200,glow)};doc.timeline.tracks.push_back(overlay);
    require(WfsVideoPlan::build(doc.timeline).end==4200,"Unexpected fixture plan duration");
    return doc.timeline;
}
void cleanup(const Control &c,const QString &directory){
    require(!c.workspacePresentAfter,QStringLiteral("Workspace cleanup failed: run=%1 attempts=%2 elapsedMs=%3")
        .arg(c.id).arg(c.workspaceCleanupAttempts).arg(c.workspaceCleanupMs));
    require(c.cancel.state()==State::Finished,"Worker not terminal");
    require(QDir(directory).entryList({".wfs-export-*"},QDir::Dirs|QDir::Hidden|QDir::NoDotAndDotDot).isEmpty(),
        "Staging directory remains");
}
QByteArray success(const Options &o,const Timeline &timeline,const QStringList &protectedPaths,
                   const QString &directory,quint64 id,bool fitted){
    Control c(id);const auto r=execute(o,timeline,protectedPaths,c);
    require(r.ok&&!r.cancelled,"Actual worker export failed: "+r.error);
    require(c.committed&&c.workspaceCreated&&c.stage.load()==7,"Expected verified publication");
    require(c.frames.load()==126&&c.totalFrames.load()==126,"Scheduled frame count mismatch");
    require(r.heldFrames==6,"Expected exactly six clean EOF held frames, got "+QString::number(r.heldFrames));
    require(c.mixedPcmBytes==qint64(126)*1600*4,"Mixed PCM frame count mismatch");
    require(!r.profile.contains("CHECK COUNTERS"),"Profile accounting failure: "+r.profile);
    for(const QString &needle:QStringList{"Profile accounting: PASS","Canvas accounting: PASS",
            "copy accounting: PASS","Fitted background accounting: PASS","transport accounting: PASS",
            "Analysis accounting: PASS","Cohort accounting: PASS","Bars cache accounting: PASS","Bokeh candidate accounting: PASS"})
        require(r.profile.contains(needle),"Missing profile check: "+needle+"\n"+r.profile);
    require(r.profile.contains(fitted?"Fitted background frames: 60":"Fitted background frames: 0"),
        "Unexpected effective fitted frame count: "+r.profile);
    require(r.profile.contains("Disposable background frames: 0"),"Unexpected disposable route");
    cleanup(c,directory);
    const auto sha=digest(o.output);
    std::cout<<"WFS-FINAL success run="<<id<<" fitted="<<fitted<<" frames="<<c.frames.load()
        <<" held="<<r.heldFrames<<" mixedBytes="<<c.mixedPcmBytes<<" sha256="<<sha.constData()<<'\n'
        <<r.profile.toStdString()<<'\n'<<std::flush;
    return sha;
}
void cancelRender(const Options &o,const Timeline &timeline,const QStringList &protectedPaths,
                  const QString &directory,quint64 id,const QByteArray &previous){
    Control c(id);
    auto job=std::async(std::launch::async,[&]{return execute(o,timeline,protectedPaths,c);});
    QElapsedTimer timeout;timeout.start();bool accepted=false;
    while(job.wait_for(std::chrono::milliseconds(1))!=std::future_status::ready){
        if(c.stage.load()==3&&c.frames.load()>=2){accepted=c.cancel.request();break;}
        if(timeout.elapsed()>120000){c.cancel.request();break;}
    }
    const auto r=job.get();
    require(accepted&&r.cancelled&&!r.ok&&!c.committed,"Render cancellation did not win");
    require(c.workspaceCreated&&c.frames.load()>=2&&c.frames.load()<126,"Did not cancel active rendering");
    cleanup(c,directory);
    if(previous.isEmpty())require(!QFileInfo::exists(o.output),"Cancelled new output was published");
    else require(digest(o.output)==previous,"Cancelled overwrite changed destination");
    std::cout<<"WFS-FINAL cancel PASS run="<<id<<" frames="<<c.frames.load()<<" elapsedMs="<<c.elapsedMs()<<'\n'<<std::flush;
}
}
int main(int argc,char **argv){
    QApplication app(argc,argv);
    // Keep actual worker terminal/cleanup diagnostics in CI on Windows,
    // where Qt's default handler can route messages to the debugger.
    qInstallMessageHandler([](QtMsgType,const QMessageLogContext &,const QString &message){
        const auto utf8=message.toUtf8();
        std::fprintf(stderr,"%s\n",utf8.constData());std::fflush(stderr);
    });
    try{
        require(app.arguments().size()==3,"Usage: export_integration FFMPEG FFPROBE");
        // Ignore any developer route overrides from the ambient shell.
        qunsetenv("WFS_EXPORT_CANVAS_ANALYSIS");qunsetenv("WFS_EXPORT_CANVAS_CONTIGUOUS_COPY");
        Options o;require(!o.gpuProbe&&!o.optimizeBars&&o.fittedBackground&&!o.reuseDecodedFrame&&!o.optimizeBokeh,
            "Accepted default policy changed");
        o.ffmpeg=app.arguments()[1];o.ffprobe=app.arguments()[2];o.size=QSize(320,180);
        QTemporaryDir tmp;require(tmp.isValid(),"Cannot create isolated test directory");
        const auto full=tmp.filePath("full.mp4"),wide=tmp.filePath("wide.mp4"),portrait=tmp.filePath("portrait.mp4");
        fixture(o.ffmpeg,full,"320x180","2");fixture(o.ffmpeg,wide,"320x100","0.8");fixture(o.ffmpeg,portrait,"100x180","2");
        const QStringList protectedPaths{full,wide,portrait};
        const auto originalFull=digest(full),originalWide=digest(wide),originalPortrait=digest(portrait);
        const auto timeline=makeTimeline(full,wide,portrait);
        auto reference=o;reference.fittedBackground=false;reference.output=tmp.filePath("reference.mp4");
        const auto refSha=success(reference,timeline,protectedPaths,tmp.path(),1,false);
        o.output=tmp.filePath("default.mp4");
        const auto fittedSha=success(o,timeline,protectedPaths,tmp.path(),2,true);
        require(refSha==fittedSha,"Reference/default MP4 SHA-256 mismatch");
        auto newOutput=o;newOutput.output=tmp.filePath("cancelled-new.mp4");
        cancelRender(newOutput,timeline,protectedPaths,tmp.path(),3,{});
        auto overwrite=o;overwrite.overwrite=true;
        cancelRender(overwrite,timeline,protectedPaths,tmp.path(),4,fittedSha);
        require(success(overwrite,timeline,protectedPaths,tmp.path(),5,true)==fittedSha,"Retry/overwrite hash changed");
        // Existing destination without overwrite permission, protected source,
        // and actual source probe failure must never publish a partial file.
        {
            Control c(6);const auto r=execute(o,timeline,protectedPaths,c);
            require(!r.ok&&!r.cancelled&&!c.committed&&digest(o.output)==fittedSha,"Existing destination guard failed");
            cleanup(c,tmp.path());
        }
        {
            auto protectedOutput=overwrite;protectedOutput.output=full;Control c(7);
            const auto r=execute(protectedOutput,timeline,protectedPaths,c);
            require(!r.ok&&!r.cancelled&&!c.committed&&digest(full)==originalFull,"Source overwrite guard failed");
            cleanup(c,tmp.path());
        }
        {
            auto broken=timeline;broken.tracks[0].clips[0].path=tmp.filePath("missing.mp4").toUtf8().toStdString();
            Control c(8);const auto r=execute(overwrite,broken,protectedPaths,c);
            require(!r.ok&&!r.cancelled&&!c.committed&&digest(o.output)==fittedSha,"Source failure changed destination");
            cleanup(c,tmp.path());
        }
        require(digest(full)==originalFull&&digest(wide)==originalWide&&digest(portrait)==originalPortrait,"Source modified");
        std::cout<<"PASS WFS-FINAL actual worker: 3 complete exports, 126 frames each, 6 held each, exact SHA-256; "
            <<"2 active render cancels, 3 destination/source guards, cleanup, retry, source integrity\n"<<std::flush;
        return 0;
    }catch(const QString &e){std::cerr<<e.toStdString()<<'\n';}
    catch(const std::exception &e){std::cerr<<e.what()<<'\n';}
    catch(...){std::cerr<<"Unexpected integration exception\n";}
    return 1;
}
