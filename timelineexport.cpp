#include "timelineexport.h"
#include "timelineexportframes.h"
#include "timelineexportlookahead.h"
#include "timelineexportpolicy.h"
#include "timelineexportrules.h"
#include "timelineexportprocess.h"
#include "timelineexportendurance.h"
#include "timelineexportprofile.h"
#include "gpurenderer.h"
#include <QCheckBox>
#include <QApplication>
#include <QComboBox>
#include <QClipboard>
#include <QSysInfo>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QElapsedTimer>
#include <QDebug>
#include <QDateTime>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QFutureWatcher>
#include <QJsonArray>
#include <QLabel>
#include <QMessageBox>
#include <QProcess>
#include <QProgressBar>
#include <QPushButton>
#include <QSaveFile>
#include <QScopedValueRollback>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QTemporaryDir>
#include <QThread>
#include <QTimer>
#include <QVBoxLayout>
#include <QtConcurrent/QtConcurrentRun>
#include <atomic>
#include <chrono>
#include <array>
#include <algorithm>
#include <memory>
#include <exception>
#include <limits>

namespace WfsTimelineExport {
namespace {
using namespace WfsAudioRules;
using WfsExportProfile::Stage;
using WfsExportProfile::Scope;
using WfsExportProfile::timed;
using WfsProject::Timeline;
using WfsExportRules::frameCount;
using WfsExportRules::frameTime;
using WfsExportRules::firstFrame;
using WfsExportRules::sampleCount;
struct Options {
    QSize size{1920,1080};int fps=30,crf=23;
    bool qsv=false,overwrite=false;
    bool gpuProbe=WfsExportPolicy::DefaultGpuProbe;
    bool optimizeBars=WfsExportPolicy::DefaultOptimizedBars;
    bool fittedBackground=WfsExportPolicy::DefaultFittedBackground;
    bool reuseDecodedFrame=WfsExportPolicy::DefaultDisposableFrame;
    bool optimizeBokeh=false;
    QString preset="medium",output,ffmpeg,ffprobe;
};
using WfsExportEndurance::State;
struct Control {
    explicit Control(quint64 run):id(run){}
    const quint64 id;
    const std::chrono::steady_clock::time_point created=std::chrono::steady_clock::now();
    WfsExportEndurance::CancelGate cancel;
    std::atomic_int stage{0},progress{0};
    std::atomic<qint64> frames{0},totalFrames{0},lastProgressMs{0};
    qint64 elapsedMs() const {
        return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-created).count();
    }
    // Worker-owned, read by the GUI only after the future has completed.
    bool workspaceCreated=false,workspacePresentAfter=false,committed=false;
    int workspaceCleanupAttempts=0;
    qint64 workspaceCleanupMs=0,estimatedPcmBytes=-1,decodedPcmBytes=0,mixedPcmBytes=-1,
        stagedBytes=-1,saveAvailableBytes=-1,commitMs=-1,committedHeldFrames=0;
};
// Preserve QTemporaryDir's existing auto-removal; observe cleanup only
// after later QFile/Process/QSaveFile locals have been destroyed.
struct Workspace {
    Control &control;
    std::unique_ptr<QTemporaryDir> directory;
    Workspace(Control &c,const QString &pattern):control(c),directory(std::make_unique<QTemporaryDir>(pattern)){
        control.workspaceCreated=directory->isValid();
    }
    ~Workspace(){
        const QString path=directory->isValid()?directory->path():QString{};
        const auto started=control.elapsedMs();
        // The owned directory can remain temporarily locked on Windows
        // after cancellation has joined child processes. Retry removal only
        // within this original QTemporaryDir, never a destination/source.
        // Bound extra worker cleanup delay to 1000ms; retain the existing
        // terminal warning if the directory still cannot be removed.
        if(!path.isEmpty()){
            constexpr std::array<unsigned long,6> delays={0,40,80,160,320,400};
            for(const auto delay:delays){
                if(delay)QThread::msleep(delay);
                ++control.workspaceCleanupAttempts;
                if(!QFileInfo::exists(path)||directory->remove())break;
                const auto remaining=QDir(path).entryList(QDir::AllEntries|QDir::Hidden|QDir::System|QDir::NoDotAndDotDot);
                qWarning().noquote()<<"WFS-OPT5-final workspace-remove-retry"<<"runId="<<control.id
                    <<"attempt="<<control.workspaceCleanupAttempts<<"remainingEntries="<<remaining.size();
            }
        }
        directory.reset();
        control.workspaceCleanupMs=control.elapsedMs()-started;
        control.workspacePresentAfter=!path.isEmpty()&&QFileInfo::exists(path);
    }
};
const char *stageName(int stage){
    switch(stage){
    case 0:return "probe";case 1:return "audio-decode";case 2:return "mix";
    case 3:return "render";case 4:return "finalize-verify";case 5:return "save";
    case 6:return "commit";case 7:return "complete";default:return "unknown";
    }
}
struct Result {bool ok=false,cancelled=false;QString error;qint64 heldFrames=0;QString profile;};
struct Cancelled {};
void check(const Control &control){if(control.cancel.load())throw Cancelled{};}
QString pathText(const std::string &s){return QString::fromUtf8(s.data(),int(s.size()));}
QString seconds(qint64 ms){return QString::number(ms/1000.0,'f',3);}
QString identity(const QString &path){
    const QFileInfo info(path);auto id=info.canonicalFilePath();
    if(id.isEmpty())id=QDir::cleanPath(info.absoluteFilePath());
#ifdef Q_OS_WIN
    id=id.toCaseFolded();
#endif
    return id;
}
void guardDestination(const QString &output,const QStringList &protectedPaths,bool overwrite){
    const auto dest=identity(output);
    for(const auto &path:protectedPaths)if(!path.isEmpty() && identity(path)==dest)
        throw QStringLiteral("The output must not overwrite a source media file.");
    if(QFileInfo(output).exists() && !overwrite)
        throw QStringLiteral("The destination already exists. Choose another name.");
}
void progress(Control &c,int stage,int value){
    const auto previous=c.stage.exchange(stage);
    c.progress.store(qBound(0,value,1000));
    const auto now=c.elapsedMs();c.lastProgressMs.store(now);
    if(previous!=stage)qInfo().noquote()<<"WFS-OPT4.5 export-stage"<<"runId="<<c.id
        <<"elapsedMs="<<now<<"stage="<<stageName(stage)<<"frames="<<c.frames.load()
        <<"totalFrames="<<c.totalFrames.load()<<"progressPermille="<<c.progress.load();
}
void writeAll(QIODevice &device,const QByteArray &data){
    qint64 sent=0;while(sent<data.size()){
        const qint64 n=device.write(data.constData()+sent,data.size()-sent);
        if(n<=0)throw QStringLiteral("Cannot write export data: ")+device.errorString();
        sent+=n;
    }
}
using Process = WfsExportIo::Process<Control, Cancelled>;

struct Source {
    int video=-1,audio=-1;QSize fit;QString pcmPath;std::unique_ptr<QFile> pcm;
    qint64 audioEnd=0,videoEnd=-1;bool explicitAudio=false,opaque=false;
    // Diagnostic metadata only; no source paths in the profile.
    QString codec,pixelFormat,rate;QSize originalSize;int profileId=0;
    quint64 outputFrames=0,rawFrames=0,rawBytes=0;
    WfsExportProfile::Ns inputNs=0,composeNs=0,sendNs=0;
};
struct Payload {
    quint64 videoFrames=0,decodedFrames=0,decoderBytes=0,encoderBytes=0,pcmBytes=0,pcmReads=0;
    quint64 segments=0,gapSegments=0,decoderStarts=0,recoveryStarts=0;
};
QString detailedProfile(const WfsExportProfile::Recorder &profile,const Payload &bytes,
                        const std::map<QString,Source> &sources,const Options &o,
                        qint64 frames,qint64 outputBytes)
{
    const auto ms=[](WfsExportProfile::Ns ns){return QString::number(double(ns)/WfsExportProfile::NsPerMs,'f',3);};
    const auto avg=[&](WfsExportProfile::Ns ns,quint64 n){return n?QString::number(double(ns)/n/WfsExportProfile::NsPerMs,'f',3):QStringLiteral("-");};
    QString out=QStringLiteral(
        "\n\nOPT-3.1 detailed profile v1 | baseline 21fdc73\n"
        "Compositor: CPU QPainter | Decoder: FFmpeg software RGBA\n"
        "Encoder input: RGBA | output pixel format requested: %1 | quality: %2\n"
        "System: %3 | architecture: %4\n"
        "Scheduled frames: %5 | video frames: %6 | gap frames: %7\n"
        "Frame-bearing segments: %8 | gap segments: %9 | regular decoder starts: %10 | recovery starts: %11\n"
        "Complete raw frames read (incl. recovery): %12 | decoder RGBA bytes: %13\n"
        "Encoder RGBA bytes submitted: %14 | mixed PCM read calls: %15 | PCM file bytes read: %16\n"
        "Output MP4 bytes: %17\n")
        .arg(o.qsv?QStringLiteral("nv12"):QStringLiteral("yuv420p")).arg(o.crf)
        .arg(QSysInfo::prettyProductName(),QSysInfo::currentCpuArchitecture())
        .arg(frames).arg(bytes.videoFrames).arg(quint64(frames)-bytes.videoFrames)
        .arg(bytes.segments).arg(bytes.gapSegments).arg(bytes.decoderStarts).arg(bytes.recoveryStarts)
        .arg(bytes.decodedFrames).arg(bytes.decoderBytes).arg(bytes.encoderBytes)
        .arg(bytes.pcmReads).arg(bytes.pcmBytes).arg(outputBytes);
    out+=QStringLiteral(
        "\nWall time on export worker, not subprocess CPU/GPU execution time.\n"
        "Total includes nested calls; self excludes them. Do not sum Total rows.\n"
        "Mean/P95/max are per invocation (frame row = per output frame).\n"
        "P95 uses 1 ms buckets; >=128 ms is the overflow bucket.\n"
        "Frame excludes regular decoder/encoder start and segment-end finish.\n"
        "Wait rows include producer/consumer stalls, not pure codec time.\n"
        "Byte counts are logical host/process payload, not GPU transfers or RAM.\n"
        "Stage | calls | total ms | self ms | mean ms | P95 upper ms | max ms\n");
    for(std::size_t i=0;i<WfsExportProfile::Names.size();++i){
        const auto &s=profile.at(static_cast<Stage>(i));
        if(!s.calls)continue;
        const int p95=s.p95UpperMs();
        out+=QStringLiteral("%1 | %2 | %3 | %4 | %5 | %6 | %7\n")
            .arg(QString::fromLatin1(WfsExportProfile::Names[i])).arg(qulonglong(s.calls))
            .arg(ms(s.total),ms(s.self),avg(s.total,s.calls),
                 p95>int(WfsExportProfile::HistogramLimit)?QStringLiteral(">=128"):QString::number(p95),ms(s.max));
    }
    // Diagnostic accounting check, not a new output-validation rule.
    quint64 sourceFrames=0,rawFrames=0,rawBytes=0;
    for(const auto &entry:sources){
        sourceFrames+=entry.second.outputFrames;
        rawFrames+=entry.second.rawFrames;rawBytes+=entry.second.rawBytes;
    }
    const auto count=quint64(frames);
    const bool consistent=profile.at(Stage::Frame).calls==count &&
        profile.at(Stage::Compose).calls==count && profile.at(Stage::EncoderSend).calls==count &&
        profile.at(Stage::PcmRead).calls==bytes.pcmReads &&
        sourceFrames==bytes.videoFrames && rawFrames==bytes.decodedFrames && rawBytes==bytes.decoderBytes &&
        bytes.encoderBytes==count*quint64(o.size.width())*quint64(o.size.height())*4 &&
        profile.selfTotal()==profile.at(Stage::Render).total+profile.at(Stage::EncoderDrain).total+profile.at(Stage::Verify).total;
    out+=QStringLiteral("\nProfile accounting: %1 (frame counts, logical bytes, nested wall-time conservation)\n")
        .arg(consistent?QStringLiteral("PASS"):QStringLiteral("CHECK COUNTERS"));
    // Largest contributors first, bounded display; IDs refer only to this run.
    std::vector<const Source*> ranked;
    for(const auto &entry:sources)if(entry.second.outputFrames)ranked.push_back(&entry.second);
    std::sort(ranked.begin(),ranked.end(),[](const Source *a,const Source *b){
        return a->inputNs!=b->inputNs?a->inputNs>b->inputNs:a->profileId<b->profileId;
    });
    out+=QStringLiteral("\nVideo sources (top 12 by accumulated frame-input time; %1 used):\n").arg(qulonglong(ranked.size()));
    for(std::size_t i=0;i<std::min<std::size_t>(12,ranked.size());++i){
        const auto &s=*ranked[i];
        out+=QStringLiteral("source %1 | %2 %3x%4 %5 @ %6 | fit %7x%8 | frames %9 | raw frames %10 | raw bytes %11 | mean input/compose/send ms %12/%13/%14\n")
            .arg(s.profileId).arg(s.codec).arg(s.originalSize.width()).arg(s.originalSize.height())
            .arg(s.pixelFormat,s.rate).arg(s.fit.width()).arg(s.fit.height()).arg(s.outputFrames)
            .arg(s.rawFrames).arg(s.rawBytes).arg(avg(s.inputNs,s.outputFrames),avg(s.composeNs,s.outputFrames),avg(s.sendNs,s.outputFrames));
    }
    return out;
}
Source probe(const Options &o,const QString &path,Control &c){
    if(!QFileInfo(path).isFile())throw QStringLiteral("Missing source: ")+path;
    Process process(c);process.start(o.ffprobe,{"-v","error","-show_streams","-show_format","-of","json",path});
    QJsonParseError err;const auto doc=QJsonDocument::fromJson(process.finish(60000,true),&err);
    if(err.error!=QJsonParseError::NoError || !doc.isObject())throw QStringLiteral("Cannot inspect source: ")+path;
    Source source;
    for(const auto &value:doc.object().value("streams").toArray()){
        const auto s=value.toObject();const int index=s.value("index").toInt(-1);
        const auto kind=s.value("codec_type").toString();
        if(index<0)continue;
        if(kind=="audio" && source.audio<0)source.audio=index;
        if(kind!="video" || source.video>=0 || s.value("disposition").toObject().value("attached_pic").toInt())continue;
        const int width=s.value("width").toInt(),height=s.value("height").toInt();
        if(width<=0 || height<=0)continue;
        double ratio=double(width)/height;
        const auto sar=s.value("sample_aspect_ratio").toString().split(':');
        if(sar.size()==2){bool a=false,b=false;const double x=sar[0].toDouble(&a),y=sar[1].toDouble(&b);if(a&&b&&x>0&&y>0)ratio*=x/y;}
        double rotation=s.value("tags").toObject().value("rotate").toString().toDouble();
        for(const auto &side:s.value("side_data_list").toArray())if(side.toObject().contains("rotation"))
            rotation=side.toObject().value("rotation").toDouble();
        if(std::isfinite(rotation) && std::abs(std::remainder(rotation,180.0))>45.0)ratio=1/ratio;
        const auto fit=WfsExportRules::fit(o.size.width(),o.size.height(),ratio);
        if(fit.w>0 && fit.h>0){
            source.video=index;source.fit=QSize(fit.w,fit.h);
            source.originalSize=QSize(width,height);
            source.codec=s.value("codec_name").toString().left(48);
            source.pixelFormat=s.value("pix_fmt").toString().left(48);
            source.rate=s.value("avg_frame_rate").toString().left(32);
            // Only known non-alpha formats may bypass compositing over black.
            const auto fmt=s.value("pix_fmt").toString();
            source.opaque=fmt.startsWith("yuv420p") || fmt.startsWith("yuv422p") || fmt.startsWith("yuv444p") ||
                fmt=="yuvj420p" || fmt=="yuvj422p" || fmt=="yuvj444p" ||
                fmt=="nv12" || fmt=="nv21" || fmt=="p010le" || fmt=="rgb24" || fmt=="bgr24";
            // Input -ss is relative to the container start, not stream zero.
            bool durationOk=false,startOk=false,formatOk=false;
            const double duration=s.value("duration").toString().toDouble(&durationOk);
            const double start=s.value("start_time").toString().toDouble(&startOk);
            const double formatStart=doc.object().value("format").toObject().value("start_time").toString().toDouble(&formatOk);
            const double end=duration+(startOk?start:0)-(formatOk?formatStart:0);
            if(durationOk && std::isfinite(end) && end>0 && end<=WfsProject::MaxTime/1000.0+1)
                source.videoEnd=qRound64(end*1000);
        }
    }
    return source;
}
QByteArray mix(const std::vector<Region> &regions,const WfsIntervals::Index &regionIndex,std::map<QString,Source> &sources,qint64 start,int frames,Control &control){
    std::vector<float> sum(std::size_t(frames)*Channels,0.0f);
    for(const auto i:regionIndex.overlap(start,start+frames)){
        const auto &r=regions[i];
        check(control);
        const qint64 begin=qMax(start,qint64(r.start*FramesPerMs)),end=qMin(start+frames,qint64(r.end*FramesPerMs));
        if(begin>=end)continue;
        auto &source=sources.at(pathText(r.path));if(!source.pcm)continue;
        const qint64 offset=(qint64(r.sourceIn*FramesPerMs)+begin-qint64(r.start*FramesPerMs))*BytesPerFrame;
        const qint64 bytes=qMin((end-begin)*BytesPerFrame,source.pcm->size()-offset);
        if(bytes<=0)continue;
        if(!source.pcm->seek(offset))throw QStringLiteral("Cannot seek decoded audio: ")+pathText(r.path);
        const QByteArray pcm=source.pcm->read(bytes);
        if(pcm.size()!=bytes || bytes%BytesPerFrame)throw QStringLiteral("Cannot read decoded audio: ")+pathText(r.path);
        const auto *data=reinterpret_cast<const uchar*>(pcm.constData());
        for(qint64 i=0;i<bytes/BytesPerFrame;++i){
            const float gain=gainAtFrame(r,begin+i);const auto at=std::size_t(begin-start+i)*Channels;
            sum[at]+=float(qFromLittleEndian<qint16>(data+i*BytesPerFrame))/32768.0f*gain;
            sum[at+1]+=float(qFromLittleEndian<qint16>(data+i*BytesPerFrame+2))/32768.0f*gain;
        }
    }
    QByteArray pcm(frames*BytesPerFrame,'\0');auto *data=reinterpret_cast<uchar*>(pcm.data());
    for(std::size_t i=0;i<sum.size();++i)qToLittleEndian<qint16>(toPcm(sum[i]),data+i*2);
    return pcm;
}

 // OPT-5.1: fixed-size, per-output-frame cohorts. Existing nested stage
 // recorder remains the timing source; no per-frame logging or allocation.
 struct FrameCohorts {
    using Ns=WfsExportProfile::Ns;
    using Stats=WfsExportProfile::Stats;
    struct Snapshot {
        Ns input=0,compose=0,bands=0,send=0,bars=0,bokeh=0,barsCalls=0,bokehCalls=0;
    };
    struct Bucket {
        Stats input,compose,bands,send,work,bars,bokeh;
        Ns overBudget=0;
        void add(const Snapshot &s,int fps){
            const Ns exclusive=s.compose-std::min(s.compose,s.bands);
            const Ns sum=s.input+s.compose+s.send;
            input.add(s.input,0);compose.add(exclusive,0);bands.add(s.bands,0);send.add(s.send,0);
            work.add(sum,0);bars.add(s.bars,0);bokeh.add(s.bokeh,0);
            if(sum>1000000000ULL/Ns(fps))++overBudget;
        }
    };
    std::array<Bucket,5> paths;
    std::array<Bucket,4> effects;
    static Snapshot snapshot(const WfsExportProfile::Recorder &r){
        return {r.at(Stage::Input).total,r.at(Stage::Compose).total,r.at(Stage::Bands).total,
            r.at(Stage::EncoderSend).total,r.at(Stage::Bars).total,r.at(Stage::Bokeh).total,
            r.at(Stage::Bars).calls,r.at(Stage::Bokeh).calls};
    }
    void add(const Snapshot &before,const Snapshot &after,int path,int fps){
        const Snapshot s{after.input-before.input,after.compose-before.compose,after.bands-before.bands,
            after.send-before.send,after.bars-before.bars,after.bokeh-before.bokeh,
            after.barsCalls-before.barsCalls,after.bokehCalls-before.bokehCalls};
        paths[std::size_t(path)].add(s,fps);
        const int effect=(s.barsCalls?1:0)|(s.bokehCalls?2:0);
        effects[std::size_t(effect)].add(s,fps);
    }
    QString summary(const WfsExportProfile::Recorder &r,qint64 frames,int fps,
                    qint64 direct,qint64 fast,qint64 fitted,qint64 disposable)const{
        const auto ms=[](Ns n){return double(n)/WfsExportProfile::NsPerMs;};
        const auto mean=[&](const Stats &s){return s.calls?QString::number(ms(s.total)/double(s.calls),'f',3):QStringLiteral("-");};
        const auto p95=[](const Stats &s){return s.p95UpperMs()>int(WfsExportProfile::HistogramLimit)?
            QStringLiteral(">=128"):QString::number(s.p95UpperMs());};
        QString out=QStringLiteral("\n\nOPT-5.1 | CPU compositor cohorts | baseline 804cfc8"
            "\nFrame budget: %1 ms @ %2 fps"
            "\nEach group partitions the same frames; do not add rows across groups."
            "\nWork = frame-input + inclusive compose + encoder-send, excludes segment startup/drain and other overhead."
            "\nCompose excludes requested-bands. Bars/Bokeh are inclusive per output frame, not per layer."
            "\nGroup | frames | input mean ms | FFT/read mean ms | compose mean ms | send mean ms"
            " | work mean ms | work P95 upper ms | work max ms | over budget | bars mean ms | bokeh mean ms")
            .arg(1000.0/fps,0,'f',3).arg(fps);
        const auto row=[&](const char *name,const Bucket &b){
            if(!b.work.calls)return;
            out+=QStringLiteral("\n%1 | %2 | %3 | %4 | %5 | %6 | %7 | %8 | %9 | %10 | %11 | %12")
                .arg(QString::fromLatin1(name)).arg(qulonglong(b.work.calls))
                .arg(mean(b.input),mean(b.bands),mean(b.compose),mean(b.send),mean(b.work),p95(b.work))
                .arg(ms(b.work.max),0,'f',3).arg(qulonglong(b.overBudget)).arg(mean(b.bars),mean(b.bokeh));
        };
        row("direct",paths[0]);row("fast-background",paths[1]);row("reference-canvas",paths[2]);
        row("fitted-background",paths[3]);row("disposable-background",paths[4]);
        row("neither Bars nor Bokeh",effects[0]);row("Bars only (of these two)",effects[1]);
        row("Bokeh only (of these two)",effects[2]);row("Bars+Bokeh",effects[3]);
        const auto accounted=[&](const auto &buckets){
            Ns n=0,input=0,compose=0,bands=0,send=0,bars=0,bokeh=0;
            for(const auto &b:buckets){n+=b.work.calls;input+=b.input.total;compose+=b.compose.total;
                bands+=b.bands.total;send+=b.send.total;bars+=b.bars.total;bokeh+=b.bokeh.total;}
            return n==Ns(frames)&&input==r.at(Stage::Input).total&&bands==r.at(Stage::Bands).total&&
                compose+bands==r.at(Stage::Compose).total&&send==r.at(Stage::EncoderSend).total&&
                bars==r.at(Stage::Bars).total&&bokeh==r.at(Stage::Bokeh).total;
        };
        const bool ok=accounted(paths)&&accounted(effects)&&paths[0].work.calls==Ns(direct)&&
            paths[1].work.calls==Ns(fast)&&paths[2].work.calls==Ns(frames-direct-fast-fitted-disposable)&&
            paths[3].work.calls==Ns(fitted)&&paths[4].work.calls==Ns(disposable);
        out+=QStringLiteral("\nCohort accounting: %1 (both partitions and stage totals)").arg(ok?"PASS":"CHECK COUNTERS");
        return out;
    }
 };

Result executeInner(const Options &o,const Timeline &timeline,const QStringList &protectedPaths,Control &control){
    try{
        QString gpuReport=QStringLiteral("status=disabled");
        qint64 gpuProbeMs=0;
        if(o.gpuProbe){
            check(control);
            guardDestination(o.output,protectedPaths,o.overwrite);
            QElapsedTimer probeClock;probeClock.start();
            qInfo().noquote()<<"WFS-OPT5.1 gpu-probe-start"<<"runId="<<control.id;
            // Diagnostic only. Failure must not change CPU export or publish policy.
            try{
                gpuReport=GpuRenderer::exportFeasibilityProbe(o.size.width(),o.size.height(),[&]{return control.cancel.load();});
            }catch(...){gpuReport=QStringLiteral("status=exception");}
            gpuProbeMs=probeClock.elapsed();
            qInfo().noquote()<<"WFS-OPT5.1 gpu-probe-end"<<"runId="<<control.id<<"wallMs="<<gpuProbeMs<<"\n"<<gpuReport;
            check(control);
        }
        // Snapshot diagnostic overrides once before any preflight. Keep the
        // OPT-3 contiguous-copy override semantics, including invalid values.
        // Fitted preparation is now the default, but only after exact parity.
        const bool canvasAnalysis=qEnvironmentVariableIntValue("WFS_EXPORT_CANVAS_ANALYSIS")==1;
        const bool contiguousDefault=!qEnvironmentVariableIsSet("WFS_EXPORT_CANVAS_CONTIGUOUS_COPY");
        const bool contiguousCopy=contiguousDefault ||
            qEnvironmentVariableIntValue("WFS_EXPORT_CANVAS_CONTIGUOUS_COPY")==1;
        WfsOptimizedBars::ParityResult barsParity;
        bool optimizedBars=false;
        qint64 barsProbeMs=0;
        if(o.optimizeBars){
            check(control);guardDestination(o.output,protectedPaths,o.overwrite);
            if(canvasAnalysis)barsParity.status=QStringLiteral("reference-canvas-analysis-enabled");
            else{
                QElapsedTimer clock;clock.start();
                qInfo().noquote()<<"WFS-OPT5.2a bars-parity-start"<<"runId="<<control.id;
                try{barsParity=WfsOptimizedBars::verify(o.size,[&]{return control.cancel.load();});}
                catch(...){barsParity.status=QStringLiteral("exception");}
                barsProbeMs=clock.elapsed();optimizedBars=barsParity.passed();
                qInfo().noquote()<<"WFS-OPT5.2a bars-parity-end"<<"runId="<<control.id
                    <<"wallMs="<<barsProbeMs<<barsParity.summary();
                check(control);
            }
        }
        qInfo().noquote()<<"WFS-OPT5.2a bars-route"<<"runId="<<control.id
            <<"requested="<<(o.optimizeBars?"optimized":"reference")
            <<"effective="<<(optimizedBars?"optimized":"reference")<<barsParity.summary();
        FittedBackgroundParity fittedParity;
        bool fittedBackground=false;
        qint64 fittedProbeMs=0;
        const auto fittedGate=WfsExportPolicy::gate(o.fittedBackground,canvasAnalysis,optimizedBars,contiguousCopy);
        if(o.fittedBackground){
            check(control);guardDestination(o.output,protectedPaths,o.overwrite);
            if(fittedGate!=WfsExportPolicy::Gate::Ready)
                fittedParity.status=QString::fromLatin1(WfsExportPolicy::status(fittedGate));
            else{
                QElapsedTimer clock;clock.start();
                qInfo().noquote()<<"WFS-OPT5.3a fitted-parity-start"<<"runId="<<control.id;
                try{fittedParity=verifyFittedBackground(o.size,[&]{return control.cancel.load();});}
                catch(...){fittedParity.status=QStringLiteral("exception");}
                fittedProbeMs=clock.elapsed();fittedBackground=WfsExportPolicy::enabled(fittedGate,fittedParity.passed());
                qInfo().noquote()<<"WFS-OPT5.3a fitted-parity-end"<<"runId="<<control.id
                    <<"wallMs="<<fittedProbeMs<<fittedParity.summary();
                check(control);
            }
        }
        qInfo().noquote()<<"WFS-OPT5.3a fitted-route"<<"runId="<<control.id
            <<"requested="<<(o.fittedBackground?"fitted-copy":"reference")
            <<"effective="<<(fittedBackground?"fitted-copy":"reference")<<fittedParity.summary();
        DisposableBackgroundParity disposableParity;
        bool reuseDecodedFrame=false;
        qint64 disposableProbeMs=0;
        const auto disposableGate=WfsExportPolicy::gate(o.reuseDecodedFrame,canvasAnalysis,optimizedBars,contiguousCopy);
        if(o.reuseDecodedFrame){
            check(control);guardDestination(o.output,protectedPaths,o.overwrite);
            if(disposableGate!=WfsExportPolicy::Gate::Ready)
                disposableParity.status=QString::fromLatin1(WfsExportPolicy::status(disposableGate));
            else{
                QElapsedTimer clock;clock.start();
                qInfo().noquote()<<"WFS-OPT5.3b disposable-parity-start"<<"runId="<<control.id;
                try{disposableParity=verifyDisposableBackground(o.size,fittedBackground,[&]{return control.cancel.load();});}
                catch(...){disposableParity.status=QStringLiteral("exception");}
                disposableProbeMs=clock.elapsed();reuseDecodedFrame=WfsExportPolicy::enabled(disposableGate,disposableParity.passed());
                qInfo().noquote()<<"WFS-OPT5.3b disposable-parity-end"<<"runId="<<control.id
                    <<"wallMs="<<disposableProbeMs<<disposableParity.summary();
                check(control);
            }
        }
        qInfo().noquote()<<"WFS-OPT5.3b transport-route"<<"runId="<<control.id
            <<"requested="<<(o.reuseDecodedFrame?"disposable":"reference")
            <<"effective="<<(reuseDecodedFrame?"disposable":"reference")<<disposableParity.summary();
        WfsBokehPreparedPaint::Parity bokehParity;
        bool preparedBokeh=false;
        qint64 bokehProbeMs=0;
        if(o.optimizeBokeh){
            check(control);guardDestination(o.output,protectedPaths,o.overwrite);
            if(canvasAnalysis)bokehParity.status=QStringLiteral("reference-canvas-analysis-enabled");
            else if(optimizedBars)bokehParity.status=QStringLiteral("reference-optimized-bars-enabled");
            else if(reuseDecodedFrame)bokehParity.status=QStringLiteral("reference-disposable-enabled");
            else if(!contiguousCopy)bokehParity.status=QStringLiteral("reference-row-copy-override");
            else{
                QElapsedTimer clock;clock.start();
                qInfo().noquote()<<"WFS-OPT5.4a bokeh-parity-start"<<"runId="<<control.id;
                try{bokehParity=WfsBokehPreparedPaint::verify(o.size,[&]{return control.cancel.load();});}
                catch(...){bokehParity.status=QStringLiteral("exception");}
                bokehProbeMs=clock.elapsed();preparedBokeh=bokehParity.passed();
                qInfo().noquote()<<"WFS-OPT5.4a bokeh-parity-end"<<"runId="<<control.id
                    <<"wallMs="<<bokehProbeMs<<bokehParity.summary();
                check(control);
            }
        }
        qInfo().noquote()<<"WFS-OPT5.4a bokeh-route"<<"runId="<<control.id
            <<"requested="<<(o.optimizeBokeh?"prepared":"reference")
            <<"effective="<<(preparedBokeh?"prepared":"reference")<<bokehParity.summary();
        const auto routePolicy=QStringLiteral(
            "OPT-5.3 Final | Defaults: Reference Bars / Fitted background / Reference transport"
            "\nEffective: Bars %1 | Canvas %2 | Frame transport %3 | GPU diagnostic %4"
            "\nFitted status: %5 | Disposable status: %6")
            .arg(optimizedBars?"optimized":"reference").arg(fittedBackground?"fitted-copy":"reference")
            .arg(reuseDecodedFrame?"disposable":"reference").arg(o.gpuProbe?"requested":"off")
            .arg(fittedParity.status,disposableParity.status);
        qInfo().noquote()<<"WFS-OPT5.3-final route-policy"<<"runId="<<control.id<<routePolicy;
        // Keep the historical Total comparable: all preflights are outside it.
        QElapsedTimer wall,step;wall.start();
        qint64 decodeNs=0,composeNs=0,sendNs=0;
        FrameCohorts cohorts;
        WfsExportProfile::Recorder detail;
        Payload payload;
        check(control);guardDestination(o.output,protectedPaths,o.overwrite);
        const auto plan=WfsVideoPlan::build(timeline);
        const auto regions=WfsAudioRules::build(timeline,plan);
        WfsIntervals::Index regionIndex;regionIndex.rebuild(regions,FramesPerMs);
        const qint64 count=frameCount(plan.end,o.fps),samples=sampleCount(count,o.fps);
        if(count<=0)throw QStringLiteral("The Timeline is empty.");
        control.totalFrames.store(count);
        qInfo().noquote()<<"WFS-OPT4.5 export-plan"<<"runId="<<control.id
            <<"durationMs="<<qint64(plan.end)<<"frames="<<count<<"samples="<<samples
            <<"videoSegments="<<qulonglong(plan.segments.size())<<"audioRegions="<<qulonglong(regions.size());
        // Use the exact route/override snapshot validated above. Canvas
        // analysis remains a separate, instrumented reference export.
        FrameComposer composer(o.size,o.fps,timeline,&detail,true,canvasAnalysis,contiguousCopy,optimizedBars,fittedBackground,preparedBokeh);
        Workspace workspace(control,QDir(QFileInfo(o.output).absolutePath()).filePath(".wfs-export-XXXXXX"));
        auto &tmp=*workspace.directory;
        if(!tmp.isValid())throw QStringLiteral("Cannot create an export workspace in the destination folder.");
        std::map<QString,Source> sources;
        std::set<QString> explicitAudio;
        const bool solo=std::any_of(timeline.tracks.begin(),timeline.tracks.end(),[](const auto &t){
            return WfsProject::effectiveTrackKind(t)=="Audio" && t.solo;
        });
        for(const auto &track:timeline.tracks)
            if(WfsProject::effectiveTrackKind(track)=="Audio" && track.enabled && track.volume>0 && (!solo || track.solo))
                for(const auto &clip:track.clips)if(!clip.path.empty())explicitAudio.insert(pathText(clip.path));
        for(const auto &segment:plan.segments)if(!segment.path.empty())sources.try_emplace(pathText(segment.path));
        for(const auto &r:regions)sources.try_emplace(pathText(r.path));
        int scanned=0;
        for(auto &entry:sources){
            check(control);entry.second=probe(o,entry.first,control);
            entry.second.profileId=scanned+1;
            entry.second.explicitAudio=explicitAudio.count(entry.first)>0;
            progress(control,0,int(++scanned*40/std::max<std::size_t>(1,sources.size())));
        }
        for(const auto &s:plan.segments)if(!s.path.empty() && sources.at(pathText(s.path)).video<0)
            throw QStringLiteral("Source has no video stream: ")+pathText(s.path);
        for(const auto &r:regions){
            auto &s=sources.at(pathText(r.path));
            if(s.audio<0 && s.explicitAudio)throw QStringLiteral("Audio clip source has no audio stream: ")+pathText(r.path);
            if(s.audio>=0)s.audioEnd=qMax(s.audioEnd,qint64(r.sourceIn+r.end-r.start));
        }
        const qint64 probeMs=wall.elapsed();
        qint64 estimated=samples*BytesPerFrame;
        for(const auto &entry:sources)estimated+=entry.second.audioEnd*FramesPerMs*BytesPerFrame+65536;
        control.estimatedPcmBytes=estimated;
        constexpr qint64 MaxPcm=16LL*1024*1024*1024;
        if(estimated>MaxPcm)throw QStringLiteral("Temporary PCM exceeds the 16 GiB export limit. Export a shorter project.");
        const QStorageInfo storage(tmp.path());
        if(storage.isValid() && storage.isReady() && storage.bytesAvailable()<estimated+512LL*1024*1024)
            throw QStringLiteral("Insufficient space for export audio cache and output.");
        progress(control,1,40);
        int decoded=0;
        for(auto &entry:sources){
            check(control);auto &s=entry.second;
            if(s.audioEnd>0){
                s.pcmPath=tmp.filePath(QString("audio-%1.pcm").arg(decoded));
                Process decoder(control);
                decoder.start(o.ffmpeg,{"-hide_banner","-loglevel","error","-nostdin","-y","-xerror","-threads","1",
                    "-i",entry.first,"-map",QString("0:%1").arg(s.audio),"-vn","-t",seconds(s.audioEnd),
                    "-ac","2","-ar","48000","-c:a","pcm_s16le","-f","s16le",s.pcmPath});
                decoder.finish(1200000);
                s.pcm=std::make_unique<QFile>(s.pcmPath);
                if(!s.pcm->open(QIODevice::ReadOnly) || s.pcm->size()%BytesPerFrame ||
                    s.pcm->size()>s.audioEnd*FramesPerMs*BytesPerFrame+65536)
                    throw QStringLiteral("Invalid decoded audio cache: ")+entry.first;
                control.decodedPcmBytes+=s.pcm->size();
            }
            progress(control,1,40+int(++decoded*100/std::max<std::size_t>(1,sources.size())));
        }
        const qint64 audioDecodeMs=wall.elapsed()-probeMs;
        progress(control,2,140);
        const QString mixedPath=tmp.filePath("mix.pcm");
        QFile mixed(mixedPath);
        if(!mixed.open(QIODevice::WriteOnly))throw QStringLiteral("Cannot create mixed audio cache.");
        for(qint64 at=0;at<samples;){
            check(control);const int n=int(std::min<qint64>(SampleRate,samples-at));
            writeAll(mixed,mix(regions,regionIndex,sources,at,n,control));at+=n;
            progress(control,2,140+int(at*110/samples));
        }
        if(!mixed.flush())throw QStringLiteral("Cannot flush mixed audio cache.");
        mixed.close();
        for(auto &entry:sources){entry.second.pcm.reset();if(!entry.second.pcmPath.isEmpty())QFile::remove(entry.second.pcmPath);}
        if(!mixed.open(QIODevice::ReadOnly))throw QStringLiteral("Cannot reopen mixed audio cache.");
        // One worker-local scratch window. Both consumers finish using it
        // before another read; no alias survives a sampler call.
        std::array<unsigned char,FftSize*BytesPerFrame> mixedWindow{};
        const qint64 mixedBytes=mixed.size();control.mixedPcmBytes=mixedBytes;
        const auto readMixedPcm=[&](qint64 position,int frames){
            Scope timing(&detail,Stage::PcmRead);
            check(control);
            const qint64 offset=position*FramesPerMs*BytesPerFrame;
            const qint64 bytes=qint64(frames)*BytesPerFrame;
            if(frames<=0 || frames>FftSize || position<0 || offset>mixedBytes || !mixed.seek(offset))
                throw QStringLiteral("Cannot seek mixed audio cache.");
            const qint64 expected=std::min(bytes,mixedBytes-offset);
            const qint64 got=expected?mixed.read(reinterpret_cast<char*>(mixedWindow.data()),expected):0;
            if(got!=expected)throw QStringLiteral("Cannot read mixed audio cache.");
            ++payload.pcmReads;payload.pcmBytes+=quint64(got);
            std::fill(mixedWindow.data()+expected,mixedWindow.data()+bytes,static_cast<unsigned char>(0));
            return mixedWindow.data();
        };
        quint64 zeroMonoWindows=0;
        const FrameComposer::BandSampleAt readMixedSpectrum=[&](qint64 position){
            Scope timing(&detail,Stage::Bands);
            const auto pcm=readMixedPcm(position,FftSize);
            bool zeroMono=false;
            const auto values=timed(&detail,Stage::Fft,[&]{return WfsTimelineFft::bands(pcm,FftSize*BytesPerFrame,&zeroMono);});
            zeroMonoWindows+=zeroMono;
            return values;
        };
        WfsLines::ActivityBank linesLevels;
        const WfsTimelineSpectrum::LinesLevelAt readLinesLevel=[&](qint64 start,qint64 position,int){
            Scope timing(&detail,Stage::LinesActivity);
            if(regions.empty())return 0.0;
            constexpr int frames=WfsLines::activityFrames(SampleRate);
            static_assert(FftSize>=frames,"PCM read must cover the Lines activity window");
            return linesLevels.levelAt(start,position,[&](WfsLines::ActivityTime at)->std::optional<double>{
                const auto pcm=readMixedPcm(qint64(at),frames);
                return WfsLines::activityFromStereo16(pcm,frames*BytesPerFrame,frames);
            });
        };
        const qint64 mixMs=wall.elapsed()-probeMs-audioDecodeMs;
        const qint64 renderStartMs=wall.elapsed();
        progress(control,3,250);
        Scope renderTiming(&detail,Stage::Render);
        const QString staged=tmp.filePath("result.mp4");
        Process encoder(control,60000,&detail);
        QStringList args={"-hide_banner","-loglevel","error","-nostdin","-y","-f","rawvideo","-pixel_format","rgba",
            "-video_size",QString("%1x%2").arg(o.size.width()).arg(o.size.height()),"-framerate",QString::number(o.fps),"-i","pipe:0",
            "-f","s16le","-ar","48000","-ac","2","-i",mixedPath,"-map","0:v:0","-map","1:a:0"};
        if(o.qsv)args<< "-c:v" << "h264_qsv" << "-global_quality" << QString::number(o.crf) << "-pix_fmt" << "nv12";
        else args<< "-c:v" << "libx264" << "-preset" << o.preset << "-crf" << QString::number(o.crf) << "-pix_fmt" << "yuv420p";
        args<< "-c:a" << "aac" << "-b:a" << "192k" << "-movflags" << "+faststart" << "-f" << "mp4" << staged;
        timed(&detail,Stage::EncoderStart,[&]{encoder.start(o.ffmpeg,args,true);});
        qint64 index=0,heldFrames=0;
        struct HeldTail {
            int sourceId=0;std::uint64_t clipId=0;
            qint64 firstFrame=0,frames=0,timelineMs=0,sourceMs=0,scheduledSourceEndMs=0,probedVideoEndMs=-1;
            qint64 allowanceFrames=0;bool recovered=false;
        };
        std::array<HeldTail,16> heldTails{};
        qint64 heldSegments=0,expectedHeldFrames=0;
        qint64 freshReceiveFrames=0,reusedReceiveFrames=0;
        qint64 lookaheadRequests=0,lookaheadReady=0,lookaheadEof=0,lookaheadTaken=0,mutableViews=0;
        for(const auto &segment:plan.segments){
            check(control);
            const qint64 first=firstFrame(segment.start,o.fps),last=firstFrame(segment.end,o.fps);
            if(first>=last)continue;
            if(index!=first)throw QStringLiteral("Non-contiguous export frame schedule.");
            std::unique_ptr<Process> decoder;
            QSize fitted;
            // Two segment-local buffers. A complete successor, never a partial
            // receive or an EOF guess, is the sole permission to consume the
            // current frame. No buffer/view survives the segment.
            WfsExportLookahead::Slots<QByteArray> frames;
            const QString sourcePath=pathText(segment.path);
            Source *source=sourcePath.isEmpty()?nullptr:&sources.at(sourcePath);
            ++payload.segments;if(!source)++payload.gapSegments;
            const auto inputBefore=detail.at(Stage::Input).total,composeBefore=detail.at(Stage::Compose).total,
                sendBefore=detail.at(Stage::EncoderSend).total;
            const auto read=[&](Process &p,qint64 bytes,QByteArray &scratch){
                const bool reusable=scratch.size()==bytes && scratch.isDetached();
                if(!timed(&detail,Stage::DecoderRead,[&]{return p.readFrameInto(bytes,scratch);}))
                    return false;
                if(reusable)++reusedReceiveFrames;else ++freshReceiveFrames;
                ++payload.decodedFrames;payload.decoderBytes+=quint64(scratch.size());
                ++source->rawFrames;source->rawBytes+=quint64(scratch.size());
                return true;
            };
            const auto finishDecoder=[&](Process &p){
                timed(&detail,Stage::DecoderFinish,[&]{p.finish(60000);});
            };
            const qint64 sourceStart=segment.sourceAt(frameTime(first,o.fps));
            const qint64 sourceEnd=segment.sourceAt(segment.end);
            bool hold=false;
            const auto launch=[&](qint64 seek,qint64 frames,bool resample){
                Scope timing(&detail,Stage::DecoderStart);
                auto process=std::make_unique<Process>(control,60000,&detail);
                QString filter=QString("scale=%1:%2:flags=bicubic,setsar=1").arg(fitted.width()).arg(fitted.height());
                if(resample)filter=QString("fps=%1:start_time=0:round=near:eof_action=pass,").arg(o.fps)+filter;
                QStringList args={"-hide_banner","-loglevel","error","-nostdin","-xerror","-threads","1",
                    "-ss",seconds(seek),"-i",sourcePath,"-map",QString("0:%1").arg(source->video),
                    "-an","-sn","-dn","-vf",filter,"-frames:v",QString::number(frames),
                    "-pix_fmt","rgba","-threads:v","1"};
                if(!resample)args<<"-fps_mode"<<"passthrough";
                args<<"-f"<<"rawvideo"<<process->rawVideoOutput();
                process->start(o.ffmpeg,args);return process;
            };
            try{
            if(source){
                ++payload.decoderStarts;fitted=source->fit;decoder=launch(sourceStart,last-first,true);
            }
            while(index<last){
                Scope frameTiming(&detail,Stage::Frame);
                check(control);const qint64 position=frameTime(index,o.fps);
                const auto cohortBefore=FrameCohorts::snapshot(detail);
                const auto directBefore=composer.directFrames(),fastBefore=composer.fastBackgroundFrames();
                const auto fittedBefore=composer.fittedBackgroundFrames();
                const auto disposableBefore=composer.disposableBackgroundFrames();
                step.start();
                Scope inputTiming(&detail,Stage::Input);
                QImage input;
                bool writable=false;
                if(source){
                    const qint64 bytes=qint64(fitted.width())*fitted.height()*4;
                    const auto receive=[&](QByteArray &scratch){return read(*decoder,bytes,scratch);};
                    if(!hold){
                        const bool pending=frames.pending();
                        if(frames.advance(receive)){
                            if(pending)++lookaheadTaken;
                        }else{
                            finishDecoder(*decoder);decoder.reset();
                            if(!WfsExportRules::canHoldTail(last-index,o.fps,sourceEnd,source->videoEnd))
                                throw QStringLiteral("Video ended substantially before the scheduled clip end.");
                            const bool needsRecovery=!frames.hasGood();
                            if(needsRecovery){
                                // A trim may begin in the final partial frame or audio-only tail.
                                // First try the native frame at the exact seek, without FPS rounding.
                                ++payload.recoveryStarts;auto native=launch(sourceStart,1,false);
                                const bool nativeOk=frames.recover([&](QByteArray &scratch){return read(*native,bytes,scratch);});finishDecoder(*native);
                                if(!nativeOk){
                                    // Recover the last available frame from a bounded preceding window.
                                    // Reuse CFR decoding to limit memory and decode work.
                                    const qint64 earlier=WfsExportRules::recoverySeek(sourceStart,source->videoEnd);
                                    ++payload.recoveryStarts;auto tail=launch(earlier,o.fps+2,true);
                                    for(int i=0;i<o.fps+2;++i){
                                        if(!frames.recover([&](QByteArray &scratch){return read(*tail,bytes,scratch);}))break;
                                    }
                                    finishDecoder(*tail);
                                }
                                if(!frames.hasGood())throw QStringLiteral("No decodable video frame near the scheduled trim.");
                            }
                            // Only after a clean decoder EOF and the existing
                            // canHoldTail gate; no policy or rendered frame change.
                            const qint64 missing=last-index;
                            const qint64 knownTail=source->videoEnd>0?qMax<qint64>(0,sourceEnd-source->videoEnd):0;
                            if(heldSegments<qint64(heldTails.size()))
                                heldTails[std::size_t(heldSegments)]={source->profileId,segment.clipId,index,missing,
                                    position,segment.sourceAt(position),sourceEnd,source->videoEnd,
                                    frameCount(knownTail+1000,o.fps),needsRecovery};
                            ++heldSegments;expectedHeldFrames+=missing;
                            hold=true;
                        }
                    }
                    if(hold)++heldFrames;
                    QByteArray *retired=nullptr;
                    if(reuseDecodedFrame && !hold && source->opaque && fitted==o.size &&
                       index+1<last && composer.wantsDisposableBackground(segment.clipId,position)){
                        ++lookaheadRequests;
                        // Complete next frame replaces lastGood; current moves
                        // to scratch. Clean EOF leaves current pristine and
                        // the next iteration enters the existing held-tail gate.
                        retired=frames.retireCurrent(true,receive);
                        if(retired)++lookaheadReady;else ++lookaheadEof;
                    }
                    const QByteArray &current=retired?*retired:frames.lastGood();
                    if(!frames.hasGood()||current.size()!=bytes)
                        throw QStringLiteral("Invalid complete decoder frame storage.");
                    // This view remains valid through compose and synchronous
                    // encoder.send(). Both images die before the next read.
                    // Even if mutable eligibility unexpectedly fails, retired
                    // storage still represents THIS frame, not its successor.
                    if(retired && retired->isDetached() &&
                       reinterpret_cast<quintptr>(retired->constData())%4==0){
                        input=QImage(reinterpret_cast<uchar*>(retired->data()),fitted.width(),fitted.height(),
                                     fitted.width()*4,QImage::Format_RGBA8888);
                        writable=true;++mutableViews;
                    }else{
                        input=QImage(reinterpret_cast<const uchar*>(current.constData()),fitted.width(),fitted.height(),
                                     fitted.width()*4,QImage::Format_RGBA8888);
                    }
                    if(input.isNull())throw QStringLiteral("Cannot view complete decoder frame.");
                }
                inputTiming.finish();
                decodeNs+=step.nsecsElapsed();step.restart();
                const auto output=writable?composer.composeDisposableSampled(input,segment.clipId,position,
                    source && source->opaque,readMixedSpectrum,readLinesLevel):
                    composer.composeSampled(input,segment.clipId,position,
                    source && source->opaque,readMixedSpectrum,readLinesLevel);
                composeNs+=step.nsecsElapsed();step.restart();
                {
                    Scope timing(&detail,Stage::EncoderSend);
                    if(output.bytesPerLine()!=o.size.width()*4)throw QStringLiteral("Invalid output frame stride.");
                    encoder.send(output.constBits(),output.sizeInBytes());
                    payload.encoderBytes+=quint64(output.sizeInBytes());
                    if(source)++payload.videoFrames;
                }
                sendNs+=step.nsecsElapsed();
                const int path=composer.directFrames()!=directBefore?0:composer.fastBackgroundFrames()!=fastBefore?1:
                    composer.fittedBackgroundFrames()!=fittedBefore?3:
                    composer.disposableBackgroundFrames()!=disposableBefore?4:2;
                cohorts.add(cohortBefore,FrameCohorts::snapshot(detail),path,o.fps);
                ++index;control.frames.store(index);progress(control,3,250+int(index*700/count));
            }
            if(frames.pending())throw QStringLiteral("Unconsumed decoder successor at segment boundary.");
            if(decoder)finishDecoder(*decoder);
            if(source){
                source->outputFrames+=quint64(last-first);
                source->inputNs+=detail.at(Stage::Input).total-inputBefore;
                source->composeNs+=detail.at(Stage::Compose).total-composeBefore;
                source->sendNs+=detail.at(Stage::EncoderSend).total-sendBefore;
            }
            }catch(const QString &reason){
                throw QStringLiteral("%1\nSource: %2\nTimeline: %3 ms | Source: %4 ms | Frame: %5/%6")
                    .arg(reason,sourcePath.isEmpty()?QStringLiteral("(black gap)"):sourcePath)
                    .arg(frameTime(index,o.fps)).arg(segment.sourceAt(frameTime(index,o.fps)))
                    .arg(index-first).arg(last-first);
            }
        }
        if(index!=count)throw QStringLiteral("Incorrect export frame count.");
        renderTiming.finish();
        const qint64 renderMs=wall.elapsed()-renderStartMs;
        const qint64 finalizeStartMs=wall.elapsed();
        {
            Scope timing(&detail,Stage::EncoderDrain);
            progress(control,4,950);encoder.closeInput();encoder.finish(1200000);
        }
        mixed.close();
        check(control);
        QFile result(staged);
        if(!result.open(QIODevice::ReadOnly) || result.size()<=0)throw QStringLiteral("Encoder produced no output.");
        control.stagedBytes=result.size();
        // Validate container and expected streams before exposing the final destination.
        Scope verifyTiming(&detail,Stage::Verify);
        Process verifier(control);verifier.start(o.ffprobe,{"-v","error","-count_packets","-show_entries",
            "stream=codec_type,codec_name,width,height,nb_read_packets,duration,sample_rate,channels","-of","json",staged});
        const auto parsed=QJsonDocument::fromJson(verifier.finish(600000,true));
        bool videoOk=false,audioOk=false;
        for(const auto &value:parsed.object().value("streams").toArray()){
            const auto stream=value.toObject();bool ok=false;
            const qint64 packets=stream.value("nb_read_packets").toString().toLongLong(&ok);
            if(!ok)continue;
            bool durationOk=false;
            const double duration=stream.value("duration").toString().toDouble(&durationOk);
            const double expectedDuration=double(count)/o.fps;
            if(stream.value("codec_type")=="video" && stream.value("codec_name")=="h264" && packets==count &&
                stream.value("width").toInt()==o.size.width() && stream.value("height").toInt()==o.size.height() &&
                durationOk && std::abs(duration-expectedDuration)<0.002)videoOk=true;
            if(stream.value("codec_type")=="audio" && stream.value("codec_name")=="aac" && packets>0 &&
                stream.value("sample_rate").toString().toInt()==SampleRate && stream.value("channels").toInt()==Channels &&
                durationOk && std::abs(duration-expectedDuration)<0.050)audioOk=true;
        }
        if(!videoOk || !audioOk)throw QStringLiteral("Output validation failed (codec, resolution, frame count or A/V duration).");
        verifyTiming.finish();
        const qint64 finalizeMs=wall.elapsed()-finalizeStartMs;
        const qint64 saveStartMs=wall.elapsed();
        progress(control,5,960);
        guardDestination(o.output,protectedPaths,o.overwrite);
        check(control);
        // The staged MP4 is still present; QSaveFile needs another full
        // copy before atomic replacement. This is a preflight, not a disk
        // reservation (free space can change during the copy).
        const QStorageInfo saveStorage(QFileInfo(o.output).absolutePath());
        if(saveStorage.isValid()&&saveStorage.isReady())control.saveAvailableBytes=saveStorage.bytesAvailable();
        qInfo().noquote()<<"WFS-OPT4.5 export-save-space"<<"runId="<<control.id
            <<"stagedBytes="<<control.stagedBytes<<"availableBytes="<<control.saveAvailableBytes
            <<"known="<<(control.saveAvailableBytes>=0);
        if(control.saveAvailableBytes>=0&&control.saveAvailableBytes<control.stagedBytes)
            throw QStringLiteral("Insufficient space to save the verified MP4. The staged file requires an additional full-size copy.");
        QSaveFile final(o.output);final.setDirectWriteFallback(false);
        if(!final.open(QIODevice::WriteOnly))throw QStringLiteral("Cannot open final output: ")+final.errorString();
        while(!result.atEnd()){
            check(control);const auto chunk=result.read(1024*1024);
            if(chunk.isEmpty())throw QStringLiteral("Cannot read staged MP4.");
            writeAll(final,chunk);
            progress(control,5,960+int(result.pos()*39/result.size()));
        }
        check(control);
        // Exactly one of a cancellation request and commit permission wins.
        // Once committing, the GUI must not promise cancellation.
        if(!control.cancel.beginCommit())throw Cancelled{};
        control.committedHeldFrames=heldFrames;
        progress(control,6,999);
        const auto commitStart=control.elapsedMs();
        const bool published=final.commit();
        control.committed=published;control.commitMs=control.elapsedMs()-commitStart;
        if(!published)throw QStringLiteral("Cannot finalize output: ")+final.errorString();
        const qint64 totalMs=wall.elapsed(),saveMs=totalMs-saveStartMs;
        const auto secondsText=[](qint64 ms){return QString::number(ms/1000.0,'f',2);};
        // Requested FFT windows now run inside compose; separate them in
        // the one-line summary without double-counting the same wall time.
        const qint64 fftNs=qint64(detail.at(Stage::Bands).total);
        const qint64 composeOnlyNs=qMax<qint64>(0,composeNs-fftNs);
        const auto average=[count](qint64 ns){return QString::number(double(ns)/count/1000000.0,'f',3);};
        QString profile=QStringLiteral(
            "Encoder: %1 | %2x%3 @ %4 fps\n"
            "Total: %5 s | Overall: %6 fps | Real-time speed: %7x\n"
            "Probe: %8 s | Audio decode: %9 s | Mix: %10 s\n"
            "Render/encode: %11 s | Finalize/verify: %12 s | Save: %13 s\n"
            "Mean per frame: decode/read %14 ms | FFT/read %15 ms | compose %16 ms | encoder pipe %17 ms\n"
            "Direct frames: %18 / %19 | Held frames: %20\n"
            "Decoder transport: bounded loopback TCP (2 MiB Qt read buffer)\n"
            "Qt runtime: %21")
            .arg(o.qsv?QStringLiteral("Intel QSV"):QStringLiteral("libx264 ")+o.preset)
            .arg(o.size.width()).arg(o.size.height()).arg(o.fps)
            .arg(secondsText(totalMs)).arg(double(count)*1000/std::max<qint64>(1,totalMs),0,'f',2)
            .arg(double(count)*1000/o.fps/std::max<qint64>(1,totalMs),0,'f',2)
            .arg(secondsText(probeMs)).arg(secondsText(audioDecodeMs)).arg(secondsText(mixMs))
            .arg(secondsText(renderMs)).arg(secondsText(finalizeMs)).arg(secondsText(saveMs))
            .arg(average(decodeNs)).arg(average(fftNs)).arg(average(composeOnlyNs)).arg(average(sendNs))
            .arg(composer.directFrames()).arg(count).arg(heldFrames)
            .arg(QString::fromLatin1(qVersion()));
        const qint64 preflightMs=gpuProbeMs+barsProbeMs+fittedProbeMs+disposableProbeMs+bokehProbeMs;
        profile+=QStringLiteral("\n\n%1\nPreflight wall sum: %2 ms | Total plus preflights: %3 s"
            "\nTotal plus preflights excludes UI, other worker setup and workspace cleanup.")
            .arg(routePolicy).arg(preflightMs).arg(double(totalMs+preflightMs)/1000.0,0,'f',3);
        const auto fitted=composer.fittedBackgroundFrames(),disposable=composer.disposableBackgroundFrames();
        const auto detached=composer.disposableDetachedFrames();
        profile+=QStringLiteral("\nOPT-3.2 | Fast background frames: %1 / %2 | Reference canvas frames: %3 | Fitted background frames: %4 | Disposable background frames: %5")
            .arg(composer.fastBackgroundFrames()).arg(count)
            .arg(count-composer.directFrames()-composer.fastBackgroundFrames()-fitted-disposable).arg(fitted).arg(disposable);
        profile+=QStringLiteral("\nOPT-3.3a | Receive buffers: fresh complete frames %1 | reused complete frames %2 | child poll interval %3 ms")
            .arg(freshReceiveFrames).arg(reusedReceiveFrames).arg(Process::RawChildPollMs);
        const auto canvasFrames=count-composer.directFrames();
        const auto fast=composer.fastBackgroundFrames();
        const auto &analysis=composer.canvasAnalysis();
        const auto &fittedWrites=composer.fittedWrites();
        const quint64 frameBytes=quint64(o.size.width())*quint64(o.size.height())*4;
        const bool fittedOk=fitted>=0 && (fittedBackground||fitted==0) &&
            fittedWrites.videoBytes+fittedWrites.blackBytes==quint64(fitted)*frameBytes &&
            (fitted==0?(fittedWrites.videoBytes==0&&fittedWrites.blackBytes==0&&fittedWrites.copyCalls==0):
                fittedWrites.videoBytes>0&&fittedWrites.blackBytes>0&&fittedWrites.copyCalls>=quint64(fitted)) &&
            detail.at(Stage::CanvasCopyFitted).calls==quint64(fitted);
        const bool transportOk=lookaheadRequests==lookaheadReady+lookaheadEof &&
            lookaheadReady==lookaheadTaken && lookaheadReady>=mutableViews &&
            mutableViews>=disposable && disposable>=detached && detached>=0 &&
            (reuseDecodedFrame||lookaheadRequests==0);
        const bool canvasOk=canvasFrames>=0 && fast>=0 && fittedOk && transportOk && fast+fitted+disposable<=canvasFrames &&
            composer.canvasAllocations()+composer.canvasReuses()+disposable==canvasFrames &&
            detail.at(Stage::Canvas).calls==quint64(canvasFrames) &&
            detail.at(Stage::CanvasStorage).calls==quint64(canvasFrames) &&
            detail.at(Stage::CanvasCopy).calls==quint64(fast+fitted) &&
            detail.at(Stage::CanvasFill).calls==quint64(canvasFrames-fast-fitted-disposable) &&
            detail.at(Stage::PainterBegin).calls==quint64(canvasFrames) &&
            detail.at(Stage::PainterEnd).calls==quint64(canvasFrames) &&
            detail.at(Stage::CanvasAnalysis).calls==analysis.selected() &&
            analysis.selected()<=analysis.eligible() && analysis.eligible()<=quint64(fast) &&
            composer.canvasCopyBytes()==quint64(fast)*frameBytes+fittedWrites.videoBytes &&
            detail.at(Stage::Canvas).total==detail.at(Stage::Canvas).self+
                detail.at(Stage::CanvasStorage).total+detail.at(Stage::CanvasCopy).total+
                detail.at(Stage::CanvasFill).total+detail.at(Stage::PainterBegin).total;
        const auto contiguousFrames=composer.contiguousCopyFrames(),rowFrames=composer.rowCopyFrames();
        const bool copyOk=canvasOk && contiguousFrames>=0 && rowFrames>=0 &&
            contiguousFrames+rowFrames==fast &&
            (contiguousCopy || contiguousFrames==0) &&
            composer.contiguousCopyBytes()==quint64(contiguousFrames)*frameBytes &&
            composer.rowCopyBytes()==quint64(rowFrames)*frameBytes &&
            composer.contiguousCopyBytes()+composer.rowCopyBytes()+fittedWrites.videoBytes==composer.canvasCopyBytes() &&
            detail.at(Stage::CanvasCopyContiguous).calls==quint64(contiguousFrames) &&
            detail.at(Stage::CanvasCopyRows).calls==quint64(rowFrames) &&
            detail.at(Stage::CanvasCopy).total==detail.at(Stage::CanvasCopy).self+
                detail.at(Stage::CanvasCopyContiguous).total+detail.at(Stage::CanvasCopyRows).total+
                detail.at(Stage::CanvasCopyFitted).total;
        profile+=QStringLiteral(
            "\nOPT-3.5c | Canvas allocations: %1 | reused: %2 | background copy logical bytes: %3"
            "\nCanvas accounting: %4")
            .arg(composer.canvasAllocations()).arg(composer.canvasReuses()).arg(composer.canvasCopyBytes())
            .arg(canvasOk?QStringLiteral("PASS"):QStringLiteral("CHECK COUNTERS"));
        profile+=QStringLiteral("\nOPT-3 Final | Canvas copy selection: %1")
            .arg(contiguousDefault?QStringLiteral("default"):QStringLiteral("environment override"));
        profile+=QStringLiteral(
            "\nOPT-3.5d | Canvas copy mode: %1"
            "\nContiguous frames: %2 | row-copy frames: %3 | row fallback frames: %4"
            "\nContiguous logical bytes: %5 | row-copy logical bytes: %6"
            "\nLogical memcpy calls: %7 | copy accounting: %8")
            .arg(contiguousCopy?(contiguousDefault?QStringLiteral("contiguous default"):
                QStringLiteral("contiguous opt-in")):QStringLiteral("row reference"))
            .arg(contiguousFrames).arg(rowFrames).arg(contiguousCopy?rowFrames:0)
            .arg(composer.contiguousCopyBytes()).arg(composer.rowCopyBytes())
            .arg(quint64(contiguousFrames)+quint64(rowFrames)*quint64(o.size.height()))
            .arg(copyOk?QStringLiteral("PASS"):QStringLiteral("CHECK COUNTERS"));
        const auto fittedReport=QStringLiteral("\n\nOPT-5.3a | Fitted background preparation"
            "\nRequested: %1 | effective: %2 | preflight wall %3 ms (excluded from Total)"
            "\nSynthetic composer parity: %4"
            "\nFitted frames: %5 | video copy bytes: %6 | opaque-black margin bytes: %7"
            "\nFitted memcpy calls: %8 | avoided redundant full-fill bytes: %9"
            "\nFitted background accounting: %10"
            "\nLogical avoided writes = fitted video area that no longer needs black initialization; not measured bandwidth."
            "\nExisting full-size copy rows/counters exclude fitted copies.")
            .arg(o.fittedBackground?"fitted-copy":"reference").arg(fittedBackground?"fitted-copy":"reference")
            .arg(fittedProbeMs).arg(fittedParity.summary()).arg(fitted)
            .arg(qulonglong(fittedWrites.videoBytes)).arg(qulonglong(fittedWrites.blackBytes))
            .arg(qulonglong(fittedWrites.copyCalls)).arg(qulonglong(fittedWrites.videoBytes))
            .arg(fittedOk?"PASS":"CHECK COUNTERS");
        profile+=fittedReport;
        qInfo().noquote()<<"WFS-OPT5.3a fitted-profile"<<"runId="<<control.id<<fittedReport;
        const auto disposableReport=QStringLiteral("\n\nOPT-5.3b | Safe decoded-frame reuse"
            "\nRequested: %1 | effective: %2 | preflight wall %3 ms (excluded from Total)"
            "\nSynthetic composer parity: %4"
            "\nSuccessor attempts: %5 | complete: %6 | clean EOF: %7 | consumed next iteration: %8"
            "\nMutable views: %9 | disposable painted frames: %10 | painter detaches: %11"
            "\nAvoided full-size canvas copy logical bytes: %12 | transport accounting: %13"
            "\nOne-frame lookahead shifts decoder-read timing between output frames; aggregate times remain comparable."
            "\nNo encoder transport or pixel-format change. Held frames remain pristine.")
            .arg(o.reuseDecodedFrame?"disposable":"reference").arg(reuseDecodedFrame?"disposable":"reference")
            .arg(disposableProbeMs).arg(disposableParity.summary())
            .arg(lookaheadRequests).arg(lookaheadReady).arg(lookaheadEof).arg(lookaheadTaken)
            .arg(mutableViews).arg(disposable).arg(detached)
            .arg(qulonglong(disposable-detached)*frameBytes).arg(transportOk?"PASS":"CHECK COUNTERS");
        profile+=disposableReport;
        qInfo().noquote()<<"WFS-OPT5.3b transport-profile"<<"runId="<<control.id<<disposableReport;
        profile+=analysis.summary();
        if(analysis.enabled())profile+=QStringLiteral(
            "\nAnalysis overhead included in compose and total export time: %1 ms."
            " Do not use this diagnostic export as a performance benchmark.")
            .arg(double(detail.at(Stage::CanvasAnalysis).total)/WfsExportProfile::NsPerMs,0,'f',3);
        const auto &raw=composer.rawAnalysisProfile();
        const auto actualFft=detail.at(Stage::Fft).calls;
        const bool analysisOk=raw.requests==raw.hits+raw.misses&&raw.misses==actualFft&&
            raw.misses==raw.evictions+composer.rawAnalysisSize()&&composer.rawAnalysisSize()<=WfsTimelineSpectrum::RawLimit&&
            actualFft==detail.at(Stage::Bands).calls&&zeroMonoWindows<=actualFft&&
            payload.pcmReads==actualFft+linesLevels.profile().reads;
        profile+=QStringLiteral("\nOPT-4.4c | Demand-driven audio analysis | raw requests %1 | hits %2 | misses %3 | evictions %4"
            "\nFFT calls %5 | zero-mono windows %6 | raw cache entries %7 / %8"
            "\nLines level calls %9 | Lines PCM reads %10 | Analysis accounting: %11"
            "\nFFT/read summary includes all requested FFT windows; compose summary excludes those windows. Detailed compose remains inclusive.")
            .arg(qulonglong(raw.requests)).arg(qulonglong(raw.hits)).arg(qulonglong(raw.misses)).arg(qulonglong(raw.evictions))
            .arg(qulonglong(actualFft)).arg(zeroMonoWindows).arg(qulonglong(composer.rawAnalysisSize())).arg(qulonglong(WfsTimelineSpectrum::RawLimit))
            .arg(qulonglong(linesLevels.profile().calls)).arg(qulonglong(linesLevels.profile().reads))
            .arg(analysisOk?QStringLiteral("PASS"):QStringLiteral("CHECK COUNTERS"));
        profile+=QStringLiteral("\nOPT-4.4d | Held-tail diagnostics | clean EOF groups %1 | held frames %2 | accounting %3")
            .arg(heldSegments).arg(expectedHeldFrames)
            .arg(expectedHeldFrames==heldFrames?QStringLiteral("PASS"):QStringLiteral("CHECK COUNTERS"));
        const auto shownHeld=std::min<qint64>(heldSegments,qint64(heldTails.size()));
        for(qint64 i=0;i<shownHeld;++i){
            const auto &h=heldTails[std::size_t(i)];
            profile+=QStringLiteral("\nHeld tail %1 | source %2 | clip %3 | first output frame %4 | frames %5"
                " | timeline ms %6 | source ms %7 | scheduled source end ms %8 | probed video end ms %9"
                " | allowed frames %10 | recovery %11")
                .arg(i+1).arg(h.sourceId).arg(qulonglong(h.clipId)).arg(h.firstFrame).arg(h.frames)
                .arg(h.timelineMs).arg(h.sourceMs).arg(h.scheduledSourceEndMs).arg(h.probedVideoEndMs)
                .arg(h.allowanceFrames).arg(h.recovered?QStringLiteral("yes"):QStringLiteral("no"));
        }
        if(heldSegments>shownHeld)profile+=QStringLiteral("\nHeld-tail groups omitted: %1 (totals include all groups)").arg(heldSegments-shownHeld);
        profile+=detailedProfile(detail,payload,sources,o,count,result.size());
        const auto cohortReport=cohorts.summary(detail,count,o.fps,composer.directFrames(),composer.fastBackgroundFrames(),fitted,disposable);
        profile+=cohortReport;
        const auto &bars=composer.optimizedBarsStats();
        const bool barsAccounting=bars.consistent() &&
            bars.calls==(optimizedBars?detail.at(Stage::Bars).calls:0);
        const auto barsReport=QStringLiteral("\n\nOPT-5.2a | CPU Spectrum Bars"
            "\nRequested: %1 | effective: %2 | preflight wall %3 ms (excluded from Total)"
            "\nSynthetic exact-pixel preflight: %4"
            "\nOptimized layers: %5 | empty: %6 | shapes: %7"
            "\nLayout hits: %8 | misses: %9 | palette hits: %10 | misses: %11"
            "\nBars cache accounting: %12")
            .arg(o.optimizeBars?"optimized":"reference").arg(optimizedBars?"optimized":"reference")
            .arg(barsProbeMs).arg(barsParity.summary()).arg(bars.calls).arg(bars.empty).arg(bars.shapes)
            .arg(bars.layoutHits).arg(bars.layoutMisses).arg(bars.paletteHits).arg(bars.paletteMisses)
            .arg(barsAccounting?"PASS":"CHECK COUNTERS");
        profile+=barsReport;
        qInfo().noquote()<<"WFS-OPT5.2a bars-profile"<<"runId="<<control.id<<barsReport;
        const auto &bokehRenderer=composer.preparedBokehStats();
        const auto &bokeh=bokehRenderer.stats();
        const auto &motion=bokehRenderer.motionStats();
        const bool bokehAccounting=bokehRenderer.consistent() &&
            (preparedBokeh?bokeh.calls<=detail.at(Stage::Bokeh).calls:bokeh.calls==0);
        const auto bokehReport=QStringLiteral("\n\nOPT-5.4a | Prepared Bokeh motion & clip culling"
            "\nRequested: %1 | effective: %2 | preflight wall %3 ms (excluded from Total)"
            "\nSynthetic exact-pixel preflight: %4"
            "\nCandidate paint calls: %5 | guarded: %6 | fallback: %7 | empty: %8"
            "\nMotion prepared: %9 | builds: %10 | hits: %11 | reference: %12"
            "\nGuarded particles: %13 | draw calls: %14 | outside clip: %15"
            "\nBokeh candidate accounting: %16"
            "\nCounts are logical draw calls, not measured raster work; existing Bokeh stage is inclusive.")
            .arg(o.optimizeBokeh?"prepared":"reference").arg(preparedBokeh?"prepared":"reference")
            .arg(bokehProbeMs).arg(bokehParity.summary())
            .arg(qulonglong(bokeh.calls)).arg(qulonglong(bokeh.guarded)).arg(qulonglong(bokeh.fallback)).arg(qulonglong(bokeh.empty))
            .arg(qulonglong(motion.prepared)).arg(qulonglong(motion.builds)).arg(qulonglong(motion.hits)).arg(qulonglong(motion.reference))
            .arg(qulonglong(bokeh.particles)).arg(qulonglong(bokeh.drawn)).arg(qulonglong(bokeh.culled))
            .arg(bokehAccounting?"PASS":"CHECK COUNTERS");
        profile+=bokehReport;
        qInfo().noquote()<<"WFS-OPT5.4a bokeh-profile"<<"runId="<<control.id<<bokehReport;
        profile+=QStringLiteral("\n\nOPT-5.1 | Isolated D3D11 feasibility probe | preflight wall %1 ms (excluded from Total)\n%2")
            .arg(gpuProbeMs).arg(gpuReport);
        qInfo().noquote()<<"WFS-OPT5.1 cpu-cohorts"<<"runId="<<control.id<<cohortReport;
        progress(control,7,1000);return {true,false,{},heldFrames,profile};
    }catch(const Cancelled &){return {false,true,{}};}
    catch(const QString &error){return {false,false,error};}
    catch(const std::exception &e){return {false,false,QString::fromLocal8Bit(e.what())};}
    catch(...){return {false,false,QStringLiteral("Unexpected export error.")};}
}
Result execute(const Options &o,const Timeline &timeline,const QStringList &protectedPaths,Control &control){
    const QFileInfo before(o.output);
    const bool existed=before.exists();
    const qint64 beforeBytes=existed?before.size():-1;
    const qint64 beforeModified=existed?before.lastModified().toMSecsSinceEpoch():-1;
    qInfo().noquote()<<"WFS-OPT4.5 export-start"<<"runId="<<control.id
        <<"elapsedMs="<<control.elapsedMs()<<"width="<<o.size.width()<<"height="<<o.size.height()
        <<"fps="<<o.fps<<"qsv="<<o.qsv<<"overwrite="<<o.overwrite
        <<"destinationExisted="<<existed<<"destinationBytes="<<beforeBytes;
    auto result=executeInner(o,timeline,protectedPaths,control);
    // executeInner's locals (including the staging directory, children and
    // QSaveFile) have unwound before the terminal event. A rare failure in
    // profile formatting after publication cannot undo a committed file.
    if(control.committed&&!result.ok){
        result.profile=QStringLiteral("Output was verified and committed; post-commit profiling failed: ")+result.error;
        result.ok=true;result.cancelled=false;result.heldFrames=control.committedHeldFrames;result.error.clear();
    }
    const auto terminal=control.cancel.finish();
    const QFileInfo after(o.output);
    const bool existsAfter=after.exists();
    const qint64 afterBytes=existsAfter?after.size():-1;
    const qint64 afterModified=existsAfter?after.lastModified().toMSecsSinceEpoch():-1;
    const bool sameMetadata=existed==existsAfter&&beforeBytes==afterBytes&&beforeModified==afterModified;
    qInfo().noquote()<<"WFS-OPT4.5 export-end"<<"runId="<<control.id
        <<"outcome="<<(result.ok?"success":result.cancelled?"cancelled":"failed")
        <<"elapsedMs="<<control.elapsedMs()<<"stage="<<stageName(control.stage.load())
        <<"frames="<<control.frames.load()<<"totalFrames="<<control.totalFrames.load()
        <<"cancelAccepted="<<(terminal==State::CancelRequested)<<"commitStarted="<<(terminal==State::Committing)
        <<"published="<<control.committed<<"commitMs="<<control.commitMs
        <<"workspaceCreated="<<control.workspaceCreated<<"workspacePresentAfter="<<control.workspacePresentAfter
        <<"workspaceCleanupAttempts="<<control.workspaceCleanupAttempts
        <<"workspaceCleanupMs="<<control.workspaceCleanupMs
        <<"estimatedPcmBytes="<<control.estimatedPcmBytes<<"decodedPcmBytes="<<control.decodedPcmBytes
        <<"mixedPcmBytes="<<control.mixedPcmBytes<<"stagedBytes="<<control.stagedBytes
        <<"saveAvailableBytes="<<control.saveAvailableBytes<<"destinationExistedBefore="<<existed
        <<"destinationExistsAfter="<<existsAfter<<"destinationBytesBefore="<<beforeBytes
        <<"destinationBytesAfter="<<afterBytes<<"destinationMetadataUnchanged="<<sameMetadata;
    if(result.ok)result.profile+=QStringLiteral("\nOPT-4.5 | Run %1 | Workspace created %2 | Workspace present after cleanup %3"
        " | Cleanup %4 ms | Commit %5 ms"
        "\nEstimated PCM bytes %6 | Decoded PCM bytes %7 | Mixed PCM bytes %8"
        " | Staged MP4 bytes %9 | Free bytes before save %10")
        .arg(control.id).arg(control.workspaceCreated?QStringLiteral("yes"):QStringLiteral("no"))
        .arg(control.workspacePresentAfter?QStringLiteral("yes"):QStringLiteral("no"))
        .arg(control.workspaceCleanupMs).arg(control.commitMs).arg(control.estimatedPcmBytes)
        .arg(control.decodedPcmBytes).arg(control.mixedPcmBytes).arg(control.stagedBytes).arg(control.saveAvailableBytes);
    return result;
}
class ExportProgress final : public QDialog {
public:
    ExportProgress(QWidget *parent,const std::shared_ptr<Control> &control):QDialog(parent),control_(control){
        setWindowTitle("Export Timeline");setWindowModality(Qt::ApplicationModal);resize(450,120);
        auto *layout=new QVBoxLayout(this);
        label_=new QLabel("Inspecting sources...");layout->addWidget(label_);
        details_=new QLabel;layout->addWidget(details_);clock_.start();
        bar_=new QProgressBar;bar_->setRange(0,1000);layout->addWidget(bar_);
        cancel_=new QPushButton("Cancel");layout->addWidget(cancel_);
        connect(cancel_,&QPushButton::clicked,this,&ExportProgress::reject);
        auto *timer=new QTimer(this);timer->setInterval(100);
        connect(timer,&QTimer::timeout,this,[this]{
            static const QStringList stages={"Inspecting sources","Decoding audio","Mixing Audio Tracks",
                "Rendering and encoding video","Finalizing and verifying MP4","Saving output",
                "Committing verified output","Finishing export"};
            const auto state=control_->cancel.state();
            const auto stage=control_->stage.load();
            const auto value=control_->progress.load();
            bar_->setValue(value);
            cancel_->setEnabled(state==State::Working);
            if(state==State::CancelRequested)label_->setText("Cancelling export...");
            else if(state==State::Committing)label_->setText("Committing verified output...");
            else if(state==State::Finished)label_->setText("Finishing export...");
            else label_->setText(stages.value(stage)+"...");
            const qint64 frames=control_->frames.load(),total=control_->totalFrames.load();
            details_->setText(QString("Elapsed: %1 s | Frames: %2 / %3").arg(clock_.elapsed()/1000).arg(frames).arg(total));
            const auto now=control_->elapsedMs();
            // A terminal gate is not active work, even if the future's
            // finished notification has not reached the GUI yet.
            if(state!=State::Finished && now-lastHeartbeatMs_>=10000){
                lastHeartbeatMs_=now;
                qInfo().noquote()<<"WFS-OPT4.5 export-heartbeat"<<"runId="<<control_->id
                    <<"elapsedMs="<<now<<"stage="<<stageName(stage)<<"frames="<<frames<<"totalFrames="<<total
                    <<"progressPermille="<<value<<"lastProgressAgeMs="<<qMax<qint64>(0,now-control_->lastProgressMs.load())
                    <<"gateState="<<int(state);
            }
        });timer->start();
    }
    void reject() override{
        const bool accepted=control_->cancel.request();
        const auto state=control_->cancel.state();
        qInfo().noquote()<<"WFS-OPT4.5 export-cancel-request"<<"runId="<<control_->id
            <<"elapsedMs="<<control_->elapsedMs()<<"accepted="<<accepted
            <<"stage="<<stageName(control_->stage.load())<<"frames="<<control_->frames.load()
            <<"gateState="<<int(state);
        cancel_->setEnabled(false);
        label_->setText(state==State::CancelRequested?"Cancelling export...":
                        state==State::Committing?"Committing verified output...":"Finishing export...");
        // Keep the modal dialog alive until worker and child processes have stopped.
    }
private:
    std::shared_ptr<Control> control_;QLabel *label_,*details_;QProgressBar *bar_;QPushButton *cancel_;QElapsedTimer clock_;
    qint64 lastHeartbeatMs_=-10000;
};
}
void runDialog(QWidget *parent,const Timeline &timeline,const QStringList &protectedPaths,
               bool &workerRunning)
{
    WfsProject::Document doc;doc.timeline=timeline;std::string error;
    if(!WfsProject::validate(doc,&error)){
        QMessageBox::warning(parent,"Export Timeline",QString::fromStdString(error));return;
    }
    const auto plan=WfsVideoPlan::build(timeline);
    if(plan.end<=0){QMessageBox::information(parent,"Export Timeline","Add media or an effect to the Timeline first.");return;}
    Options o;
#ifdef Q_OS_WIN
    o.ffmpeg="C:/ffmpeg/bin/ffmpeg.exe";o.ffprobe="C:/ffmpeg/bin/ffprobe.exe";
#else
    o.ffmpeg=QStandardPaths::findExecutable("ffmpeg");o.ffprobe=QStandardPaths::findExecutable("ffprobe");
#endif
    if(!QFileInfo(o.ffmpeg).isFile())o.ffmpeg=QStandardPaths::findExecutable("ffmpeg");
    if(!QFileInfo(o.ffprobe).isFile())o.ffprobe=QStandardPaths::findExecutable("ffprobe");
    if(o.ffmpeg.isEmpty() || o.ffprobe.isEmpty() || !QFileInfo(o.ffmpeg).isFile() || !QFileInfo(o.ffprobe).isFile()){
        QMessageBox::warning(parent,"Export Timeline","FFmpeg and FFprobe are required in C:/ffmpeg/bin or PATH.");return;
    }
    QDialog settings(parent);settings.setWindowTitle("Timeline Export Settings");
    auto *form=new QFormLayout(&settings);
    auto *resolution=new QComboBox;resolution->addItems({"1280 x 720","1920 x 1080","3840 x 2160"});resolution->setCurrentIndex(1);
    auto *fps=new QComboBox;fps->addItems({"24","25","30","50","60"});fps->setCurrentIndex(2);
    auto *quality=new QComboBox;quality->addItems({"High (18)","Balanced (23)","Smaller file (28)"});quality->setCurrentIndex(1);
    auto *encoder=new QComboBox;encoder->addItems({"CPU H.264 (libx264)","Intel Quick Sync H.264 (QSV)"});
    auto *speed=new QComboBox;
    speed->addItems({"Medium (original)","Fast","Very fast"});speed->setCurrentIndex(0);
    speed->setToolTip("CPU encoder speed preset; faster may use more bitrate at the same CRF.");
    QObject::connect(encoder,qOverload<int>(&QComboBox::currentIndexChanged),&settings,[speed](int i){speed->setEnabled(i==0);});
    form->addRow("Resolution",resolution);form->addRow("Frame rate",fps);form->addRow("Quality",quality);form->addRow("Encoder",encoder);
    form->addRow("CPU speed",speed);
    auto *gpuProbe=new QCheckBox("Run isolated D3D11 feasibility probe (diagnostic only)");
    gpuProbe->setChecked(WfsExportPolicy::DefaultGpuProbe);
    gpuProbe->setToolTip("Before export, measure a synthetic 128-bar GPU upload/draw/readback and CPU control at the selected resolution. Output still uses the original CPU compositor. Probe time is excluded from the export benchmark.");
    form->addRow("OPT-5.1",gpuProbe);
    auto *barsRoute=new QComboBox;
    barsRoute->addItems({"Reference (accepted)","Optimized (experimental, exact-pixel preflight)"});
    barsRoute->setCurrentIndex(WfsExportPolicy::DefaultOptimizedBars?1:0);
    barsRoute->setToolTip("Timeline Bars only. Optimized caches static geometry and brushes. If the synthetic pixel check fails, use Reference. Preview and other Spectrum modes are unchanged.");
    form->addRow("CPU Bars renderer",barsRoute);
    auto *backgroundRoute=new QComboBox;
    backgroundRoute->addItems({"Reference (accepted)","Fitted background copy (default, pixel-checked)"});
    backgroundRoute->setCurrentIndex(WfsExportPolicy::DefaultFittedBackground?1:0);
    backgroundRoute->setToolTip("Default: copy opaque integer-centered fitted video and fill only black margins. An exact-pixel preflight runs at the selected resolution before each export; failure uses Reference. Canvas diagnostics, effective experimental Bars, or explicit row-copy override use Reference preparation. Other frames keep their existing compositor path.");
    form->addRow("Canvas preparation",backgroundRoute);
    auto *transportRoute=new QComboBox;
    transportRoute->addItems({"Reference (accepted)","Disposable frame (one-frame lookahead, experimental)"});
    transportRoute->setCurrentIndex(WfsExportPolicy::DefaultDisposableFrame?1:0);
    transportRoute->setToolTip("Reference is the default. Opt in to paint into a full-size opaque decoder frame only after its complete successor is received. Never consume the last-good or held frame. Requires Reference Bars, contiguous-copy mode and an exact-pixel preflight; improvement depends on workload.");
    form->addRow("Frame transport",transportRoute);
    auto *bokehRoute=new QComboBox;
    bokehRoute->addItems({"Reference (accepted)","Prepared motion & clip culling (experimental, pixel-checked)"});
    bokehRoute->setCurrentIndex(0);
    bokehRoute->setToolTip("Timeline export only. Cache invariant motion coefficients and skip sprites completely outside the clip. Exact-pixel preflight at export resolution; use Reference on mismatch or when experimental Bars, Disposable Frame, or canvas diagnostics are effective. No change to particle settings or Preview.");
    form->addRow("Bokeh renderer",bokehRoute);
    auto *duration=new QLabel(QString("%1 seconds (all Timeline clips; not empty ruler space)").arg(plan.end/1000.0,0,'f',3));
    duration->setWordWrap(true);form->addRow("Duration",duration);
    auto *note=new QLabel("Timeline effects use the CPU compositor. Fitted background is the default after pixel validation. Reference frame transport remains the default. Hardware encoding is optional. Output: MP4 / H.264 / AAC stereo 48 kHz.");
    note->setWordWrap(true);form->addRow(note);
    auto *buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);
    form->addRow(buttons);QObject::connect(buttons,&QDialogButtonBox::accepted,&settings,&QDialog::accept);
    QObject::connect(buttons,&QDialogButtonBox::rejected,&settings,&QDialog::reject);
    if(settings.exec()!=QDialog::Accepted)return;
    const QSize sizes[]={QSize(1280,720),QSize(1920,1080),QSize(3840,2160)};
    const int qualities[]={18,23,28};
    o.size=sizes[resolution->currentIndex()];o.fps=fps->currentText().toInt();
    o.crf=qualities[quality->currentIndex()];o.qsv=encoder->currentIndex()==1;o.gpuProbe=gpuProbe->isChecked();o.optimizeBars=barsRoute->currentIndex()==1;o.fittedBackground=backgroundRoute->currentIndex()==1;o.reuseDecodedFrame=transportRoute->currentIndex()==1;o.optimizeBokeh=bokehRoute->currentIndex()==1;
    const QStringList presets={"medium","fast","veryfast"};o.preset=presets.value(speed->currentIndex(),"medium");
    o.output=QFileDialog::getSaveFileName(parent,"Export Timeline MP4",QDir::home().filePath("timeline.mp4"),
        "MP4 Video (*.mp4)",nullptr,QFileDialog::DontConfirmOverwrite);
    if(o.output.isEmpty())return;
    if(!o.output.endsWith(".mp4",Qt::CaseInsensitive))o.output+=".mp4";
    QStringList protectedAll=protectedPaths;
    for(const auto &track:timeline.tracks)for(const auto &clip:track.clips)
        if(!clip.path.empty())protectedAll.append(pathText(clip.path));
    try{guardDestination(o.output,protectedAll,true);}
    catch(const QString &reason){QMessageBox::warning(parent,"Export Timeline",reason);return;}
    if(QFileInfo(o.output).exists()){
        if(QMessageBox::question(parent,"Replace file?",o.output+"\nReplace this existing file only after export succeeds?",
            QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
        o.overwrite=true;
    }
    static std::atomic<quint64> nextRun{0};
    auto control=std::make_shared<Control>(++nextRun);
    const auto logDialog=[&](const char *event,const char *phase){
        qInfo().noquote()<<"WFS-OPT4.6"<<event<<"runId="<<control->id
            <<"elapsedMs="<<control->elapsedMs()<<"phase="<<phase
            <<"workerRunning="<<workerRunning;
    };
    Result result;
    {
        // Keep progress UI, its heartbeat timer, watcher and worker flag
        // in the worker lifetime only. The result message runs a separate
        // modal event loop after these objects have been destroyed.
        QScopedValueRollback<bool> workerGuard(workerRunning,true);
        ExportProgress progressDialog(parent,control);
        QFutureWatcher<Result> watcher;
        QObject::connect(&watcher,&QFutureWatcher<Result>::finished,&progressDialog,&QDialog::accept);
        watcher.setFuture(QtConcurrent::run([o,timeline,protectedAll,control]{return execute(o,timeline,protectedAll,*control);}));
        if(!watcher.isFinished()){
            logDialog("export-dialog-open","progress");
            progressDialog.exec();
            logDialog("export-dialog-close","progress");
        }
        watcher.waitForFinished();result=watcher.result();
    }
    qInfo().noquote()<<"WFS-OPT4.5 export-worker-joined"<<"runId="<<control->id
        <<"elapsedMs="<<control->elapsedMs();
    const QString cleanupWarning=control->workspacePresentAfter?
        QStringLiteral("\n\nThe temporary export workspace is still present. Check the destination folder for .wfs-export-* after closing the export dialog."):QString{};
    logDialog("export-dialog-open","result");
    if(result.ok){
        QString message="Export complete:\n"+o.output;
        if(result.heldFrames>0)message+=QString("\n\nHeld the last valid video frame for %1 output frame(s) at source ends. Audio and effect timing were preserved.").arg(result.heldFrames);
        QMessageBox box(QMessageBox::Information,"Timeline Export",message+cleanupWarning,QMessageBox::Ok,parent);
        box.setDetailedText(result.profile);
        auto *copy=box.addButton("Copy profile",QMessageBox::ActionRole);
        QObject::connect(copy,&QPushButton::clicked,&box,[&result]{QApplication::clipboard()->setText(result.profile);});
        box.setDefaultButton(QMessageBox::Ok);box.exec();
    }
    else if(result.cancelled)QMessageBox::information(parent,"Timeline Export",
        QStringLiteral("Export cancelled. Destination was not replaced.")+cleanupWarning);
    else QMessageBox::critical(parent,"Timeline Export failed",result.error+cleanupWarning);
    logDialog("export-dialog-close","result");
}
}
