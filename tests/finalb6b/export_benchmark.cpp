// Reuse the actual production-worker integration helpers without changing
// the original executable or its assertions. A/B is a separate experiment.
#define main wfsOriginalIntegrationMain
#include "../final/export_integration.cpp"
#undef main
#include "runtime_identity.h"
#include <QByteArrayView>
#include <QElapsedTimer>

namespace {
void sourceOverBench(){
    BokehExportSettings s;s.enabled=true;s.count=100;s.opacity=75;s.gradientEnabled=true;
    s.shape=2;s.size=35;s.blur=70;s.glow=60;
    QImage sprite=WfsBokehVisual::createSprite(s);
    QImage canvas(1920,1080,QImage::Format_RGBA8888);
    require(!sprite.isNull()&&!canvas.isNull(),"SourceOver allocation failed");
    const QRectF area(0,0,1920,1080);
    for(int repeat=0;repeat<=5;++repeat){
        qint64 ns=0;QCryptographicHash hash(QCryptographicHash::Sha256);
        for(int n=0;n<30;++n){
            QElapsedTimer timer;timer.start();
            canvas.fill(QColor(19,43,97,255));
            {
                QPainter p(&canvas);
                require(p.isActive(),"SourceOver painter failed");
                p.setCompositionMode(QPainter::CompositionMode_SourceOver);
                WfsBokehVisual::paint(p,area,s,0.25+n/30.0,0.6,sprite);
            }
            ns+=timer.nsecsElapsed();
            hash.addData(QByteArrayView(reinterpret_cast<const char*>(canvas.constBits()),canvas.sizeInBytes()));
        }
        std::cout<<"WFS-B6B sourceover repeat="<<repeat<<" ms="<<ns/30000000.0
            <<" sha="<<hash.result().toHex().constData()<<std::endl;
    }
}
}
int main(int argc,char **argv){
    QApplication app(argc,argv);
    qInstallMessageHandler([](QtMsgType,const QMessageLogContext &,const QString &m){
        std::fprintf(stderr,"%s\n",m.toUtf8().constData());std::fflush(stderr);
    });
    try{
        require(app.arguments().size()==4,"Usage: export_benchmark FFMPEG FFPROBE QT_PREFIX");
        require(verifyRuntime(app.arguments()[3],false),"Wrong Qt runtime or AVX2 disabled");
        qunsetenv("WFS_EXPORT_CANVAS_ANALYSIS");qunsetenv("WFS_EXPORT_CANVAS_CONTIGUOUS_COPY");
        Options o;
        require(!o.qsv&&!o.gpuProbe&&!o.optimizeBars&&o.fittedBackground&&!o.reuseDecodedFrame&&!o.optimizeBokeh,
            "Accepted default policy changed");
        o.ffmpeg=app.arguments()[1];o.ffprobe=app.arguments()[2];
        o.size=QSize(1920,1080);
        QTemporaryDir tmp;require(tmp.isValid(),"Temporary directory failed");
        const auto full=tmp.filePath("full.mp4"),wide=tmp.filePath("wide.mp4"),portrait=tmp.filePath("portrait.mp4");
        fixture(o.ffmpeg,full,"1920x1080","2");
        fixture(o.ffmpeg,wide,"1920x600","0.8");
        fixture(o.ffmpeg,portrait,"600x1080","2");
        const QStringList inputs{full,wide,portrait};
        const auto fullSha=digest(full),wideSha=digest(wide),portraitSha=digest(portrait);
        std::cout<<"WFS-B6B fixtures "<<fullSha.constData()<<" "<<wideSha.constData()<<" "<<portraitSha.constData()<<std::endl;
        const auto timeline=makeTimeline(full,wide,portrait);
        sourceOverBench();
        QByteArray first;
        for(int repeat=0;repeat<=5;++repeat){
            o.output=tmp.filePath(QString("bench-%1.mp4").arg(repeat));
            QElapsedTimer timer;timer.start();
            const auto sha=success(o,timeline,inputs,tmp.path(),100+repeat,true);
            const double ms=timer.nsecsElapsed()/1000000.0;
            if(first.isEmpty())first=sha;
            require(sha==first,"Repeated 1080p output SHA mismatch");
            std::cout<<"WFS-B6B export repeat="<<repeat<<" wallMs="<<ms<<" sha="<<sha.constData()<<std::endl;
            require(QFile::remove(o.output),"Cannot remove measured output");
        }
        require(digest(full)==fullSha&&digest(wide)==wideSha&&digest(portrait)==portraitSha,"Source changed");
        std::cout<<"WFS-B6B benchmark PASS"<<std::endl;
        return 0;
    }catch(const QString &e){std::cerr<<e.toStdString()<<std::endl;}
    catch(const std::exception &e){std::cerr<<e.what()<<std::endl;}
    return 1;
}
