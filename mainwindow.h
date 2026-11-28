#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QMediaPlayer>
#include <QVector>
#include <QJsonObject>
#include <functional>

class QAudioOutput;
class QVideoWidget;
class QLabel;
class QPushButton;
class QSlider;
class QCloseEvent;
class QTimer;
class SpectrumAnalyzer;
class TimelineWidget;
class TimelinePlayback;
class TimelineAudio;
class QScrollArea;
class SpectrumDisplay;

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

signals:
    void effectPropertiesChanged();

private:
    friend class ProjectController;
    friend class TimelinePlayback;
    TimelinePlayback *timelinePlayback = nullptr;
    TimelineAudio *timelineAudio = nullptr;
    void importAudio();
    void showTimelineSpectrum(const QVector<float> &bands);
    void setTimelinePreviewBlank(bool blank, const QString &reason, bool resetFrame = true);
    void clearTimelineAudio();
    void analyzeTimelineSource(const QString &path);
    std::function<QJsonObject()> captureEffectProperties;
    std::function<void(const QJsonObject&)> restoreEffectProperties;
    Ui::MainWindow *ui;

    QMediaPlayer *player;
    QAudioOutput *audioOutput;
    QVideoWidget *videoWidget;

    QPushButton *playButton;
    QSlider *positionSlider;
    QLabel *timeLabel;
    QLabel *videoInfoLabel;

    SpectrumAnalyzer *spectrumAnalyzer;
    SpectrumDisplay *spectrumDisplay;
    SpectrumDisplay *spectrumOverlay;
    QTimer *spectrumTimer;
    QLabel *analyzerStatusLabel;
    TimelineWidget *timelineWidget = nullptr;
    QScrollArea *timelineScrollArea = nullptr;
    QString pendingTimelineVideoPath;

    bool isSeeking;

    void openVideo();
    void togglePlayback();
    void updatePosition(qint64 position);
    void updateDuration(qint64 duration);
    void updatePlaybackState(QMediaPlayer::PlaybackState state);
    void updateTimeLabel(qint64 position, qint64 duration);
    QString formatTime(qint64 milliseconds) const;
};

#endif // MAINWINDOW_H
