#ifndef WFSTIMELINEAUDIO_H
#define WFSTIMELINEAUDIO_H
#include "timelineaudiorules.h"
#include <QObject>
#include <QProcess>
#include <QTimer>
#include <QTemporaryDir>
#include <QFile>
#include <QAudioSink>
#include <QVector>
#include <QStringList>
#include <map>
#include <memory>
class TimelineAudio final : public QObject
{
    Q_OBJECT
public:
    explicit TimelineAudio(QObject *parent=nullptr);
    ~TimelineAudio() override;
    void setTimeline(const WfsProject::Timeline &timeline,bool preview);
    void importFile(const QString &path);
    bool importPending() const { return !importPath_.isEmpty(); }
    void cancelImport() { importPath_.clear(); }
    void reset();
    void suspend();
    void sync(qint64 position,bool playing,float volume);
    QVector<float> spectrum(qint64 position);
signals:
    void waveformReady(const QString &path,const QVector<float> &peaks);
    void imported(const QString &path,qint64 duration);
    void importFailed(const QString &reason);
    void notice(const QString &message);
private:
    struct Cache {
        QString filename;
        QFile pcm;
        QVector<float> peaks;
        qint64 bytes=0,frames=0;
        float peak=0;
        bool ready=false,failed=false;
    };
    void request(const QString &path);
    void startNext();
    void drain();
    void finish(bool success);
    void completeImport(const QString &path,Cache &entry);
    QByteArray mix(qint64 startFrame,int frames);
    bool startSink(qint64 position,float volume);
    QTemporaryDir directory_;
    std::map<QString,std::unique_ptr<Cache>> cache_;
    QStringList queue_;
    QString decoding_,importPath_;
    QProcess decoder_;
    QTimer decodeTimeout_;
    QByteArray remainder_;
    std::vector<WfsAudioRules::Region> regions_;
    std::unique_ptr<QAudioSink> sink_;
    QIODevice *output_=nullptr;
    QByteArray pending_;
    qint64 cursor_=0,anchor_=0,totalBytes_=0;
    int serial_=0;
    bool resetting_=false,decodeFailed_=false,deviceFailed_=false;
};
#endif
