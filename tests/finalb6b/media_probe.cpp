// Offscreen decode/packaging test, not physical audio or QSV qualification.
#include "runtime_identity.h"
#include <QApplication>
#include <QMediaPlayer>
#include <QVideoSink>
#include <QVideoFrame>
#include <QVideoWidget>
#include <QTimer>
#include <QUrl>
#include <QEventLoop>
#include <QImage>

int main(int argc,char **argv){
    QApplication app(argc,argv);
    if(app.arguments().size()!=3||qgetenv("QT_MEDIA_BACKEND")!="ffmpeg")return 2;
    QMediaPlayer player;
    QVideoWidget widget; // exercise MultimediaWidgets as well as Multimedia
    auto *sink=widget.videoSink();
    player.setVideoSink(sink);
    QEventLoop loop;
    int frames=0;bool failed=false;
    QObject::connect(&player,&QMediaPlayer::errorOccurred,&loop,[&](QMediaPlayer::Error,const QString &why){
        std::cerr<<"WFS-B6B media error "<<why.toStdString()<<std::endl;failed=true;loop.quit();
    });
    QObject::connect(sink,&QVideoSink::videoFrameChanged,&loop,[&](const QVideoFrame &f){
        if(!f.isValid())return;
        const auto image=f.toImage();
        if(image.isNull()||image.size()!=QSize(320,180)){failed=true;loop.quit();return;}
        ++frames;
        if(frames>=5&&player.hasAudio()&&player.hasVideo())loop.quit();
    });
    QTimer timeout;timeout.setSingleShot(true);
    QObject::connect(&timeout,&QTimer::timeout,&loop,[&]{failed=true;loop.quit();});
    timeout.start(20000);
    player.setSource(QUrl::fromLocalFile(app.arguments()[1]));
    player.play();
    if(!failed&&frames<5)loop.exec();
    const bool audio=player.hasAudio(),video=player.hasVideo();
    const bool identity=verifyRuntime(app.arguments()[2],true);
    player.stop();
    std::cout<<"WFS-B6B media frames="<<frames<<" audio="<<audio<<" video="<<video
             <<" identity="<<identity<<" failed="<<failed<<std::endl;
    return (!failed&&frames>=5&&audio&&video&&identity)?0:1;
}
