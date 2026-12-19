#include "timelineproxystore.h"
#include "timelineproxyjobpolicy.h"
#include "timelineproxymetadatapolicy.h"
#include "timelineproxysarpolicy.h"
#include "timelineproxybudgetpolicy.h"
#include <QBuffer>
#include <QCryptographicHash>
#include <QDataStream>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QStringList>
#include <QTemporaryDir>
#include <QtConcurrent/QtConcurrentRun>
#include <cmath>
#include <functional>
#include <QtGlobal>

namespace {
using Source=WfsFrameCache::Source;
using Entry=WfsProxy::Entry;
constexpr quint32 magic=0x57505331; // WPS1, fixed big endian
constexpr qint64 indexLimit=16+qint64(WfsProxy::maxFrames)*32;
// Include the normal maximum JPEG frame as a soft -fs overshoot allowance.
constexpr qint64 reserveBytes=WfsProxy::sourceBytes+indexLimit+WfsProxy::maxFrameBytes;
constexpr qint64 freeMargin=64LL*1024*1024;

QString localPath(const Source &source) {
    return QString::fromUtf8(source.path.data(),int(source.path.size()));
}
QString key(const Source &source) {
    // Format revision + original path/size/mtime. This is not a media
    // content hash; edits preserving all three metadata fields are not seen.
    QCryptographicHash hash(QCryptographicHash::Sha256);
    hash.addData(QByteArray("wfs-indexed-jpeg-v1\0",20));
    hash.addData(QByteArray(source.path.data(),qsizetype(source.path.size())));
    hash.addData(QByteArray(1,'\0'));
    hash.addData(QByteArray::number(qint64(source.size)));
    hash.addData(QByteArray(1,'\0'));
    hash.addData(QByteArray::number(qint64(source.modifiedMs)));
    return QString::fromLatin1(hash.result().toHex());
}
bool sameFile(const Source &source) {
    const QFileInfo info(localPath(source));
    return source.valid() && info.isFile() && info.size()==source.size &&
           info.lastModified().isValid() &&
           info.lastModified().toMSecsSinceEpoch()==source.modifiedMs;
}
QString executable(const QString &name) {
#ifdef Q_OS_WIN
    const QString configured=QStringLiteral("C:/ffmpeg/bin/")+name+QStringLiteral(".exe");
    if(QFileInfo(configured).isFile())return configured;
#endif
    return QStandardPaths::findExecutable(name);
}

using Consume=std::function<bool(const QByteArray &,const QByteArray &)>;
using WfsProxyBudget::Stop;
struct RunReport {
    Stop stop=Stop::StartFailed;
    qint64 bytes=0,elapsedMs=0;
    int exitCode=-1,exitStatus=-1;
};

QString stopReason(Stop stop)
{
    switch(stop){
    case Stop::Complete:return QStringLiteral("complete");
    case Stop::Cancelled:return QStringLiteral("cancelled");
    case Stop::StartFailed:return QStringLiteral("ffmpeg-start-failed");
    case Stop::Timeout:return QStringLiteral("encode-timeout");
    case Stop::OutputRejected:return QStringLiteral("encode-log-invalid");
    case Stop::ProcessFailed:return QStringLiteral("ffmpeg-exit-failed");
    case Stop::SizeLimit:return QStringLiteral("source-budget");
    }
    return QStringLiteral("ffmpeg-exit-failed");
}

bool run(const QString &program,const QStringList &args,int timeoutMs,
         const std::shared_ptr<std::atomic_bool> &cancel,const Consume &consume,
         const QString &boundedFile=QString(),RunReport *report=nullptr)
{
    if(report)*report=RunReport{};
    if(program.isEmpty() || cancel->load() || timeoutMs<=0){
        if(report)report->stop=cancel->load()?Stop::Cancelled:
            timeoutMs<=0?Stop::Timeout:Stop::StartFailed;
        return false;
    }
    QProcess p;
    p.setProcessChannelMode(QProcess::SeparateChannels);
    QElapsedTimer timer;timer.start();
    p.start(program,args,QIODevice::ReadOnly);
    bool rejected=false,timedOut=false,stoppedForSize=false;
    const auto drain=[&]{
        const auto out=p.readAllStandardOutput(),err=p.readAllStandardError();
        if(!consume(out,err)){rejected=true;return false;}
        if(!boundedFile.isEmpty() && QFileInfo(boundedFile).size()>WfsProxy::sourceBytes){
            // Record why we stopped, not just the eventual exit code.
            // A natural nonzero exit is not proof of a budget-only failure.
            if(p.state()!=QProcess::NotRunning)stoppedForSize=true;
            return false;
        }
        return true;
    };
    const bool started=p.waitForStarted(qMin(3000,timeoutMs));
    bool ok=started;
    while(ok && p.state()!=QProcess::NotRunning){
        if(cancel->load()){ok=false;break;}
        if(timer.elapsed()>=timeoutMs){timedOut=true;ok=false;break;}
        p.waitForReadyRead(40);
        ok=drain();
    }
    if(!ok && p.state()!=QProcess::NotRunning){
        p.kill();p.waitForFinished(1000);
    }
    // Consume any complete frame lines already delivered, including after
    // a size stop. Never retry after the parser has rejected evidence.
    if(started && !rejected && !cancel->load())drain();
    const auto bytes=boundedFile.isEmpty()?qint64(0):QFileInfo(boundedFile).size();
    const bool processOk=started && p.state()==QProcess::NotRunning &&
        p.exitStatus()==QProcess::NormalExit && p.exitCode()==0;
    if(started && timer.elapsed()>=timeoutMs)timedOut=true;
    const auto stop=WfsProxyBudget::classify(cancel->load(),started,rejected,timedOut,
        stoppedForSize,processOk,!boundedFile.isEmpty() && bytes>WfsProxy::sourceBytes);
    if(report){
        report->stop=stop;report->bytes=bytes;report->elapsedMs=timer.elapsed();
        if(started){report->exitCode=p.exitCode();report->exitStatus=int(p.exitStatus());}
    }
    return stop==Stop::Complete;
}
class Lines {
public:
    using Handler=std::function<bool(std::string_view)>;
    explicit Lines(Handler handler):handler_(std::move(handler)){}
    bool feed(const QByteArray &bytes){
        pending_.append(bytes);
        qsizetype start=0;
        for(;;){
            const auto end=pending_.indexOf('\n',start);
            if(end<0)break;
            if(end-start>1048576 ||
               !handler_(std::string_view(pending_.constData()+start,std::size_t(end-start))))return false;
            start=end+1;
        }
        if(start)pending_.remove(0,start);
        return pending_.size()<=1048576;
    }
    bool finish(){
        return pending_.isEmpty() ||
            handler_(std::string_view(pending_.constData(),std::size_t(pending_.size())));
    }
private:
    QByteArray pending_;
    Handler handler_;
};

// Metadata eligibility and safe evidence are shared with the policy tests.
std::shared_ptr<const std::vector<Entry>> loadIndex(const QString &dir,qint64 &bytes)
{
    const QFileInfo directory(dir);
    if(!directory.isDir()||directory.isSymLink())return {};
    const QString pack=QDir(dir).filePath("frames.mjpg"),path=QDir(dir).filePath("index.bin");
    const QFileInfo info(pack),indexInfo(path);
    if(!info.isFile() || info.isSymLink())return {};
    QFile f(path);
    if(!indexInfo.isFile()||indexInfo.isSymLink()||!f.open(QIODevice::ReadOnly)||f.size()<16||f.size()>indexLimit)return {};
    QDataStream in(&f);in.setVersion(QDataStream::Qt_6_0);
    quint32 tag=0,count=0;qint64 size=0;in>>tag>>count>>size;
    if(tag!=magic || !count || count>WfsProxy::maxFrames || size!=info.size() ||
       f.size()!=16+qint64(count)*32)return {};
    auto entries=std::make_shared<std::vector<Entry>>();entries->reserve(count);
    for(quint32 i=0;i<count;++i){
        qint64 start,end,offset,length;in>>start>>end>>offset>>length;
        if(in.status()!=QDataStream::Ok)return {};
        entries->push_back({start,end,offset,length});
    }
    if(!WfsProxy::validIndex(*entries,size))return {};
    bytes=size;return entries;
}
bool saveIndex(const QString &path,const std::vector<Entry> &entries,qint64 bytes)
{
    QSaveFile f(path);
    if(!f.open(QIODevice::WriteOnly))return false;
    QDataStream out(&f);out.setVersion(QDataStream::Qt_6_0);
    out<<magic<<quint32(entries.size())<<bytes;
    for(const auto &e:entries)out<<qint64(e.start)<<qint64(e.end)<<qint64(e.offset)<<qint64(e.bytes);
    return out.status()==QDataStream::Ok && f.commit();
}
bool jpegMarkers(const QByteArray &data){
    return data.size()>=4 && uchar(data[0])==0xff && uchar(data[1])==0xd8 &&
        uchar(data[data.size()-2])==0xff && uchar(data.back())==0xd9;
}
bool validatePack(const QString &path,const std::vector<Entry> &index,
                  const std::shared_ptr<std::atomic_bool> &cancel)
{
    QFile file(path);if(!file.open(QIODevice::ReadOnly))return false;
    for(const auto &e:index){
        if(cancel->load() || !file.seek(e.offset))return false;
        const auto first=file.read(2);
        if(!file.seek(e.offset+e.bytes-2))return false;
        const auto last=file.read(2);
        if(!jpegMarkers(first+last))return false;
    }
    return true;
}
// Only app-owned, versioned cache directories are eligible for eviction.
// Lock held across build, so abandoned staging directories cannot be live
// jobs from another WaveformStudio instance using this cache.
// Recognize only the two regular files used by a published cache pack.
// Fail closed on unexpected contents rather than miscount or remove them.
bool ownedPackBytes(const QString &path,qint64 &bytes)
{
    bytes=0;
    const QFileInfo directory(path);
    if(!directory.isDir() || directory.isSymLink() || !directory.isReadable())return false;
    const QDir sub(path);
    for(const auto &file:sub.entryInfoList(QDir::AllEntries|QDir::NoDotAndDotDot|QDir::Hidden|QDir::System)){
        if(file.isSymLink() || !file.isFile() ||
           (file.fileName()!=QStringLiteral("frames.mjpg") && file.fileName()!=QStringLiteral("index.bin")) ||
           file.size()<0 || file.size()>(std::numeric_limits<qint64>::max)()-bytes)return false;
        bytes+=file.size();
    }
    return true;
}
QString reserveDisk(const QDir &root,qint64 diskBudget,const std::set<QString> &protectedKeys,
                    const std::shared_ptr<std::atomic_bool> &cancel,quint64 jobId,const QString &sourceId)
{
    const QRegularExpression proxyName("^wfs-p1-[0-9a-f]{64}$");
    const QRegularExpression stagingName("^build-[A-Za-z0-9]{6}$");
    struct DiskEntry{QString path,id;qint64 bytes;QDateTime modified;bool protectedSource;};
    std::vector<DiskEntry> files;
    for(const auto &dir:root.entryInfoList(QDir::Dirs|QDir::NoDotAndDotDot|QDir::NoSymLinks|QDir::Hidden)){
        if(cancel->load())return QStringLiteral("cancelled");
        if(stagingName.match(dir.fileName()).hasMatch()){
            if(!QDir(dir.absoluteFilePath()).removeRecursively())return QStringLiteral("cache-staging-cleanup-failed");
            continue;
        }
        if(!proxyName.match(dir.fileName()).hasMatch())continue;
        const auto id=dir.fileName().mid(7);
        qint64 bytes=0;
        if(!ownedPackBytes(dir.absoluteFilePath(),bytes))return QStringLiteral("cache-inventory-invalid");
        files.push_back({dir.absoluteFilePath(),id,bytes,
            QFileInfo(QDir(dir.absoluteFilePath()).filePath("index.bin")).lastModified(),
            protectedKeys.count(id)!=0});
    }
    std::sort(files.begin(),files.end(),[](const DiskEntry &a,const DiskEntry &b){
        return a.modified==b.modified?a.id<b.id:a.modified<b.modified;
    });
    std::vector<WfsProxyBudget::DiskEntry> inventory;inventory.reserve(files.size());
    for(const auto &entry:files)inventory.push_back({entry.bytes,entry.protectedSource});
    const QStorageInfo storage(root.absolutePath());
    if(!storage.isValid() || !storage.isReady() || storage.bytesAvailable()<0)
        return QStringLiteral("disk-free-space-deferred");
    const auto plan=WfsProxyBudget::planReserve(inventory,diskBudget,reserveBytes,
                                               storage.bytesAvailable(),freeMargin);
    using WfsProxyBudget::Admission;
    const QString decision=plan.admission==Admission::Granted?QStringLiteral("granted"):
        plan.admission==Admission::DiskBudget?QStringLiteral("disk-budget-deferred"):
        plan.admission==Admission::FreeSpace?QStringLiteral("disk-free-space-deferred"):
        QStringLiteral("cache-inventory-invalid");
    qInfo().noquote()<<"WFS-OPT4.2b.4 reserve"<<"sourceId="<<sourceId<<"jobId="<<jobId
        <<"decision="<<decision<<"diskBudgetBytes="<<diskBudget
        <<"totalBytes="<<qint64(plan.total)<<"protectedBytes="<<qint64(plan.protectedBytes)
        <<"reserveBytes="<<reserveBytes<<"freeBytes="<<storage.bytesAvailable()
        <<"reclaimBytes="<<qint64(plan.reclaimBytes)<<"victims="<<qulonglong(plan.victims.size())
        <<"protectedSources="<<qulonglong(protectedKeys.size());
    if(plan.admission!=Admission::Granted)return decision;
    // The complete feasible plan precedes any published-pack deletion.
    // A foreground cancel stops further deletions. The worker holds the
    // cache lock and uses the desired-identity snapshot taken at launch.
    for(const auto i:plan.victims){
        if(cancel->load())return QStringLiteral("cancelled");
        const auto &entry=files.at(i);
        if(entry.protectedSource || protectedKeys.count(entry.id))
            return QStringLiteral("cache-inventory-invalid");
        qint64 currentBytes=0;
        if(QFileInfo(entry.path).isSymLink() || !ownedPackBytes(entry.path,currentBytes) ||
           currentBytes!=entry.bytes)return QStringLiteral("cache-inventory-changed");
        if(cancel->load())return QStringLiteral("cancelled");
        if(!QDir(entry.path).removeRecursively())return QStringLiteral("cache-eviction-failed");
        qInfo().noquote()<<"WFS-OPT4.2b.4 evicted"<<"sourceId="<<entry.id.left(8)
            <<"requestSourceId="<<sourceId<<"jobId="<<jobId<<"bytes="<<entry.bytes
            <<"reason= outside-desired-queue";
    }
    const QStorageInfo after(root.absolutePath());
    if(!after.isValid() || !after.isReady() || after.bytesAvailable()<reserveBytes+freeMargin)
        return QStringLiteral("disk-free-space-deferred");
    if(cancel->load())return QStringLiteral("cancelled");
    return {};
}
} // namespace

TimelineProxyStore::Result TimelineProxyStore::prepare(Source source,
        const std::shared_ptr<std::atomic_bool> &cancel,quint64 jobId,
        qint64 diskBudget,const std::set<QString> &protectedKeys)
{
    Result result;result.source=source;
    QElapsedTimer timer;timer.start();
    const auto fail=[&](const QString &reason){result.reason=reason;result.elapsedMs=timer.elapsed();return result;};
    if(cancel->load())return fail("cancelled");
    if(!QFileInfo(localPath(source)).isFile())return fail("source-missing");
    if(!sameFile(source))return fail("source-changed");
    const auto cache=QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    if(cache.isEmpty())return fail("cache-location");
    const QString rootPath=QDir(cache).filePath("wfs-indexed-proxy-v1");
    if(!QDir().mkpath(rootPath))return fail("cache-directory");
    const QDir root(rootPath);
    QLockFile lock(root.filePath("build.lock"));lock.setStaleLockTime(0);
    if(!lock.tryLock(0))return fail("cache-busy");
    const QString final=root.filePath("wfs-p1-"+key(source));
    if(QFileInfo(final).isSymLink())return fail("cache-link");
    if(auto index=loadIndex(final,result.bytes);index && sameFile(source) && !cancel->load()){
        result.index=std::move(index);result.pack=QDir(final).filePath("frames.mjpg");
        QFile touch(QDir(final).filePath("index.bin"));
        if(touch.open(QIODevice::ReadWrite))touch.setFileTime(QDateTime::currentDateTime(),QFileDevice::FileModificationTime);
        result.reused=true;result.elapsedMs=timer.elapsed();return result;
    }
    if(cancel->load())return fail("cancelled");
    if(!sameFile(source))return fail("source-changed");
    // An unreadable existing pack might be temporarily locked, not corrupt.
    // Do not destroy it as a side effect of preparing a new proxy.
    if(QFileInfo(final).exists())return fail("cache-invalid");
    const auto ffmpeg=executable("ffmpeg"),ffprobe=executable("ffprobe");
    if(ffmpeg.isEmpty() || ffprobe.isEmpty())return fail("ffmpeg-unavailable");
    QByteArray metadata;
    const QString path=localPath(source);
    RunReport probeReport;
    if(!run(ffprobe,{"-v","error","-show_streams","-show_format","-of","json",path},30000,cancel,
        [&](const QByteArray &out,const QByteArray &){if(out.size()>262144-metadata.size())return false;metadata+=out;return true;},
        QString(),&probeReport)){
        qInfo().noquote()<<"WFS-OPT4.2b probe-failed"<<"sourceId="<<key(source).left(8)
            <<"jobId="<<jobId<<"stop="<<stopReason(probeReport.stop)
            <<"exitCode="<<probeReport.exitCode<<"exitStatus="<<probeReport.exitStatus
            <<"metadataBytes="<<metadata.size()<<"probeMs="<<probeReport.elapsedMs;
        return fail("probe-failed");
    }
    const auto inspection=WfsProxyMetadata::inspect(metadata);
    auto evidence=inspection.evidence;
    evidence.insert("eligible",inspection.eligible());
    evidence.insert("reason",inspection.reason);
    evidence.insert("durationUs",inspection.durationUs);
    evidence.insert("verifySourceSar",inspection.verifySourceSar);
    evidence.insert("rotate180",inspection.rotate180);
    evidence.insert("rotationDegrees",inspection.rotationDegrees);
    evidence.insert("metadataBytes",qint64(metadata.size()));
    evidence.insert("probeMs",probeReport.elapsedMs);
    qInfo().noquote()<<"WFS-OPT4.2b metadata"<<"sourceId="<<key(source).left(8)
        <<"jobId="<<jobId
        <<QString::fromUtf8(QJsonDocument(evidence).toJson(QJsonDocument::Compact));
    if(!inspection.eligible())return fail(inspection.reason);
    const bool checkSourceSar=inspection.verifySourceSar;
    const qint64 duration=inspection.durationUs;
    if(cancel->load())return fail("cancelled");
    if(checkSourceSar)qInfo().noquote()<<"WFS-PROXY sar-unspecified"
        <<"sourceId="<<key(source).left(8)<<"policy=verify-source-frames-assume-square";
    const auto reservation=reserveDisk(root,diskBudget,protectedKeys,cancel,jobId,key(source).left(8));
    if(!reservation.isEmpty())return fail(reservation);
    QTemporaryDir staging(root.filePath("build-XXXXXX"));
    if(!staging.isValid())return fail("staging");
    const QString pack=QDir(staging.path()).filePath("frames.mjpg");
    std::vector<WfsProxy::Stamp> stamps;
    // Keep the cache key/pack/index contract: quarter turns were formerly
    // rejected; existing unrotated and 180-degree packs remain compatible.
    // Apply orientation BEFORE fitting to the existing 640x360 envelope.
    // Source SAR evidence stays before the transform; disable autorotate
    // as before so pixels cannot be rotated twice.
    QString filter=QStringLiteral("scale=w='min(640,iw)':h='min(360,ih)':force_original_aspect_ratio=decrease:force_divisible_by=2:out_color_matrix=bt601:out_range=full,setsar=1,settb=1/1000000,showinfo");
    const auto orientation=QString::fromLatin1(WfsProxyOrientation::filterForRotation(inspection.rotationDegrees));
    if(!orientation.isEmpty())filter.prepend(orientation+QLatin1Char(','));
    if(checkSourceSar)filter.prepend(QStringLiteral("showinfo@wfs_source=checksum=0,"));
    if(inspection.rotate180)qInfo().noquote()<<"WFS-OPT4.2b.2 orientation"
        <<"sourceId="<<key(source).left(8)<<"jobId="<<jobId
        <<"rotation= 180 transform= hflip,vflip autorotate= false";
    if(inspection.rotationDegrees!=0)qInfo().noquote()<<"WFS-OPT5.3-final-p1 orientation"
        <<"sourceId="<<key(source).left(8)<<"jobId="<<jobId
        <<"rotation="<<inspection.rotationDegrees<<"transform="<<orientation<<"autorotate= false";
    const auto sourceId=key(source).left(8);
    QElapsedTimer encodeClock;encodeClock.start();
    int quality=WfsProxyBudget::defaultQuality;
    for(;;){
        if(cancel->load())return fail("cancelled");
        if(!sameFile(source))return fail("source-changed");
        const auto remaining=WfsProxyBudget::remaining(encodeClock.elapsed());
        if(!remaining)return fail("encode-timeout");
        stamps.clear();
        std::size_t sourceFrames=0;
        QString rejectedReason;
        const auto rejectFrame=[&](const char *stage,const QString &reason,
                                    std::string_view line,std::size_t expected){
            rejectedReason=reason;
            std::int64_t n=-1,pts=-1,frameDuration=-1;
            const bool nKnown=WfsProxy::field(line," n:",n);
            const bool ptsKnown=WfsProxy::field(line," pts:",pts);
            const bool durationKnown=WfsProxy::field(line," duration:",frameDuration);
            // Numeric evidence only; no raw FFmpeg paths or media metadata.
            qInfo().noquote()<<"WFS-PROXY frame-rejected"<<"sourceId="<<sourceId
                <<"stage="<<stage<<"reason="<<reason<<"q="<<quality
                <<"expected="<<qulonglong(expected)<<"n="<<(nKnown?qint64(n):-1)
                <<"pts="<<(ptsKnown?qint64(pts):-1)
                <<"duration="<<(durationKnown?qint64(frameDuration):-1)
                <<"progressive="<<(line.find(" i:P ")!=std::string_view::npos)
                <<"square="<<(line.find(" sar:1/1 ")!=std::string_view::npos)
                <<"sarUnspecified="<<(line.find(" sar:0/1 ")!=std::string_view::npos);
            return false;
        };
        Lines showinfo([&](std::string_view line){
            if(checkSourceSar && WfsProxySar::sourceLine(line)){
                if(sourceFrames>=WfsProxy::maxFrames)
                    return rejectFrame("source",QStringLiteral("frame-count-limit"),line,sourceFrames);
                if(!WfsProxySar::sourceFrame(line,sourceFrames))
                    return rejectFrame("source",QStringLiteral("unsupported-source-frame-sar-or-layout"),line,sourceFrames);
                ++sourceFrames;return true;
            }
            if(line.find("Parsed_showinfo_")==std::string_view::npos || line.find(" n:")==std::string_view::npos)return true;
            WfsProxy::Stamp stamp;
            if(stamps.size()>=WfsProxy::maxFrames)
                return rejectFrame("output-us",QStringLiteral("frame-count-limit"),line,stamps.size());
            if(!WfsProxy::stamp(line,stamps.size(),stamp) ||
               (stamps.empty()?stamp.start!=0:stamp.start<=stamps.back().start))
                return rejectFrame("output-us",QStringLiteral("unsupported-output-frame-pts-or-layout"),line,stamps.size());
            stamps.push_back(stamp);return true;
        });
        // OPT-4.2b.3: keep the encoder on the filter/index microsecond
        // time base. A coarser default (1/framerate) can collapse distinct
        // VFR timestamps into the same MJPEG PTS. Do not drop/retime frames.
        qInfo().noquote()<<"WFS-OPT4.2b.3 timestamp"<<"sourceId="<<sourceId
            <<"jobId="<<jobId<<"q="<<quality<<"encoderTimeBase=1:1000000";
        qInfo().noquote()<<"WFS-PROXY encode-start"<<"sourceId="<<sourceId
            <<"q="<<quality<<"limitBytes="<<qint64(WfsProxy::sourceBytes)
            <<"remainingMs="<<qint64(remaining);
        RunReport report;
        const bool encoded=run(ffmpeg,{"-hide_banner","-nostdin","-nostats","-y","-loglevel","info","-xerror",
             "-threads","1","-filter_threads","1","-copyts","-noautorotate","-i",path,
             "-map",QStringLiteral("0:%1").arg(inspection.streamIndex),"-an","-sn","-dn","-vf",filter,"-fps_mode","passthrough",
             "-enc_time_base:v","1:1000000",
             "-c:v","mjpeg","-threads","1","-q:v",QString::number(quality),"-pix_fmt","yuvj420p",
             "-fs",QString::number(qint64(WfsProxy::sourceBytes+1)),"-f","mjpeg",pack},
             int(remaining),cancel,[&](const QByteArray &,const QByteArray &err){return showinfo.feed(err);},
             pack,&report);
        if(encoded && !showinfo.finish())report.stop=Stop::OutputRejected;
        if(report.stop==Stop::Complete &&
           !WfsProxySar::complete(checkSourceSar,sourceFrames,stamps.size())){
            report.stop=Stop::OutputRejected;
            rejectedReason=checkSourceSar?QStringLiteral("source-frame-sar-evidence-incomplete"):
                                           QStringLiteral("empty-frame-output");
        }
        const auto reason=report.stop==Stop::OutputRejected && !rejectedReason.isEmpty()?
            rejectedReason:stopReason(report.stop);
        qInfo().noquote()<<"WFS-PROXY encode-result"<<"sourceId="<<sourceId
            <<"q="<<quality<<"reason="<<reason<<"packBytes="<<report.bytes
            <<"limitBytes="<<qint64(WfsProxy::sourceBytes)
            <<"sourceFrames="<<qulonglong(sourceFrames)<<"outputFrames="<<qulonglong(stamps.size())
            <<"lastEndUs="<<(stamps.empty()?qint64(-1):qint64(stamps.back().start+stamps.back().duration))
            <<"sourceDurationUs="<<duration<<"exitCode="<<report.exitCode
            <<"exitStatus="<<report.exitStatus<<"ageMs="<<report.elapsedMs;
        if(report.stop==Stop::Complete){
            if(checkSourceSar)qInfo().noquote()<<"WFS-PROXY sar-verified"
                <<"sourceId="<<sourceId<<"frames="<<qulonglong(sourceFrames)
                <<"policy=unspecified-or-square-progressive";
            break;
        }
        if(report.stop!=Stop::SizeLimit)return fail(reason);
        if(cancel->load())return fail("cancelled");
        if(!sameFile(source))return fail("source-changed");
        if(!WfsProxyBudget::remaining(encodeClock.elapsed()))return fail("encode-timeout");
        const auto next=WfsProxyBudget::nextQuality(quality,report.stop,encodeClock.elapsed(),true,false);
        if(!next)return fail("source-budget");
        // One staged pack at a time. The failed partial pack is never
        // indexed or published, even when FFmpeg returned exit code zero.
        if(QFileInfo(pack).exists() && !QFile::remove(pack))return fail("staging-cleanup-failed");
        qInfo().noquote()<<"WFS-PROXY quality-retry"<<"sourceId="<<sourceId
            <<"fromQ="<<quality<<"toQ="<<next<<"reason=source-budget"
            <<"packBytes="<<report.bytes<<"limitBytes="<<qint64(WfsProxy::sourceBytes);
        quality=next;
    }
    const qint64 bytes=QFileInfo(pack).size();
    if(bytes<4)return fail("empty-proxy-pack");
    if(bytes>WfsProxy::sourceBytes)return fail("source-budget");
    std::vector<WfsProxy::Packet> packets;
    Lines packetLines([&](std::string_view line){
        if(line.empty())return true;
        WfsProxy::Packet packet;
        if(packets.size()>=WfsProxy::maxFrames || !WfsProxy::packet(line,packet))return false;
        packets.push_back(packet);return true;
    });
    if(!run(ffprobe,{"-v","error","-f","mjpeg","-show_packets","-show_entries","packet=pos,size",
                   "-of","csv=p=0",pack},120000,cancel,
        [&](const QByteArray &out,const QByteArray &){return packetLines.feed(out);}) || !packetLines.finish())
        return fail("packet-index-failed");
    std::vector<Entry> entries;
    if(!WfsProxy::buildIndex(stamps,packets,bytes,duration,entries)){
        qInfo().noquote()<<"WFS-PROXY index-rejected"<<"sourceId="<<sourceId
            <<"q="<<quality<<"outputFrames="<<qulonglong(stamps.size())
            <<"packets="<<qulonglong(packets.size())<<"packBytes="<<bytes
            <<"lastEndUs="<<(stamps.empty()?qint64(-1):qint64(stamps.back().start+stamps.back().duration))
            <<"sourceDurationUs="<<duration;
        return fail("invalid-frame-index");
    }
    if(!validatePack(pack,entries,cancel))
        return fail(cancel->load()?QStringLiteral("cancelled"):QStringLiteral("invalid-jpeg-pack"));
    if(!sameFile(source) || cancel->load())return fail("source-changed-or-cancelled");
    if(!saveIndex(QDir(staging.path()).filePath("index.bin"),entries,bytes) ||
       !QDir().rename(staging.path(),final))return fail("publish-failed");
    staging.setAutoRemove(false);
    // Publish only a complete directory. Re-open exactly what future runs
    // will read, not a partial temporary file.
    result.index=loadIndex(final,result.bytes);
    if(!result.index)return fail("published-index-invalid");
    result.pack=QDir(final).filePath("frames.mjpg");
    qInfo().noquote()<<"WFS-PROXY encode-verified"<<"sourceId="<<sourceId
        <<"q="<<quality<<"frames="<<qulonglong(result.index->size())
        <<"bytes="<<result.bytes<<"encodeAgeMs="<<encodeClock.elapsed();
    result.elapsedMs=timer.elapsed();return result;
}

TimelineProxyStore::TimelineProxyStore():
    diskBudgetBytes_(qEnvironmentVariable("WFS_PROXY_DISK_GIB")==QStringLiteral("4")?
                     WfsProxyBudget::expandedDiskBytes:WfsProxy::diskBytes)
{
    qInfo().noquote()<<"WFS-OPT4.2b.4 cache-config"<<"diskBudgetBytes="<<diskBudgetBytes_
        <<"sourceLimitBytes="<<qint64(WfsProxy::sourceBytes)<<"reserveBytes="<<reserveBytes;
    qInfo().noquote()<<"WFS-OPT4.4d.1 proxy-config"<<"indexBudgetBytes="<<qulonglong(indices_.budget())
        <<"catalog= all-project-video-sources";
}
TimelineProxyStore::~TimelineProxyStore(){
    cancelWork("shutdown");
    if(jobActive_)work_.waitForFinished();
}
void TimelineProxyStore::cancelWork(const char *reason){
    if(jobActive_ && cancel_ && !cancel_->exchange(true)){
        const auto id=key(working_);
        attempted_.erase(id);
        cancellationReason_=QString::fromLatin1(reason);
        // Only actual foreground interruptions of a still-wanted source
        // increase the restart delay. Account at first cancel request,
        // not harvest: a later New/Open may clear this state safely.
        const bool lifecycle=cancellationReason_==QStringLiteral("project-reset") ||
            cancellationReason_==QStringLiteral("shutdown") ||
            cancellationReason_==QStringLiteral("source-left-queue") ||
            cancellationReason_==QStringLiteral("queue-membership-changed");
        if(!lifecycle && std::find(desired_.begin(),desired_.end(),working_)!=desired_.end())
            interruptions_[id]=WfsProxyJobs::nextInterruptions(interruptions(id));
        cancelRequestAgeMs_=jobClock_.isValid()?jobClock_.elapsed():-1;
        qInfo().noquote()<<"WFS-PROXY cancel-request"<<"sourceId="<<key(working_).left(8)
            <<"jobId="<<jobId_<<"reason="<<cancellationReason_
            <<"jobAgeMs="<<cancelRequestAgeMs_
            <<"interruptions="<<interruptions(id)
            <<"retryIdleMs="<<WfsProxyJobs::retryIdleMs(interruptions(id));
    }
}
QString TimelineProxyStore::sourceId(const Source &source)
{
    return source.valid()?key(source).left(8):QStringLiteral("invalid");
}
void TimelineProxyStore::reset(const char *reason){
    cancelWork(reason);desired_.clear();desiredKeys_.clear();ready_.clear();indices_.clear();
    attempted_.clear();failed_.clear();interruptions_.clear();diskChecked_.clear();validateAfter_.clear();
    indexReloads_=diskAdoptions_=diskChecks_=lookupHits_=lookupMisses_=0;
}
void TimelineProxyStore::setSources(const std::vector<Source> &sources){
    auto previousKeys=std::move(desiredKeys_);
    desiredKeys_.clear();desired_.clear();
    std::set<std::string> paths;
    for(const auto &s:sources){
        if(!s.valid()||!paths.insert(s.path).second)continue;
        if(desiredKeys_.insert(key(s)).second)desired_.push_back(s);
    }
    for(auto it=ready_.begin();it!=ready_.end();){
        if(desiredKeys_.count(it->first)){++it;continue;}
        indices_.erase(it->first);it=ready_.erase(it);
    }
    if(jobActive_&&!desiredKeys_.count(key(working_)))cancelWork("source-left-queue");
    if(jobActive_&&desiredKeys_!=previousKeys)cancelWork("queue-membership-changed");
    for(auto it=attempted_.begin();it!=attempted_.end();)
        if(!desiredKeys_.count(*it))it=attempted_.erase(it);else ++it;
    for(auto it=failed_.begin();it!=failed_.end();)
        if(!desiredKeys_.count(it->first))it=failed_.erase(it);else ++it;
    for(auto it=interruptions_.begin();it!=interruptions_.end();)
        if(!desiredKeys_.count(it->first))it=interruptions_.erase(it);else ++it;
    for(auto it=diskChecked_.begin();it!=diskChecked_.end();)
        if(!desiredKeys_.count(*it))it=diskChecked_.erase(it);else ++it;
    if(desiredKeys_!=previousKeys)
        qInfo().noquote()<<"WFS-OPT4.4d.1 proxy-coverage"<<"desired="<<qulonglong(desired_.size())
            <<"diskReady="<<qulonglong(ready_.size())<<"residentIndexes="<<qulonglong(indices_.size())
            <<"residentIndexBytes="<<qulonglong(indices_.bytes());
}
void TimelineProxyStore::prioritize(const Source &source){
    if(!source.valid()||(!desired_.empty()&&desired_.front()==source))return;
    const auto found=std::find(desired_.begin(),desired_.end(),source);
    if(found!=desired_.end()){
        // Priority changes never discard another desired source or its
        // failure/ready state, and never cancel a job just for reordering.
        std::rotate(desired_.begin(),found,std::next(found));return;
    }
    auto next=desired_;
    next.erase(std::remove_if(next.begin(),next.end(),[&](const Source &s){return s.path==source.path;}),next.end());
    next.insert(next.begin(),source);setSources(next);
}
QString TimelineProxyStore::residentFailure(const Result &r)
{
    if(!QFileInfo(localPath(r.source)).isFile())return QStringLiteral("source-missing");
    if(!sameFile(r.source))return QStringLiteral("source-changed");
    const qint64 frames=r.index?qint64(r.index->size()):r.frames;
    const QFileInfo pack(r.pack),index(QDir(pack.absolutePath()).filePath("index.bin"));
    if(!pack.exists()||!index.exists())return QStringLiteral("cache-missing");
    if(QFileInfo(pack.absolutePath()).isSymLink()||frames<=0||frames>qint64(WfsProxy::maxFrames)||
       !WfsProxyJobs::residentFiles(true,pack.isFile()&&!pack.isSymLink(),index.isFile()&&!index.isSymLink(),
                                  r.bytes,pack.size(),frames,index.size()))return QStringLiteral("cache-invalid");
    return {};
}
bool TimelineProxyStore::publishReady(Result result)
{
    if(!result.index||!residentFailure(result).isEmpty())return false;
    const auto id=key(result.source);
    result.frames=qint64(result.index->size());
    if(!indices_.insert(id,std::move(result.index)))return false;
    failed_.erase(id);interruptions_.erase(id);attempted_.insert(id);
    diskChecked_.insert(id);ready_[id]=std::move(result);return true;
}
void TimelineProxyStore::invalidateReady(const QString &id,const QString &reason)
{
    // Do not auto-rebuild in a loop after deletion or corruption.
    failed_[id]=reason;indices_.erase(id);ready_.erase(id);
    qInfo().noquote()<<"WFS-PROXY invalidated"<<"sourceId="<<id.left(8)<<"reason="<<reason;
}
bool TimelineProxyStore::discoverExisting(const Source &source,const QString &id,QString &reason)
{
    // No FFmpeg, directory walk, build lock or future wait on the GUI.
    // One bounded full-index validation per source until normal background
    // preparation publishes a result or the project membership changes.
    if(!diskChecked_.insert(id).second)return false;
    ++diskChecks_;
    const auto cache=QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    if(cache.isEmpty())return false;
    const QString dir=QDir(QDir(cache).filePath("wfs-indexed-proxy-v1")).filePath("wfs-p1-"+id);
    if(!QFileInfo(dir).exists())return false;
    QElapsedTimer elapsed;elapsed.start();
    Result result;result.source=source;result.reused=true;
    result.pack=QDir(dir).filePath("frames.mjpg");
    result.index=loadIndex(dir,result.bytes);
    if(!result.index||!publishReady(std::move(result))){
        reason=QStringLiteral("disk-index-unverified");return false;
    }
    ++diskAdoptions_;
    qInfo().noquote()<<"WFS-OPT4.4d.1 disk-adopt"<<"sourceId="<<id.left(8)
        <<"loadMs="<<elapsed.elapsed()<<"frames="<<ready_.at(id).frames
        <<"residentIndexBytes="<<qulonglong(indices_.bytes());
    return true;
}
void TimelineProxyStore::refreshReady()
{
    // Bounded periodic scan for external deletion/change. Every actual
    // lookup additionally validates that source and pack before using it.
    const auto count=std::min<std::size_t>(16,ready_.size());
    for(std::size_t i=0;i<count&&!ready_.empty();++i){
        auto it=ready_.upper_bound(validateAfter_);
        if(it==ready_.end())it=ready_.begin();
        validateAfter_=it->first;
        const auto reason=residentFailure(it->second);
        if(!reason.isEmpty())invalidateReady(validateAfter_,reason);
    }
}
unsigned TimelineProxyStore::interruptions(const QString &id) const
{
    const auto it=interruptions_.find(id);
    return it==interruptions_.end()?0:it->second;
}
bool TimelineProxyStore::waitingForRetry(qint64 idleMs) const
{
    if(jobActive_||!hasPendingWork()||idleMs<WfsProxyJobs::idleDelayMs)return false;
    for(const auto &source:desired_){
        const auto id=key(source);
        if(!attempted_.count(id) && !failed_.count(id) &&
           !WfsProxyJobs::mayRetry(true,idleMs,interruptions(id)))return true;
    }
    return false;
}
QString TimelineProxyStore::poll(bool allowStart,qint64 idleMs){
    if(jobActive_){
        if(!work_.isFinished())return {};
        jobActive_=false;
        Result result;
        try{result=work_.result();}
        catch(...){result.source=working_;result.reason="worker-exception";}
        // Do not retain a second future-owned index after harvest.
        work_=QFuture<Result>();
        const bool cancelled=cancel_ && cancel_->load();
        const auto resultId=key(result.source);
        const bool wanted=desiredKeys_.count(resultId)!=0;
        const auto jobAgeMs=jobClock_.isValid()?jobClock_.elapsed():-1;
        jobClock_.invalidate();
        cancel_.reset();
        if(cancelled)qInfo().noquote()<<"WFS-PROXY cancelled"<<"sourceId="<<key(working_).left(8)
            <<"jobId="<<jobId_<<"reason="<<cancellationReason_
            <<"jobAgeMs="<<jobAgeMs<<"cancelToHarvestMs="
            <<(cancelRequestAgeMs_>=0 && jobAgeMs>=cancelRequestAgeMs_?
                jobAgeMs-cancelRequestAgeMs_:-1)
            <<"retryable="<<wanted<<"workerReason="<<result.reason;
        // A foreground lookup may have already adopted a fully published
        // pack; a duplicate worker result/failure must not overwrite it.
        if(WfsProxyJobs::mayPublish(cancelled,wanted)&&!ready_.count(resultId)){
            interruptions_.erase(key(result.source));
            // Recheck external file changes; own reservation excludes
            // all desired packs in the job's protection snapshot.
            refreshReady();
            if(result.index){
                const auto reason=residentFailure(result);
                if(!reason.isEmpty()){result.index.reset();result.reason=reason;}
            }
            if(result.index){
                const auto frames=result.index->size();
                const auto bytes=result.bytes,buildMs=result.elapsedMs;
                const bool reused=result.reused;
                if(publishReady(std::move(result))){
                    qInfo().noquote()<<"WFS-PROXY ready"<<"sourceId="<<resultId.left(8)
                        <<"jobId="<<jobId_<<"reused="<<reused
                        <<"frames="<<qulonglong(frames)<<"bytes="<<bytes<<"buildMs="<<buildMs;
                    return QStringLiteral("Preview proxy ready");
                }
                result.reason=QStringLiteral("catalog-admission-failed");result.elapsedMs=buildMs;
            }
            failed_[resultId]=result.reason;
            const bool deferred=result.reason==QStringLiteral("disk-budget-deferred") ||
                result.reason==QStringLiteral("disk-free-space-deferred");
            qInfo().noquote()<<(deferred?"WFS-PROXY deferred":"WFS-PROXY unavailable")
                <<"sourceId="<<resultId.left(8)
                <<"jobId="<<jobId_<<"reason="<<result.reason<<"ageMs="<<result.elapsedMs;
            return deferred?QStringLiteral("Preview proxy deferred; using original media"):
                QStringLiteral("Preview proxy unavailable; using original media");
        }
    }
    if(!allowStart||!hasPendingWork())return {};
    for(const auto &source:desired_){
        const auto id=key(source);
        const auto count=interruptions(id);
        if(ready_.count(id)||attempted_.count(id)||failed_.count(id)||
           !WfsProxyJobs::mayRetry(allowStart,idleMs,count))continue;
        attempted_.insert(id);working_=source;
        cancel_=std::make_shared<std::atomic_bool>(false);
        const auto cancel=cancel_;
        const auto jobId=++jobId_;
        cancellationReason_.clear();cancelRequestAgeMs_=-1;jobClock_.start();
        qInfo().noquote()<<"WFS-PROXY prepare"<<"sourceId="<<id.left(8)
            <<"jobId="<<jobId<<"interruptions="<<count
            <<"requiredIdleMs="<<WfsProxyJobs::retryIdleMs(count)<<"idleMs="<<idleMs;
        const auto protectedKeys=desiredKeys_;
        const auto budget=diskBudgetBytes_;
        work_=QtConcurrent::run([source,cancel,jobId,budget,protectedKeys]{
            return prepare(source,cancel,jobId,budget,protectedKeys);
        });
        jobActive_=true;
        return QStringLiteral("Preparing Preview proxy (background)");
    }
    return {};
}
QString TimelineProxyStore::status(const Source &source) const
{
    using WfsProxyJobs::State;
    const auto id=key(source);
    const auto failure=failed_.find(id);
    const auto s=WfsProxyJobs::state(source.valid(),desiredKeys_.count(id)!=0,ready_.count(id)!=0,
        jobActive_ && working_==source,cancel_ && cancel_->load(),failure!=failed_.end());
    switch(s){
    case State::Missing:return QStringLiteral("Source missing or invalid");
    case State::OutsideQueue:return QStringLiteral("Not queued");
    case State::Ready:return QStringLiteral("Ready");
    case State::Preparing:return QStringLiteral("Preparing");
    case State::Cancelling:return QStringLiteral("Cancelling; queued again");
    case State::Unavailable:
        if(failure->second==QStringLiteral("disk-budget-deferred") ||
           failure->second==QStringLiteral("disk-free-space-deferred"))
            return QStringLiteral("Deferred: ")+failure->second;
        return QStringLiteral("Unavailable: ")+failure->second;
    case State::Queued:{
        const auto count=interruptions(key(source));
        return count?QStringLiteral("Queued (retry after %1 ms idle)").arg(qint64(WfsProxyJobs::retryIdleMs(count))):
            QStringLiteral("Queued");
    }
    }
    return QStringLiteral("Queued");
}
QString TimelineProxyStore::summary() const
{
    if(desired_.empty())return QStringLiteral("Proxy: no queued video");
    const int ready=int(ready_.size());
    int deferred=0;
    for(const auto &f:failed_)if(f.second==QStringLiteral("disk-budget-deferred")||
        f.second==QStringLiteral("disk-free-space-deferred"))++deferred;
    const int failed=int(failed_.size())-deferred;
    const auto workingId=key(working_);
    const int working=jobActive_&&cancel_&&!cancel_->load()&&desiredKeys_.count(workingId)&&
        !ready_.count(workingId)&&!failed_.count(workingId)?1:0;
    return QStringLiteral("Proxy (%1 GiB): %2 ready / %3 preparing / %4 queued / %5 deferred / %6 unavailable")
        .arg(diskBudgetBytes_/(1024LL*1024*1024)).arg(ready).arg(working)
        .arg(int(desired_.size())-ready-working-failed-deferred).arg(deferred).arg(failed);
}
bool TimelineProxyStore::find(const Source &source,qint64 targetMs,Hit &hit){
    hit={};
    const auto miss=[&](const QString &reason){hit.reason=reason;++lookupMisses_;return false;};
    if(!source.valid())return miss(QStringLiteral("invalid-source"));
    const auto id=key(source);
    if(!desiredKeys_.count(id))return miss(QStringLiteral("outside-project-queue"));
    auto it=ready_.find(id);
    QString mode=QStringLiteral("resident-index");
    if(it==ready_.end()){
        const auto failure=failed_.find(id);
        if(failure!=failed_.end())return miss(failure->second);
        if(!sameFile(source))return miss(QStringLiteral("source-changed-or-missing"));
        QString reason;
        if(!discoverExisting(source,id,reason)){
            if(!reason.isEmpty())return miss(reason);
            if(jobActive_&&working_==source)
                return miss(cancel_&&cancel_->load()?QStringLiteral("cancelling"):QStringLiteral("preparing"));
            return miss(QStringLiteral("not-prepared"));
        }
        it=ready_.find(id);mode=QStringLiteral("disk-adopt");
    }
    const auto invalid=residentFailure(it->second);
    if(!invalid.isEmpty()){invalidateReady(id,invalid);return miss(invalid);}
    auto index=indices_.find(id);
    if(!index){
        QElapsedTimer elapsed;elapsed.start();qint64 bytes=0;
        index=loadIndex(QFileInfo(it->second.pack).absolutePath(),bytes);
        if(!index||bytes!=it->second.bytes||qint64(index->size())!=it->second.frames||
           !sameFile(source)||!indices_.insert(id,index)){
            invalidateReady(id,QStringLiteral("index-reload-failed"));
            return miss(QStringLiteral("index-reload-failed"));
        }
        ++indexReloads_;mode=QStringLiteral("index-reload");
        qInfo().noquote()<<"WFS-OPT4.4d.1 index-reload"<<"sourceId="<<id.left(8)
            <<"loadMs="<<elapsed.elapsed()<<"frames="<<it->second.frames
            <<"residentIndexBytes="<<qulonglong(indices_.bytes());
    }
    const auto *entry=WfsProxy::at(*index,targetMs);
    if(!entry)return miss(QStringLiteral("target-outside-index"));
    QFile f(it->second.pack);
    if(f.open(QIODevice::ReadOnly)&&f.size()==it->second.bytes&&f.seek(entry->offset)){
        const auto data=f.read(entry->bytes);
        if(data.size()==entry->bytes&&jpegMarkers(data)){
            QBuffer buffer;buffer.setData(data);buffer.open(QIODevice::ReadOnly);
            QImageReader reader(&buffer,"jpeg");
            const auto size=reader.size();
            if(size.isValid()&&size.width()>0&&size.height()>0&&
               size.width()<=WfsProxy::width&&size.height()<=WfsProxy::height){
                auto image=reader.read();
                if(!image.isNull()&&image.size()==size&&sameFile(source)){
                    hit={std::move(image),qint64(entry->start),qint64(entry->end),mode};
                    ++lookupHits_;return true;
                }
            }
        }
    }
    qInfo().noquote()<<"WFS-PROXY read-failed"<<"sourceId="<<id.left(8);
    invalidateReady(id,QStringLiteral("cache-read-failed"));
    return miss(QStringLiteral("cache-read-failed"));
}
