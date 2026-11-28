#include "timelineaudio.h"
#include <QAudioFormat>
#include <QAudioDevice>
#include <QMediaDevices>
#include <QFileInfo>
#include <QIODevice>
#include <QtEndian>
#include <complex>
#include <cmath>
#include <algorithm>
namespace {
using namespace WfsAudioRules;
constexpr qint64 PerSourceLimit=512LL*1024*1024, CacheLimit=2LL*1024*1024*1024;
constexpr int ChunkFrames=960, FftSize=2048;
constexpr float Pi=3.14159265358979323846f;
QString pathText(const std::string &s){return QString::fromUtf8(s.data(),int(s.size()));}
}
using namespace WfsAudioRules;
TimelineAudio::TimelineAudio(QObject *parent):QObject(parent)
{
    decoder_.setProcessChannelMode(QProcess::SeparateChannels);
    decodeTimeout_.setSingleShot(true);decodeTimeout_.setInterval(600000);
    connect(&decodeTimeout_,&QTimer::timeout,this,[this]{decodeFailed_=true;decoder_.kill();});
    connect(&decoder_,&QProcess::readyReadStandardOutput,this,[this]{drain();});
    connect(&decoder_,&QProcess::readyReadStandardError,this,[this]{decoder_.readAllStandardError();});
    connect(&decoder_,qOverload<int,QProcess::ExitStatus>(&QProcess::finished),this,
        [this](int code,QProcess::ExitStatus status){finish(code==0 && status==QProcess::NormalExit);});
    connect(&decoder_,&QProcess::errorOccurred,this,[this](QProcess::ProcessError error){
        if(error==QProcess::FailedToStart)finish(false);
    });
}
TimelineAudio::~TimelineAudio(){reset();}
void TimelineAudio::reset()
{
    suspend();resetting_=true;decodeTimeout_.stop();queue_.clear();importPath_.clear();
    if(decoder_.state()!=QProcess::NotRunning){decoder_.kill();decoder_.waitForFinished(1000);}
    decoder_.readAllStandardOutput();decoder_.readAllStandardError();
    decoding_.clear();remainder_.clear();
    for(auto &pair:cache_){pair.second->pcm.close();QFile::remove(pair.second->filename);}
    cache_.clear();regions_.clear();totalBytes_=0;deviceFailed_=false;resetting_=false;
}
void TimelineAudio::setTimeline(const WfsProject::Timeline &timeline,bool preview)
{
    auto next=preview?WfsAudioRules::build(timeline,WfsVideoPlan::build(timeline)):std::vector<Region>{};
    if(next!=regions_){suspend();regions_=std::move(next);}
    for(const auto &track:timeline.tracks){
        const auto kind=WfsProject::effectiveTrackKind(track);
        if(kind!="Audio" && !(preview && kind=="Video"))continue;
        for(const auto &clip:track.clips){
            const QString path=pathText(clip.path);
            if(path.isEmpty())continue;
            auto it=cache_.find(path);
            if(it!=cache_.end() && it->second->ready)emit waveformReady(path,it->second->peaks);
            else request(path);
        }
    }
}
void TimelineAudio::importFile(const QString &path)
{
    if(importPending())return;
    importPath_=path;
    auto it=cache_.find(path);
    if(it!=cache_.end()){
        if(it->second->ready){completeImport(path,*it->second);return;}
        if(it->second->failed)cache_.erase(it);
    }
    request(path);
}
void TimelineAudio::request(const QString &path)
{
    if(path.isEmpty() || cache_.count(path))return;
    cache_[path]=std::make_unique<Cache>();
    queue_.append(path);startNext();
}
void TimelineAudio::startNext()
{
    if(resetting_ || !decoding_.isEmpty() || decoder_.state()!=QProcess::NotRunning || queue_.isEmpty())return;
    decoding_=queue_.takeFirst();
    auto &entry=*cache_.at(decoding_);
    entry.filename=directory_.filePath(QString("pcm-%1.raw").arg(++serial_));
    entry.pcm.setFileName(entry.filename);
    decodeFailed_=false;remainder_.clear();
    const QString ffmpeg=QStringLiteral("C:/ffmpeg/bin/ffmpeg.exe");
    if(!directory_.isValid() || !QFileInfo(ffmpeg).isFile() || !QFileInfo(decoding_).isFile() ||
        !entry.pcm.open(QIODevice::WriteOnly)){finish(false);return;}
    emit notice(tr("Preparing audio cache: %1").arg(QFileInfo(decoding_).fileName()));
    decoder_.setProgram(ffmpeg);
    decoder_.setArguments({"-hide_banner","-loglevel","error","-nostdin","-i",decoding_,
        "-map","0:a:0","-vn","-ac","2","-ar","48000","-f","s16le","-acodec","pcm_s16le","pipe:1"});
    decodeTimeout_.start();decoder_.start();
}
void TimelineAudio::drain()
{
    QByteArray data=decoder_.readAllStandardOutput();
    if(resetting_ || decoding_.isEmpty() || decodeFailed_)return;
    auto &entry=*cache_.at(decoding_);
    data.prepend(remainder_);
    const qsizetype aligned=data.size()-data.size()%BytesPerFrame;
    remainder_=data.mid(aligned);data.truncate(aligned);
    if(entry.bytes+aligned>PerSourceLimit || totalBytes_+aligned>CacheLimit ||
        entry.pcm.write(data)!=aligned){decodeFailed_=true;decoder_.kill();return;}
    entry.bytes+=aligned;totalBytes_+=aligned;
    const auto *raw=reinterpret_cast<const uchar*>(data.constData());
    for(qsizetype i=0;i<aligned;i+=BytesPerFrame){
        const float l=float(qFromLittleEndian<qint16>(raw+i))/32768.0f;
        const float r=float(qFromLittleEndian<qint16>(raw+i+2))/32768.0f;
        entry.peak=std::max(entry.peak,std::max(std::abs(l),std::abs(r)));
        if(++entry.frames%(SampleRate/10)==0){entry.peaks.append(entry.peak);entry.peak=0;}
    }
}
void TimelineAudio::finish(bool success)
{
    if(resetting_ || decoding_.isEmpty())return;
    drain();decodeTimeout_.stop();
    const QString path=decoding_;decoding_.clear();
    auto &entry=*cache_.at(path);
    entry.pcm.close();
    if(success && !decodeFailed_ && entry.frames>0 && entry.pcm.open(QIODevice::ReadOnly)){
        if(entry.frames%(SampleRate/10)!=0)entry.peaks.append(entry.peak);
        entry.ready=true;
        emit waveformReady(path,entry.peaks);
        emit notice(tr("Audio cache ready: %1").arg(QFileInfo(path).fileName()));
        if(importPath_==path)completeImport(path,entry);
    }else{
        totalBytes_-=entry.bytes;entry.bytes=0;entry.failed=true;entry.peaks.clear();
        QFile::remove(entry.filename);
        const QString reason=tr("No readable audio, FFmpeg unavailable, or PCM cache limit exceeded: %1").arg(QFileInfo(path).fileName());
        if(importPath_==path){importPath_.clear();emit importFailed(reason);}
        else emit notice(reason);
    }
    QTimer::singleShot(0,this,[this]{startNext();});
}
void TimelineAudio::completeImport(const QString &path,Cache &entry)
{
    importPath_.clear();
    const qint64 duration=(entry.frames+FramesPerMs-1)/FramesPerMs;
    if(duration<=0 || duration>WfsProject::MaxTime){emit importFailed(tr("Audio duration is outside Timeline limits."));return;}
    emit imported(path,duration);
}
QByteArray TimelineAudio::mix(qint64 startFrame,int frames)
{
    std::vector<float> sum(std::size_t(frames)*Channels,0.0f);
    for(const auto &r:regions_){
        const qint64 begin=qMax(startFrame,qint64(r.start*FramesPerMs));
        const qint64 end=qMin(startFrame+frames,qint64(r.end*FramesPerMs));
        if(begin>=end)continue;
        const auto it=cache_.find(pathText(r.path));
        if(it==cache_.end() || !it->second->ready)continue;
        auto &entry=*it->second;
        const qint64 source=qint64(r.sourceIn*FramesPerMs)+begin-qint64(r.start*FramesPerMs);
        if(source<0 || source>=entry.frames || !entry.pcm.seek(source*BytesPerFrame))continue;
        const auto raw=entry.pcm.read((end-begin)*BytesPerFrame);
        const auto *data=reinterpret_cast<const uchar*>(raw.constData());
        const qint64 count=raw.size()/BytesPerFrame;
        for(qint64 i=0;i<count;++i){
            const float gain=gainAtFrame(r,begin+i);
            const auto offset=std::size_t(begin-startFrame+i)*Channels;
            sum[offset]+=float(qFromLittleEndian<qint16>(data+i*BytesPerFrame))/32768.0f*gain;
            sum[offset+1]+=float(qFromLittleEndian<qint16>(data+i*BytesPerFrame+2))/32768.0f*gain;
        }
    }
    QByteArray pcm(frames*BytesPerFrame,'\0');
    auto *dest=reinterpret_cast<uchar*>(pcm.data());
    for(std::size_t i=0;i<sum.size();++i)qToLittleEndian<qint16>(toPcm(sum[i]),dest+i*2);
    return pcm;
}
void TimelineAudio::suspend()
{
    if(sink_)sink_->reset();
    output_=nullptr;sink_.reset();pending_.clear();
}
bool TimelineAudio::startSink(qint64 position,float volume)
{
    if(deviceFailed_)return false;
    QAudioFormat format;format.setSampleRate(SampleRate);format.setChannelCount(Channels);
    format.setSampleFormat(QAudioFormat::Int16);
    const auto device=QMediaDevices::defaultAudioOutput();
    if(device.isNull() || !device.isFormatSupported(format)){
        deviceFailed_=true;emit notice(tr("Timeline mixer requires a 48 kHz stereo Int16 audio output."));return false;
    }
    sink_=std::make_unique<QAudioSink>(device,format);
    sink_->setBufferSize(4*ChunkFrames*BytesPerFrame);
    sink_->setVolume(volume);
    output_=sink_->start();
    if(!output_){suspend();deviceFailed_=true;emit notice(tr("Cannot start Timeline audio output."));return false;}
    anchor_=position*FramesPerMs;cursor_=anchor_;
    return true;
}
void TimelineAudio::sync(qint64 position,bool playing,float volume)
{
    if(!playing || regions_.empty()){if(sink_)suspend();return;}
    if(!sink_ && !startSink(position,volume))return;
    if(sink_->error()!=QAudio::NoError && sink_->error()!=QAudio::UnderrunError){
        suspend();deviceFailed_=true;emit notice(tr("Timeline audio output failed."));return;
    }
    sink_->setVolume(volume);
    const qint64 target=position*FramesPerMs;
    const qint64 audible=anchor_+sink_->processedUSecs()*SampleRate/1000000;
    if(qAbs(audible-target)>FramesPerMs*180){
        suspend();if(!startSink(position,volume))return;
    }
    for(int attempt=0;attempt<4;++attempt){
        if(pending_.isEmpty()){
            if(cursor_>=target+FramesPerMs*80 || sink_->bytesFree()<ChunkFrames*BytesPerFrame)break;
            pending_=mix(cursor_,ChunkFrames);cursor_+=ChunkFrames;
        }
        const qint64 count=output_->write(pending_);
        if(count<0){suspend();return;}
        if(count==0)break;
        pending_.remove(0,qsizetype(count));
        if(!pending_.isEmpty())break;
    }
}
QVector<float> TimelineAudio::spectrum(qint64 position)
{
    const auto pcm=mix(position*FramesPerMs,FftSize);
    const auto *data=reinterpret_cast<const uchar*>(pcm.constData());
    std::vector<std::complex<float>> v(FftSize);
    for(int i=0;i<FftSize;++i){
        const float mono=(float(qFromLittleEndian<qint16>(data+i*4))+
            float(qFromLittleEndian<qint16>(data+i*4+2)))/65536.0f;
        v[i]=mono*(0.5f-0.5f*std::cos(2*Pi*i/(FftSize-1)));
    }
    for(int i=1,j=0;i<FftSize;++i){
        int bit=FftSize>>1;while(j&bit){j^=bit;bit>>=1;}j^=bit;
        if(i<j)std::swap(v[i],v[j]);
    }
    for(int n=2;n<=FftSize;n*=2){
        const std::complex<float> step=std::polar(1.0f,-2*Pi/n);
        for(int i=0;i<FftSize;i+=n){
            std::complex<float> w(1,0);
            for(int j=0;j<n/2;++j){
                const auto a=v[i+j],b=v[i+j+n/2]*w;
                v[i+j]=a+b;v[i+j+n/2]=a-b;w*=step;
            }
        }
    }
    QVector<float> bands(64,0.0f);
    for(int i=0;i<64;++i){
        const int lo=qMax(1,int(30*std::pow(600.0f,float(i)/64)*FftSize/SampleRate));
        const int hi=qMin(FftSize/2,qMax(lo+1,int(30*std::pow(600.0f,float(i+1)/64)*FftSize/SampleRate)));
        float sum=0;for(int j=lo;j<hi;++j)sum+=std::abs(v[j])/FftSize;
        const float lift=1+3*std::pow((i+0.5f)/64,1.35f);
        bands[i]=qBound(0.0f,float(std::log1p(sum/qMax(1,hi-lo)*lift*120)/std::log1p(120.0f)),1.0f);
    }
    return bands;
}
