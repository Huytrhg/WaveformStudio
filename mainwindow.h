#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QMediaPlayer>
#include <QVector>
#include <QJsonObject>
#include <QHash>
#include <QStringList>
#include "mediaimportbatch.h"
#include "timelineanimation.h"
#include "timelinespectrumstate.h"
#include "timelineoverlaystate.h"
#include <functional>

class QAudioOutput;
class QImage;
class QElapsedTimer;
class QLabel;
class QPushButton;
class QSlider;
class QCloseEvent;
class QTimer;
class SpectrumAnalyzer;
class TimelineWidget;
class TimelinePlayback;
class TimelineAudio;
namespace WfsEffectPlan { struct Plan; }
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

protected:
    bool eventFilter(QObject *watched,QEvent *event) override;

signals:
    void effectPropertiesChanged();
    void timelinePreviewImageCommitted(qint64 startUs,qint64 endUs,double frameRate);
    // Stable facade for Source-mode UI and ProjectController; only the
    // currently selected player's generation may forward these signals.
    void previewPositionChanged(qint64 position);
    void previewDurationChanged(qint64 duration);
    void previewPlaybackStateChanged(QMediaPlayer::PlaybackState state);
    void previewSourceChanged(const QUrl &source);
    void previewMediaStatusChanged(QMediaPlayer::MediaStatus status);
    void previewSeekableChanged(bool seekable);

private:
    friend class ProjectController;
    friend class TimelinePlayback;
    TimelinePlayback *timelinePlayback = nullptr;
    TimelineAudio *timelineAudio = nullptr;
    // Modal export session guard: settings, worker and result dialogs.
    // Keep existing playback/project/reentrancy protections tied to this.
    bool timelineExportRunning=false;
    // GUI-thread diagnostics only: true from worker launch until join.
    bool timelineExportWorkerRunning_=false;
    void importMedia();
    bool mediaImportBusy() const;
    void scheduleMediaImport();
    void pumpMediaImport();
    void finishMediaImport(const QString &path,bool success,const QString &reason={});
    void cancelMediaImports();
    WfsImport::Batch<QString> mediaImports_;
    QStringList mediaImportErrors_;
    bool mediaImportPaused_=false;
    void importAudioFile(const QString &path);
    void showTimelineSpectrum(const QVector<float> &bands);
    void applyTimelineVideoFrame(const WfsAnimation::VideoFrame &frame);
    void enterTimelineEffects();
    void leaveTimelineEffects();
    void refreshTimelineEffectCache(const WfsEffectPlan::Plan &plan);
    void applyTimelineEffects(const WfsEffectPlan::Plan &plan,qint64 position,bool spectrumReady);
    void resetTimelineSpectrum();
    void resetTimelineSpectrumForSeek(qint64 target,quint64 requestId);
    QJsonObject timelineRawCacheSnapshot() const;
    bool timelineAnalysisSeekPending_=false;
    quint64 timelineAnalysisSeekId_=0;
    QVector<float> sampleTimelineSpectrum(qint64 position);
    WfsTimelineSpectrum::Bank timelineSpectrumBank;
    WfsTimelineOverlay::Bank timelineOverlayBank;
    QJsonObject sourceEffectState, appliedEffectState;
    QHash<quint64,QJsonObject> timelineEffectCache;
    QVector<quint64> appliedEffectIds;
    bool effectSelectionValid=false;
    bool timelineEffectsActive=false;
    std::function<void(bool)> refreshSelectedEffectProperties;
    quint64 editingEffectId=0;
    QJsonObject editingEffectState;
    bool updatingEffectEditor=false;
    void setTimelineStillPresentation(bool still);
    void holdTimelineBoundaryFrame();
    void clearTimelineBoundaryHold();
    void setTimelinePreviewBlank(bool blank, const QString &reason, bool resetFrame = true,
                                 bool preserveBoundaryHold = false);
    QImage committedTimelineFrameImage() const;
    void setTimelineSeekImage(const QImage &image,qint64 targetMs,qint64 ptsUs,
                              const QElapsedTimer &requestClock,int maxVisibleMs=0,quint64 requestId=0);
    bool hasTimelineSeekImage() const;
    bool adoptCachedTimelineFrame(qint64 targetMs);
    void bindPreviewPlayerSignals();
    QMediaPlayer *promoteTimelineDecoder(QMediaPlayer *incoming,const QImage &image,
                                        qint64 startUs,qint64 endUs,double rate);
    QVector<QMetaObject::Connection> previewPlayerConnections_;
    quint64 previewPlayerGeneration_=0;
    bool committedTimelineFrameMetadata(qint64 &startUs,qint64 &endUs,double &rate) const;
    void clearTimelineAudio();
    void analyzeTimelineSource(const QString &path);
    std::function<QJsonObject()> captureEffectProperties;
    std::function<void(const QJsonObject&)> restoreEffectProperties;
    Ui::MainWindow *ui;

    QMediaPlayer *player;
    QAudioOutput *audioOutput;

    QPushButton *playButton;
    QSlider *positionSlider;
    QLabel *timeLabel;
    QLabel *videoInfoLabel;

    SpectrumAnalyzer *spectrumAnalyzer;
    SpectrumDisplay *spectrumDisplay;
    SpectrumDisplay *spectrumOverlay;
    QTimer *spectrumTimer;
    QTimer *longProjectProfileTimer_ = nullptr;
    QLabel *analyzerStatusLabel;
    TimelineWidget *timelineWidget = nullptr;
    QScrollArea *timelineScrollArea = nullptr;
    QString pendingTimelineVideoPath;

    bool isSeeking;

    QMediaPlayer *mediaProbe=nullptr;
    void probeVideo(const QString &path,bool allowAudioOnly=false);
    void cancelVideoProbe();
    void togglePlayback();
    void updatePosition(qint64 position);
    void updateDuration(qint64 duration);
    void updatePlaybackState(QMediaPlayer::PlaybackState state);
    void updateTimeLabel(qint64 position, qint64 duration);
    QString formatTime(qint64 milliseconds) const;
};

#endif // MAINWINDOW_H
