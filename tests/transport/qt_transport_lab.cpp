// Isolated qualification only. Never compiled into WaveformStudio.
#include "bounded_send.h"
#include "timelineexportprocess.h"
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QTemporaryDir>
#include <QThread>
#include <QUuid>
#include <array>
#include <atomic>
#include <cstdio>
#include <future>
#include <iostream>
#include <vector>
#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace {
using WfsTransportLab::Count;
struct Control {std::atomic_bool cancel{false};};
struct Cancelled {};
using Pipe=WfsExportIo::Process<Control,Cancelled>;
constexpr int Width=1920,Height=1080,Bytes=Width*Height*4;
void require(bool ok,const char *message){if(!ok)throw std::runtime_error(message);}
void checkCancel(Control &c){if(c.cancel.load())throw Cancelled{};}
QByteArray fileBytes(const QString &path){QFile f(path);require(f.open(QIODevice::ReadOnly),"file read");return f.readAll();}
void save(const QString &path,const QByteArray &bytes){QSaveFile f(path);require(f.open(QIODevice::WriteOnly)&&f.write(bytes)==bytes.size()&&f.commit(),"file commit");}

// Child-side controlled sink. The nonce is a fixture-only handshake, NOT
// an FFmpeg feature or protection against a hostile same-user process.
int sink(const QStringList &args){
    if(args.size()!=7)return 2;
    const auto port=args[2].toUShort();const auto token=args[3].toLatin1();
    bool ok=false;const qint64 expected=args[4].toLongLong(&ok);
    if(!ok||expected<=0)return 2;
    const QString mode=args[5];const int delay=args[6].toInt();
    QTcpSocket socket;
#ifdef Q_OS_WIN
    HANDLE pipe=INVALID_HANDLE_VALUE;
#else
    QFile pipe;
#endif
    if(mode=="no-connect"){QThread::msleep(10000);return 9;}
    if(port){
        socket.setReadBufferSize(64*1024);
        socket.connectToHost(QHostAddress::LocalHost,port);
        if(!socket.waitForConnected(5000))return 3;
        const auto hello=(mode=="bad-token"?QByteArray("wrong"):token)+"\n";
        if(socket.write(hello)!=hello.size())return 4;
        while(socket.bytesToWrite()>0)if(!socket.waitForBytesWritten(5000))return 4;
    }else{
#ifdef Q_OS_WIN
        // QProcess provides an inherited anonymous pipe. Read raw bytes
        // without the CRT/QFile layer, which may report pipe closure as
        // an error rather than EOF on Windows. Do not close the inherited
        // handle; the controlled child owns it until process exit.
        pipe=GetStdHandle(STD_INPUT_HANDLE);
        if(!pipe||pipe==INVALID_HANDLE_VALUE||GetFileType(pipe)!=FILE_TYPE_PIPE){
            std::cerr<<"sink: invalid inherited stdin pipe\n";return 5;
        }
#else
        if(!pipe.open(stdin,QIODevice::ReadOnly)){
            std::cerr<<"sink: stdin open failed: "<<pipe.errorString().toStdString()<<'\n';return 5;
        }
#endif
    }
    if(mode=="stall"){QThread::msleep(10000);return 9;}
    if(mode=="early-exit")return 17;
    QCryptographicHash hash(QCryptographicHash::Sha256);
    QByteArray buffer(65536,Qt::Uninitialized);qint64 total=0;
    for(;;){
        if(port&&socket.bytesAvailable()==0&&socket.state()!=QAbstractSocket::UnconnectedState){
            if(!socket.waitForReadyRead(5000)&&socket.state()!=QAbstractSocket::UnconnectedState){
                std::cerr<<"sink: socket wait failed: "<<socket.errorString().toStdString()<<" bytes="<<total<<'\n';return 6;
            }
        }
        if(port&&socket.bytesAvailable()==0&&socket.state()==QAbstractSocket::UnconnectedState)break;
        qint64 n=0;
        if(port){
            n=socket.read(buffer.data(),buffer.size());
            if(n<0){std::cerr<<"sink: socket read failed: "<<socket.errorString().toStdString()<<" bytes="<<total<<'\n';return 6;}
        }else{
#ifdef Q_OS_WIN
            DWORD got=0;
            if(!ReadFile(pipe,buffer.data(),static_cast<DWORD>(buffer.size()),&got,nullptr)){
                const DWORD error=GetLastError();
                if(error!=ERROR_BROKEN_PIPE){
                    std::cerr<<"sink: stdin ReadFile failed: "<<error<<" bytes="<<total<<'\n';return 6;
                }
                // An anonymous pipe closed by its writer is EOF. The
                // exact byte-count and SHA receipt checks below still
                // reject truncated data, even on a clean close.
                n=0;
            }else n=static_cast<qint64>(got);
#else
            n=pipe.read(buffer.data(),buffer.size());
            if(n<0){std::cerr<<"sink: stdin read failed: "<<pipe.errorString().toStdString()<<" bytes="<<total<<'\n';return 6;}
#endif
        }
        if(n==0){if(!port)break;continue;}
        total+=n;if(total>expected)return 7;
        hash.addData(QByteArrayView(buffer.constData(),n));
        if(mode=="short-close")return 0; // success exit without receipt is NOT success
        if(delay>0)QThread::msleep(static_cast<unsigned long>(delay));
    }
    if(total!=expected){std::cerr<<"sink: incomplete stream: "<<total<<"/"<<expected<<'\n';return 8;}
    const auto receipt=QByteArray::number(total)+" "+hash.result().toHex()+"\n";
    return std::fwrite(receipt.constData(),1,std::size_t(receipt.size()),stdout)==std::size_t(receipt.size())?0:9;
}

class TcpWriter {
public:
    explicit TcpWriter(Control &c):c_(c){clock_.start();p_.setProcessChannelMode(QProcess::SeparateChannels);}
    ~TcpWriter(){
        if(socket_)socket_->abort();server_.close();
        if(p_.state()!=QProcess::NotRunning){p_.kill();p_.waitForFinished(3000);}
    }
    quint16 open(){require(server_.listen(QHostAddress::LocalHost,0),"listen failed");server_.setMaxPendingConnections(1);return server_.serverPort();}
    void start(const QString &program,const QStringList &args,const QByteArray &nonce={},int timeout=5000){
        p_.start(program,args);require(p_.waitForStarted(5000),"child start failed");p_.closeWriteChannel();
        QElapsedTimer timer;timer.start();
        while(!server_.hasPendingConnections()){
            childCheck();require(timer.elapsed()<timeout,"accept timeout");server_.waitForNewConnection(50);
        }
        socket_.reset(server_.nextPendingConnection());require(socket_!=nullptr,"accept failed");
        socket_->setParent(nullptr);server_.close();
        require(socket_->peerAddress().isLoopback(),"non-loopback peer");
        socket_->setReadBufferSize(256);
        socket_->setSocketOption(QAbstractSocket::LowDelayOption,1);
        if(!nonce.isEmpty()){
            while(!socket_->canReadLine()){
                check();require(timer.elapsed()<timeout,"handshake timeout");
                require(socket_->bytesAvailable()<128,"oversized handshake");socket_->waitForReadyRead(50);
            }
            require(socket_->readLine(128)==nonce+"\n"&&socket_->bytesAvailable()==0,"peer handshake mismatch");
        }
    }
    void send(const char *data,Count n,Count timeout=5000){WfsTransportLab::sendBounded(*this,data,n,timeout,stats);}
    Count queued(){return socket_->bytesToWrite();}
    Count write(const char *data,Count n){return socket_->write(data,n);}
    void wait(int ms){socket_->waitForBytesWritten(ms);}
    Count nowMs()const{return clock_.elapsed();}
    void check(){childCheck();require(socket_&&socket_->state()==QAbstractSocket::ConnectedState,"socket closed");}
    QByteArray finish(){
        checkCancel(c_);require(socket_&&socket_->bytesToWrite()==0,"pending at finish");
        socket_->disconnectFromHost();
        QElapsedTimer timer;timer.start();
        while(socket_->state()!=QAbstractSocket::UnconnectedState){checkCancel(c_);require(timer.elapsed()<5000,"disconnect timeout");socket_->waitForDisconnected(50);}
        while(p_.state()!=QProcess::NotRunning){checkCancel(c_);require(timer.elapsed()<60000,"child finish timeout");p_.waitForFinished(50);drainError();}
        checkCancel(c_);drainError();require(p_.exitStatus()==QProcess::NormalExit&&p_.exitCode()==0,"child exit failure");
        const auto receipt=p_.readAllStandardOutput();require(receipt.size()<4096,"oversized receipt");return receipt;
    }
    WfsTransportLab::Stats stats;
private:
    void drainError(){if(p_.isReadable())error_+=p_.readAllStandardError();if(error_.size()>16384)error_=error_.right(16384);}
    void childCheck(){checkCancel(c_);if(p_.state()!=QProcess::NotRunning)p_.waitForFinished(0);drainError();require(p_.state()==QProcess::Running,"child stopped early");}
    Control &c_;QProcess p_;QTcpServer server_;std::unique_ptr<QTcpSocket> socket_;QByteArray error_;QElapsedTimer clock_;
};
QStringList sinkArgs(quint16 port,const QByteArray &token,qint64 bytes,const QString &mode="normal",int delay=0){return {"--sink",QString::number(port),QString::fromLatin1(token),QString::number(bytes),mode,QString::number(delay)};}
QByteArray nonce(){return QUuid::createUuid().toByteArray(QUuid::WithoutBraces);}
QByteArray baseFrame(){
    QByteArray f(Bytes,Qt::Uninitialized);
    for(int y=0;y<Height;++y)for(int x=0;x<Width;++x){auto *p=f.data()+4*(y*Width+x);p[0]=char((x/8+y/4)%256);p[1]=char((x/12+y/6+80)%256);p[2]=char((x/16+y/8+140)%256);p[3]=char(255);}
    return f;
}
struct Result {double wallMs=0,sendMs=0;qint64 peak=-1,writes=-1;QByteArray raw,output;};
void verifyReceipt(const QByteArray &receipt,int frames,const QByteArray &hash){require(receipt.trimmed()==QByteArray::number(qint64(frames)*Bytes)+" "+hash,"sink receipt mismatch");}
QByteArray verifyMp4(const QString &ffprobe,const QString &path,int frames){
    Control c;Pipe probe(c);probe.start(ffprobe,{"-v","error","-count_frames","-select_streams","v:0","-show_entries","stream=nb_read_frames,width,height","-of","json",path});
    const auto streams=QJsonDocument::fromJson(probe.finish(60000,true)).object().value("streams").toArray();
    require(streams.size()==1,"video stream count");const auto s=streams[0].toObject();
    require(s.value("nb_read_frames").toString().toInt()==frames&&s.value("width").toInt()==Width&&s.value("height").toInt()==Height,"mp4 frame validation");
    QFile f(path);require(f.open(QIODevice::ReadOnly),"mp4 open");QCryptographicHash hash(QCryptographicHash::Sha256);require(hash.addData(&f),"mp4 hash");return hash.result().toHex();
}
QStringList encoderArgs(const QString &input,const QString &path){return {"-hide_banner","-loglevel","error","-nostdin","-y","-f","rawvideo","-pixel_format","rgba","-video_size","1920x1080","-framerate","30","-i",input,"-an","-c:v","libx264","-threads","2","-preset","medium","-crf","23","-pix_fmt","yuv420p","-movflags","+faststart","-f","mp4",path};}
Result success(bool tcp,int frames,const QString &ffmpeg={},const QString &ffprobe={},const QString &output={}){
    Control c;const bool real=!ffmpeg.isEmpty();const auto token=nonce();
    auto frame=baseFrame();QCryptographicHash hash(QCryptographicHash::Sha256);
    Result r;QElapsedTimer wall;wall.start();qint64 ns=0;
    const auto feed=[&](auto send){for(int i=0;i<frames;++i){frame[0]=char(i%256);frame[1]=char(i/256);hash.addData(frame);QElapsedTimer t;t.start();send(frame.constData(),frame.size());ns+=t.nsecsElapsed();}};
    QByteArray receipt;
    if(tcp){
        TcpWriter sender(c);const auto port=sender.open();
        sender.start(real?ffmpeg:QCoreApplication::applicationFilePath(),real?encoderArgs(QString("tcp://127.0.0.1:%1?tcp_nodelay=1").arg(port),output):sinkArgs(port,token,qint64(frames)*Bytes),real?QByteArray():token);
        feed([&](const char *d,qint64 n){sender.send(d,n);});receipt=sender.finish();
        require(sender.stats.frames==frames&&sender.stats.bytes==qint64(frames)*Bytes&&sender.stats.peak<=WfsTransportLab::QueueLimit,"tcp accounting");r.peak=sender.stats.peak;r.writes=sender.stats.writes;
    }else{
        Pipe sender(c);sender.start(real?ffmpeg:QCoreApplication::applicationFilePath(),real?encoderArgs("pipe:0",output):sinkArgs(0,"-",qint64(frames)*Bytes),true);
        feed([&](const char *d,qint64 n){sender.send(reinterpret_cast<const uchar*>(d),n);});sender.closeInput();receipt=sender.finish(60000,true);
    }
    r.wallMs=wall.nsecsElapsed()/1e6;r.sendMs=ns/1e6;r.raw=hash.result().toHex();
    if(real)r.output=verifyMp4(ffprobe,output,frames);else verifyReceipt(receipt,frames,r.raw);
    return r;
}
void faults(){
    QTemporaryDir dir;require(dir.isValid(),"temp dir");const auto destination=dir.filePath("existing.mp4");const QByteArray sentinel("existing destination sentinel");save(destination,sentinel);
    auto frame=baseFrame();
    // Independent loopback listeners do not share a fixed port.
    {Control a,b;TcpWriter first(a),second(b);require(first.open()!=second.open(),"listener port collision");}
    for(const QString mode:{"no-connect","bad-token","early-exit","short-close","stall","cancel","partial","extra","rogue"}){
        Control c;bool cancelled=false;QString rejection;QElapsedTimer timer;timer.start();
        try{
            TcpWriter sender(c);const auto port=sender.open();const auto token=nonce();QTcpSocket rogue;
            if(mode=="rogue"){
                rogue.connectToHost(QHostAddress::LocalHost,port);require(rogue.waitForConnected(1000),"rogue fixture connect");
                rogue.write("wrong\n");while(rogue.bytesToWrite()>0)require(rogue.waitForBytesWritten(1000),"rogue fixture hello");
            }
            const QString childMode=mode=="cancel"?QStringLiteral("stall"):(mode=="partial"||mode=="extra"||mode=="rogue"?QStringLiteral("normal"):mode);
            const int frames=(mode=="stall"||mode=="cancel")?32:1;
            sender.start(QCoreApplication::applicationFilePath(),sinkArgs(port,token,qint64(frames)*Bytes,childMode),token,mode=="no-connect"?500:5000);
            std::future<void> cancellation;
            if(mode=="cancel")cancellation=std::async(std::launch::async,[&]{QThread::msleep(150);c.cancel.store(true);});
            if(mode=="partial")sender.send(frame.constData(),Bytes/2,500);
            else for(int i=0;i<frames+(mode=="extra"?1:0);++i)sender.send(frame.constData(),Bytes,500);
            const auto receipt=sender.finish();
            QCryptographicHash hash(QCryptographicHash::Sha256);for(int i=0;i<frames;++i)hash.addData(frame);
            verifyReceipt(receipt,frames,hash.result().toHex());
            save(destination,"unexpected publication"); // must never execute
        }catch(const Cancelled &){cancelled=true;}
        catch(const std::exception &e){rejection=QString::fromUtf8(e.what());}
        const bool closed=rejection=="child stopped early"||rejection=="socket closed"||rejection=="invalid write progress"||rejection=="child exit failure";
        const bool expected=mode=="cancel"?cancelled:mode=="no-connect"?rejection=="accept timeout":
            (mode=="bad-token"||mode=="rogue")?rejection=="peer handshake mismatch":
            mode=="stall"?rejection=="send idle timeout":mode=="partial"?rejection=="child exit failure":
            closed||(mode=="short-close"&&rejection=="sink receipt mismatch");
        std::cout<<"fault "<<mode.toStdString()<<": "<<(cancelled?"cancelled":rejection.toStdString())<<'\n';
        require(expected,"fault not rejected as expected");require(fileBytes(destination)==sentinel,"destination changed");
        require(timer.elapsed()<15000,"fault cleanup exceeded limit");
        std::cout<<"PASS fault "<<mode.toStdString()<<" elapsedMs="<<timer.elapsed()<<'\n';
    }
    // A clean run after faults must still work. No shared socket or child state.
    const auto a=success(false,4),b=success(true,4);require(a.raw==b.raw,"retry parity");
    std::cout<<"PASS 9 fault cases, distinct ports, sentinel preservation and retry\n";
}
void benchmark(const QString &ffmpeg={},const QString &ffprobe={}){
    QTemporaryDir dir;require(dir.isValid(),"benchmark temp");const bool real=!ffmpeg.isEmpty();
    const int pairs=real?5:3,frames=real?120:60;
    std::vector<double> wallDeltas,sendDeltas;QByteArray raw,output;
    for(int i=0;i<pairs;++i){
        Result r,o;const auto ref=[&]{return success(false,frames,ffmpeg,ffprobe,dir.filePath("ref.mp4"));};const auto opt=[&]{return success(true,frames,ffmpeg,ffprobe,dir.filePath("tcp.mp4"));};
        if(i%2){o=opt();r=ref();}else{r=ref();o=opt();}
        require(r.raw==o.raw&&r.output==o.output,"A/B byte parity");
        if(i==0){raw=r.raw;output=r.output;}else require(r.raw==raw&&r.output==output,"across-pair byte parity");
        const double wd=100*(o.wallMs/r.wallMs-1),sd=100*(o.sendMs/r.sendMs-1);wallDeltas.push_back(wd);sendDeltas.push_back(sd);
        std::cout<<"PAIR "<<i+1<<" refMs="<<r.wallMs<<" tcpMs="<<o.wallMs<<" refSendMs="<<r.sendMs<<" tcpSendMs="<<o.sendMs<<" wallDeltaPct="<<wd<<" sendDeltaPct="<<sd<<" peakQtQueue="<<o.peak<<" writes="<<o.writes<<'\n'<<std::flush;
    }
    std::sort(wallDeltas.begin(),wallDeltas.end());std::sort(sendDeltas.begin(),sendDeltas.end());
    std::cout<<"PASS "<<(real?"FFmpeg":"synthetic sink")<<" paired parity frames="<<frames<<" pairs="<<pairs<<" medianWallDeltaPct="<<wallDeltas[pairs/2]<<" medianSendDeltaPct="<<sendDeltas[pairs/2]<<" rawSha="<<raw.toStdString()<<" mp4Sha="<<output.toStdString()<<'\n';
}
} // namespace
int main(int argc,char **argv){
    QCoreApplication app(argc,argv);const auto args=app.arguments();
    if(args.size()>1&&args[1]=="--sink")return sink(args);
    try{
        std::cout<<"Qt "<<qVersion()<<" transport qualification (not production)\n"<<std::flush;
        if(args.size()==2&&args[1]=="--faults")faults();
        else if(args.size()==2&&args[1]=="--benchmark")benchmark();
        else if(args.size()==4&&args[1]=="--ffmpeg")benchmark(args[2],args[3]);
        else return 2;
        return 0;
    }catch(const QString &e){std::cerr<<e.toStdString()<<'\n';}catch(const std::exception &e){std::cerr<<e.what()<<'\n';}catch(const Cancelled &){std::cerr<<"unexpected cancellation\n";}
    return 1;
}
