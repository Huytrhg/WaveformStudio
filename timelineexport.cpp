#include "timelineexport.h"
#include "timelineexportframes.h"
#include "timelineexportrules.h"
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QElapsedTimer>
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
#include <QStandardPaths>
#include <QStorageInfo>
#include <QTemporaryDir>
#include <QTimer>
#include <QVBoxLayout>
#include <QtConcurrent/QtConcurrentRun>
#include <atomic>
#include <memory>
#include <exception>
#include <limits>

namespace WfsTimelineExport {
namespace {
using namespace WfsAudioRules;
using WfsProject::Timeline;
using WfsExportRules::frameCount;
using WfsExportRules::frameTime;
using WfsExportRules::firstFrame;
using WfsExportRules::sampleCount;
struct Options {QSize size{1920,1080};int fps=30,crf=23;bool qsv=false,overwrite=false;QString preset="medium",output,ffmpeg,ffprobe;};
struct Control {std::atomic_bool cancel{false};std::atomic_int stage{0},progress{0};std::atomic<qint64> frames{0},totalFrames{0};};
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
void progress(Control &c,int stage,int value){c.stage.store(stage);c.progress.store(qBound(0,value,1000));}
void writeAll(QIODevice &device,const QByteArray &data){
    qint64 sent=0;while(sent<data.size()){
        const qint64 n=device.write(data.constData()+sent,data.size()-sent);
        if(n<=0)throw QStringLiteral("Cannot write export data: ")+device.errorString();
        sent+=n;
    }
}
class Process {
public:
    explicit Process(Control &c):control_(c){p_.setProcessChannelMode(QProcess::SeparateChannels);}
    ~Process(){if(p_.state()!=QProcess::NotRunning){p_.kill();p_.waitForFinished(3000);}}
    void start(const QString &program,const QStringList &args,bool input=false){
        check(control_);p_.start(program,args);
        if(!p_.waitForStarted(5000))throw QStringLiteral("Cannot start ")+QFileInfo(program).fileName()+": "+p_.errorString();
        if(!input)p_.closeWriteChannel();
    }
    void drainError(){
        error_+=p_.readAllStandardError();
        if(error_.size()>16384)error_=error_.right(16384);
    }
    void fail(const QString &message){
        drainError();
        const auto detail=QString::fromLocal8Bit(error_).trimmed();
        throw detail.isEmpty()?message:message+"\n"+detail;
    }
    // Empty means a clean EOF only. A partial raw frame or failed process is an error.
    QByteArray readFrame(qint64 bytes){
        QByteArray out;out.reserve(qsizetype(bytes));QElapsedTimer idle;idle.start();
        while(out.size()<bytes){
            check(control_);drainError();
            const auto chunk=p_.read(bytes-out.size());
            if(!chunk.isEmpty()){out.append(chunk);idle.restart();continue;}
            if(p_.state()==QProcess::NotRunning){
                if(p_.exitStatus()!=QProcess::NormalExit || p_.exitCode()!=0)
                    fail(QStringLiteral("Video decoder failed."));
                if(!out.isEmpty())fail(QStringLiteral("Video decoder returned a partial raw frame."));
                return {};
            }
            if(idle.elapsed()>60000)fail(QStringLiteral("Video decoder timed out."));
            p_.waitForReadyRead(100);
        }
        return out;
    }
    void send(const uchar *data,qint64 bytes){
        qint64 offset=0;QElapsedTimer idle;idle.start();
        while(offset<bytes){
            check(control_);drainError();
            if(p_.state()!=QProcess::Running)fail(QStringLiteral("Video encoder stopped early."));
            const auto n=p_.write(reinterpret_cast<const char*>(data)+offset,bytes-offset);
            if(n<=0)fail(QStringLiteral("Cannot send frame to encoder."));
            offset+=n;
            while(p_.bytesToWrite()>0){
                check(control_);drainError();
                if(p_.state()!=QProcess::Running)fail(QStringLiteral("Video encoder stopped early."));
                if(p_.waitForBytesWritten(100))idle.restart();
                else if(idle.elapsed()>60000)fail(QStringLiteral("Video encoder timed out."));
            }
        }
    }
    void closeInput(){p_.closeWriteChannel();}
    QByteArray finish(int timeoutMs=600000,bool collect=false){
        QElapsedTimer clock;clock.start();QByteArray output;
        const auto drain=[&]{
            drainError();auto chunk=p_.readAllStandardOutput();
            if(collect){output.append(chunk);if(output.size()>2*1024*1024)fail(QStringLiteral("Unexpectedly large FFprobe response."));}
        };
        while(p_.state()!=QProcess::NotRunning){
            check(control_);drain();
            if(clock.elapsed()>timeoutMs)fail(QStringLiteral("FFmpeg/FFprobe timed out."));
            p_.waitForFinished(100);
        }
        check(control_);drain();
        if(p_.exitStatus()!=QProcess::NormalExit || p_.exitCode()!=0)fail(QStringLiteral("FFmpeg/FFprobe failed."));
        return output;
    }
private:
    Control &control_;QProcess p_;QByteArray error_;
};
struct Source {int video=-1,audio=-1;QSize fit;QString pcmPath;std::unique_ptr<QFile> pcm;qint64 audioEnd=0,videoEnd=-1;bool explicitAudio=false,opaque=false;};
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
Result execute(const Options &o,const Timeline &timeline,const QStringList &protectedPaths,Control &control){
    try{
        QElapsedTimer wall,step;wall.start();
        qint64 decodeNs=0,fftNs=0,composeNs=0,sendNs=0;
        check(control);guardDestination(o.output,protectedPaths,o.overwrite);
        const auto plan=WfsVideoPlan::build(timeline);
        const auto regions=WfsAudioRules::build(timeline,plan);
        WfsIntervals::Index regionIndex;regionIndex.rebuild(regions,FramesPerMs);
        const qint64 count=frameCount(plan.end,o.fps),samples=sampleCount(count,o.fps);
        if(count<=0)throw QStringLiteral("The Timeline is empty.");
        control.totalFrames.store(count);
        FrameComposer composer(o.size,o.fps,timeline);
        QTemporaryDir tmp(QDir(QFileInfo(o.output).absolutePath()).filePath(".wfs-export-XXXXXX"));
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
        constexpr qint64 MaxPcm=16LL*1024*1024*1024;
        if(estimated>MaxPcm)throw QStringLiteral("Temporary PCM exceeds the 16 GiB export limit. Export a shorter project.");
        const QStorageInfo storage(tmp.path());
        if(storage.isValid() && storage.isReady() && storage.bytesAvailable()<estimated+512LL*1024*1024)
            throw QStringLiteral("Insufficient space for export audio cache and output.");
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
            }
            progress(control,1,40+int(++decoded*100/std::max<std::size_t>(1,sources.size())));
        }
        const qint64 audioDecodeMs=wall.elapsed()-probeMs;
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
        const qint64 mixMs=wall.elapsed()-probeMs-audioDecodeMs;
        const qint64 renderStartMs=wall.elapsed();
        const QString staged=tmp.filePath("result.mp4");
        Process encoder(control);
        QStringList args={"-hide_banner","-loglevel","error","-nostdin","-y","-f","rawvideo","-pixel_format","rgba",
            "-video_size",QString("%1x%2").arg(o.size.width()).arg(o.size.height()),"-framerate",QString::number(o.fps),"-i","pipe:0",
            "-f","s16le","-ar","48000","-ac","2","-i",mixedPath,"-map","0:v:0","-map","1:a:0"};
        if(o.qsv)args<< "-c:v" << "h264_qsv" << "-global_quality" << QString::number(o.crf) << "-pix_fmt" << "nv12";
        else args<< "-c:v" << "libx264" << "-preset" << o.preset << "-crf" << QString::number(o.crf) << "-pix_fmt" << "yuv420p";
        args<< "-c:a" << "aac" << "-b:a" << "192k" << "-movflags" << "+faststart" << "-f" << "mp4" << staged;
        encoder.start(o.ffmpeg,args,true);
        qint64 index=0,heldFrames=0;
        for(const auto &segment:plan.segments){
            check(control);
            const qint64 first=firstFrame(segment.start,o.fps),last=firstFrame(segment.end,o.fps);
            if(first>=last)continue;
            if(index!=first)throw QStringLiteral("Non-contiguous export frame schedule.");
            std::unique_ptr<Process> decoder;
            QSize fitted;
            QByteArray lastGoodFrame;
            const QString sourcePath=pathText(segment.path);
            const Source *source=sourcePath.isEmpty()?nullptr:&sources.at(sourcePath);
            const qint64 sourceStart=segment.sourceAt(frameTime(first,o.fps));
            const qint64 sourceEnd=segment.sourceAt(segment.end);
            bool hold=false;
            const auto launch=[&](qint64 seek,qint64 frames,bool resample){
                auto process=std::make_unique<Process>(control);
                QString filter=QString("scale=%1:%2:flags=bicubic,setsar=1").arg(fitted.width()).arg(fitted.height());
                if(resample)filter=QString("fps=%1:start_time=0:round=near:eof_action=pass,").arg(o.fps)+filter;
                QStringList args={"-hide_banner","-loglevel","error","-nostdin","-xerror","-threads","1",
                    "-ss",seconds(seek),"-i",sourcePath,"-map",QString("0:%1").arg(source->video),
                    "-an","-sn","-dn","-vf",filter,"-frames:v",QString::number(frames),
                    "-pix_fmt","rgba","-threads:v","1"};
                if(!resample)args<<"-fps_mode"<<"passthrough";
                args<<"-f"<<"rawvideo"<<"pipe:1";
                process->start(o.ffmpeg,args);return process;
            };
            try{
            if(source){
                fitted=source->fit;decoder=launch(sourceStart,last-first,true);
            }
            while(index<last){
                check(control);const qint64 position=frameTime(index,o.fps);
                step.start();
                QByteArray raw;QImage input;
                if(source){
                    const qint64 bytes=qint64(fitted.width())*fitted.height()*4;
                    if(!hold){
                        raw=decoder->readFrame(bytes);
                        if(!raw.isEmpty())lastGoodFrame=raw;
                        else{
                            decoder->finish(60000);decoder.reset();
                            if(!WfsExportRules::canHoldTail(last-index,o.fps,sourceEnd,source->videoEnd))
                                throw QStringLiteral("Video ended substantially before the scheduled clip end.");
                            if(lastGoodFrame.isEmpty()){
                                // A trim may begin in the final partial frame or audio-only tail.
                                // First try the native frame at the exact seek, without FPS rounding.
                                auto native=launch(sourceStart,1,false);
                                lastGoodFrame=native->readFrame(bytes);native->finish(60000);
                                if(lastGoodFrame.isEmpty()){
                                    // Recover the last available frame from a bounded preceding window.
                                    // Reuse CFR decoding to limit memory and decode work.
                                    const qint64 earlier=WfsExportRules::recoverySeek(sourceStart,source->videoEnd);
                                    auto tail=launch(earlier,o.fps+2,true);
                                    for(int i=0;i<o.fps+2;++i){
                                        auto frame=tail->readFrame(bytes);
                                        if(frame.isEmpty())break;
                                        lastGoodFrame=std::move(frame);
                                    }
                                    tail->finish(60000);
                                }
                                if(lastGoodFrame.isEmpty())throw QStringLiteral("No decodable video frame near the scheduled trim.");
                            }
                            hold=true;raw=lastGoodFrame;
                        }
                    }else raw=lastGoodFrame;
                    if(hold)++heldFrames;
                    input=QImage(reinterpret_cast<const uchar*>(raw.constData()),fitted.width(),fitted.height(),fitted.width()*4,QImage::Format_RGBA8888);
                }
                decodeNs+=step.nsecsElapsed();step.restart();
                QVector<float> bands;
                if(composer.needsBands(position)){
                    const qint64 offset=position*FramesPerMs*BytesPerFrame;
                    if(!mixed.seek(offset))throw QStringLiteral("Cannot seek mixed audio cache.");
                    QByteArray pcm=mixed.read(FftSize*BytesPerFrame);
                    const qint64 expected=std::min<qint64>(FftSize*BytesPerFrame,mixed.size()-offset);
                    if(pcm.size()!=expected || expected<0)throw QStringLiteral("Cannot read mixed audio cache.");
                    pcm.append(QByteArray(FftSize*BytesPerFrame-pcm.size(),'\0'));
                    bands=spectrumFromPcm(pcm);
                }
                fftNs+=step.nsecsElapsed();step.restart();
                const auto output=composer.compose(input,segment.clipId,position,bands,source && source->opaque);
                composeNs+=step.nsecsElapsed();step.restart();
                if(output.bytesPerLine()!=o.size.width()*4)throw QStringLiteral("Invalid output frame stride.");
                encoder.send(output.constBits(),output.sizeInBytes());
                sendNs+=step.nsecsElapsed();
                ++index;control.frames.store(index);progress(control,3,250+int(index*700/count));
            }
            if(decoder)decoder->finish(60000);
            }catch(const QString &reason){
                throw QStringLiteral("%1\nSource: %2\nTimeline: %3 ms | Source: %4 ms | Frame: %5/%6")
                    .arg(reason,sourcePath.isEmpty()?QStringLiteral("(black gap)"):sourcePath)
                    .arg(frameTime(index,o.fps)).arg(segment.sourceAt(frameTime(index,o.fps)))
                    .arg(index-first).arg(last-first);
            }
        }
        if(index!=count)throw QStringLiteral("Incorrect export frame count.");
        const qint64 renderMs=wall.elapsed()-renderStartMs;
        const qint64 finalizeStartMs=wall.elapsed();
        encoder.closeInput();progress(control,4,950);encoder.finish(1200000);
        mixed.close();
        check(control);
        QFile result(staged);
        if(!result.open(QIODevice::ReadOnly) || result.size()<=0)throw QStringLiteral("Encoder produced no output.");
        // Validate container and expected streams before exposing the final destination.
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
        const qint64 finalizeMs=wall.elapsed()-finalizeStartMs;
        const qint64 saveStartMs=wall.elapsed();
        guardDestination(o.output,protectedPaths,o.overwrite);
        QSaveFile final(o.output);final.setDirectWriteFallback(false);
        if(!final.open(QIODevice::WriteOnly))throw QStringLiteral("Cannot open final output: ")+final.errorString();
        while(!result.atEnd()){
            check(control);const auto chunk=result.read(1024*1024);
            if(chunk.isEmpty())throw QStringLiteral("Cannot read staged MP4.");
            writeAll(final,chunk);
            progress(control,5,960+int(result.pos()*39/result.size()));
        }
        check(control);
        if(!final.commit())throw QStringLiteral("Cannot finalize output: ")+final.errorString();
        const qint64 totalMs=wall.elapsed(),saveMs=totalMs-saveStartMs;
        const auto secondsText=[](qint64 ms){return QString::number(ms/1000.0,'f',2);};
        const auto average=[count](qint64 ns){return QString::number(double(ns)/count/1000000.0,'f',3);};
        const QString profile=QStringLiteral(
            "Encoder: %1 | %2x%3 @ %4 fps\n"
            "Total: %5 s | Overall: %6 fps | Real-time speed: %7x\n"
            "Probe: %8 s | Audio decode: %9 s | Mix: %10 s\n"
            "Render/encode: %11 s | Finalize/verify: %12 s | Save: %13 s\n"
            "Mean per frame: decode/read %14 ms | FFT/read %15 ms | compose %16 ms | encoder pipe %17 ms\n"
            "Direct frames: %18 / %19 | Held frames: %20")
            .arg(o.qsv?QStringLiteral("Intel QSV"):QStringLiteral("libx264 ")+o.preset)
            .arg(o.size.width()).arg(o.size.height()).arg(o.fps)
            .arg(secondsText(totalMs)).arg(double(count)*1000/std::max<qint64>(1,totalMs),0,'f',2)
            .arg(double(count)*1000/o.fps/std::max<qint64>(1,totalMs),0,'f',2)
            .arg(secondsText(probeMs)).arg(secondsText(audioDecodeMs)).arg(secondsText(mixMs))
            .arg(secondsText(renderMs)).arg(secondsText(finalizeMs)).arg(secondsText(saveMs))
            .arg(average(decodeNs)).arg(average(fftNs)).arg(average(composeNs)).arg(average(sendNs))
            .arg(composer.directFrames()).arg(count).arg(heldFrames);
        progress(control,5,1000);return {true,false,{},heldFrames,profile};
    }catch(const Cancelled &){return {false,true,{}};}
    catch(const QString &error){return {false,false,error};}
    catch(const std::exception &e){return {false,false,QString::fromLocal8Bit(e.what())};}
    catch(...){return {false,false,QStringLiteral("Unexpected export error.")};}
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
                "Rendering and encoding video","Finalizing and verifying MP4","Saving output"};
            bar_->setValue(control_->progress.load());
            if(!control_->cancel.load())label_->setText(stages.value(control_->stage.load())+"...");
            const qint64 frames=control_->frames.load(),total=control_->totalFrames.load();
            details_->setText(QString("Elapsed: %1 s | Frames: %2 / %3").arg(clock_.elapsed()/1000).arg(frames).arg(total));
        });timer->start();
    }
    void reject() override{
        control_->cancel.store(true);cancel_->setEnabled(false);label_->setText("Cancelling export...");
        // Keep the modal dialog alive until worker and child processes have stopped.
    }
private:
    std::shared_ptr<Control> control_;QLabel *label_,*details_;QProgressBar *bar_;QPushButton *cancel_;QElapsedTimer clock_;
};
}
void runDialog(QWidget *parent,const Timeline &timeline,const QStringList &protectedPaths)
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
    auto *duration=new QLabel(QString("%1 seconds (all Timeline clips; not empty ruler space)").arg(plan.end/1000.0,0,'f',3));
    duration->setWordWrap(true);form->addRow("Duration",duration);
    auto *note=new QLabel("Timeline effects use the CPU compositor. Hardware encoding is optional. Output: MP4 / H.264 / AAC stereo 48 kHz.");
    note->setWordWrap(true);form->addRow(note);
    auto *buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);
    form->addRow(buttons);QObject::connect(buttons,&QDialogButtonBox::accepted,&settings,&QDialog::accept);
    QObject::connect(buttons,&QDialogButtonBox::rejected,&settings,&QDialog::reject);
    if(settings.exec()!=QDialog::Accepted)return;
    const QSize sizes[]={QSize(1280,720),QSize(1920,1080),QSize(3840,2160)};
    const int qualities[]={18,23,28};
    o.size=sizes[resolution->currentIndex()];o.fps=fps->currentText().toInt();
    o.crf=qualities[quality->currentIndex()];o.qsv=encoder->currentIndex()==1;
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
    auto control=std::make_shared<Control>();ExportProgress progressDialog(parent,control);
    QFutureWatcher<Result> watcher;
    QObject::connect(&watcher,&QFutureWatcher<Result>::finished,&progressDialog,&QDialog::accept);
    watcher.setFuture(QtConcurrent::run([o,timeline,protectedAll,control]{return execute(o,timeline,protectedAll,*control);}));
    if(!watcher.isFinished())progressDialog.exec();
    watcher.waitForFinished();const auto result=watcher.result();
    if(result.ok){
        QString message="Export complete:\n"+o.output;
        if(result.heldFrames>0)message+=QString("\n\nHeld the last valid video frame for %1 output frame(s) at source ends. Audio and effect timing were preserved.").arg(result.heldFrames);
        QMessageBox box(QMessageBox::Information,"Timeline Export",message,QMessageBox::Ok,parent);
        box.setDetailedText(result.profile);box.exec();
    }
    else if(result.cancelled)QMessageBox::information(parent,"Timeline Export","Export cancelled. Destination was not replaced.");
    else QMessageBox::critical(parent,"Timeline Export failed",result.error);
}
}
