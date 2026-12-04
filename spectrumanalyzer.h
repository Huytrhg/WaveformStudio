#ifndef SPECTRUMANALYZER_H
#define SPECTRUMANALYZER_H

#include <QObject>
#include <QVector>
#include <QString>
#include <QStringList>
#include <QProcess>
#include <QByteArray>
#include <QJsonObject>
#include "spectrumlinesresponse.h"

    class SpectrumAnalyzer : public QObject
{
    Q_OBJECT

public:
    explicit SpectrumAnalyzer(QObject *parent = nullptr);
    ~SpectrumAnalyzer();

    bool isReady() const;
    // Source-mode PCM is distinct from TimelineAudio's disk cache.
    QJsonObject resourceSnapshot() const {
        return {{"ready",ready},{"parsing",parsingOutput},
            {"durationMs",totalDurationMs},{"sampleRate",audioSampleRate},
            {"channels",audioChannels},{"pcmPayloadBytes",qint64(pcmData.size())},
            {"pcmCapacityBytes",qint64(pcmData.capacity())}};
    }

    void analyzeFile(const QString &videoFile);
    void stop();
    // Project/source replacement, unlike an ordinary stop, discards PCM.
    void resetForProject();

    int durationMs() const;
    int sampleRate() const;

    QVector<float> spectrumAt(int positionMs, int bandCount = 64);
    double linesLevel(qint64 positionMs,int points);
    WfsLines::ActivityProfile linesProfile() const{return linesLevels_.profile();}

signals:
    void analysisStarted();
    void analysisProgress(int percentage);
    void analysisFinished();
    void analysisError(const QString &message);

private:
    QProcess *process = nullptr;
    quint64 processGeneration_ = 0;
    QByteArray pcmData;
    WfsLines::ActivityBank linesLevels_;

    int audioSampleRate;
    int audioChannels;
    int totalDurationMs;

    bool ready;
    bool parsingOutput;

    void startAnalysisProcess(const QString &program,const QStringList &arguments);
    friend class SpectrumAnalyzerLifecycleTest;
    void processFinished(int exitCode, QProcess::ExitStatus status);
    void processError(QProcess::ProcessError error);

    QVector<float> computeSpectrum(
        qint64 startSample,
        int bandCount
        ) const;
};

#endif
