#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "spectrumanalyzer.h"
#include "spectrumrenderer.h"
#include "spectrumexportframes.h" // B3.2: frame generator; encoder wiring pending.
#include "effectoverlays.h"
#include "gpurenderer.h"
#include "nativegpupresenter.h"
#include "timelinewidget.h"
#include "timelineplayback.h"
#include "timelinepreviewseek.h"
#include "timelineboundaryhold.h"
#include "timelineaudio.h"
#include "timelineexport.h"
#include <QScopedValueRollback>
#include <QJsonDocument>
#include <QJsonArray>
#include "timelineeffectplan.h"
#include "timelinevisualsettings.h"
#include "timelinespectrumframes.h"
#include "timelineoverlayframes.h"
#include "effectclipeditor.h"
#include <QDrag>
#include <QMimeData>
#include <QListWidget>
#include "effectprojectstate.h"

#include <QPainter>
#include <QPainterPath>
#include <QFont>
#include <QDebug>
#include <QLinearGradient>
#include <QAbstractItemView>
#include <algorithm>
#include <climits>
#include <QTimer>
#include <QScrollArea>
#include <cmath>
#include <QPaintEvent>
#include <QResizeEvent>
#include <QShowEvent>
#include <QHideEvent>
#include <QEvent>
#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>
#endif

#ifdef Q_OS_WIN
namespace {
LRESULT CALLBACK waveformNativePreviewProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (message == WM_ERASEBKGND) return 1;
    if (message == WM_PAINT) {
        PAINTSTRUCT ps{};
        BeginPaint(hwnd, &ps);
        EndPaint(hwnd, &ps);
        return 0;
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}
LRESULT CALLBACK waveformNativeHudProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (message == WM_ERASEBKGND) return 1;
    if (message == WM_NCHITTEST) return HTTRANSPARENT;
    if (message == WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    if (message == WM_PAINT) {
        PAINTSTRUCT ps{};
        HDC targetDc = BeginPaint(hwnd, &ps);
        RECT rc{};
        GetClientRect(hwnd, &rc);
        const int width = qMax(1L, rc.right - rc.left);
        const int height = qMax(1L, rc.bottom - rc.top);

        // Paint off-screen and blit once. This prevents visible tearing/flicker
        // when the native preview is presenting at the same time.
        HDC memoryDc = CreateCompatibleDC(targetDc);
        HBITMAP bitmap = memoryDc ? CreateCompatibleBitmap(targetDc, width, height) : nullptr;
        HGDIOBJ oldBitmap = bitmap ? SelectObject(memoryDc, bitmap) : nullptr;
        HDC dc = bitmap ? memoryDc : targetDc;

        HBRUSH background = CreateSolidBrush(RGB(10, 14, 20));
        HPEN border = CreatePen(PS_SOLID, 1, RGB(58, 68, 78));
        HGDIOBJ oldBrush = SelectObject(dc, background);
        HGDIOBJ oldPen = SelectObject(dc, border);
        // Initialize every pixel in the back buffer before drawing the border.
        FillRect(dc, &rc, background);
        RoundRect(dc, rc.left, rc.top, rc.right, rc.bottom, 9, 9);

        wchar_t text[512]{};
        GetWindowTextW(hwnd, text, ARRAYSIZE(text));
        HFONT font = CreateFontW(-12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                 DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                                 CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                 DEFAULT_PITCH | FF_DONTCARE, L"Consolas");
        HGDIOBJ oldFont = SelectObject(dc, font);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(230, 240, 245));
        RECT textRect = rc;
        textRect.left += 8;
        textRect.right -= 6;
        DrawTextW(dc, text, -1, &textRect,
                  DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS | DT_NOPREFIX);

        SelectObject(dc, oldFont);
        SelectObject(dc, oldPen);
        SelectObject(dc, oldBrush);
        if (bitmap) {
            BitBlt(targetDc, 0, 0, width, height, memoryDc, 0, 0, SRCCOPY);
            SelectObject(memoryDc, oldBitmap);
            DeleteObject(bitmap);
            DeleteDC(memoryDc);
        } else if (memoryDc) {
            DeleteDC(memoryDc);
        }
        DeleteObject(font);
        DeleteObject(border);
        DeleteObject(background);
        EndPaint(hwnd, &ps);
        return 0;
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}
bool registerWaveformNativePreviewClass()
{
    static const wchar_t className[] = L"WaveformStudioNativePreviewSurface";
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = waveformNativePreviewProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = className;
    if (RegisterClassExW(&wc)) return true;
    return GetLastError() == ERROR_CLASS_ALREADY_EXISTS;
}
bool registerWaveformNativeHudClass()
{
    static const wchar_t className[] = L"WaveformStudioNativePreviewHud";
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = waveformNativeHudProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = className;
    if (RegisterClassExW(&wc)) return true;
    return GetLastError() == ERROR_CLASS_ALREADY_EXISTS;
}
}
#endif
#include <QElapsedTimer>

#include <QAudioOutput>
#include <QKeyEvent>
#include <QKeySequence>
#include <QAbstractSpinBox>
#include <QTextEdit>
#include <QVideoSink>
#include <QVideoFrame>
#include <QVideoFrameFormat>
#include <QFileDialog>
#include <QFile>
#include <QFileInfo>
#include <QMessageBox>
#include <QPushButton>
#include <QSlider>
#include <QCheckBox>
#include <QLabel>
#include <QFrame>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QSplitter>
#include <QListWidget>
#include <QTabWidget>
#include <QMenuBar>
#include <QMenu>
#include <QAction>
#include <QStatusBar>
#include <QSizePolicy>
#include <QStyle>
#include <QUrl>
#include <QSignalBlocker>
#include <QDir>
#include <QColor>
#include <QColorDialog>
#include <QComboBox>
#include <QStackedLayout>
#include <QStackedWidget>
#include <QPolygonF>
#include <QtMath>
#include <QMouseEvent>
#include <QSettings>
#include <QInputDialog>
#include <QLineEdit>
#include <QApplication>
#include <QClipboard>
#include <QDialog>
#include <QPlainTextEdit>
#include <QProcess>
#include <QProgressDialog>
#include <QScrollArea>
#include <QSpinBox>
#include <functional>
#include <memory>
#include <atomic>
#include <thread>
#ifdef Q_OS_WIN
#include <windows.h>
#endif

// Interactive Photoshop-inspired gradient bar: click to add, drag stops,
// double-click a stop to choose its color. Keeps rendering independent of FFT.
class GradientEditor : public QWidget
{
public:
    using Stops = QVector<QPair<qreal, QColor>>;
    explicit GradientEditor(QWidget *parent = nullptr) : QWidget(parent)
    {
        setMinimumHeight(77);
        setMaximumHeight(77);
        setMouseTracking(true);
        setToolTip("Click below the gradient to add a stop; drag to move; double-click to edit color");
    }
    Stops stops;
    int selected = 0;
    std::function<void()> changed;
    std::function<void(int)> selectionChanged;
    std::function<void(int)> editColor;
    void refresh() { update(); }
    void setStops(const Stops &v) { stops = v; selected = 0; update(); if (changed) changed(); }

protected:
    QRectF bar() const { return QRectF(12, 10, qMax(1, width()-24), 28); }
    qreal positionAt(qreal x) const { const auto r = bar(); return qBound(0.0, (x-r.left())/r.width(), 1.0); }
    int hitStop(const QPointF &point) const
    {
        const auto r = bar();
        if (point.y() < 35 || point.y() > 73) return -1;
        for (int i = stops.size()-1; i >= 0; --i)
            if (qAbs(point.x() - (r.left() + stops[i].first*r.width())) < 10) return i;
        return -1;
    }
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        auto r = bar();
        QLinearGradient grad(r.topLeft(), r.topRight());
        for (const auto &stop : stops) grad.setColorAt(qBound(0.0,stop.first,1.0),stop.second);
        painter.setPen(QPen(QColor("#70757A"), 1));
        painter.setBrush(grad);
        painter.drawRoundedRect(r, 3, 3);
        for (int i=0;i<stops.size();++i) {
            const qreal x = r.left()+stops[i].first*r.width();
            QPolygonF triangle;
            triangle << QPointF(x,40) << QPointF(x-7,49) << QPointF(x+7,49);
            painter.setPen(QPen(i==selected ? QColor("#FFFFFF") : QColor("#A0A5AA"),i==selected?2:1));
            painter.setBrush(stops[i].second);
            painter.drawPolygon(triangle);
            painter.drawRect(QRectF(x-7,49,14,12));
        }
    }
    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button()!=Qt::LeftButton) return;
        int hit=hitStop(event->position());
        if (hit<0 && stops.size()<4096 && event->position().y() >= 38 && event->position().y() <= 73) {
            const qreal pos=positionAt(event->position().x());
            QColor c = stops.isEmpty()? QColor("#FFFFFF") : stops.first().second;
            for(int i=1;i<stops.size();++i) if(stops[i].first>=pos) {
                const auto &a=stops[i-1], &b=stops[i];
                const qreal t=(pos-a.first)/qMax(0.00001,b.first-a.first);
                c=QColor::fromRgbF(a.second.redF()*(1-t)+b.second.redF()*t,
                    a.second.greenF()*(1-t)+b.second.greenF()*t,
                    a.second.blueF()*(1-t)+b.second.blueF()*t); break;
            }
            stops.append({pos,c});
            std::sort(stops.begin(),stops.end(),[](const auto &a,const auto &b){return a.first<b.first;});
            for(int i=0;i<stops.size();++i) if(qAbs(stops[i].first-pos)<0.00001){hit=i;break;}
            if(changed) changed();
        }
        if(hit>=0) {selected=hit; dragging=true; if(selectionChanged) selectionChanged(selected); update();}
    }
    void mouseMoveEvent(QMouseEvent *event) override
    {
        if(!dragging || selected<0 || selected>=stops.size()) return;
        qreal pos=positionAt(event->position().x());
        const qreal lo=selected>0?stops[selected-1].first+0.001:0.0;
        const qreal hi=selected+1<stops.size()?stops[selected+1].first-0.001:1.0;
        if(lo>hi)return;
        stops[selected].first=qBound(lo,pos,hi);
        update(); if(changed) changed();
    }
    void mouseReleaseEvent(QMouseEvent *) override {dragging=false;}
    void mouseDoubleClickEvent(QMouseEvent *event) override
    {
        const int i=hitStop(event->position());
        if(i>=0) { selected=i; update(); if(selectionChanged) selectionChanged(i); if(editColor) editColor(i); }
    }
private:
    bool dragging=false;
};

// Properties must not mutate the currently playing clip's renderer.
struct EffectEditorPalette {
    GradientEditor::Stops stops;
    QColor solid,bokeh,secondary;
    int selectedStopIndex=0;
    const GradientEditor::Stops &getGradientStops() const {return stops;}
    QColor getSolidColor() const{return solid;}
    QColor getBokehColor() const{return bokeh;}
    QColor getBokehSecondaryColor() const{return secondary;}
    void setSolidColor(const QColor &v){solid=v;}
    void setBokehColor(const QColor &v){bokeh=v;}
    void setBokehSecondaryColor(const QColor &v){secondary=v;}
    void setGradientStops(const GradientEditor::Stops &v){
        if(v.size()<2)return;
        stops=v;selectedStopIndex=qBound(0,selectedStopIndex,int(stops.size())-1);
    }
    void addGradientStop(){
        if(stops.size()<2 || stops.size()>=4096)return;
        const int i=qBound(0,selectedStopIndex,int(stops.size())-2);
        const auto a=stops[i],b=stops[i+1];
        const qreal pos=(a.first+b.first)/2;
        if(pos<=a.first || pos>=b.first)return;
        const QColor color=QColor::fromRgbF((a.second.redF()+b.second.redF())/2,
            (a.second.greenF()+b.second.greenF())/2,(a.second.blueF()+b.second.blueF())/2,
            (a.second.alphaF()+b.second.alphaF())/2);
        stops.insert(i+1,{pos,color});selectedStopIndex=i+1;
    }
    bool removeGradientStop(int index){
        if(stops.size()<=2 || index<0 || index>=stops.size())return false;
        stops.removeAt(index);selectedStopIndex=qBound(0,index,int(stops.size())-1);return true;
    }
    void setGradientStopColor(int index,const QColor &v){
        if(v.isValid() && index>=0 && index<stops.size())stops[index].second=v;
    }
};

// Audio-reactive overlay supporting bars, waveform and circular styles.
// Position values are percentages of the video stage.
class SpectrumDisplay : public QWidget
{
public:
    explicit SpectrumDisplay(QWidget *parent = nullptr)
        : QWidget(parent), bands(64, 0.0f), visualMode(0),
          positionX(50), positionY(78), opacityPercent(92), scalePercent(72),
          solidColor(QColor("#35B8FF")), useGradient(true),
          columnCount(64), heightPercent(100), thicknessPercent(75), glowPercent(0),
          glowRadius(50), glowIntensity(100), gradientSpeed(0), gradientPhase(0.0), curveTravelSpeed(35), curveReleaseSpeed(80), curvePhase(0.0), peakHoldEnabled(false)
    {
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
#ifdef Q_OS_WIN
        setAttribute(Qt::WA_NativeWindow, true);
#endif
        setAttribute(Qt::WA_TransparentForMouseEvents, true);
        setAttribute(Qt::WA_TranslucentBackground, false);
        setAttribute(Qt::WA_AlwaysStackOnTop, false);
        setAutoFillBackground(false);
        effectClock.start();
        setToolTip("Spectrum Overlay — Bars / Waveform / Circular");
        bindVideoSink(new QVideoSink(this));
        // Phase 4D.1: animate between 20 Hz FFT samples at ~30 Hz.
        // Stop the animation when the analyzer clears its bands.
        motionTimer = new QTimer(this);
        motionTimer->setInterval(16);
        connect(motionTimer, &QTimer::timeout, this, [this]() {
            if (scheduledEffects || targetBands.isEmpty()) { motionTimer->stop(); return; }
            bool changed = false;
            for (int i = 0; i < bands.size(); ++i) {
                const float delta = targetBands[i] - bands[i];
                const float response = visualMode == 4
                    ? (delta > 0.0f ? 0.34f : 0.22f)
                    : (delta > 0.0f ? 0.52f :
                        (visualMode == 1 ? float(0.08 + 0.92 * curveReleaseSpeed / 100.0) : 0.32f));
                const float next = std::abs(delta) < 0.0005f
                    ? targetBands[i] : bands[i] + delta * response;
                if (next != bands[i]) { bands[i] = next; changed = true; }
            }
            if (peakHoldEnabled && !bands.isEmpty()) {
                if (peakLevels.size() != bands.size()) {
                    peakLevels = bands;
                    peakTicks.fill(0, bands.size());
                }
                for (int i = 0; i < bands.size(); ++i) {
                    if (targetBands[i] >= peakLevels[i]) {
                        peakLevels[i] = targetBands[i];
                        peakTicks[i] = 8; // About 264 ms at 33 ms/tick.
                    } else if (peakTicks[i] > 0) {
                        --peakTicks[i];
                    } else {
                        peakLevels[i] = qMax(bands[i], peakLevels[i] - 0.008f);
                    }
                }
                changed = true;
            }
            if (changed) {
                // Spectrum smoothing alone does not change the cached video background.
                // Invalidate it only when an audio-reactive background effect needs new values.
                if (hasAudioReactiveBackgroundEffects()) gpuBackgroundDirty = true;
                update();
            }
        });
        // Independent animation clock: Bokeh keeps moving when FFT data is absent.
        bokehTimer = new QTimer(this);
        bokehTimer->setInterval(33); // ~30 fps, separate from spectrum smoothing.
        connect(bokehTimer, &QTimer::timeout, this, [this]() {
            if (scheduledEffects || (!bokehEnabled && !rainGlassEnabled && !particlesEnabled)) return;
            if (bokehEnabled && bokehAudioReactive) {
                const qreal target = effectLevel(framePulseEnergy, bokehSensitivity);
                const qreal smoothing = bokehAudioSmoothing / 100.0;
                const qreal attack = 0.42 - smoothing * 0.32;
                const qreal release = 0.18 - smoothing * 0.14;
                const qreal response = target > bokehSmoothedEnergy ? attack : release;
                bokehSmoothedEnergy += (target - bokehSmoothedEnergy) * response;
            }
            if (ambientAnimationNeeded()) { gpuBackgroundDirty = true; update(); }
        });
        gradientStops = {
            {0.0, QColor("#00D5FF")},
            {0.5, QColor("#376BFF")},
            {1.0, QColor("#D64DFF")}
        };
    }

    // Every decoder retains its own sink. Changing the selected sink
    // invalidates already queued callbacks from the previously active one.
    void bindVideoSink(QVideoSink *sink)
    {
        QObject::disconnect(videoSinkConnection);
        const auto token=++videoSinkGeneration;
        videoSink=sink;
        if(!videoSink)return;
        videoSinkConnection=connect(videoSink, &QVideoSink::videoFrameChanged, this,
                [this,token](const QVideoFrame &frame) {
                    if (token!=videoSinkGeneration || !frame.isValid()) return;
                    QElapsedTimer callbackProcessingTimer;
                    callbackProcessingTimer.start();
                    const auto finishCallbackProcessing = [this, &callbackProcessingTimer](int outcome) {
                        const qint64 elapsedNs = callbackProcessingTimer.nsecsElapsed();
                        recordPhase6fTiming(elapsedNs, videoCallbackProcessingLastMs,
                            videoCallbackProcessingAverageMs, videoCallbackProcessingMaxMs,
                            videoCallbackProcessingSamples);
                        if (outcome == 1) {
                            recordPhase6fTiming(elapsedNs, acceptedCallbackLastMs,
                                acceptedCallbackAverageMs, acceptedCallbackMaxMs,
                                acceptedCallbackSamples);
                        } else if (outcome == 0) {
                            recordPhase6fTiming(elapsedNs, skippedCallbackLastMs,
                                skippedCallbackAverageMs, skippedCallbackMaxMs,
                                skippedCallbackSamples);
                        } else {
                            ++videoConversionFailures;
                        }
                    };
                    ++videoFramesReceived;
                    if (videoFramesReceived == 1) {
                        videoProfilingClock.start();
                        previewPaintEvents = 0;
                        previewVideoUpdateRequests = 0;
                        previewVideoUpdateRequestsCoalesced = 0;
                        previewMaxVideoUpdatesBetweenPaints = 0;
                        lastPaintedVideoUpdateRequestCount = 0;
                        firstPendingVideoUpdateNs = -1;
                        lastPendingVideoUpdateNs = -1;
                        lastPreviewPaintNs = -1;
                    }
                    // Phase 6F.7: measure callback arrival cadence independently of PTS.
                    const qint64 callbackElapsedNs = videoCallbackClock.isValid()
                        ? videoCallbackClock.nsecsElapsed() : -1;
                    videoCallbackClock.restart();
                    if (callbackElapsedNs >= 0) {
                        videoCallbackIntervalLastMs = double(callbackElapsedNs) / 1000000.0;
                        videoCallbackIntervalMinMs = videoCallbackIntervalSamples == 0
                            ? videoCallbackIntervalLastMs
                            : qMin(videoCallbackIntervalMinMs, videoCallbackIntervalLastMs);
                        videoCallbackIntervalMaxMs = qMax(videoCallbackIntervalMaxMs, videoCallbackIntervalLastMs);
                        ++videoCallbackIntervalSamples;
                        videoCallbackIntervalAverageMs +=
                            (videoCallbackIntervalLastMs - videoCallbackIntervalAverageMs)
                            / double(videoCallbackIntervalSamples);
                        if (videoCallbackIntervalWindow.size() < 8192)
                            videoCallbackIntervalWindow.append(videoCallbackIntervalLastMs);
                        else {
                            videoCallbackIntervalWindow[videoCallbackIntervalWindowWriteIndex] =
                                videoCallbackIntervalLastMs;
                            videoCallbackIntervalWindowWriteIndex =
                                (videoCallbackIntervalWindowWriteIndex + 1) % 8192;
                        }
                        if (videoCallbackIntervalLastMs < 5.0) {
                            ++videoCallbackIntervalsUnder5;
                            ++videoCallbackFastRunLength;
                            if (videoCallbackFastRunLength == 2) ++videoCallbackBurstCount;
                            videoCallbackBurstMaxRun = qMax(videoCallbackBurstMaxRun,
                                videoCallbackFastRunLength);
                        } else {
                            videoCallbackFastRunLength = 0;
                        }
                        if (videoCallbackIntervalLastMs < 16.0) ++videoCallbackIntervalsUnder16;
                        else if (videoCallbackIntervalLastMs < 25.0) ++videoCallbackIntervals16To25;
                        else if (videoCallbackIntervalLastMs < 33.0) ++videoCallbackIntervals25To33;
                        else ++videoCallbackIntervalsOver33;
                    }
                    // Phase 6F.6: observe source presentation timestamps before the
                    // preview throttle. Metadata only; no frame mapping or copying.
                    const qint64 framePtsUs = frame.startTime();
                    const qreal sourceRate = frame.streamFrameRate();
                    if (sourceRate > 0.0) videoSourceFrameRate = sourceRate;
                    qint64 currentPtsIntervalUs = -1;
                    if (framePtsUs >= 0) {
                        if (lastVideoPtsUs >= 0) {
                            const qint64 intervalUs = framePtsUs - lastVideoPtsUs;
                            currentPtsIntervalUs = intervalUs;
                            if (intervalUs > 0) {
                                videoPtsIntervalLastMs = intervalUs / 1000.0;
                                videoPtsIntervalMinMs = videoPtsIntervalSamples == 0
                                    ? videoPtsIntervalLastMs : qMin(videoPtsIntervalMinMs, videoPtsIntervalLastMs);
                                videoPtsIntervalMaxMs = qMax(videoPtsIntervalMaxMs, videoPtsIntervalLastMs);
                                ++videoPtsIntervalSamples;
                                videoPtsIntervalAverageMs += (videoPtsIntervalLastMs - videoPtsIntervalAverageMs)
                                    / double(videoPtsIntervalSamples);
                                if (intervalUs > 50000) ++videoPtsGapsOver50ms;
                                if (intervalUs > 100000) ++videoPtsGapsOver100ms;
                            } else if (intervalUs == 0) {
                                ++videoPtsDuplicate;
                            } else {
                                ++videoPtsNonMonotonic;
                            }
                        }
                        lastVideoPtsUs = framePtsUs;
                    } else {
                        ++videoPtsUnavailable;
                    }
                    if (callbackElapsedNs >= 0 && currentPtsIntervalUs > 0) {
                        const double ptsIntervalMs = currentPtsIntervalUs / 1000.0;
                        const double arrivalVsPtsMs = double(callbackElapsedNs) / 1000000.0
                            - ptsIntervalMs;
                        videoArrivalPtsDeltaLastMs = arrivalVsPtsMs;
                        videoArrivalPtsDeltaMinMs = videoArrivalPtsDeltaSamples == 0
                            ? arrivalVsPtsMs : qMin(videoArrivalPtsDeltaMinMs, arrivalVsPtsMs);
                        videoArrivalPtsDeltaMaxMs = qMax(videoArrivalPtsDeltaMaxMs, arrivalVsPtsMs);
                        ++videoArrivalPtsDeltaSamples;
                        videoArrivalPtsDeltaAverageMs +=
                            (arrivalVsPtsMs - videoArrivalPtsDeltaAverageMs)
                            / double(videoArrivalPtsDeltaSamples);
                        if (double(callbackElapsedNs) / 1000000.0 < 5.0) {
                            if (currentPtsIntervalUs < 20000) ++videoBurstPtsUnder20;
                            else if (currentPtsIntervalUs < 30000) ++videoBurstPts20To30;
                            else ++videoBurstPtsAtLeast30;
                        }
                    }
                    // Phase 6F.9: pace accepted preview frames by source PTS, not
                    // callback arrival time. A burst can deliver several frames close
                    // together; compare each frame with the last frame actually shown.
                    constexpr qint64 targetPreviewIntervalUs = 33300; // ~30 FPS; tolerates 16.666 ms timestamp rounding
                    bool acceptedByPts = false;
                    bool acceptedByFallback = false;
                    if (framePtsUs >= 0) {
                        if (lastPresentedVideoPtsUs >= 0) {
                            const qint64 sincePresentedUs = framePtsUs - lastPresentedVideoPtsUs;
                            if (sincePresentedUs > 0 && sincePresentedUs < targetPreviewIntervalUs) {
                                ++videoFramesThrottled;
                                if (sincePresentedUs < 20000)
                                    ++videoThrottledPtsUnder20;
                                else if (sincePresentedUs < 30000)
                                    ++videoThrottledPts20To30;
                                else
                                    ++videoThrottledPtsOver30;
                                finishCallbackProcessing(0);
                                return;
                            }
                            if (sincePresentedUs == 0) {
                                ++videoFramesThrottled;
                                ++videoDuplicatePtsSkipped;
                                ++videoThrottledPtsUnknown;
                                finishCallbackProcessing(0);
                                return;
                            }
                            if (sincePresentedUs < 0)
                                ++videoPtsTimelineResets;
                        }
                        acceptedByPts = true;
                    } else {
                        ++videoFramesWithoutPts;
                        // Fallback only for sources that do not provide usable PTS.
                        if (frameClock.isValid() && frameClock.elapsed() < 33) {
                            ++videoFramesThrottled;
                            ++videoThrottledPtsUnknown;
                            finishCallbackProcessing(0);
                            return;
                        }
                        acceptedByFallback = true;
                    }

                    // Phase 6F.5: inspect metadata only. Do not map the frame here:
                    // mapping can force GPU-backed buffers into CPU-readable memory
                    // and perturb the conversion timing being measured.
                    videoPixelFormat = QVideoFrameFormat::pixelFormatToString(frame.pixelFormat());
                    videoFrameWidth = frame.size().width();
                    videoFrameHeight = frame.size().height();
                    videoPlaneCount = frame.planeCount();
                    switch (frame.handleType()) {
                    case QVideoFrame::NoHandle:
                        videoHandleType = QStringLiteral("NoHandle");
                        ++videoNoHandleFrames;
                        break;
                    case QVideoFrame::RhiTextureHandle:
                        videoHandleType = QStringLiteral("RhiTextureHandle");
                        ++videoRhiTextureFrames;
                        break;
                    default:
                        videoHandleType = QStringLiteral("Other");
                        ++videoOtherHandleFrames;
                        break;
                    }

                    QElapsedTimer conversionTimer;
                    conversionTimer.start();
                    QImage image = frame.toImage();
                    recordPhase6fTiming(conversionTimer.nsecsElapsed(),
                        videoConvertLastMs, videoConvertAverageMs,
                        videoConvertMaxMs, videoConvertSamples);
                    appendPhase6fSample(videoConvertLastMs, videoConvertTimingWindow, videoConvertTimingWindowWriteIndex);
                    if (image.isNull()) { finishCallbackProcessing(2); return; }
                    // Preview only: cap image size to reduce CPU painting cost.
                    const QSize limit(960, 540);
                    if (image.width() > limit.width() || image.height() > limit.height()) {
                        QElapsedTimer scaleTimer;
                        scaleTimer.start();
                        image = image.scaled(limit, Qt::KeepAspectRatio, Qt::FastTransformation);
                        recordPhase6fTiming(scaleTimer.nsecsElapsed(),
                            videoScaleLastMs, videoScaleAverageMs,
                            videoScaleMaxMs, videoScaleSamples);
                        appendPhase6fSample(videoScaleLastMs, videoScaleTimingWindow, videoScaleTimingWindowWriteIndex);
                    }
                    // Commit the pacing baseline only after conversion succeeds,
                    // so a failed QImage conversion cannot advance the preview timeline.
                    if (acceptedByPts) {
                        ++videoFramesPacedByPts;
                        lastPresentedVideoPtsUs = framePtsUs;
                        frameClock.restart();
                    } else if (acceptedByFallback) {
                        ++videoFramesFallbackPaced;
                        lastPresentedVideoPtsUs = -1;
                        frameClock.restart();
                    }
                    ++videoFramesAccepted;
                    videoImage = std::move(image);
                    // Record precisely the image that the Preview widget owns,
                    // rather than the frame last seen by QVideoSink.
                    committedFrameStartUs=framePtsUs;
                    committedFrameEndUs=frame.endTime();
                    committedFrameRate=frame.streamFrameRate();
                    gpuBackgroundDirty = true;
                    ++previewVideoUpdateRequests;
                    if (videoProfilingClock.isValid()) {
                        const qint64 requestNs = videoProfilingClock.nsecsElapsed();
                        if (firstPendingVideoUpdateNs < 0)
                            firstPendingVideoUpdateNs = requestNs;
                        lastPendingVideoUpdateNs = requestNs;
                    }
                    update();
                    if(imageCommittedCallback)
                        imageCommittedCallback(committedFrameStartUs,
                            committedFrameEndUs,committedFrameRate);
                    finishCallbackProcessing(1);
                });
    }
    QVideoSink *getVideoSink() const { return videoSink; }
    // This image came from the promoted decoder's actual private sink,
    // not the Proxy/LRU. The transport validated its exact interval and
    // paused clock before transferring ownership. Do not map it again.
    void commitPromotedFrame(const QImage &image,qint64 startUs,qint64 endUs,double rate)
    {
        clearTimelineSeekImage();clearTimelineBoundaryHold();
        timelineBlank=false;timelineBlankReason.clear();
        videoImage=image;cachedGpuBackground=QImage();gpuBackgroundDirty=true;
        committedFrameStartUs=startUs;committedFrameEndUs=endUs;committedFrameRate=rate;
        lastVideoPtsUs=lastPresentedVideoPtsUs=startUs;
        frameClock.restart();videoCallbackClock.invalidate();
        presentationTracePending=true;update();
        if(imageCommittedCallback)imageCommittedCallback(startUs,endUs,rate);
    }
    void setImageCommittedCallback(std::function<void(qint64,qint64,double)> cb)
    {
        imageCommittedCallback=std::move(cb);
    }
    bool committedFrameMetadata(qint64 &startUs,qint64 &endUs,double &rate) const
    {
        if(videoImage.isNull())return false;
        startUs=committedFrameStartUs;
        endUs=committedFrameEndUs;
        rate=committedFrameRate;
        return true;
    }
    QImage committedFrameImage() const { return videoImage; }
    // Presentation-only cache hit. Never assign it to videoImage, the sink,
    // pacing timestamps or committed-frame metadata; the real decoder must
    // still satisfy its existing seek gate before Timeline Play can resume.
    void setTimelineSeekImage(const QImage &image,qint64 targetMs,qint64 ptsUs,
                              const QElapsedTimer &requestClock,int maxVisibleMs=0,quint64 requestId=0)
    {
        if(!timelineBlank || image.isNull())return;
        const auto token=++seekImageGeneration;
        timelineSeekImage=image;seekCacheTargetMs=targetMs;seekCachePtsUs=ptsUs;
        seekCachePaintClock=requestClock;seekCacheRequestId=requestId;
        gpuBackgroundDirty=true;presentationTracePending=true;update();
        if(maxVisibleMs>0)QTimer::singleShot(maxVisibleMs,Qt::PreciseTimer,this,[this,token]{
            if(token==seekImageGeneration && hasTimelineSeekImage())clearTimelineSeekImage();
        });
    }
    bool hasTimelineSeekImage() const {return timelineBlank && !timelineSeekImage.isNull();}
    const QImage &displayedVideoImage() const
    {
        return hasTimelineSeekImage()?timelineSeekImage:videoImage;
    }
    void clearTimelineSeekImage()
    {
        if(timelineSeekImage.isNull())return;
        ++seekImageGeneration;timelineSeekImage=QImage();seekCachePaintClock.invalidate();seekCacheRequestId=0;
        gpuBackgroundDirty=true;presentationTracePending=true;update();
    }
    bool adoptCachedSinkFrameAt(qint64 targetMs)
    {
        if(!videoImage.isNull() || !videoSink)return false;
        const auto frame=videoSink->videoFrame();
        // Never adopt unknown-time or out-of-range frames from a previous
        // decoding position. Only the caller can check the current source URL.
        if(!frame.isValid() || frame.startTime()<0)return false;
        if(!WfsPreviewSeek::frameCovers(targetMs,frame.startTime(),
                frame.endTime(),frame.streamFrameRate()) &&
           !WfsPreviewSeek::nextFrameNearSeek(targetMs,frame.startTime(),
                frame.streamFrameRate()))return false;
        QImage image=frame.toImage();
        if(image.isNull())return false;
        const QSize limit(960,540);
        if(image.width()>limit.width() || image.height()>limit.height())
            image=image.scaled(limit,Qt::KeepAspectRatio,Qt::FastTransformation);
        videoImage=std::move(image);
        committedFrameStartUs=frame.startTime();
        committedFrameEndUs=frame.endTime();
        committedFrameRate=frame.streamFrameRate();
        lastVideoPtsUs=lastPresentedVideoPtsUs=frame.startTime();
        frameClock.restart();gpuBackgroundDirty=true;
        update();
        qInfo().noquote()<<"WFS-PREVIEW adopted-cached-sink-image"
            <<"targetMs="<<targetMs<<"imagePtsUs="<<committedFrameStartUs;
        if(imageCommittedCallback)
            imageCommittedCallback(committedFrameStartUs,committedFrameEndUs,
                committedFrameRate);
        return true;
    }
    // A Timeline discontinuity must not display a cached frame from the
    // previous clip or leave the native swap-chain child covering a gap.
    void setTimelineVideoFrame(const WfsAnimation::VideoFrame &frame)
    {
        if(timelineVideoFrame==frame)return;
        timelineVideoFrame=frame;gpuBackgroundDirty=true;update();
    }
    void setTimelineEffectLayers(bool scheduled,bool spectrumVisible,const QVector<WfsTimelineSpectrum::Layer> &layers)
    {
        const bool scheduleChanged=scheduledEffects!=scheduled;
        bool changed=scheduleChanged || timelineSpectrumVisible!=spectrumVisible ||
            timelineSpectrumLayers.size()!=layers.size();
        if(scheduled && layers.size()==1 && layers.first().settings.mode==1){
            changed=changed || timelineSpectrumLayers.size()!=1 ||
                timelineSpectrumLayers.first().settings.linesTime!=layers.first().settings.linesTime ||
                timelineSpectrumLayers.first().settings.linesLevel!=layers.first().settings.linesLevel;
        }
        scheduledEffects=scheduled;timelineSpectrumVisible=spectrumVisible;timelineSpectrumLayers=layers;
        if(scheduleChanged)refreshAmbientTimer();
        if(scheduled){
            motionTimer->stop();
            // Timeline owns displayed Spectrum and overlay state. Raw
            // setBands() only supplies band presence for non-Spectrum gaps.
            const auto nextBands=layers.isEmpty()?targetBands:layers.first().bands;
            const auto nextPeaks=layers.isEmpty()?QVector<float>{}:layers.first().peaks;
            changed=changed || bands!=nextBands || peakLevels!=nextPeaks;
            bands=nextBands;peakLevels=nextPeaks;peakTicks.clear();
            if(layers.size()==1){
                const auto &settings=layers.first().settings;
                // Do not request extra paints for phases unused by this mode.
                changed=changed || ((settings.mode==1?settings.linesGradient:settings.gradient)
                    && gradientPhase!=settings.gradientPhase);
                gradientPhase=settings.gradientPhase;curvePhase=settings.curvePhase;
            }
        }
        if(changed || (scheduled && layers.size()>1))update();
    }
    void setTimelineOverlayFrame(const WfsTimelineOverlay::Frame &frame)
    {
        if(frame==timelineOverlayFrame)return;
        // Video paints can consume the exact latest clip clock. Only request
        // extra animation paints on the shared grid (or an actual state/seek
        // change), not every 20ms transport tick. Glow is composed separately.
        const bool repaint=timelineStillPresentation || frame.grid!=timelineOverlayFrame.grid ||
            !frame.sameState(timelineOverlayFrame);
        if(!frame.sameBackground(timelineOverlayFrame))gpuBackgroundDirty=true;
        timelineOverlayFrame=frame;
        if(repaint)update();
    }
    // Paused Timeline frames still use GPU composition for Bars/Particles,
    // but are presented by Qt with a current-frame readback, not a native HWND.
    void setTimelineStillPresentation(bool still)
    {
        if(timelineStillPresentation==still)return;
        timelineStillPresentation=still;
        gpuBackgroundDirty=true;
        presentationTracePending=true;
#ifdef Q_OS_WIN
        if(still)hideNativePreviewSurfaces();
#endif
        update();
        qInfo().noquote()<<"WFS-PREVIEW timeline-still="<<still;
    }
    // Capture a bounded, presentation-only image BEFORE the transport resets
    // the outgoing clip's effects, animation, image or native surface.
    // Never insert this image into videoImage or the committed-frame metadata.
    void holdTimelineBoundaryFrame()
    {
        clearTimelineBoundaryHold();
        if(timelineBlank || videoImage.isNull() || width()<2 || height()<2)return;
        QSize snapshotSize=size();
        if(snapshotSize.width()>960 || snapshotSize.height()>540)
            snapshotSize=snapshotSize.scaled(QSize(960,540),Qt::KeepAspectRatio);
        if(snapshotSize.width()<2 || snapshotSize.height()<2)return;
        QImage snapshot(snapshotSize,QImage::Format_ARGB32_Premultiplied);
        if(snapshot.isNull())return;
        snapshot.fill(Qt::black);
        QPainter p(&snapshot);
        if(!p.isActive())return;
        p.setRenderHint(QPainter::Antialiasing,true);
        p.scale(qreal(snapshotSize.width())/width(),qreal(snapshotSize.height())/height());
        const QRectF canvas(rect());
        // Reuse the CPU composition only once per boundary. Do not read back
        // the native swap chain or change the normal Preview renderer.
        paintVideoBackground(p,canvas);
        if(timelineSpectrumVisible){
            if(scheduledEffects && timelineSpectrumLayers.size()>1){
                for(auto it=timelineSpectrumLayers.crbegin();it!=timelineSpectrumLayers.crend();++it)
                    if(!it->bands.isEmpty())
                        SpectrumRenderer::paint(p,canvas,it->bands,it->settings,
                            it->settings.peakHold?it->peaks:QVector<float>{});
            }else if(!bands.isEmpty()){
                SpectrumRenderer::paint(p,canvas,bands,currentRenderSettings(),peakLevels);
            }
        }
        p.end();
        boundaryHoldImage=std::move(snapshot);
        boundaryHoldClock.restart();
        qInfo().noquote()<<"WFS-PREVIEW boundary-hold-start";
        // Context-bound callback: old callbacks cannot clear a newer, young
        // snapshot. A retry never restarts the clock or extends the hold.
        QTimer::singleShot(WfsBoundaryHold::maxHoldMs,Qt::PreciseTimer,this,[this]{
            if(boundaryHoldClock.isValid() &&
               boundaryHoldClock.elapsed()>=WfsBoundaryHold::maxHoldMs)
                clearTimelineBoundaryHold();
        });
    }
    void clearTimelineBoundaryHold()
    {
        const bool hadImage=!boundaryHoldImage.isNull();
        boundaryHoldImage=QImage();
        boundaryHoldClock.invalidate();
        if(hadImage)update();
    }
    void setTimelineBlank(bool blank, const QString &reason, bool resetFrame,
                          bool preserveBoundaryHold=false)
    {
        clearTimelineSeekImage();
        if(!blank || !preserveBoundaryHold)clearTimelineBoundaryHold();
        if(timelineBlank!=blank){
            gpuBackgroundDirty=true;
            presentationTracePending=true;
        }
        timelineBlank=blank;timelineBlankReason=reason;
        if(blank && resetFrame){
            videoImage=QImage();cachedGpuBackground=QImage();gpuBackgroundDirty=true;
            committedFrameStartUs=committedFrameEndUs=-1;committedFrameRate=0;
            lastVideoPtsUs=lastPresentedVideoPtsUs=-1;frameClock.invalidate();
        }
#ifdef Q_OS_WIN
        // Hide the native child before the Qt backing-store paint starts,
        // even for an unchanged source position with a retained QImage.
        if(blank)hideNativePreviewSurfaces();
#endif
        update();
    }
    // Only called at a project boundary. Normal Pause, seek and clip
    // promotion intentionally keep their existing presentation state.
    void resetProjectPresentation()
    {
        setTimelineBlank(true,QString(),true);
        // Do not leave Source mode in Timeline Loading/blank mode.
        setTimelineBlank(false,QString(),false);
        setTimelineStillPresentation(false);
        setTimelineEffectLayers(false,false,{});
        setTimelineOverlayFrame({});
        setTimelineVideoFrame({});
        setBands(QVector<float>());
        frameZoomEnergy=frameShakeEnergy=framePulseEnergy=bokehSmoothedEnergy=0.0;
        gradientPhase=curvePhase=0.0;sourceLinesTime=sourceLinesLevel=0.0;
        effectOverlayRenderer.reset();effectClock.restart();
        videoCallbackClock.invalidate();
        firstPendingVideoUpdateNs=lastPendingVideoUpdateNs=-1;
        videoSourceFrameRate=0.0;
        presentationTracePending=true;gpuBackgroundDirty=true;
        update();
    }
    QJsonObject projectPresentationSnapshot() const
    {
        QJsonObject state{
            {"committed",!videoImage.isNull()},
            {"committedPtsUs",committedFrameStartUs},
            {"videoPayloadBytes",qint64(videoImage.sizeInBytes())},
            {"seekPayloadBytes",qint64(timelineSeekImage.sizeInBytes())},
            {"holdPayloadBytes",qint64(boundaryHoldImage.sizeInBytes())},
            {"backgroundPayloadBytes",qint64(cachedGpuBackground.sizeInBytes())},
            {"sinkFrameValid",videoSink && videoSink->videoFrame().isValid()},
            {"timelineBlank",timelineBlank},{"timelineStill",timelineStillPresentation}};
#ifdef Q_OS_WIN
        state.insert("nativeVisible",nativePreviewHwnd &&
            (GetWindowLongPtrW(nativePreviewHwnd,GWL_STYLE)&WS_VISIBLE)!=0);
        state.insert("nativeHudVisible",nativeHudVisible);
#endif
        return state;
    }
    ~SpectrumDisplay() override
    {
#ifdef Q_OS_WIN
        GpuRenderer::instance().disableNativePresentation();
        if (nativeHudHwnd && IsWindow(nativeHudHwnd)) DestroyWindow(nativeHudHwnd);
        nativeHudHwnd = nullptr;
        if (nativePreviewHwnd && IsWindow(nativePreviewHwnd)) DestroyWindow(nativePreviewHwnd);
        nativePreviewHwnd = nullptr;
#endif
    }

    void setBands(const QVector<float> &values)
    {
        if (values.isEmpty()) {
            motionTimer->stop();
            targetBands.clear();
            bands.clear();
            peakLevels.clear();
            peakTicks.clear();
            // Clear the Glow envelope immediately when the audio stream stops.
            frameGradientEnergy = 0.0;
            frameEnergyBaseline = 0.0;
            previousFullEnergy = 0.0;
            update();
            return;
        }
        targetBands = values;
        if (targetBands.size() > 64) targetBands.resize(64);
        if (scheduledEffects) {
            motionTimer->stop();
            // Shared project-time state already supplies the envelopes.
            // Preserve raw band presence for non-Spectrum overlays in gaps.
            if (timelineSpectrumLayers.isEmpty() && bands!=targetBands) {
                bands=targetBands;peakLevels.clear();update();
            }
            return;
        }
        // React to prominent energy peaks across the entire spectrum, not bass alone.
        qreal energySum = 0.0;
        for (float sample : targetBands) {
            const qreal v = qBound(0.0, qreal(sample), 1.0);
            energySum += v * v;
        }
        const qreal fullEnergy = targetBands.isEmpty()
            ? 0.0 : qBound(0.0, qSqrt(energySum / targetBands.size()) * 2.4, 1.0);
        // Adaptive loudness baseline distinguishes rhythmic accents from sustained sound.
        const qreal baselineRate = fullEnergy > frameEnergyBaseline ? 0.035 : 0.012;
        frameEnergyBaseline += (fullEnergy - frameEnergyBaseline) * baselineRate;
        const qreal positiveOnset = qMax(0.0, fullEnergy - previousFullEnergy);
        previousFullEnergy = fullEnergy;
        const qreal prominence = qMax(0.0, fullEnergy - frameEnergyBaseline);
        const qreal transient = qBound(0.0, prominence * 2.4 + positiveOnset * 2.0, 1.0);
        const auto motionEnvelope = [transient](qreal previous, int smoothing, bool shake) {
            const qreal smooth = qBound(0, smoothing, 100) / 100.0;
            const qreal attack = shake ? (0.85 - smooth * 0.25)
                                       : (0.70 - smooth * 0.27);
            const qreal release = shake ? (0.42 - smooth * 0.31)
                                        : (0.26 - smooth * 0.20);
            const qreal response = transient > previous ? attack : release;
            return previous + (transient - previous) * response;
        };
        frameZoomEnergy = motionEnvelope(frameZoomEnergy, zoomSmoothing, false);
        frameShakeEnergy = motionEnvelope(frameShakeEnergy, shakeSmoothing, true);

        // Exposure pulse and edge glow continue to use broad musical energy.
        const qreal rawEnergy = fullEnergy;
        const auto smoothEnergy = [rawEnergy](qreal previous, int smoothing) {
            const qreal response = 1.0 - (qBound(0, smoothing, 100) / 100.0) * 0.90;
            return previous + (rawEnergy - previous) * response;
        };
        framePulseEnergy = smoothEnergy(framePulseEnergy, pulseSmoothing);
        frameGradientEnergy = smoothEnergy(frameGradientEnergy, edgeSmoothing);
        // Do not rebuild the full-size background for ordinary Spectrum animation.
        // Only audio-reactive background effects consume these smoothed energy values.
        if (hasAudioReactiveBackgroundEffects()) gpuBackgroundDirty = true;
        if (bands.size() != targetBands.size()) {
            bands = targetBands; // First sample: no ramp from stale values.
            peakLevels = targetBands;
            peakTicks.fill(0, bands.size());
            update();
        }
        if (!motionTimer->isActive()) motionTimer->start();
    }
    void setMessage(const QString &text) { message = text; update(); }
    void setVisualMode(int mode)
    {
        const int nextMode = qBound(0, mode, 4);
        if (visualMode != nextMode) resetPhase6fRenderStats();
        visualMode = nextMode;
        update();
    }
    void setPosition(int x, int y) { positionX = qBound(0, x, 100); positionY = qBound(0, y, 100); update(); }
    void setOpacityPercent(int value) { opacityPercent = qBound(0, value, 100); update(); }
    void setForceCpuFallback(bool enabled)
    {
        if (forceCpuFallback != enabled) {
            resetPhase6fRenderStats();
            // CPU fallback no longer builds a GPU background. Rebuild it
            // when switching back, even if no new video frame arrives.
            gpuBackgroundDirty=true;
        }
        forceCpuFallback = enabled;
#ifdef Q_OS_WIN
        if(enabled && nativePreviewHwnd && IsWindowVisible(nativePreviewHwnd))
            hideNativePreviewSurfaces();
#endif
        presentationTracePending=true;
        update();
    }
    QString diagnosticsText() const
    {
        const QString modeName = visualMode == 0 ? QStringLiteral("Bars")
            : visualMode == 1 ? QStringLiteral("Waveform")
            : visualMode == 2 ? QStringLiteral("Circular")
            : visualMode == 3 ? QStringLiteral("Filled")
                              : QStringLiteral("Dancing Particles");
        const QString cpuStats = QStringLiteral(
            "Phase 6F CPU preview profiling (since preview start)\n"
            "Mode: %1 | paint FPS (rolling ~1 s): %2 | paint last/avg/max: %3 / %4 / %5 ms | samples: %6\n"
            "Video frames: received %7 | accepted %8 | skipped by PTS pacing/fallback %9\n"
            "QVideoFrame to QImage: last/avg/max %10 / %11 / %12 ms | samples: %13\n"
            "Video downscale: last/avg/max %14 / %15 / %16 ms | samples: %17\n"
            "Visualizer scene preparation: last/avg/max %18 / %19 / %20 ms | samples: %21\n"
            "Cached video background rebuild: last/avg/max %22 / %23 / %24 ms | builds: %25\n"
            "Qt SpectrumRenderer paint: last/avg/max %26 / %27 / %28 ms | samples: %29\n"
            "Background routes (since renderer reset): direct Qt paints %30 | native backing blits %31\n\n")
            .arg(modeName)
            .arg(measuredFps, 0, 'f', 1)
            .arg(paintLastMs, 0, 'f', 3)
            .arg(paintAverageMs, 0, 'f', 3)
            .arg(paintMaxMs, 0, 'f', 3)
            .arg(paintSamples)
            .arg(videoFramesReceived).arg(videoFramesAccepted).arg(videoFramesThrottled)
            .arg(videoConvertLastMs, 0, 'f', 3)
            .arg(videoConvertAverageMs, 0, 'f', 3)
            .arg(videoConvertMaxMs, 0, 'f', 3)
            .arg(videoConvertSamples)
            .arg(videoScaleLastMs, 0, 'f', 3)
            .arg(videoScaleAverageMs, 0, 'f', 3)
            .arg(videoScaleMaxMs, 0, 'f', 3)
            .arg(videoScaleSamples)
            .arg(scenePrepLastMs, 0, 'f', 3)
            .arg(scenePrepAverageMs, 0, 'f', 3)
            .arg(scenePrepMaxMs, 0, 'f', 3)
            .arg(scenePrepSamples)
            .arg(backgroundBuildLastMs, 0, 'f', 3)
            .arg(backgroundBuildAverageMs, 0, 'f', 3)
            .arg(backgroundBuildMaxMs, 0, 'f', 3)
            .arg(gpuBackgroundBuilds)
            .arg(qtSpectrumLastMs, 0, 'f', 3)
            .arg(qtSpectrumAverageMs, 0, 'f', 3)
            .arg(qtSpectrumMaxMs, 0, 'f', 3)
            .arg(qtSpectrumSamples)
            .arg(qtBackgroundPaints)
            .arg(nativeBackgroundBlits);
        const double profileSeconds = videoProfilingClock.isValid()
            ? qMax(0.001, videoProfilingClock.elapsed() / 1000.0) : 0.001;
        const double callbackFps = videoCallbackIntervalSamples > 0
            ? double(videoFramesReceived - 1) / profileSeconds : 0.0;
        const double acceptedFps = double(videoFramesAccepted) / profileSeconds;
        const double actualPaintFps = double(previewPaintEvents) / profileSeconds;
        const double updateRequestFps = double(previewVideoUpdateRequests) / profileSeconds;
        const QString pipelineHandoffStats = QStringLiteral(
            "Phase 6F.13 preview pipeline handoff (cumulative; rolling P95/P99 window max 4096)\n"
            "QVideoFrame::toImage last/avg/max: %1 / %2 / %3 ms | P95/P99: %21 / %22 ms | samples: %4\n"
            "QImage scale last/avg/max: %5 / %6 / %7 ms | P95/P99: %23 / %24 ms | samples: %8\n"
            "D3D11 render call CPU wall last/avg/max: %9 / %10 / %11 ms | samples: %12\n"
            "QPainter GPU composite blit last/avg/max: %13 / %14 / %15 ms | samples: %16\n"
            "QWidget paintEvent total last/avg/max: %17 / %18 / %19 ms | samples: %20\n")
            .arg(videoConvertLastMs, 0, 'f', 3).arg(videoConvertAverageMs, 0, 'f', 3)
            .arg(videoConvertMaxMs, 0, 'f', 3).arg(videoConvertSamples)
            .arg(videoScaleLastMs, 0, 'f', 3).arg(videoScaleAverageMs, 0, 'f', 3)
            .arg(videoScaleMaxMs, 0, 'f', 3).arg(videoScaleSamples)
            .arg(gpuRenderCallLastMs, 0, 'f', 3).arg(gpuRenderCallAverageMs, 0, 'f', 3)
            .arg(gpuRenderCallMaxMs, 0, 'f', 3).arg(gpuRenderCallSamples)
            .arg(gpuCompositeBlitLastMs, 0, 'f', 3).arg(gpuCompositeBlitAverageMs, 0, 'f', 3)
            .arg(gpuCompositeBlitMaxMs, 0, 'f', 3).arg(gpuCompositeBlitSamples)
            .arg(paintLastMs, 0, 'f', 3).arg(paintAverageMs, 0, 'f', 3)
            .arg(paintMaxMs, 0, 'f', 3).arg(paintSamples)
            .arg(phase6fPercentile(videoConvertTimingWindow, 95), 0, 'f', 3)
            .arg(phase6fPercentile(videoConvertTimingWindow, 99), 0, 'f', 3)
            .arg(phase6fPercentile(videoScaleTimingWindow, 95), 0, 'f', 3)
            .arg(phase6fPercentile(videoScaleTimingWindow, 99), 0, 'f', 3);
        const QString presentationStats = QStringLiteral(
            "Phase 6F.10 actual preview presentation (same window: %1 s)\n"
            "Video update() requests: %2 (%3 FPS) | QWidget paintEvent calls: %4 (%5 FPS)\n"
            "Video update requests coalesced before paint: %6 | max requests between paints: %7\n"
            "Paint events / video update requests: %8%\n")
            .arg(profileSeconds, 0, 'f', 1)
            .arg(previewVideoUpdateRequests)
            .arg(updateRequestFps, 0, 'f', 2)
            .arg(previewPaintEvents)
            .arg(actualPaintFps, 0, 'f', 2)
            .arg(previewVideoUpdateRequestsCoalesced)
            .arg(previewMaxVideoUpdatesBetweenPaints)
            .arg(previewVideoUpdateRequests > 0
                ? 100.0 * double(previewPaintEvents) / double(previewVideoUpdateRequests)
                : 0.0, 0, 'f', 1);
        const QString guiWorkloadStats = QStringLiteral(
            "Phase 6F.11 GUI-thread workload (callback outcome timing)\n"
            "Accepted callback work last/avg/max: %1 / %2 / %3 ms | samples: %4\n"
            "Skipped callback work last/avg/max: %5 / %6 / %7 ms | samples: %8\n"
            "QVideoFrame::toImage failures: %9\n"
            "Phase 6F.11 update-to-paint latency\n"
            "Oldest pending update to paint last/avg/max: %10 / %11 / %12 ms | samples: %13\n"
            "Newest update to paint last/max: %14 / %15 ms\n"
            "Paint-to-paint interval last/avg/max: %16 / %17 / %18 ms | samples: %19\n")
            .arg(acceptedCallbackLastMs, 0, 'f', 3)
            .arg(acceptedCallbackAverageMs, 0, 'f', 3)
            .arg(acceptedCallbackMaxMs, 0, 'f', 3)
            .arg(acceptedCallbackSamples)
            .arg(skippedCallbackLastMs, 0, 'f', 3)
            .arg(skippedCallbackAverageMs, 0, 'f', 3)
            .arg(skippedCallbackMaxMs, 0, 'f', 3)
            .arg(skippedCallbackSamples)
            .arg(videoConversionFailures)
            .arg(updateToPaintOldestLastMs, 0, 'f', 3)
            .arg(updateToPaintOldestAverageMs, 0, 'f', 3)
            .arg(updateToPaintOldestMaxMs, 0, 'f', 3)
            .arg(updateToPaintSamples)
            .arg(updateToPaintNewestLastMs, 0, 'f', 3)
            .arg(updateToPaintNewestMaxMs, 0, 'f', 3)
            .arg(previewPaintGapLastMs, 0, 'f', 3)
            .arg(previewPaintGapAverageMs, 0, 'f', 3)
            .arg(previewPaintGapMaxMs, 0, 'f', 3)
            .arg(previewPaintGapSamples);
        QVector<double> sortedCallbackIntervals = videoCallbackIntervalWindow;
        std::sort(sortedCallbackIntervals.begin(), sortedCallbackIntervals.end());
        const auto callbackPercentile = [&sortedCallbackIntervals](double percentile) {
            if (sortedCallbackIntervals.isEmpty()) return 0.0;
            const int index = qBound(0, int(std::ceil(percentile
                * sortedCallbackIntervals.size())) - 1, sortedCallbackIntervals.size() - 1);
            return sortedCallbackIntervals[index];
        };
        const QString callbackStats = QStringLiteral(
            "Phase 6F.8 callback burst & processing-gap analysis\n"
            "Callback interval P50/P90/P95/P99: %1 / %2 / %3 / %4 ms | window samples: %5\n"
            "Callback intervals <5 ms: %6 | burst groups (2+ consecutive): %7 | max consecutive: %8\n"
            "Callback processing last/avg/max: %9 / %10 / %11 ms | samples: %12\n"
            "Arrival interval minus PTS interval last/avg/min/max: %13 / %14 / %15 / %16 ms | samples: %17\n"
            "Fast callback (<5 ms) with PTS interval: <20 ms %18 | 20–30 ms %19 | >=30 ms %20\n"
            "Callback interval last/avg/min/max: %21 / %22 / %23 / %24 ms | total samples: %25\n"
            "Callback intervals: <16 ms %26 | 16–25 ms %27 | 25–33 ms %28 | >33 ms %29\n"
            "Approx. callback FPS: %30 | accepted preview FPS: %31 | elapsed: %32 s\n"
            "Skipped by interval since last presented PTS: <20 ms %33 | 20–30 ms %34 | >=30 ms %35 | duplicate/unknown %36\n"
            "Pacing decisions: PTS accepted %37 | no-PTS fallback accepted %38 | duplicate PTS skipped %39 | PTS timeline resets %40 | frames without PTS %41 | target interval 33.300 ms\n\n")
            .arg(callbackPercentile(0.50), 0, 'f', 3)
            .arg(callbackPercentile(0.90), 0, 'f', 3)
            .arg(callbackPercentile(0.95), 0, 'f', 3)
            .arg(callbackPercentile(0.99), 0, 'f', 3)
            .arg(sortedCallbackIntervals.size())
            .arg(videoCallbackIntervalsUnder5).arg(videoCallbackBurstCount)
            .arg(videoCallbackBurstMaxRun)
            .arg(videoCallbackProcessingLastMs, 0, 'f', 3)
            .arg(videoCallbackProcessingAverageMs, 0, 'f', 3)
            .arg(videoCallbackProcessingMaxMs, 0, 'f', 3)
            .arg(videoCallbackProcessingSamples)
            .arg(videoArrivalPtsDeltaLastMs, 0, 'f', 3)
            .arg(videoArrivalPtsDeltaAverageMs, 0, 'f', 3)
            .arg(videoArrivalPtsDeltaSamples ? videoArrivalPtsDeltaMinMs : 0.0, 0, 'f', 3)
            .arg(videoArrivalPtsDeltaMaxMs, 0, 'f', 3)
            .arg(videoArrivalPtsDeltaSamples)
            .arg(videoBurstPtsUnder20).arg(videoBurstPts20To30).arg(videoBurstPtsAtLeast30)
            .arg(videoCallbackIntervalLastMs, 0, 'f', 3)
            .arg(videoCallbackIntervalAverageMs, 0, 'f', 3)
            .arg(videoCallbackIntervalSamples ? videoCallbackIntervalMinMs : 0.0, 0, 'f', 3)
            .arg(videoCallbackIntervalMaxMs, 0, 'f', 3)
            .arg(videoCallbackIntervalSamples)
            .arg(videoCallbackIntervalsUnder16).arg(videoCallbackIntervals16To25)
            .arg(videoCallbackIntervals25To33).arg(videoCallbackIntervalsOver33)
            .arg(callbackFps, 0, 'f', 2).arg(acceptedFps, 0, 'f', 2)
            .arg(profileSeconds, 0, 'f', 1)
            .arg(videoThrottledPtsUnder20).arg(videoThrottledPts20To30)
            .arg(videoThrottledPtsOver30).arg(videoThrottledPtsUnknown)
            .arg(videoFramesPacedByPts).arg(videoFramesFallbackPaced)
            .arg(videoDuplicatePtsSkipped).arg(videoPtsTimelineResets)
            .arg(videoFramesWithoutPts);
        const QString videoFrameDetails = QStringLiteral(
            "Phase 6F.6 temporal cadence profiling (QVideoFrame PTS; metadata only)\n"
            "Source frame rate metadata: %1 FPS | PTS interval last/avg/min/max: %2 / %3 / %4 / %5 ms | samples: %6\n"
            "PTS gaps >50 ms: %7 | >100 ms: %8 | duplicate: %9 | non-monotonic: %10 | unavailable: %11\n"
            "Phase 6F.5 native frame capability audit (metadata only; no map)\n"
            "Frame format: %12 | size: %13 x %14 | planes: %15\n"
            "Handle type: %16 | NoHandle frames: %17 | RhiTextureHandle frames: %18 | other: %19\n\n")
            .arg(videoSourceFrameRate, 0, 'f', 3)
            .arg(videoPtsIntervalLastMs, 0, 'f', 3)
            .arg(videoPtsIntervalAverageMs, 0, 'f', 3)
            .arg(videoPtsIntervalSamples ? videoPtsIntervalMinMs : 0.0, 0, 'f', 3)
            .arg(videoPtsIntervalMaxMs, 0, 'f', 3)
            .arg(videoPtsIntervalSamples)
            .arg(videoPtsGapsOver50ms).arg(videoPtsGapsOver100ms)
            .arg(videoPtsDuplicate).arg(videoPtsNonMonotonic).arg(videoPtsUnavailable)
            .arg(videoPixelFormat)
            .arg(videoFrameWidth).arg(videoFrameHeight).arg(videoPlaneCount)
            .arg(videoHandleType)
            .arg(videoNoHandleFrames).arg(videoRhiTextureFrames).arg(videoOtherHandleFrames);
        const EffectOverlayRenderer::GlowProfile glowStats =
            EffectOverlayRenderer::glowProfile();
        const QString glowProfileStats = QStringLiteral(
            "Glow profiling (Preview thread; CPU painter time, shared texture cache)\\n"
            "Paint last/avg/max: %1 / %2 / %3 ms | samples: %4\\n"
            "Cached texture builds: %5 | cache hits: %6\\n")
            .arg(glowStats.lastMs, 0, 'f', 4)
            .arg(glowStats.averageMs, 0, 'f', 4)
            .arg(glowStats.maxMs, 0, 'f', 4)
            .arg(glowStats.samples)
            .arg(glowStats.textureBuilds)
            .arg(glowStats.cacheHits);
        return QStringLiteral("Preview mode: %1\nMeasured paint rate: %2 FPS\n\n%3%4\n%5\n\n%6")
            .arg(forceCpuFallback ? QStringLiteral("CPU fallback (QPainter)")
                                  : QStringLiteral("Hybrid GPU (D3D11; native presentation when supported)"))
            .arg(measuredFps, 0, 'f', 1)
            .arg(cpuStats + glowProfileStats)
            .arg(pipelineHandoffStats + callbackStats + presentationStats + guiWorkloadStats)
            .arg(videoFrameDetails)
            .arg(GpuRenderer::instance().diagnostics());
    }
    void setScalePercent(int value) { scalePercent = qBound(20, value, 100); update(); }
    void setColumnCount(int value) { columnCount = qBound(8, value, 128); update(); }
    void setHeightPercent(int value) { heightPercent = qBound(10, value, 200); update(); }
    void setThicknessPercent(int value) { thicknessPercent = qBound(10, value, 100); update(); }
    void setGlowPercent(int value) { glowPercent = qBound(0, value, 100); update(); }
    void setGlowRadius(int value) { glowRadius = qBound(0, value, 100); update(); }
    void setGlowIntensity(int value) { glowIntensity = qBound(0, value, 100); update(); }
    void setPeakHoldEnabled(bool enabled) { peakHoldEnabled = enabled; peakLevels = bands; peakTicks.fill(0, bands.size()); update(); }
    void setGradientSpeed(int value) { gradientSpeed = qBound(0, value, 100); update(); }
    void advanceGradient(qreal seconds)
    {
        if(scheduledEffects){update();return;}
        bool changed = false;
        if (useGradient && gradientSpeed > 0) {
            gradientPhase = std::fmod(gradientPhase + seconds * gradientSpeed / 100.0 * 0.45, 2.0);
            changed = true;
        }
        if (curveTravelSpeed > 0) {
            curvePhase = std::fmod(curvePhase + seconds * curveTravelSpeed / 100.0 * 0.42, 1.0);
            changed = true;
        }
        if (changed) update();
    }
    bool usesLines() const{return visualMode==1;}
    int linesPointCount() const{return linesParams.points;}
    void setLinesParameters(const SpectrumRenderSettings &settings){
        linesParams=settings.lines;linesColorA=settings.linesColorA;linesColorB=settings.linesColorB;
        linesGradient=settings.linesGradient;update();
    }
    void setSourceLinesSample(double time,double level){
        if(sourceLinesTime==time && sourceLinesLevel==level)return;
        sourceLinesTime=time;sourceLinesLevel=level;
        if(!scheduledEffects && visualMode==1)update();
    }
    void setCurveTravelSpeed(int value) { curveTravelSpeed = qBound(0, value, 100); update(); }
    void setCurveReleaseSpeed(int value) { curveReleaseSpeed = qBound(0, value, 100); update(); }
    void setSpectrumParticleSize(int value) { spectrumParticleSize = qBound(1, value, 100); update(); }
    void setSolidColor(const QColor &color) { if (color.isValid()) solidColor = color; update(); }
    void setUseGradient(bool enabled) { useGradient = enabled; update(); }
    bool isGradientEnabled() const { return useGradient; }
    QColor getSolidColor() const { return solidColor; }
    QVector<QPair<qreal, QColor>> getGradientStops() const { return gradientStops; }
    void setGradientStops(const QVector<QPair<qreal,QColor>> &v) {
        if(v.size()<2) return;
        gradientStops=v; selectedStopIndex=qBound(0,selectedStopIndex,v.size()-1); update();
    }
    void setInterpolation(int mode) { interpolation=qBound(0,mode,2); update(); }

    void setAudioZoomEnabled(bool enabled) { audioZoomEnabled = enabled; gpuBackgroundDirty = true; update(); }
    void setAudioZoomAmount(int value) { zoomAmount = qBound(0, value, 100); gpuBackgroundDirty = true; update(); }
    void setAudioZoomSensitivity(int value) { zoomSensitivity = qBound(0, value, 100); gpuBackgroundDirty = true; update(); }
    void setAudioZoomSmoothing(int value) { zoomSmoothing = qBound(0, value, 100); gpuBackgroundDirty = true; update(); }

    void setAudioShakeEnabled(bool enabled) { audioShakeEnabled = enabled; gpuBackgroundDirty = true; update(); }
    void setAudioShakeAmount(int value) { shakeAmount = qBound(0, value, 100); gpuBackgroundDirty = true; update(); }
    void setAudioShakeSpeed(int value) { shakeSpeed = qBound(0, value, 100); gpuBackgroundDirty = true; update(); }
    void setAudioShakeHorizontal(int value) { shakeHorizontal = qBound(0, value, 100); gpuBackgroundDirty = true; update(); }
    void setAudioShakeVertical(int value) { shakeVertical = qBound(0, value, 100); gpuBackgroundDirty = true; update(); }
    void setAudioShakeSensitivity(int value) { shakeSensitivity = qBound(0, value, 100); gpuBackgroundDirty = true; update(); }
    void setAudioShakeSmoothing(int value) { shakeSmoothing = qBound(0, value, 100); gpuBackgroundDirty = true; update(); }

    void setExposurePulseEnabled(bool enabled) { exposurePulseEnabled = enabled; gpuBackgroundDirty = true; update(); }
    void setExposureZoomAmount(int value) { pulseZoomAmount = qBound(0, value, 100); gpuBackgroundDirty = true; update(); }
    void setExposureBrightnessAmount(int value) { pulseBrightnessAmount = qBound(0, value, 100); gpuBackgroundDirty = true; update(); }
    void setExposureSensitivity(int value) { pulseSensitivity = qBound(0, value, 100); gpuBackgroundDirty = true; update(); }
    void setExposureSmoothing(int value) { pulseSmoothing = qBound(0, value, 100); gpuBackgroundDirty = true; update(); }

    void setBokehEnabled(bool enabled) {
        bokehEnabled = enabled; refreshAmbientTimer();
        gpuBackgroundDirty = true; update();
    }
    void setBokehCount(int value) { bokehCount = qBound(4, value, 100); gpuBackgroundDirty = true; update(); }
    void setBokehSize(int value) { bokehSize = qBound(1, value, 100); gpuBackgroundDirty = true; update(); }
    void setBokehSpeed(int value) {
        bokehSpeed = qBound(0, value, 100);
        refreshAmbientTimer();
        gpuBackgroundDirty = true; update();
    }
    void setBokehOpacity(int value) { bokehOpacity = qBound(0, value, 100); gpuBackgroundDirty = true; update(); }
    void setBokehAudioReactive(bool enabled) {
        bokehAudioReactive = enabled;
        refreshAmbientTimer();
        gpuBackgroundDirty = true; update();
    }
    void setBokehSensitivity(int value) { bokehSensitivity = qBound(0, value, 100); gpuBackgroundDirty = true; update(); }
    void setBokehShape(int value) { bokehShape = qBound(0, value, 2); bokehSprite = QImage(); gpuBackgroundDirty = true; update(); }
    void setBokehBlur(int value) { bokehBlur = qBound(0, value, 100); bokehSprite = QImage(); gpuBackgroundDirty = true; update(); }
    void setBokehGlow(int value) { bokehGlow = qBound(0, value, 100); bokehSprite = QImage(); gpuBackgroundDirty = true; update(); }
    void setBokehDepth(int value) { bokehDepth = qBound(0, value, 100); gpuBackgroundDirty = true; update(); }
    void setBokehTwinkle(int value) {
        bokehTwinkle = qBound(0, value, 100);
        refreshAmbientTimer();
        gpuBackgroundDirty = true; update();
    }
    void setBokehAudioSmoothing(int value) { bokehAudioSmoothing = qBound(0, value, 100); gpuBackgroundDirty = true; update(); }
    void setBokehDirection(int value) { bokehDirection = qBound(0, value, 3); gpuBackgroundDirty = true; update(); }
    void setBokehGradientEnabled(bool enabled) { bokehGradientEnabled = enabled; bokehSprite = QImage(); gpuBackgroundDirty = true; update(); }
    QColor getBokehColor() const { return bokehColor; }
    QColor getBokehSecondaryColor() const { return bokehSecondaryColor; }
    void setBokehSecondaryColor(const QColor &color) {
        if (color.isValid()) { bokehSecondaryColor = color; bokehSprite = QImage(); gpuBackgroundDirty = true; update(); }
    }
    void setBokehColor(const QColor &color) {
        if (color.isValid()) { bokehColor = color; bokehSprite = QImage(); gpuBackgroundDirty = true; update(); }
    }

    void setRainGlassEnabled(bool v) { rainGlassEnabled = v; refreshAmbientTimer(); gpuBackgroundDirty = true; update(); }
    void setRainGlassCount(int v) { rainCount = qBound(1, v, 180); gpuBackgroundDirty = true; update(); }
    void setRainGlassSize(int v) { rainSize = qBound(1, v, 100); gpuBackgroundDirty = true; update(); }
    void setRainGlassSpeed(int v) { rainSpeed = qBound(0, v, 100); refreshAmbientTimer(); gpuBackgroundDirty = true; update(); }
    void setRainGlassOpacity(int v) { rainOpacity = qBound(0, v, 100); gpuBackgroundDirty = true; update(); }
    void setRainGlassStreakLength(int v) { rainStreakLength = qBound(0, v, 100); gpuBackgroundDirty = true; update(); }
    void setRainGlassAudioReactive(bool v) { rainAudioReactive = v; refreshAmbientTimer(); gpuBackgroundDirty = true; update(); }
    void setRainGlassSensitivity(int v) { rainSensitivity = qBound(0, v, 100); gpuBackgroundDirty = true; update(); }
    void setParticlesEnabled(bool v) { particlesEnabled = v; refreshAmbientTimer(); gpuBackgroundDirty = true; update(); }
    void setParticleCount(int v) { particleCount = qBound(1, v, 180); gpuBackgroundDirty = true; update(); }
    void setParticleSize(int v) { particleSize = qBound(1, v, 100); gpuBackgroundDirty = true; update(); }
    void setParticleSpeed(int v) { particleSpeed = qBound(0, v, 100); refreshAmbientTimer(); gpuBackgroundDirty = true; update(); }
    void setParticleOpacity(int v) { particleOpacity = qBound(0, v, 100); gpuBackgroundDirty = true; update(); }
    void setParticleGlow(int v) { particleGlow = qBound(0, v, 100); effectOverlayRenderer.reset(); gpuBackgroundDirty = true; update(); }
    void setParticleTwinkle(int v) { particleTwinkle = qBound(0, v, 100); refreshAmbientTimer(); gpuBackgroundDirty = true; update(); }
    void setParticlesAudioReactive(bool v) { particlesAudioReactive = v; refreshAmbientTimer(); gpuBackgroundDirty = true; update(); }
    void setParticleSensitivity(int v) { particleSensitivity = qBound(0, v, 100); gpuBackgroundDirty = true; update(); }
    void setParticleRandomMotion(bool v) { particleRandomMotion = v; gpuBackgroundDirty = true; update(); }

    void setEdgeGlowEnabled(bool enabled) { edgeGlowEnabled = enabled; update(); }
    void setEdgeGlowOpacity(int value) { edgeOpacity = qBound(0, value, 100); update(); }
    void setEdgeGlowSpread(int value) { edgeSpread = qBound(5, value, 20); update(); }
    void setEdgeGlowGradientSpeed(int value) { edgeGradientSpeed = qBound(0, value, 100); update(); }
    void setEdgeGlowSensitivity(int value) { edgeSensitivity = qBound(0, value, 100); update(); }
    void setEdgeGlowSmoothing(int value) { edgeSmoothing = qBound(0, value, 100); update(); }
    void setEdgeGlowColors(const QColor &a, const QColor &b, const QColor &c, const QColor &d) {
        if (a.isValid()) edgeColors[0] = a;
        if (b.isValid()) edgeColors[1] = b;
        if (c.isValid()) edgeColors[2] = c;
        if (d.isValid()) edgeColors[3] = d;
        edgeGlowGradientStops = {{0.0, edgeColors[0]}, {0.33, edgeColors[1]},
                                 {0.66, edgeColors[2]}, {1.0, edgeColors[3]}};
        gpuBackgroundDirty = true;
        update();
    }
    void setEdgeGlowGradientStops(const QVector<QPair<qreal, QColor>> &stops) {
        if (stops.size() < 2) return;
        edgeGlowGradientStops = stops;
        for (int i = 0; i < 4; ++i) {
            const qreal t = i / 3.0;
            int j = 0;
            while (j + 1 < stops.size() && stops[j + 1].first < t) ++j;
            const int k = qMin(j + 1, stops.size() - 1);
            const qreal span = qMax<qreal>(0.0001, stops[k].first - stops[j].first);
            const qreal u = qBound(0.0, (t - stops[j].first) / span, 1.0);
            edgeColors[i] = QColor::fromRgbF(
                stops[j].second.redF() * (1-u) + stops[k].second.redF() * u,
                stops[j].second.greenF() * (1-u) + stops[k].second.greenF() * u,
                stops[j].second.blueF() * (1-u) + stops[k].second.blueF() * u);
        }
        gpuBackgroundDirty = true;
        update();
    }

    void addGradientStop()
    {
        qreal newPos = 0.5;
        if (gradientStops.size() >= 2) {
            int index = qBound(0, selectedStopIndex, gradientStops.size() - 2);
            newPos = (gradientStops[index].first + gradientStops[index + 1].first) / 2.0;
        }
        QColor c = colorAt(newPos);
        gradientStops.push_back({newPos, c});
        std::sort(gradientStops.begin(), gradientStops.end(),
                  [](const auto &a, const auto &b) { return a.first < b.first; });
        selectedStopIndex = 0;
        for (int i = 0; i < gradientStops.size(); ++i)
            if (qAbs(gradientStops[i].first - newPos) < 0.0001) selectedStopIndex = i;
        update();
    }
    bool removeGradientStop(int index)
    {
        if (gradientStops.size() <= 2 || index < 0 || index >= gradientStops.size()) return false;
        gradientStops.removeAt(index);
        selectedStopIndex = qBound(0, index, gradientStops.size() - 1);
        update();
        return true;
    }
    void setGradientStopColor(int index, const QColor &color)
    {
        if (color.isValid() && index >= 0 && index < gradientStops.size()) {
            gradientStops[index].second = color;
            update();
        }
    }
    int selectedStopIndex = 0;
    SpectrumRenderSettings exportSettings() const { return currentRenderSettings(); }
    int exportGradientSpeed() const { return gradientSpeed; }
    EffectOverlaySettings exportEffectSettings() const
    {
        EffectOverlaySettings s;
        s.rainGlassEnabled = rainGlassEnabled; s.rainCount = rainCount;
        s.rainSize = rainSize; s.rainSpeed = rainSpeed; s.rainOpacity = rainOpacity;
        s.rainStreakLength = rainStreakLength; s.rainAudioReactive = rainAudioReactive;
        s.rainAudioSensitivity = rainSensitivity;
        s.particlesEnabled = particlesEnabled; s.particleCount = particleCount;
        s.particleSize = particleSize; s.particleSpeed = particleSpeed;
        s.particleOpacity = particleOpacity; s.particleGlow = particleGlow;
        s.particleTwinkle = particleTwinkle; s.particlesAudioReactive = particlesAudioReactive;
        s.particleSensitivity = particleSensitivity;
        s.particleRandomMotion = particleRandomMotion;
        s.glowEnabled = edgeGlowEnabled; s.glowOpacity = edgeOpacity;
        s.glowRadius = edgeSpread; s.glowSensitivity = edgeSensitivity;
        s.glowGradientSpeed = edgeGradientSpeed;
        s.glowSmoothing = edgeSmoothing;
        for (int i = 0; i < 4; ++i) s.glowColors[i] = edgeColors[i];
        s.glowGradientStops = edgeGlowGradientStops;
        return s;
    }

    BokehExportSettings exportBokehSettings() const
    {
        BokehExportSettings settings;
        settings.enabled = bokehEnabled;
        settings.audioReactive = bokehAudioReactive;
        settings.count = bokehCount;
        settings.size = bokehSize;
        settings.speed = bokehSpeed;
        settings.opacity = bokehOpacity;
        settings.sensitivity = bokehSensitivity;
        settings.color = bokehColor;
        settings.secondaryColor = bokehSecondaryColor;
        settings.gradientEnabled = bokehGradientEnabled;
        settings.shape = bokehShape;
        settings.blur = bokehBlur;
        settings.glow = bokehGlow;
        settings.depth = bokehDepth;
        settings.direction = bokehDirection;
        settings.twinkle = bokehTwinkle;
        settings.audioSmoothing = bokehAudioSmoothing;
        settings.pulseSmoothing = pulseSmoothing;
        return settings;
    }

private:
    qreal effectLevel(qreal smoothed, int sensitivity) const
    {
        const qreal gain = 0.25 + qBound(0, sensitivity, 100) / 50.0;
        return qBound(0.0, smoothed * gain, 1.0);
    }

    using OverlayKind=WfsTimelineOverlay::Kind;
    qreal overlayEnergy(OverlayKind kind,qreal legacy) const
    {
        return scheduledEffects?timelineOverlayFrame.at(kind).energy:legacy;
    }
    qreal overlayTime(OverlayKind kind) const
    {
        return scheduledEffects?timelineOverlayFrame.at(kind).seconds():
            (effectClock.isValid()?effectClock.elapsed()/1000.0:0.0);
    }
    void paintBokeh(QPainter &painter, const QRectF &area)
    {
        if (!bokehEnabled || area.isEmpty() || bokehOpacity == 0) return;
        const qreal t=overlayTime(OverlayKind::Bokeh);
        const qreal energy=bokehAudioReactive?overlayEnergy(OverlayKind::Bokeh,bokehSmoothedEnergy):0.0;
        const auto settings=exportBokehSettings();

        // Timeline already prepares a Qt background for native GPU Spectrum.
        // Composite the same cached sprites as Export into that background:
        // no stale asynchronous Bokeh image, extra full-frame readback, or
        // different shape on Pause. Legacy Source circular GPU route remains.
        if (!scheduledEffects && bokehShape==0 && !bokehGradientEnabled) {
            QVector<QRectF> gpuBounds;QVector<QColor> gpuColors;
            gpuBounds.reserve(bokehCount);gpuColors.reserve(bokehCount);
            WfsOverlayVisual::forEachBokeh(area.width(),area.height(),WfsBokehVisual::motion(settings),t,energy,
                [&](const WfsOverlayVisual::BokehParticle &particle){
                    gpuBounds.push_back(QRectF(particle.x,particle.y,particle.diameter,particle.diameter));
                    QColor color=bokehColor;color.setAlphaF(particle.opacity);gpuColors.push_back(color);
                });
            QImage overlay;
            if (GpuRenderer::instance().renderBokehCircles(qMax(1,qRound(area.width())),
                    qMax(1,qRound(area.height())),gpuBounds,gpuColors,bokehBlur,&overlay)) {
                painter.save();painter.setClipRect(area);
                painter.drawImage(area.topLeft(),overlay);painter.restore();return;
            }
        }
        WfsBokehVisual::paint(painter,area,settings,t,energy,bokehSprite);
    }

    QRectF videoTarget(const QRectF &canvas) const
    {
        if(timelineBlank && !hasTimelineSeekImage())return canvas;
        const auto &image=displayedVideoImage();
        if(image.isNull() || canvas.width()<2 || canvas.height()<2)return {};
        const QSizeF sourceSize(image.size());
        const qreal scale=qMin(canvas.width()/sourceSize.width(),canvas.height()/sourceSize.height());
        const QSizeF fitted(sourceSize.width()*scale,sourceSize.height()*scale);
        return QRectF(canvas.center()-QPointF(fitted.width()/2,fitted.height()/2),fitted);
    }
    void paintVideoBackground(QPainter &painter, const QRectF &canvas, bool includeGlow = true)
    {
        if(timelineBlank && !hasTimelineSeekImage()){
            painter.fillRect(canvas,Qt::black);
            if(!scheduledEffects || bands.isEmpty())return;
            const auto settings=currentEffectOverlaySettings();
            paintBokeh(painter,canvas);
            effectOverlayRenderer.paintRainGlass(painter,canvas,settings,
                overlayTime(OverlayKind::Rain),overlayEnergy(OverlayKind::Rain,framePulseEnergy));
            effectOverlayRenderer.paintParticles(painter,canvas,settings,
                overlayTime(OverlayKind::Particles),overlayEnergy(OverlayKind::Particles,framePulseEnergy));
            if(includeGlow)EffectOverlayRenderer::paintGlow(painter,canvas,settings,
                overlayEnergy(OverlayKind::Glow,frameGradientEnergy),overlayTime(OverlayKind::Glow));
            return;
        }
        // Timeline export initializes its canvas to black, including letterbox
        // regions. Keep the legacy Source Preview workspace tint.
        painter.fillRect(canvas,scheduledEffects?QColor(Qt::black):QColor("#101114"));
        const QRectF target=videoTarget(canvas);
        if(target.isEmpty())return;

        qreal zoom = 1.0;
        if (audioZoomEnabled)
            zoom += 0.16 * (zoomAmount / 100.0) *
                    effectLevel(overlayEnergy(OverlayKind::Zoom,frameZoomEnergy), zoomSensitivity);
        if (exposurePulseEnabled)
            zoom += 0.10 * (pulseZoomAmount / 100.0) *
                    effectLevel(overlayEnergy(OverlayKind::Pulse,framePulseEnergy), pulseSensitivity);

        const qreal shakeLevel = audioShakeEnabled
            ? effectLevel(overlayEnergy(OverlayKind::Shake,frameShakeEnergy), shakeSensitivity) * (shakeAmount / 100.0)
            : 0.0;
        const qreal time = overlayTime(OverlayKind::Shake);
        const qreal shakePhase = time * (1.0 + shakeSpeed * 0.22);
        const qreal shakeX = qSin(shakePhase * 6.28318530718) *
                             target.width() * 0.025 * shakeLevel * (shakeHorizontal / 100.0);
        const qreal shakeY = qCos(shakePhase * 7.3) *
                             target.height() * 0.025 * shakeLevel * (shakeVertical / 100.0);

        if (audioShakeEnabled && shakeLevel > 0.001)
            zoom = qMax(zoom, 1.055); // Overscan prevents black edges during shake.

        painter.save();
        const auto &transform=timelineVideoFrame;
        const bool transformed=!(transform==WfsAnimation::VideoFrame{});
        if(transformed)painter.fillRect(canvas,Qt::black);
        painter.setClipRect(transformed?canvas:target);
        if(transform.transition==1 && transform.level<1){
            QRectF reveal=canvas;reveal.setWidth(canvas.width()*transform.level);
            painter.setClipRect(reveal,Qt::IntersectClip);
        }
        painter.setOpacity(painter.opacity()*transform.opacity/100.0*
            (transform.transition==0?transform.level:1.0));
        painter.translate(target.center().x() + shakeX + canvas.width()*transform.x/100.0,
                          target.center().y() + shakeY + canvas.height()*transform.y/100.0);
        painter.rotate(transform.rotation);
        painter.scale(zoom*transform.scale/100.0, zoom*transform.scale/100.0);
        painter.translate(-target.center().x(), -target.center().y());
        painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
        painter.drawImage(target, displayedVideoImage());
        painter.restore();

        paintBokeh(painter, target);
        const EffectOverlaySettings overlaySettings = currentEffectOverlaySettings();
        effectOverlayRenderer.paintRainGlass(painter,target,overlaySettings,
            overlayTime(OverlayKind::Rain),overlayEnergy(OverlayKind::Rain,framePulseEnergy));
        effectOverlayRenderer.paintParticles(painter,target,overlaySettings,
            overlayTime(OverlayKind::Particles),overlayEnergy(OverlayKind::Particles,framePulseEnergy));

        if (exposurePulseEnabled) {
            const qreal level = effectLevel(overlayEnergy(OverlayKind::Pulse,framePulseEnergy), pulseSensitivity);
            const qreal alpha = 0.28 * (pulseBrightnessAmount / 100.0) * level;
            if (alpha > 0.001) {
                painter.save();
                painter.setClipRect(target);
                painter.fillRect(target, QColor(255, 255, 255,
                    qBound(0, qRound(alpha * 255.0), 72)));
                painter.restore();
            }
        }

        if (includeGlow) {
            EffectOverlayRenderer::paintGlow(painter, target,
                overlaySettings, overlayEnergy(OverlayKind::Glow,frameGradientEnergy),
                overlayTime(OverlayKind::Glow));
        }
    }

protected:
#ifdef Q_OS_WIN
    bool event(QEvent *event) override
    {
        const bool nativeHandleChanged = event->type() == QEvent::WinIdChange;
        const bool handled = QWidget::event(event);
        if (nativeHandleChanged) {
            GpuRenderer::instance().disableNativePresentation();
            if (nativeHudHwnd && IsWindow(nativeHudHwnd)) DestroyWindow(nativeHudHwnd);
            if (nativePreviewHwnd && IsWindow(nativePreviewHwnd)) DestroyWindow(nativePreviewHwnd);
            nativeHudHwnd = nullptr;
            nativePreviewHwnd = nullptr;
            nativeHudVisible = false;
            nativeHudWidth = 0;
            nativeHudLastText.clear();
            nativeHudRefreshClock.invalidate();
            if (isVisible()) ensureNativePreviewWindow();
        }
        return handled;
    }
    void showEvent(QShowEvent *event) override
    {
        QWidget::showEvent(event);
        if (window() && window() != this) window()->installEventFilter(this);
        ensureNativePreviewWindow();
    }
    void hideEvent(QHideEvent *event) override
    {
        QWidget::hideEvent(event);
        hideNativePreviewSurfaces();
    }
    void resizeEvent(QResizeEvent *event) override
    {
        QWidget::resizeEvent(event);
        if (nativePreviewHwnd)
            SetWindowPos(nativePreviewHwnd, HWND_TOP, 0, 0, width(), height(), SWP_NOACTIVATE);
        if (nativeHudHwnd && nativePreviewHwnd && width() > 40) {
            const int hudWidth = qMin(width() - 16, 640);
            nativeHudWidth = hudWidth;
            SetWindowPos(nativeHudHwnd, HWND_TOP, 8, 8, hudWidth, 28,
                         SWP_NOACTIVATE | SWP_NOZORDER);
        }
    }
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (watched == window() && event->type() == QEvent::WindowStateChange) {
            QWidget *topLevel = qobject_cast<QWidget *>(watched);
            if (topLevel && topLevel->isMinimized()) {
                hideNativePreviewSurfaces();
            } else if (topLevel && topLevel->isVisible()) {
                ensureNativePreviewWindow();
                update();
            }
        }
        return QWidget::eventFilter(watched, event);
    }
#endif
    void paintEvent(QPaintEvent *) override
    {
        QElapsedTimer paintTimer;
        paintTimer.start();
        ++diagnosticFrameCount;
        if (videoProfilingClock.isValid()) {
            ++previewPaintEvents;
            const qint64 paintStartNs = videoProfilingClock.nsecsElapsed();
            if (lastPreviewPaintNs >= 0) {
                recordPhase6fTiming(paintStartNs - lastPreviewPaintNs,
                    previewPaintGapLastMs, previewPaintGapAverageMs,
                    previewPaintGapMaxMs, previewPaintGapSamples);
            }
            lastPreviewPaintNs = paintStartNs;
            if (firstPendingVideoUpdateNs >= 0) {
                const qint64 oldestLatencyNs = qMax<qint64>(0, paintStartNs - firstPendingVideoUpdateNs);
                const qint64 newestLatencyNs = qMax<qint64>(0, paintStartNs - lastPendingVideoUpdateNs);
                recordPhase6fTiming(oldestLatencyNs, updateToPaintOldestLastMs,
                    updateToPaintOldestAverageMs, updateToPaintOldestMaxMs,
                    updateToPaintSamples);
                updateToPaintNewestLastMs = newestLatencyNs / 1000000.0;
                updateToPaintNewestMaxMs = qMax(updateToPaintNewestMaxMs, updateToPaintNewestLastMs);
                firstPendingVideoUpdateNs = -1;
                lastPendingVideoUpdateNs = -1;
            }
            const quint64 updatesSinceLastPaint =
                previewVideoUpdateRequests - lastPaintedVideoUpdateRequestCount;
            if (updatesSinceLastPaint > 1)
                previewVideoUpdateRequestsCoalesced += updatesSinceLastPaint - 1;
            previewMaxVideoUpdatesBetweenPaints = qMax(
                previewMaxVideoUpdatesBetweenPaints, updatesSinceLastPaint);
            lastPaintedVideoUpdateRequestCount = previewVideoUpdateRequests;
        }
        if (!diagnosticsClock.isValid()) diagnosticsClock.start();
        else if (diagnosticsClock.elapsed() >= 1000) {
            measuredFps = diagnosticFrameCount * 1000.0 / diagnosticsClock.elapsed();
            diagnosticFrameCount = 0;
            diagnosticsClock.restart();
        }
        // Phase 6E: DXGI presents into a dedicated native child HWND rather
        // than the Qt-owned widget surface. Qt paints the fallback path; the
        // compact native HUD is a separate child above the swap-chain surface.

        // Select the paint route before building any GPU scene or background.
        // Empty/special/CPU Spectrum paths must not pay for unused GPU prep.
        const bool specialSpectrum=!timelineSpectrumVisible ||
            (scheduledEffects && timelineSpectrumLayers.size()>1);
        const bool gpuSpectrumMode=visualMode==0 || visualMode==4;
        const bool gpuSpectrumPaint=!specialSpectrum && gpuSpectrumMode &&
            !forceCpuFallback && !bands.isEmpty() && width()>=2 && height()>=2;
#ifdef Q_OS_WIN
        const bool nativeVisibleAtPaintStart =
            nativePreviewHwnd && IsWindowVisible(nativePreviewHwnd);
        if (nativePreviewHwnd && (!gpuSpectrumPaint || timelineStillPresentation))
            hideNativePreviewSurfaces();
#endif
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setCompositionMode(QPainter::CompositionMode_SourceOver);
        // An outgoing snapshot is never proof of the new clip's frame.
        // While the actual transport remains Waiting, paint it instead of a
        // black Loading flash. Fall back to normal Loading after the deadline.
        if(WfsBoundaryHold::visible(timelineBlank,!boundaryHoldImage.isNull(),
                boundaryHoldClock.isValid()?boundaryHoldClock.elapsed():-1)){
            p.setRenderHint(QPainter::SmoothPixmapTransform,true);
            p.drawImage(rect(),boundaryHoldImage);
            recordPhase6fTiming(paintTimer.nsecsElapsed(),paintLastMs,paintAverageMs,paintMaxMs,paintSamples);
            return;
        }
        if(hasTimelineSeekImage() && seekCachePaintClock.isValid()){
            qInfo().noquote()<<"WFS-SEEK cache-paint-start"<<"requestId="<<seekCacheRequestId
                <<"targetMs="<<seekCacheTargetMs<<"imagePtsUs="<<seekCachePtsUs
                <<"requestToPaintStartMs="<<seekCachePaintClock.elapsed();
            seekCachePaintClock.invalidate();
        }
        const bool loadingPaint=timelineBlank && !hasTimelineSeekImage() && bands.isEmpty();
        if(loadingPaint!=lastTimelinePaintBlank ||
           (loadingPaint && (!timelinePaintTraceClock.isValid() || timelinePaintTraceClock.elapsed()>=1000))){
            lastTimelinePaintBlank=loadingPaint;
            timelinePaintTraceClock.restart();
            qInfo().noquote()<<"WFS-PREVIEW paint loading="<<loadingPaint
                <<"hasImage="<<!videoImage.isNull()
                <<"imagePtsUs="<<committedFrameStartUs;
        }
        if (loadingPaint) {
            p.fillRect(rect(),Qt::black);
            p.setPen(QColor(220,224,230));
            p.drawText(rect().adjusted(12,12,-12,-12),Qt::AlignCenter|Qt::TextWordWrap,timelineBlankReason);
            return;
        }
        // GPU composition already needs a complete opaque background.
        // Do not render the same video, transforms and effects to Qt first.
        // Direct Qt rendering remains available for non-GPU and failed paths.
        const auto paintQtBackground=[&](bool includeGlow){
            ++qtBackgroundPaints;
            paintVideoBackground(p,QRectF(rect()),includeGlow);
        };
        const auto paintQtMessage=[&]{
            if (!timelineBlank && !message.isEmpty()) {
                p.setPen(QColor(235,238,242,210));
                p.drawText(rect().adjusted(10,10,-10,-10),Qt::AlignCenter,message);
            }
        };
        if(!gpuSpectrumPaint)
            paintQtBackground(specialSpectrum || !(gpuSpectrumMode && !forceCpuFallback));
        if(specialSpectrum){
            // Multi-Spectrum composition uses the existing offscreen CPU renderer.
            // Top track is painted last. Single-layer rendering retains the GPU path.
            if(timelineSpectrumVisible)
                for(auto it=timelineSpectrumLayers.crbegin();it!=timelineSpectrumLayers.crend();++it)
                    if(!it->bands.isEmpty())
                        SpectrumRenderer::paint(p,QRectF(rect()),it->bands,it->settings,
                            it->settings.peakHold?it->peaks:QVector<float>{});
            if(!timelineBlank && videoImage.isNull() && !message.isEmpty()){
                p.setPen(QColor(235,238,242,210));
                p.drawText(rect().adjusted(10,10,-10,-10),Qt::AlignCenter|Qt::TextWordWrap,message);
            }
            if(!timelineBlank)tracePreviewPresentation("qt-special-spectrum");
            recordPhase6fTiming(paintTimer.nsecsElapsed(),paintLastMs,paintAverageMs,paintMaxMs,paintSamples);
            return;
        }
        if(!gpuSpectrumPaint)paintQtMessage();
        if (bands.isEmpty() || width() < 2 || height() < 2) {
            const QString idleHudText =
                QStringLiteral("Preview FPS: %1  |  ").arg(measuredFps, 0, 'f', 1)
                + (forceCpuFallback ? QStringLiteral("CPU fallback")
                    : GpuRenderer::instance().runtimeSummary());
            p.save();
            p.setOpacity(0.92);
            p.setFont(QFont(QStringLiteral("Consolas"), 9));
            p.setPen(QColor(230, 240, 245));
            p.setBrush(QColor(10, 14, 20, 205));
            const QRect hudRect(8, 8, qMin(width() - 16, 640), 28);
            if (hudRect.width() > 0 && hudRect.height() > 0) {
                p.drawRoundedRect(hudRect, 5, 5);
                p.drawText(hudRect.adjusted(8, 0, -6, 0),
                           Qt::AlignVCenter | Qt::AlignLeft, idleHudText);
            }
            p.restore();
            if(!timelineBlank)tracePreviewPresentation("qt-video-only");
            recordPhase6fTiming(paintTimer.nsecsElapsed(),
                paintLastMs, paintAverageMs, paintMaxMs, paintSamples);
            return;
        }

        p.save();
        if (gpuSpectrumPaint) { // Bars / Dancing Particles: shared D3D11 GPU path.
            QElapsedTimer scenePrepTimer;
            scenePrepTimer.start();
            const auto settings=currentRenderSettings();
            QVector<QRectF> gpuRects;
            QVector<QColor> gpuColors;
            QVector<qreal> gpuRadii;
            const int reserve=qBound(8,settings.columns,WfsSpectrumShapes::MaxColumns)*
                (visualMode==4?(settings.glow>0 && settings.glowIntensity>0?3:2):WfsSpectrumShapes::MaxShapesPerColumn);
            gpuRects.reserve(reserve);gpuColors.reserve(reserve);gpuRadii.reserve(reserve);
            // One quad per rounded bar, capsule stem, circle or halo.
            // The shared Export geometry also supplies identical colors.
            SpectrumRenderer::forEachShape(QRectF(rect()),bands,settings,peakLevels,
                [&](const QRectF &bounds,QColor color,qreal radius,WfsSpectrumShapes::Role){
                    color.setAlphaF(qBound(0.0,color.alphaF()*settings.opacity/100.0,1.0));
                    gpuRects.push_back(bounds);gpuColors.push_back(color);gpuRadii.push_back(radius);
                });
            // Phase 4A hybrid compositing: prepare a correctly letterboxed,
            // opaque background, upload it to D3D11 and draw bars on the same
            // render target. The final readback remains until native presentation.
            // Phase 4B.3: cache the CPU-prepared background. Spectrum/audio
            // updates repaint frequently, but the video image and stage size often
            // stay unchanged between video frames. Avoid allocating and repainting
            // this full-size image on every Spectrum tick.
            if (gpuBackgroundDirty || cachedGpuBackground.size() != size()
                || cachedGpuBackground.format() != QImage::Format_ARGB32) {
                QElapsedTimer backgroundBuildTimer;
                backgroundBuildTimer.start();
                cachedGpuBackground = QImage(size(), QImage::Format_ARGB32);
                if(!cachedGpuBackground.isNull()){
                    // paintVideoBackground fills the entire image, including
                    // letterboxing/blank, before applying video and effects.
                    QPainter bgPainter(&cachedGpuBackground);
                    bgPainter.setRenderHint(QPainter::Antialiasing, true);
                    paintVideoBackground(bgPainter, QRectF(cachedGpuBackground.rect()), false);
                    ++gpuBackgroundBuilds;
                }
                gpuBackgroundDirty = cachedGpuBackground.isNull();
                recordPhase6fTiming(backgroundBuildTimer.nsecsElapsed(),
                    backgroundBuildLastMs, backgroundBuildAverageMs,
                    backgroundBuildMaxMs, backgroundBuildSamples);
            }
            recordPhase6fTiming(scenePrepTimer.nsecsElapsed(),
                scenePrepLastMs, scenePrepAverageMs, scenePrepMaxMs, scenePrepSamples);
            QImage gpuComposite;
            bool nativeConfigured=false;
#ifdef Q_OS_WIN
            if (!forceCpuFallback && !timelineStillPresentation && nativePreviewHwnd) {
                nativeConfigured=GpuRenderer::instance().configureNativePresentation(
                    nativePreviewHwnd, width(), height());
                // Present must target a visible child. Do not advertise a
                // hidden/occluded first swap-chain frame as presented.
                if(nativeConfigured && !IsWindowVisible(nativePreviewHwnd))
                    ShowWindow(nativePreviewHwnd, SW_SHOWNA);
            }
#endif
            if (!nativeConfigured) GpuRenderer::instance().disableNativePresentation();
            const EffectOverlaySettings overlaySettings = currentEffectOverlaySettings();
            const qreal effectTime = overlayTime(OverlayKind::Glow);
            GpuGlowParams gpuGlow;
            const QRectF glowArea=videoTarget(QRectF(rect()));
            const auto glowFrame=EffectOverlayRenderer::prepareGlow(glowArea,overlaySettings,
                overlayEnergy(OverlayKind::Glow,frameGradientEnergy),effectTime);
            const GpuGlowParams *gpuGlowPtr=nullptr;
            if(!glowFrame.texture.isNull()){
                gpuGlow.strength=float(glowFrame.pose.strength);
                gpuGlow.inverseDiagonal=float(1.0/glowFrame.pose.diagonal);
                gpuGlow.cosAngle=float(glowFrame.pose.cosAngle);
                gpuGlow.sinAngle=float(glowFrame.pose.sinAngle);
                gpuGlow.width=float(glowArea.width());gpuGlow.height=float(glowArea.height());
                gpuGlow.left=float(glowArea.left());gpuGlow.top=float(glowArea.top());
                gpuGlowPtr=&gpuGlow;
            }
            QElapsedTimer gpuRenderCallTimer;
            gpuRenderCallTimer.start();
            const bool gpuRendered = !cachedGpuBackground.isNull() && GpuRenderer::instance().renderColoredRects(
                width(), height(), gpuRects, gpuColors, &gpuComposite, &cachedGpuBackground,
                nullptr, gpuGlowPtr, timelineStillPresentation, &gpuRadii, &glowFrame.texture);
            recordPhase6fTiming(gpuRenderCallTimer.nsecsElapsed(),
                gpuRenderCallLastMs, gpuRenderCallAverageMs,
                gpuRenderCallMaxMs, gpuRenderCallSamples);
#ifdef Q_OS_WIN
            const bool nativePresented = nativeConfigured && gpuRendered &&
                GpuRenderer::instance().nativePresentationActive();
            if (nativePreviewHwnd && !nativePresented) {
                // If the child covered the parent at paint entry, schedule
                // another Qt paint for the newly exposed region. Do not loop
                // when a hidden child is briefly shown for a failed Present.
                hideNativePreviewSurfaces(nativeVisibleAtPaintStart);
            }
#else
            const bool nativePresented = false;
#endif
            if (nativePresented) {
                // Keep the Qt backing surface current for any exposed region
                // without recomputing the video's scale, transforms or effects.
                // The native child still presents the complete GPU composite.
                p.setOpacity(1.0);
                p.drawImage(QPoint(0,0),cachedGpuBackground);
                ++nativeBackgroundBlits;
                paintQtMessage();
                tracePreviewPresentation("native-dxgi");
            } else if (gpuRendered && !gpuComposite.isNull()) {
                tracePreviewPresentation((timelineStillPresentation || nativeConfigured)
                    ? "gpu-current-readback" : "gpu-async-readback",
                    nativeConfigured ? GpuRenderer::instance().nativePresentationError() : QString());
                p.setOpacity(1.0);
                QElapsedTimer gpuCompositeBlitTimer;
                gpuCompositeBlitTimer.start();
                p.drawImage(QPoint(0, 0), gpuComposite);
                recordPhase6fTiming(gpuCompositeBlitTimer.nsecsElapsed(),
                    gpuCompositeBlitLastMs, gpuCompositeBlitAverageMs,
                    gpuCompositeBlitMaxMs, gpuCompositeBlitSamples);
            } else {
                tracePreviewPresentation("cpu-render-fallback",
                    GpuRenderer::instance().lastRenderError());
                // No successful GPU result: paint a current Qt background
                // now, rather than exposing an old/loading backing image.
                // Preserve the original fallback Glow blend/opacity.
                p.setOpacity(1.0);
                paintQtBackground(false);
                paintQtMessage();
                p.setOpacity(opacityPercent / 100.0);
                const EffectOverlaySettings fallbackGlowSettings = currentEffectOverlaySettings();
                const qreal fallbackGlowTime = overlayTime(OverlayKind::Glow);
                EffectOverlayRenderer::paintGlow(p, videoTarget(QRectF(rect())), fallbackGlowSettings,
                    overlayEnergy(OverlayKind::Glow,frameGradientEnergy), fallbackGlowTime);
                // B2: CPU Bars fallback shares the same drawing engine as export.
                // Reset opacity: SpectrumRenderer applies its own opacity once.
                p.setOpacity(1.0);
                QElapsedTimer qtSpectrumTimer;
                qtSpectrumTimer.start();
                SpectrumRenderer::paint(p, QRectF(rect()), bands,
                                        currentRenderSettings(), peakLevels);
                recordPhase6fTiming(qtSpectrumTimer.nsecsElapsed(),
                    qtSpectrumLastMs, qtSpectrumAverageMs, qtSpectrumMaxMs, qtSpectrumSamples);
            }
        } else {
            tracePreviewPresentation(forceCpuFallback && gpuSpectrumMode
                ? "cpu-selected" : "qt-spectrum");
            // B2: selected CPU Bars/Particles and other Qt Spectrum modes
            // share the established offscreen-capable renderer.
            p.setOpacity(1.0);
            QElapsedTimer qtSpectrumTimer;
            qtSpectrumTimer.start();
            SpectrumRenderer::paint(p, QRectF(rect()), bands,
                                    currentRenderSettings(), peakLevels);
            recordPhase6fTiming(qtSpectrumTimer.nsecsElapsed(),
                qtSpectrumLastMs, qtSpectrumAverageMs, qtSpectrumMaxMs, qtSpectrumSamples);
        }
        // Put FPS first so the diagnostic is visible in a narrow CPU viewport.
        const QString gpuFrameLine = forceCpuFallback ? QStringLiteral("CPU fallback")
            : GpuRenderer::instance().runtimeSummary();
        const QString fpsLine = QStringLiteral("Preview FPS: %1")
            .arg(measuredFps, 0, 'f', 1);
        const QString hudText = fpsLine + QStringLiteral("  |  ") + gpuFrameLine;
#ifdef Q_OS_WIN
        const bool nativeHudActive = gpuSpectrumPaint && !timelineStillPresentation &&
            nativePreviewHwnd && IsWindowVisible(nativePreviewHwnd)
            && GpuRenderer::instance().nativePresentationActive();
        if (nativeHudActive)
            updateNativeHud(true, hudText);
        else
            updateNativeHud(false, QString());
#else
        const bool nativeHudActive = false;
#endif
        // Native DXGI frames need a child HWND HUD above the swap-chain surface.
        // All Qt-rendered modes (including Waveform and Circular) use this
        // QPainter HUD instead, so diagnostics remain visible on every mode.
        if (!nativeHudActive) {
            p.save();
            p.setOpacity(0.92);
            p.setFont(QFont(QStringLiteral("Consolas"), 9));
            p.setPen(QColor(230, 240, 245));
            p.setBrush(QColor(10, 14, 20, 205));
            const QRect hudRect(8, 8, qMin(width() - 16, 640), 28);
            if (hudRect.width() > 0) {
                p.drawRoundedRect(hudRect, 5, 5);
                p.drawText(hudRect.adjusted(8, 0, -6, 0),
                           Qt::AlignVCenter | Qt::AlignLeft, hudText);
            }
            p.restore();
        }
        p.restore();
        recordPhase6fTiming(paintTimer.nsecsElapsed(),
            paintLastMs, paintAverageMs, paintMaxMs, paintSamples);
    }

private:
    bool ambientAnimationNeeded() const
    {
        return (bokehEnabled && (bokehSpeed > 0 || bokehTwinkle > 0 || bokehAudioReactive))
            || (rainGlassEnabled && rainSpeed > 0)
            || (particlesEnabled && (particleSpeed > 0 || particleTwinkle > 0 ||
                                      particlesAudioReactive || particleRandomMotion));
    }
    void refreshAmbientTimer()
    {
        if (!bokehTimer) return;
        if (!scheduledEffects && ambientAnimationNeeded()) bokehTimer->start();
        else bokehTimer->stop();
    }
    EffectOverlaySettings currentEffectOverlaySettings() const
    {
        EffectOverlaySettings s;
        s.rainGlassEnabled = rainGlassEnabled; s.rainCount = rainCount;
        s.rainSize = rainSize; s.rainSpeed = rainSpeed; s.rainOpacity = rainOpacity;
        s.rainStreakLength = rainStreakLength; s.rainAudioReactive = rainAudioReactive;
        s.rainAudioSensitivity = rainSensitivity;
        s.particlesEnabled = particlesEnabled; s.particleCount = particleCount;
        s.particleSize = particleSize; s.particleSpeed = particleSpeed;
        s.particleOpacity = particleOpacity; s.particleGlow = particleGlow;
        s.particleTwinkle = particleTwinkle; s.particlesAudioReactive = particlesAudioReactive;
        s.particleSensitivity = particleSensitivity;
        s.particleRandomMotion = particleRandomMotion;
        s.glowEnabled = edgeGlowEnabled; s.glowOpacity = edgeOpacity;
        s.glowRadius = edgeSpread; s.glowSensitivity = edgeSensitivity;
        s.glowGradientSpeed = edgeGradientSpeed;
        s.glowSmoothing = edgeSmoothing;
        for (int i = 0; i < 4; ++i) s.glowColors[i] = edgeColors[i];
        s.glowGradientStops = edgeGlowGradientStops;
        return s;
    }
    bool hasAudioReactiveBackgroundEffects() const
    {
        const bool animatedBokeh = bokehEnabled
            && (bokehSpeed > 0 || bokehTwinkle > 0 || bokehAudioReactive);
        return audioZoomEnabled || audioShakeEnabled || exposurePulseEnabled
            || animatedBokeh
            || (rainGlassEnabled && rainAudioReactive)
            || (particlesEnabled && particlesAudioReactive);
    }

    void resetPhase6fRenderStats()
    {
        SpectrumRenderer::linesPaintProfile()={};
        paintLastMs = paintAverageMs = paintMaxMs = 0.0;
        paintSamples = 0;
        scenePrepLastMs = scenePrepAverageMs = scenePrepMaxMs = 0.0;
        scenePrepSamples = 0;
        backgroundBuildLastMs = backgroundBuildAverageMs = backgroundBuildMaxMs = 0.0;
        backgroundBuildSamples = 0;
        qtSpectrumLastMs = qtSpectrumAverageMs = qtSpectrumMaxMs = 0.0;
        qtSpectrumSamples = 0;
        gpuBackgroundBuilds = 0;
        qtBackgroundPaints = nativeBackgroundBlits = 0;
        diagnosticFrameCount = 0;
        measuredFps = 0.0;
        diagnosticsClock.restart();
    }

    static void appendPhase6fSample(double value, QVector<double> &window, int &writeIndex)
    {
        constexpr int maxSamples = 4096;
        if (window.size() < maxSamples) window.append(value);
        else {
            window[writeIndex] = value;
            writeIndex = (writeIndex + 1) % maxSamples;
        }
    }

    static double phase6fPercentile(const QVector<double> &window, double percentile)
    {
        if (window.isEmpty()) return 0.0;
        QVector<double> sorted = window;
        std::sort(sorted.begin(), sorted.end());
        const int index = qBound(0, int(std::ceil((percentile / 100.0) * sorted.size())) - 1,
                                 sorted.size() - 1);
        return sorted[index];
    }

    static void recordPhase6fTiming(qint64 elapsedNs, double &lastMs,
                                    double &averageMs, double &maxMs,
                                    quint64 &samples)
    {
        lastMs = elapsedNs / 1000000.0;
        maxMs = qMax(maxMs, lastMs);
        ++samples;
        averageMs += (lastMs - averageMs) / double(samples);
    }

    SpectrumRenderSettings currentRenderSettings() const
    {
        // The shared Timeline layer owns the exact Lines time and level.
        // Do not reconstruct them from the legacy callback-driven phase.
        if(scheduledEffects && timelineSpectrumLayers.size()==1 &&
           timelineSpectrumLayers.first().settings.mode==1)
            return timelineSpectrumLayers.first().settings;
        SpectrumRenderSettings s;
        s.lines=linesParams;s.linesColorA=linesColorA;s.linesColorB=linesColorB;s.linesGradient=linesGradient;
        s.linesTime=sourceLinesTime;s.linesLevel=sourceLinesLevel;
        s.mode = visualMode;
        s.shapeReferenceWidth=scheduledEffects?WfsSpectrumShapes::TimelineReferenceWidth:0.0;
        s.positionX = positionX;
        s.positionY = positionY;
        s.opacity = opacityPercent;
        s.scale = scalePercent;
        s.columns = columnCount;
        s.height = heightPercent;
        s.thickness = thicknessPercent;
        s.glow = glowPercent;
        s.glowRadius = glowRadius;
        s.glowIntensity = glowIntensity;
        s.peakHold = peakHoldEnabled;
        s.gradient = useGradient;
        s.interpolation = interpolation;
        s.gradientPhase = visualMode==1
            ?std::fmod(sourceLinesTime*gradientSpeed/100.0*0.45,2.0):gradientPhase;
        s.curveTravelSpeed = curveTravelSpeed;
        s.curveReleaseSpeed = curveReleaseSpeed;
        s.curvePhase = curvePhase;
        s.particleSize = spectrumParticleSize;
        s.solidColor = solidColor;
        s.stops = gradientStops;
        return s;
    }

    bool tryNativeGpuPaint()
    {
#ifdef Q_OS_WIN
        if (!nativeGpuAttempted) {
            nativeGpuAttempted = true;
            nativeGpuReady = nativeGpuPresenter.initialize(
                reinterpret_cast<void *>(winId()), qMax(1, width()), qMax(1, height()));
            if (!nativeGpuReady)
                qWarning() << "Native GPU preview unavailable; keeping Phase 4A fallback:"
                           << nativeGpuPresenter.lastError();
        }
        if (!nativeGpuReady || width() < 2 || height() < 2)
            return false;
        if (!nativeGpuPresenter.resize(width(), height())) {
            qWarning() << "Native GPU resize failed; switching to Phase 4A:"
                       << nativeGpuPresenter.lastError();
            nativeGpuReady = false;
            nativeGpuPresenter.shutdown();
            return false;
        }

        const int count = columnCount;
        const qreal maxW = width() * (scalePercent / 100.0);
        const qreal maxH = height() * 0.42 * (scalePercent / 72.0) * (heightPercent / 100.0);
        const qreal cx = width() * positionX / 100.0;
        const qreal cy = height() * positionY / 100.0;
        const qreal cellW = maxW / count;
        const qreal barW = qMax(0.6, cellW * thicknessPercent / 100.0);
        const qreal startX = cx - maxW / 2.0;
        QVector<QRectF> rects;
        QVector<QColor> colors;
        rects.reserve(count * (glowPercent > 0 ? 2 : 1));
        colors.reserve(rects.capacity());
        for (int i = 0; i < count; ++i) {
            const qreal sourceIndex = qreal(i) * (bands.size() - 1) / qMax(1, count - 1);
            const int lo = qBound(0, int(sourceIndex), bands.size() - 1);
            const int hi = qMin(lo + 1, bands.size() - 1);
            const qreal frac = sourceIndex - lo;
            const qreal value = qBound(0.0, qreal(bands[lo]) * (1.0 - frac)
                                              + qreal(bands[hi]) * frac, 1.0);
            const qreal h = qMax(1.0, value * maxH);
            const QRectF bar(startX + i * cellW + (cellW - barW) / 2.0,
                             cy - h, barW, h);
            const QColor color = colorForBand(i, count);
            if (glowPercent > 0) {
                QColor halo = color;
                halo.setAlpha(qBound(0, qRound(55.0 * glowPercent / 100.0 * glowIntensity / 100.0), 55));
                const qreal radius = 0.5 + 4.0 * (glowRadius / 100.0);
                rects.push_back(bar.adjusted(-radius, -radius, radius, radius));
                colors.push_back(halo);
            }
            rects.push_back(bar);
            colors.push_back(color);
        }
        QImage background = videoImage;
        if (background.isNull()) {
            background = QImage(size(), QImage::Format_ARGB32);
            background.fill(QColor("#101114"));
        }
        if (!nativeGpuPresenter.presentFrame(background, rects, colors, opacityPercent / 100.0)) {
            qWarning() << "Native GPU present failed; switching to Phase 4A:"
                       << nativeGpuPresenter.lastError();
            nativeGpuReady = false;
            nativeGpuPresenter.shutdown();
            return false;
        }
        return true;
#else
        return false;
#endif
    }

    QVideoSink *videoSink = nullptr;
    QMetaObject::Connection videoSinkConnection;
    quint64 videoSinkGeneration=0;
#ifdef Q_OS_WIN
    HWND nativePreviewHwnd = nullptr;
    HWND nativeHudHwnd = nullptr;
    QString nativeHudLastText;
    QElapsedTimer nativeHudRefreshClock;
    int nativeHudWidth = 0;
    bool nativeHudVisible = false;

    void ensureNativePreviewWindow()
    {
        if (nativePreviewHwnd || width() < 1 || height() < 1) return;
        if (!registerWaveformNativePreviewClass()) return;
        HWND parentHwnd = reinterpret_cast<HWND>(winId());
        nativePreviewHwnd = CreateWindowExW(0, L"WaveformStudioNativePreviewSurface", L"",
            WS_CHILD | WS_CLIPSIBLINGS | WS_CLIPCHILDREN,
            0, 0, width(), height(), parentHwnd, nullptr, GetModuleHandleW(nullptr), nullptr);
        if (nativePreviewHwnd)
            SetWindowPos(nativePreviewHwnd, HWND_TOP, 0, 0, width(), height(), SWP_NOACTIVATE | SWP_HIDEWINDOW);
    }

    void ensureNativeHudWindow()
    {
        if (nativeHudHwnd || !nativePreviewHwnd || !registerWaveformNativeHudClass()) return;
        // Parent the small HUD directly to the swap-chain child HWND. This
        // guarantees it remains above the DXGI surface without covering the
        // rest of the preview or intercepting mouse input.
        nativeHudHwnd = CreateWindowExW(WS_EX_NOACTIVATE,
            L"WaveformStudioNativePreviewHud", L"",
            WS_CHILD | WS_CLIPSIBLINGS,
            8, 8, qMin(width() - 16, 640), 28,
            nativePreviewHwnd, nullptr, GetModuleHandleW(nullptr), nullptr);
        nativeHudWidth = qMin(width() - 16, 640);
        nativeHudVisible = false;
        nativeHudLastText.clear();
        nativeHudRefreshClock.invalidate();
    }

    void updateNativeHud(bool visible, const QString &text)
    {
        if (!visible || width() < 80 || height() < 40) {
            if (nativeHudHwnd && nativeHudVisible) ShowWindow(nativeHudHwnd, SW_HIDE);
            nativeHudVisible = false;
            return;
        }
        ensureNativeHudWindow();
        if (!nativeHudHwnd) return;

        // Do not reset the window text or invalidate it on every video frame.
        // FPS is sampled once per second, so the HUD only repaints when it changes.
        if (nativeHudLastText != text
            && (!nativeHudRefreshClock.isValid() || nativeHudRefreshClock.elapsed() >= 1000)) {
            nativeHudLastText = text;
            nativeHudRefreshClock.restart();
            SetWindowTextW(nativeHudHwnd, reinterpret_cast<LPCWSTR>(text.utf16()));
            InvalidateRect(nativeHudHwnd, nullptr, FALSE);
        }
        const int hudWidth = qMin(width() - 16, 640);
        if (nativeHudWidth != hudWidth) {
            nativeHudWidth = hudWidth;
            SetWindowPos(nativeHudHwnd, HWND_TOP, 8, 8, hudWidth, 28,
                         SWP_NOACTIVATE | SWP_NOZORDER);
        }
        if (!nativeHudVisible) {
            ShowWindow(nativeHudHwnd, SW_SHOWNOACTIVATE);
            nativeHudVisible = true;
            InvalidateRect(nativeHudHwnd, nullptr, FALSE);
        }
    }

    void hideNativePreviewSurfaces(bool repaintExposed=true)
    {
        if (nativeHudHwnd && nativeHudVisible) ShowWindow(nativeHudHwnd, SW_HIDE);
        nativeHudVisible = false;
        if (nativePreviewHwnd) {
            const bool wasVisible=IsWindowVisible(nativePreviewHwnd);
            // Clear WS_VISIBLE even if the top-level window is currently
            // hidden/minimized; otherwise the old child may reappear on restore.
            ShowWindow(nativePreviewHwnd, SW_HIDE);
            GpuRenderer::instance().disableNativePresentation();
            if(wasVisible && repaintExposed)update();
        }
    }
    NativeGpuPresenter nativeGpuPresenter;
    bool nativeGpuAttempted = false;
    bool nativeGpuReady = false;
#endif
    void tracePreviewPresentation(const char *path,const QString &detail=QString())
    {
        const QLatin1String name(path);
        if(!presentationTracePending && lastPresentationPath==name &&
           lastPresentationDetail==detail)return;
        presentationTracePending=false;
        lastPresentationPath=name;
        lastPresentationDetail=detail;
        qInfo().noquote()<<"WFS-PREVIEW presentation="<<name
            <<"still="<<timelineStillPresentation
            <<"imagePtsUs="<<committedFrameStartUs
            <<"detail="<<detail;
    }
    bool timelineStillPresentation=false;
    bool presentationTracePending=true;
    QString lastPresentationPath,lastPresentationDetail;
    bool timelineBlank=false;
    WfsAnimation::VideoFrame timelineVideoFrame;
    bool scheduledEffects=false,timelineSpectrumVisible=false;
    QVector<WfsTimelineSpectrum::Layer> timelineSpectrumLayers;
    WfsTimelineOverlay::Frame timelineOverlayFrame;
    QString timelineBlankReason;
    std::function<void(qint64,qint64,double)> imageCommittedCallback;
    qint64 committedFrameStartUs=-1,committedFrameEndUs=-1;
    double committedFrameRate=0;
    QElapsedTimer timelinePaintTraceClock;
    bool lastTimelinePaintBlank=false;
    QImage videoImage;
    QImage timelineSeekImage;
    QElapsedTimer seekCachePaintClock;
    qint64 seekCacheTargetMs=-1,seekCachePtsUs=-1;
    quint64 seekImageGeneration=0,seekCacheRequestId=0;
    QImage boundaryHoldImage;
    QElapsedTimer boundaryHoldClock;
    QImage cachedGpuBackground;
    bool gpuBackgroundDirty = true;
    quint64 gpuBackgroundBuilds = 0;
    quint64 qtBackgroundPaints = 0, nativeBackgroundBlits = 0;
    // Phase 6F: CPU-side preview pipeline profiling. Averages/maxima are
    // cumulative from the lifetime of this preview widget.
    quint64 videoFramesReceived = 0;
    quint64 videoFramesAccepted = 0;
    // Phase 6F.10 counters share the videoProfilingClock start point.
    quint64 previewPaintEvents = 0;
    quint64 previewVideoUpdateRequests = 0;
    quint64 previewVideoUpdateRequestsCoalesced = 0;
    quint64 previewMaxVideoUpdatesBetweenPaints = 0;
    quint64 lastPaintedVideoUpdateRequestCount = 0;
    // Phase 6F.11: GUI-thread callback outcome and update-to-paint timing.
    double acceptedCallbackLastMs = 0.0, acceptedCallbackAverageMs = 0.0;
    double acceptedCallbackMaxMs = 0.0;
    quint64 acceptedCallbackSamples = 0;
    double skippedCallbackLastMs = 0.0, skippedCallbackAverageMs = 0.0;
    double skippedCallbackMaxMs = 0.0;
    quint64 skippedCallbackSamples = 0, videoConversionFailures = 0;
    qint64 firstPendingVideoUpdateNs = -1, lastPendingVideoUpdateNs = -1;
    qint64 lastPreviewPaintNs = -1;
    double updateToPaintOldestLastMs = 0.0, updateToPaintOldestAverageMs = 0.0;
    double updateToPaintOldestMaxMs = 0.0, updateToPaintNewestLastMs = 0.0;
    double updateToPaintNewestMaxMs = 0.0;
    quint64 updateToPaintSamples = 0;
    double previewPaintGapLastMs = 0.0, previewPaintGapAverageMs = 0.0;
    double previewPaintGapMaxMs = 0.0;
    quint64 previewPaintGapSamples = 0;
    quint64 videoFramesThrottled = 0; // Frames skipped by the PTS pacing policy or no-PTS fallback.
    quint64 videoFramesPacedByPts = 0;
    quint64 videoFramesFallbackPaced = 0;
    quint64 videoFramesWithoutPts = 0;
    quint64 videoDuplicatePtsSkipped = 0;
    quint64 videoPtsTimelineResets = 0;
    qint64 lastPresentedVideoPtsUs = -1;
    double videoConvertLastMs = 0.0, videoConvertAverageMs = 0.0, videoConvertMaxMs = 0.0;
    quint64 videoConvertSamples = 0;
    QVector<double> videoConvertTimingWindow;
    int videoConvertTimingWindowWriteIndex = 0;
    // Phase 6F.8 callback arrival, burst, PTS-correlation and processing profiling.
    QElapsedTimer videoCallbackClock;
    QElapsedTimer videoProfilingClock;
    QVector<double> videoCallbackIntervalWindow;
    int videoCallbackIntervalWindowWriteIndex = 0;
    quint64 videoCallbackIntervalsUnder5 = 0;
    quint64 videoCallbackBurstCount = 0;
    quint64 videoCallbackFastRunLength = 0;
    quint64 videoCallbackBurstMaxRun = 0;
    double videoCallbackProcessingLastMs = 0.0, videoCallbackProcessingAverageMs = 0.0;
    double videoCallbackProcessingMaxMs = 0.0;
    quint64 videoCallbackProcessingSamples = 0;
    double videoArrivalPtsDeltaLastMs = 0.0, videoArrivalPtsDeltaAverageMs = 0.0;
    double videoArrivalPtsDeltaMinMs = 0.0, videoArrivalPtsDeltaMaxMs = 0.0;
    quint64 videoArrivalPtsDeltaSamples = 0;
    quint64 videoBurstPtsUnder20 = 0, videoBurstPts20To30 = 0, videoBurstPtsAtLeast30 = 0;
    double videoCallbackIntervalLastMs = 0.0, videoCallbackIntervalAverageMs = 0.0;
    double videoCallbackIntervalMinMs = 0.0, videoCallbackIntervalMaxMs = 0.0;
    quint64 videoCallbackIntervalSamples = 0;
    quint64 videoCallbackIntervalsUnder16 = 0, videoCallbackIntervals16To25 = 0;
    quint64 videoCallbackIntervals25To33 = 0, videoCallbackIntervalsOver33 = 0;
    quint64 videoThrottledPtsUnder20 = 0, videoThrottledPts20To30 = 0;
    quint64 videoThrottledPtsOver30 = 0, videoThrottledPtsUnknown = 0;
    // Phase 6F.6 PTS cadence counters include every valid frame, even throttled frames.
    qint64 lastVideoPtsUs = -1;
    double videoSourceFrameRate = 0.0;
    double videoPtsIntervalLastMs = 0.0, videoPtsIntervalAverageMs = 0.0;
    double videoPtsIntervalMinMs = 0.0, videoPtsIntervalMaxMs = 0.0;
    quint64 videoPtsIntervalSamples = 0;
    quint64 videoPtsGapsOver50ms = 0, videoPtsGapsOver100ms = 0;
    quint64 videoPtsDuplicate = 0, videoPtsNonMonotonic = 0, videoPtsUnavailable = 0;
    QString videoPixelFormat = QStringLiteral("unknown");
    QString videoHandleType = QStringLiteral("unknown");
    quint64 videoNoHandleFrames = 0, videoRhiTextureFrames = 0, videoOtherHandleFrames = 0;
    int videoFrameWidth = 0, videoFrameHeight = 0, videoPlaneCount = 0;
    double videoScaleLastMs = 0.0, videoScaleAverageMs = 0.0, videoScaleMaxMs = 0.0;
    quint64 videoScaleSamples = 0;
    QVector<double> videoScaleTimingWindow;
    int videoScaleTimingWindowWriteIndex = 0;
    double paintLastMs = 0.0, paintAverageMs = 0.0, paintMaxMs = 0.0;
    quint64 paintSamples = 0;
    double gpuRenderCallLastMs = 0.0, gpuRenderCallAverageMs = 0.0, gpuRenderCallMaxMs = 0.0;
    quint64 gpuRenderCallSamples = 0;
    double gpuCompositeBlitLastMs = 0.0, gpuCompositeBlitAverageMs = 0.0, gpuCompositeBlitMaxMs = 0.0;
    quint64 gpuCompositeBlitSamples = 0;
    double scenePrepLastMs = 0.0, scenePrepAverageMs = 0.0, scenePrepMaxMs = 0.0;
    quint64 scenePrepSamples = 0;
    double backgroundBuildLastMs = 0.0, backgroundBuildAverageMs = 0.0, backgroundBuildMaxMs = 0.0;
    quint64 backgroundBuildSamples = 0;
    double qtSpectrumLastMs = 0.0, qtSpectrumAverageMs = 0.0, qtSpectrumMaxMs = 0.0;
    quint64 qtSpectrumSamples = 0;
    QElapsedTimer frameClock; // Fallback pacing clock for frames without valid PTS.
    QElapsedTimer diagnosticsClock;
    int diagnosticFrameCount = 0;
    double measuredFps = 0.0;
    bool forceCpuFallback = false;
    QVector<float> bands;
    QVector<float> targetBands;
    QVector<float> peakLevels;
    QVector<int> peakTicks;
    QTimer *motionTimer = nullptr;
    bool peakHoldEnabled;
    QString message;
    int visualMode;
    int positionX, positionY, opacityPercent, scalePercent;
    QColor solidColor;
    bool useGradient;
    int columnCount, heightPercent, thicknessPercent, glowPercent, glowRadius, glowIntensity, gradientSpeed;
    int interpolation = 1;
    qreal gradientPhase;
    int curveTravelSpeed;
    int curveReleaseSpeed;
    qreal curvePhase;
    WfsLines::Parameters linesParams;
    QColor linesColorA=QColor(0xffffff),linesColorB=QColor(0xffe600);
    bool linesGradient=false;
    double sourceLinesTime=0,sourceLinesLevel=0;
    int spectrumParticleSize = 35;
    QVector<QPair<qreal, QColor>> gradientStops;

    QTimer *bokehTimer = nullptr;
    QImage bokehSprite;
    EffectOverlayRenderer effectOverlayRenderer;
    bool rainGlassEnabled = false;
    int rainCount = 70, rainSize = 45, rainSpeed = 55, rainOpacity = 55;
    int rainStreakLength = 35, rainSensitivity = 55;
    bool rainAudioReactive = false;
    bool particlesEnabled = false;
    int particleCount = 45, particleSize = 35, particleSpeed = 35;
    int particleOpacity = 65, particleGlow = 60, particleTwinkle = 25;
    int particleSensitivity = 55;
    bool particlesAudioReactive = false;
    bool particleRandomMotion = false;
    bool bokehEnabled = false;
    bool bokehAudioReactive = false;
    int bokehCount = 28, bokehSize = 35, bokehSpeed = 35;
    int bokehOpacity = 55, bokehSensitivity = 60;
    QColor bokehColor = QColor("#A9D9FF");
    QColor bokehSecondaryColor = QColor("#E8A5FF");
    bool bokehGradientEnabled = false;
    int bokehShape = 0, bokehBlur = 70, bokehGlow = 60;
    int bokehDepth = 45, bokehDirection = 0;
    int bokehTwinkle = 22, bokehAudioSmoothing = 65;
    qreal bokehSmoothedEnergy = 0.0;

    bool audioZoomEnabled = false;
    int zoomAmount = 30, zoomSensitivity = 60, zoomSmoothing = 65;
    qreal frameZoomEnergy = 0.0;
    qreal previousFullEnergy = 0.0;
    qreal frameEnergyBaseline = 0.0;
    bool audioShakeEnabled = false;
    int shakeAmount = 20, shakeSpeed = 50, shakeHorizontal = 50, shakeVertical = 50;
    int shakeSensitivity = 60, shakeSmoothing = 70;
    qreal frameShakeEnergy = 0.0;
    bool exposurePulseEnabled = false;
    int pulseZoomAmount = 20, pulseBrightnessAmount = 25;
    int pulseSensitivity = 60, pulseSmoothing = 70;
    qreal framePulseEnergy = 0.0;
    bool edgeGlowEnabled = false;
    int edgeOpacity = 35, edgeSpread = 12, edgeSensitivity = 60, edgeSmoothing = 75;
    int edgeGradientSpeed = 25;
    qreal frameGradientEnergy = 0.0;
    QColor edgeColors[4] = {QColor("#00D5FF"), QColor("#376BFF"),
                            QColor("#D64DFF"), QColor("#00D5FF")};
    QVector<QPair<qreal, QColor>> edgeGlowGradientStops = {
        {0.0, QColor("#00D5FF")}, {0.33, QColor("#376BFF")},
        {0.66, QColor("#D64DFF")}, {1.0, QColor("#00D5FF")}
    };
    QElapsedTimer effectClock;

    QColor colorAt(qreal t) const
    {
        if (!useGradient || gradientStops.isEmpty()) return solidColor;
        if (t <= gradientStops.first().first) return gradientStops.first().second;
        if (t >= gradientStops.last().first) return gradientStops.last().second;
        for (int i = 0; i < gradientStops.size() - 1; ++i) {
            const auto a = gradientStops[i]; const auto b = gradientStops[i + 1];
            if (t >= a.first && t <= b.first) {
                const qreal span = qMax<qreal>(0.0001, b.first - a.first);
                qreal u=(t-a.first)/span;
                if(interpolation==1) u=u*u*(3.0-2.0*u);
                if(interpolation==2) {
                    const QColor ah=a.second.toHsv(), bh=b.second.toHsv();
                    qreal h1=ah.hueF(),h2=bh.hueF();
                    if(h1<0) h1=0; if(h2<0) h2=0;
                    qreal dh=h2-h1;
                    if(dh>0.5) dh-=1.0; if(dh< -0.5) dh+=1.0;
                    qreal h=std::fmod(h1+dh*u+1.0,1.0);
                    return QColor::fromHsvF(h, ah.saturationF()+(bh.saturationF()-ah.saturationF())*u,
                       ah.valueF()+(bh.valueF()-ah.valueF())*u,
                       a.second.alphaF()+(b.second.alphaF()-a.second.alphaF())*u);
                }
                return QColor::fromRgbF(
                    a.second.redF()+(b.second.redF()-a.second.redF())*u,
                    a.second.greenF()+(b.second.greenF()-a.second.greenF())*u,
                    a.second.blueF()+(b.second.blueF()-a.second.blueF())*u,
                    a.second.alphaF()+(b.second.alphaF()-a.second.alphaF())*u);
            }
        }
        return gradientStops.last().second;
    }
    // Reflect the gradient at its endpoints instead of jumping from last color
    // to first color. This keeps neighboring bars continuous while animating.
    static qreal gradientCoordinate(qreal phase)
    {
        qreal t = std::fmod(phase, 2.0);
        if (t < 0.0) t += 2.0;
        return t <= 1.0 ? t : 2.0 - t;
    }

    QColor colorForBand(int index, int count) const
    {
        const qreal t = count <= 1 ? 0.0 : qreal(index) / (count - 1);
        return useGradient ? colorAt(gradientCoordinate(t + gradientPhase)) : solidColor;
    }
};
// Keep the actual preview canvas at 16:9 within the available center panel.
// Empty space outside the canvas belongs to the workspace, not the video.
class PreviewAspectContainer : public QWidget
{
public:
    explicit PreviewAspectContainer(QWidget *parent = nullptr) : QWidget(parent)
    {
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        setStyleSheet("background:transparent;");
    }

    void setCanvas(QWidget *widget)
    {
        canvas = widget;
        if (canvas) {
            canvas->setParent(this);
            canvas->show();
        }
        layoutCanvas();
    }

protected:
    void resizeEvent(QResizeEvent *event) override
    {
        QWidget::resizeEvent(event);
        layoutCanvas();
    }

private:
    QWidget *canvas = nullptr;

    void layoutCanvas()
    {
        if (!canvas || width() <= 0 || height() <= 0) return;
        int w = qMin(width(), int(qint64(height()) * 16 / 9));
        int h = qMin(height(), int(qint64(w) * 9 / 16));
        w = int(qint64(h) * 16 / 9);
        canvas->setGeometry((width() - w) / 2, (height() - h) / 2, w, h);
    }
};

namespace {
void applyEffectState(SpectrumDisplay *display,const QJsonObject &state,const QJsonObject &previous);
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , player(new QMediaPlayer(this))
    , audioOutput(new QAudioOutput(this))
    , playButton(nullptr)
    , positionSlider(nullptr)
    , timeLabel(nullptr)
    , videoInfoLabel(nullptr)
    , spectrumAnalyzer(new SpectrumAnalyzer(this))
    , spectrumDisplay(nullptr)
    , spectrumOverlay(nullptr)
    , spectrumTimer(new QTimer(this))
    , analyzerStatusLabel(nullptr)
    , isSeeking(false)
{
    ui->setupUi(this);

    setWindowTitle("WaveformStudio");
    resize(1440, 900);
    setMinimumSize(1100, 700);

    player->setAudioOutput(audioOutput);
    // Video output is connected to SpectrumDisplay's QVideoSink below, after
    // the preview stage has been created. Do not use QVideoWidget here.

    audioOutput->setVolume(0.8);

    setStyleSheet(R"(
        QMainWindow, QWidget {
            background-color: #202124;
            color: #E8EAED;
            font-family: "Segoe UI";
            font-size: 10pt;
        }

        QMenuBar {
            background-color: #292A2D;
            border-bottom: 1px solid #3C4043;
        }

        QMenuBar::item {
            padding: 6px 12px;
            color: #E8EAED;
            background-color: #292A2D;
        }

        QMenuBar::item:selected, QMenuBar::item:pressed {
            color: #E8EAED;
            background-color: #3C4043;
        }

        QMenu {
            background-color: #292A2D;
            border: 1px solid #45474C;
        }

        QMenu::item {
            padding: 7px 24px;
        }

        QMenu::item:selected {
            background-color: #234A83;
        }

        QPushButton {
            background-color: #35363A;
            color: #F1F3F4;
            border: 1px solid #4A4C50;
            border-radius: 5px;
            padding: 7px 12px;
        }

        QPushButton:hover {
            background-color: #45474C;
        }

        QPushButton:pressed {
            background-color: #2D6CDF;
        }

        QLabel#sectionTitle {
            color: #9AA0A6;
            font-weight: bold;
            font-size: 9pt;
        }

        QFrame#panel {
            background-color: #292A2D;
            border: 1px solid #3C4043;
            border-radius: 6px;
        }

        QListWidget {
            background-color: #202124;
            border: 1px solid #3C4043;
            border-radius: 4px;
            padding: 4px;
            outline: none;
        }

        QListWidget::item {
            padding: 9px 6px;
            border-radius: 4px;
        }

        QListWidget::item:selected {
            background-color: #234A83;
        }

        QSlider::groove:horizontal {
            height: 5px;
            background: #4A4C50;
            border-radius: 2px;
        }

        QSlider::handle:horizontal {
            background: #8AB4F8;
            width: 13px;
            margin: -4px 0;
            border-radius: 6px;
        }

        QStatusBar {
            background-color: #292A2D;
            border-top: 1px solid #3C4043;
        }
    )");

    // =========================================================
    // MENU BAR
    // =========================================================

    QMenu *fileMenu = menuBar()->addMenu("File");

    QAction *newAction =
        fileMenu->addAction("New Project");

    QAction *importAction = fileMenu->addAction("Import...");
    importAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_I));
    connect(importAction,&QAction::triggered,this,&MainWindow::importMedia);

    fileMenu->addSeparator();

    QAction *exportAction = fileMenu->addAction("Export Timeline...");
    QAction *legacyExportAction = fileMenu->addAction("Export Source Video (Legacy)...");

    fileMenu->addSeparator();

    QAction *exitAction =
        fileMenu->addAction("Exit");

    QMenu *editMenu = menuBar()->addMenu("Edit");
    editMenu->addAction("Undo");
    editMenu->addAction("Redo");

    QMenu *viewMenu = menuBar()->addMenu("View");
    viewMenu->addAction("Reset Workspace");

    QMenu *helpMenu = menuBar()->addMenu("Help");
    helpMenu->addAction("About WaveformStudio");

    // =========================================================
    // CENTRAL WIDGET
    // =========================================================

    QWidget *central = new QWidget(this);
    setCentralWidget(central);

    QVBoxLayout *rootLayout = new QVBoxLayout(central);
    rootLayout->setContentsMargins(8, 8, 8, 8);
    rootLayout->setSpacing(8);

    // =========================================================
    // TOP TOOLBAR
    // =========================================================

    QFrame *toolbarPanel = new QFrame;
    toolbarPanel->setObjectName("panel");

    QHBoxLayout *toolbarLayout =
        new QHBoxLayout(toolbarPanel);

    toolbarLayout->setContentsMargins(10, 7, 10, 7);
    toolbarLayout->setSpacing(8);

    QLabel *appLogo = new QLabel("W");
    appLogo->setAlignment(Qt::AlignCenter);
    appLogo->setFixedSize(34, 34);

    appLogo->setStyleSheet(
        "background-color:#2D6CDF;"
        "border-radius:7px;"
        "font-size:18pt;"
        "font-weight:bold;"
        );

    QLabel *appName =
        new QLabel("WaveformStudio");

    appName->setStyleSheet(
        "font-size:14pt;font-weight:bold;"
        );

    toolbarLayout->addWidget(appLogo);
    toolbarLayout->addWidget(appName);
    toolbarLayout->addStretch();

    QLabel *resolutionLabel =
        new QLabel("1920 × 1080  |  60 FPS");

    resolutionLabel->setStyleSheet(
        "color:#8AB4F8;font-weight:bold;"
        );

    toolbarLayout->addWidget(resolutionLabel);

    QPushButton *exportButton =
        new QPushButton("Export Timeline");

    exportButton->setStyleSheet(
        "QPushButton {"
        "background-color:#2D6CDF;"
        "border:1px solid #4A83E8;"
        "font-weight:bold;"
        "padding:8px 16px;"
        "}"
        "QPushButton:hover {"
        "background-color:#4285F4;"
        "}"
        );

    toolbarLayout->addWidget(exportButton);

    rootLayout->addWidget(toolbarPanel);

    // =========================================================
    // MAIN WORKSPACE
    // =========================================================

    QSplitter *workspaceSplitter =
        new QSplitter(Qt::Horizontal);

    workspaceSplitter->setChildrenCollapsible(false);

    // ---------------------------------------------------------
    // LEFT: PROJECT / EFFECTS LIBRARY
    // ---------------------------------------------------------

    QFrame *effectsPanel = new QFrame;
    effectsPanel->setObjectName("panel");
    effectsPanel->setMinimumWidth(190);
    effectsPanel->setMaximumWidth(290);

    QVBoxLayout *effectsLayout = new QVBoxLayout(effectsPanel);
    effectsLayout->setContentsMargins(8, 8, 8, 8);
    effectsLayout->setSpacing(6);

    QTabWidget *libraryTabs = new QTabWidget(effectsPanel);
    libraryTabs->setDocumentMode(true);
    libraryTabs->setTabPosition(QTabWidget::North);

    QWidget *projectPage = new QWidget(libraryTabs);
    QVBoxLayout *projectLayout = new QVBoxLayout(projectPage);
    projectLayout->setContentsMargins(4, 8, 4, 4);
    projectLayout->setSpacing(8);

    QLabel *projectTitle = new QLabel("PROJECT MEDIA");
    projectTitle->setObjectName("sectionTitle");
    projectLayout->addWidget(projectTitle);

    class ProjectMediaList final : public QListWidget {
    public:
        explicit ProjectMediaList(QWidget *parent):QListWidget(parent){
            setDragEnabled(true);setDragDropMode(QAbstractItemView::DragOnly);setDefaultDropAction(Qt::CopyAction);
        }
        std::function<void()> importRequested;
    protected:
        void mouseDoubleClickEvent(QMouseEvent *event) override{
            if(event->button()==Qt::LeftButton&&importRequested){
                event->accept();importRequested();return;
            }
            QListWidget::mouseDoubleClickEvent(event);
        }
        void startDrag(Qt::DropActions) override {
            auto items=selectedItems();
            if(items.isEmpty())return;
            std::sort(items.begin(),items.end(),[this](const auto *a,const auto *b){return row(a)<row(b);});
            QJsonArray paths;
            for(const auto *item:items){
                const auto path=item->data(Qt::UserRole).toString();
                if(path.isEmpty() || item->data(Qt::UserRole+1).toLongLong()<=0)return;
                paths.append(path);
            }
            auto *mime=new QMimeData;
            if(paths.size()==1)mime->setData("application/x-wfs-media",paths.first().toString().toUtf8());
            else {
                const auto payload=QJsonDocument(paths).toJson(QJsonDocument::Compact);
                if(payload.size()>4*1024*1024){delete mime;return;}
                mime->setData("application/x-wfs-media-list",payload);
            }
            auto *drag=new QDrag(this);drag->setMimeData(mime);drag->exec(Qt::CopyAction);drag->deleteLater();
        }
    };
    auto *projectMediaList = new ProjectMediaList(projectPage);
    projectMediaList->importRequested=[this]{importMedia();};
    projectMediaList->setObjectName("projectMediaList");
    projectMediaList->setSelectionMode(QAbstractItemView::ExtendedSelection);
    projectMediaList->addItem("No media imported yet");
    projectMediaList->item(0)->setFlags(Qt::NoItemFlags);
    projectMediaList->setToolTip("Ctrl/Shift-select media, then drag the selection onto a matching Timeline track. Double-click or Ctrl+I to import.");
    projectLayout->addWidget(projectMediaList, 1);
    auto *proxyStatus=new QLabel(QStringLiteral("Proxy: no queued video"),projectPage);
    proxyStatus->setObjectName(QStringLiteral("projectProxyStatus"));
    proxyStatus->setWordWrap(true);
    proxyStatus->setTextFormat(Qt::PlainText);
    proxyStatus->setToolTip(QStringLiteral("Preview-only indexed proxies prepare while idle. Original media remains usable. Up to 16 resident sources; cancelled work restarts when idle. Unavailable/evicted proxies can be retried by reopening the project."));
    projectLayout->addWidget(proxyStatus);

    QHBoxLayout *mediaActionsLayout = new QHBoxLayout;
    QPushButton *removeProjectMediaButton = new QPushButton("Remove", projectPage);
    removeProjectMediaButton->setEnabled(false);
    mediaActionsLayout->addWidget(removeProjectMediaButton);
    projectLayout->addLayout(mediaActionsLayout);
    auto updateMediaActionState = [projectMediaList, removeProjectMediaButton]() {
        const auto items=projectMediaList->selectedItems();
        const bool valid=items.size()==1 && items.first()->data(Qt::UserRole).isValid();
        removeProjectMediaButton->setEnabled(valid);
    };
    connect(projectMediaList, &QListWidget::currentRowChanged, this,
            [updateMediaActionState](int) { updateMediaActionState(); });
    connect(projectMediaList,&QListWidget::itemSelectionChanged,this,updateMediaActionState);
    removeProjectMediaButton->setToolTip(tr("Remove one selected Media item. Files and existing Timeline clips are preserved."));

    QWidget *effectsPage = new QWidget(libraryTabs);
    QVBoxLayout *effectsPageLayout = new QVBoxLayout(effectsPage);
    effectsPageLayout->setContentsMargins(4, 8, 4, 4);
    effectsPageLayout->setSpacing(8);

    QLabel *effectsTitle = new QLabel("EFFECT LIBRARY");
    effectsTitle->setObjectName("sectionTitle");
    effectsPageLayout->addWidget(effectsTitle);

    auto *effectsList = new WfsEffects::LibraryList(effectsPage);
    effectsList->addItem("Audio Waveform");
    effectsList->addItem("Spectrum Analyzer");
    effectsList->addItem("Circular Waveform");
    effectsList->addItem("Audio Bars");
    effectsList->addItem("Filled Waveform");
    effectsList->addItem("Dancing Particles");
    effectsList->addItem("Bokeh Overlay");
    effectsList->addItem("Rain Glass");
    effectsList->addItem("Glow");
    effectsList->addItem("Audio Zoom");
    effectsList->addItem("Audio Shake");
    effectsList->addItem("Exposure Pulse");
    effectsList->addItem("Particles");
    effectsList->setCurrentRow(0);
    effectsPageLayout->addWidget(effectsList, 1);


    libraryTabs->addTab(projectPage, "Media");
    libraryTabs->addTab(effectsPage, "Effects");
    effectsLayout->addWidget(libraryTabs, 1);
    workspaceSplitter->addWidget(effectsPanel);

    connect(removeProjectMediaButton, &QPushButton::clicked, this,
            [this, projectMediaList, updateMediaActionState]() {
        if(mediaImports_.active()){statusBar()->showMessage("Finish or cancel the media import before removing media.",5000);return;}
        const auto items=projectMediaList->selectedItems();
        if(items.size()!=1)return;
        QListWidgetItem *item=items.first();
        if(!item->data(Qt::UserRole).isValid())return;
        const QString path = item->data(Qt::UserRole).toString();
        const QString name = item->text();
        if (QMessageBox::question(this, "Remove Media",
                "Remove \"" + name + "\" from this Project?\n\n"
                "Files on disk and existing Timeline clips will not be deleted.",
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
            return;
        if (pendingTimelineVideoPath == path) cancelVideoProbe();
        delete projectMediaList->takeItem(projectMediaList->row(item));
        if (projectMediaList->count() == 0) {
            auto *placeholder = new QListWidgetItem("No media imported yet", projectMediaList);
            placeholder->setFlags(Qt::NoItemFlags);
        }
        updateMediaActionState();
        statusBar()->showMessage("Removed from Project: " + name, 4000);
    });

    // ---------------------------------------------------------
    // CENTER: VIDEO PREVIEW
    // ---------------------------------------------------------

    QFrame *previewPanel = new QFrame;
    previewPanel->setObjectName("panel");

    QVBoxLayout *previewLayout =
        new QVBoxLayout(previewPanel);

    previewLayout->setContentsMargins(12, 12, 12, 12);
    previewLayout->setSpacing(10);

    QHBoxLayout *previewHeader =
        new QHBoxLayout;

    QLabel *previewTitle =
        new QLabel("PREVIEW");

    previewTitle->setObjectName("sectionTitle");

    videoInfoLabel =
        new QLabel("No video loaded");

    videoInfoLabel->setStyleSheet(
        "color:#9AA0A6;"
        );

    previewHeader->addWidget(previewTitle);
    previewHeader->addSpacing(12);
    QLabel *rendererLabel = new QLabel("Renderer");
    rendererLabel->setStyleSheet("color:#9AA0A6;");
    QComboBox *rendererModeCombo = new QComboBox;
    rendererModeCombo->addItem("Hybrid GPU");
    rendererModeCombo->addItem("CPU fallback");
    rendererModeCombo->setToolTip("Hybrid GPU composites Spectrum with D3D11 then reads back to Qt. CPU fallback uses QPainter.");
    rendererModeCombo->setMinimumWidth(125);
    QPushButton *diagnosticsButton = new QPushButton("Diagnostics");
    diagnosticsButton->setToolTip("Show renderer performance and Direct3D 11 diagnostics");
    previewHeader->addWidget(rendererLabel);
    previewHeader->addWidget(rendererModeCombo);
    previewHeader->addWidget(diagnosticsButton);
    previewHeader->addStretch();
    previewHeader->addWidget(videoInfoLabel);

    previewLayout->addLayout(previewHeader);

    // Composite video and Spectrum Overlay in one QWidget. QVideoWidget can
    // use a native surface that sits above ordinary child widgets on Windows.
    // QVideoSink gives us frames so SpectrumDisplay paints video + effect itself.
    PreviewAspectContainer *stageContainer = new PreviewAspectContainer(previewPanel);
    QFrame *videoStage = new QFrame(stageContainer);
    videoStage->setStyleSheet("background:#101114;border:1px solid #45474C;border-radius:4px;");
    QVBoxLayout *stageLayout = new QVBoxLayout(videoStage);
    stageLayout->setContentsMargins(0, 0, 0, 0);
    stageLayout->setSpacing(0);

    spectrumOverlay = new SpectrumDisplay(videoStage);
    stageLayout->addWidget(spectrumOverlay);
    stageContainer->setCanvas(videoStage);
    // Each player owns its private sink across active/standby exchanges.
    spectrumOverlay->getVideoSink()->setParent(player);
    player->setVideoOutput(spectrumOverlay->getVideoSink());
    // The image-ready handshake fires after SpectrumDisplay has stored a
    // successfully converted frame and scheduled a paint. No duplicate
    // QVideoFrame mapping or conversion in TimelinePlayback.
    spectrumOverlay->setImageCommittedCallback([this](qint64 startUs,qint64 endUs,double rate){
        if(timelinePlayback && timelinePlayback->active())
            emit timelinePreviewImageCommitted(startUs,endUs,rate);
    });
    previewLayout->addWidget(stageContainer, 1);

    // The separate 64-band monitor is unnecessary while the effect is already
    // rendered on the video preview. Keep its data object for compatibility,
    // but hide the monitor to reclaim preview space.
    QHBoxLayout *spectrumHeader = new QHBoxLayout;
    QLabel *spectrumTitle = new QLabel("SPECTRUM ANALYZER · 64 BANDS");
    spectrumTitle->setObjectName("sectionTitle");
    analyzerStatusLabel = new QLabel("Waiting for media");
    analyzerStatusLabel->setStyleSheet("color:#9AA0A6;font-size:8pt;");
    spectrumHeader->addWidget(spectrumTitle);
    spectrumHeader->addStretch();
    spectrumHeader->addWidget(analyzerStatusLabel);
    // Do not add spectrumHeader to the visible preview layout.
    // Analyzer state continues to be reported in the status bar.
    spectrumTitle->setParent(previewPanel);
    analyzerStatusLabel->setParent(previewPanel);
    spectrumTitle->hide();
    analyzerStatusLabel->hide();
    delete spectrumHeader;

    spectrumDisplay = new SpectrumDisplay(previewPanel);
    spectrumDisplay->hide();

    // ---------------------------------------------------------
    // PLAYBACK CONTROLS
    // ---------------------------------------------------------

    QHBoxLayout *playbackLayout =
        new QHBoxLayout;

    QPushButton *startButton =
        new QPushButton("|◀");

    QPushButton *previousButton =
        new QPushButton("◀");

    playButton =
        new QPushButton("▶ Play");

    QPushButton *nextButton =
        new QPushButton("▶|");

    timeLabel =
        new QLabel("00:00:00 / 00:00:00");

    timeLabel->setStyleSheet(
        "font-family:Consolas;"
        "font-size:9pt;"
        "color:#8AB4F8;"
        );

    playbackLayout->addWidget(startButton);
    playbackLayout->addWidget(previousButton);
    playbackLayout->addWidget(playButton);
    playbackLayout->addWidget(nextButton);
    playbackLayout->addSpacing(8);
    playbackLayout->addWidget(timeLabel);
    playbackLayout->addStretch();

    previewLayout->addLayout(playbackLayout);

    // ---------------------------------------------------------
    // VIDEO POSITION SLIDER
    // ---------------------------------------------------------

    positionSlider = new QSlider(Qt::Horizontal);

    positionSlider->setRange(0, 0);
    positionSlider->setSingleStep(1000);
    positionSlider->setPageStep(5000);
    positionSlider->setEnabled(false);

    previewLayout->addWidget(positionSlider);

    workspaceSplitter->addWidget(previewPanel);

    // ---------------------------------------------------------
    // RIGHT: PROPERTIES
    // ---------------------------------------------------------

    QFrame *propertiesPanel = new QFrame;
    propertiesPanel->setObjectName("panel");
    propertiesPanel->setMinimumWidth(230);
    propertiesPanel->setMaximumWidth(340);

    QVBoxLayout *propertiesPanelLayout = new QVBoxLayout(propertiesPanel);
    propertiesPanelLayout->setContentsMargins(12, 12, 12, 12);
    propertiesPanelLayout->setSpacing(10);

    QLabel *propertiesTitle =
        new QLabel("PROPERTIES");

    propertiesTitle->setObjectName("sectionTitle");

    propertiesPanelLayout->addWidget(propertiesTitle);

    QLabel *selectedEffectLabel = new QLabel("No effect selected");
    selectedEffectLabel->setStyleSheet("font-size:12pt;font-weight:bold;");
    propertiesPanelLayout->addWidget(selectedEffectLabel);

    QStackedWidget *propertiesStack = new QStackedWidget(propertiesPanel);
    propertiesPanelLayout->addWidget(propertiesStack, 1);

    QWidget *spectrumPropertiesPage = new QWidget(propertiesStack);
    QVBoxLayout *spectrumPropertiesLayout = new QVBoxLayout(spectrumPropertiesPage);
    spectrumPropertiesLayout->setContentsMargins(2, 4, 2, 4);
    spectrumPropertiesLayout->setSpacing(9);
    propertiesStack->addWidget(spectrumPropertiesPage);

    QVBoxLayout *propertiesLayout = spectrumPropertiesLayout;

    QLabel *styleLabel = new QLabel("Visualization Style");
    propertiesLayout->addWidget(styleLabel);
    QComboBox *visualModeCombo = new QComboBox;
    visualModeCombo->addItems({"A · Vertical Bars", "B · Waveform Lines", "C · Circular", "D · Filled Waveform", "E · Dancing Particles"});
    visualModeCombo->setCurrentIndex(0);
    propertiesLayout->addWidget(visualModeCombo);

    QLabel *colorModeLabel = new QLabel("Color Mode");
    propertiesLayout->addWidget(colorModeLabel);
    QComboBox *colorModeCombo = new QComboBox;
    colorModeCombo->addItems({"Gradient", "Single Color"});
    propertiesLayout->addWidget(colorModeCombo);
    auto *linesColorModeCombo=new QComboBox;
    linesColorModeCombo->addItems({"Two Colors","Gradient"});
    linesColorModeCombo->setToolTip(tr("Lines only: keep independent A/B colors or reuse the Spectrum gradient below."));
    propertiesLayout->addWidget(linesColorModeCombo);

    QPushButton *colorButton = new QPushButton("Choose Single Color…");
    propertiesLayout->addWidget(colorButton);

    QLabel *gradientTitle = new QLabel("Gradient Color Stops");
    gradientTitle->setStyleSheet("font-weight:bold;");
    propertiesLayout->addWidget(gradientTitle);
    auto editorPalette=std::make_shared<EffectEditorPalette>();
    editorPalette->stops=spectrumOverlay->getGradientStops();
    editorPalette->solid=spectrumOverlay->getSolidColor();
    editorPalette->bokeh=spectrumOverlay->getBokehColor();
    editorPalette->secondary=spectrumOverlay->getBokehSecondaryColor();
    GradientEditor *gradientEditor = new GradientEditor;
    gradientEditor->stops = editorPalette->stops;
    propertiesLayout->addWidget(gradientEditor);
    QHBoxLayout *stopPositionRow = new QHBoxLayout;
    stopPositionRow->addWidget(new QLabel("Stop position"));
    QSpinBox *stopPosition = new QSpinBox;
    stopPosition->setRange(0,100); stopPosition->setSuffix("%");
    stopPositionRow->addWidget(stopPosition);
    propertiesLayout->addLayout(stopPositionRow);
    propertiesLayout->addWidget(new QLabel("Interpolation"));
    QComboBox *interpolationCombo = new QComboBox;
    interpolationCombo->addItems({"Linear", "Smooth", "HSV (shortest hue)"});
    interpolationCombo->setCurrentIndex(1);
    propertiesLayout->addWidget(interpolationCombo);
    propertiesLayout->addWidget(new QLabel("Gradient Presets"));
    QComboBox *presetCombo = new QComboBox;
    presetCombo->addItems({"Ocean Blue", "Sunset", "Neon", "Rainbow"});
    propertiesLayout->addWidget(presetCombo);
    QPushButton *savePresetButton = new QPushButton("Save Current Preset…");
    propertiesLayout->addWidget(savePresetButton);
    QListWidget *gradientStopsList = new QListWidget;
    gradientStopsList->setMaximumHeight(112);
    gradientStopsList->setSelectionMode(QAbstractItemView::SingleSelection);
    gradientStopsList->hide(); // Internal selection mirror; editor is the visible UI.

    QHBoxLayout *gradientButtons = new QHBoxLayout;
    QPushButton *addStopButton = new QPushButton("+ Add");
    QPushButton *removeStopButton = new QPushButton("− Remove");
    QPushButton *changeStopColorButton = new QPushButton("Change Color…");
    gradientButtons->addWidget(addStopButton);
    gradientButtons->addWidget(removeStopButton);
    propertiesLayout->addLayout(gradientButtons);
    propertiesLayout->addWidget(changeStopColorButton);

    // Explicit persistent keys, not translated labels or widget traversal order.
    auto effectBindings = std::make_shared<WfsEffects::Bindings>();
    const auto bindSlider = [this,effectBindings](const QString &key, QSlider *slider) {
        slider->setTracking(false);
        effectBindings->add(key,[slider] { return QJsonValue(slider->value()); },
            [slider](const QJsonValue &v) { slider->setValue(v.toInt()); });
        connect(slider,&QSlider::valueChanged,this,[this] { emit effectPropertiesChanged(); });
    };
    auto addPercentSlider = [propertiesLayout](const QString &title, int value,
                                                QLabel **valueLabelOut = nullptr) {
        QHBoxLayout *row = new QHBoxLayout;
        QLabel *label = new QLabel(title);
        QLabel *valueLabel = new QLabel(QString::number(value) + "%");
        valueLabel->setMinimumWidth(38);
        valueLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        row->addWidget(label);
        row->addStretch();
        row->addWidget(valueLabel);
        propertiesLayout->addLayout(row);
        QSlider *slider = new QSlider(Qt::Horizontal);
        slider->setRange(0, 100);
        slider->setValue(value);
        propertiesLayout->addWidget(slider);
        if (valueLabelOut) *valueLabelOut = valueLabel;
        return slider;
    };

    QLabel *xValueLabel = nullptr;
    QLabel *yValueLabel = nullptr;
    QLabel *scaleValueLabel = nullptr;
    QLabel *opacityValueLabel = nullptr;
    QLabel *positionTitle = new QLabel("Position (video frame)");
    positionTitle->setStyleSheet("font-weight:bold;");
    propertiesLayout->addWidget(positionTitle);
    QSlider *xPositionSlider = addPercentSlider("Horizontal · X", 50, &xValueLabel);
    QSlider *yPositionSlider = addPercentSlider("Vertical · Y", 78, &yValueLabel);
    QSlider *scaleSlider = addPercentSlider("Size", 72, &scaleValueLabel);
    scaleSlider->setMinimum(20);
    QSlider *opacitySlider = addPercentSlider("Opacity", 92, &opacityValueLabel);

    // Waveform geometry and animated gradient controls.
    QLabel *waveTitle = new QLabel("WAVEFORM SETTINGS");
    waveTitle->setObjectName("sectionTitle");
    propertiesLayout->addWidget(waveTitle);

    auto addWaveSlider = [&propertiesLayout,bindSlider](const QString &key, const QString &name, int min, int max,
                                            int initial, const QString &suffix) {
        QHBoxLayout *row = new QHBoxLayout;
        QLabel *label = new QLabel(name);
        const auto format=[key,suffix](int v){
            if(key=="LinesGlow" || key=="LinesMoveSpeed" || key=="LinesShapeSpeed")
                return QString::number(v/10.0,'f',1)+"x";
            if(key=="LinesLag")return QString::number(v/100.0,'f',2)+" s";
            return QString::number(v)+suffix;
        };
        QLabel *value = new QLabel(format(initial));
        value->setMinimumWidth(50);
        value->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        row->addWidget(label);
        row->addStretch();
        row->addWidget(value);
        propertiesLayout->addLayout(row);
        QSlider *slider = new QSlider(Qt::Horizontal);
        slider->setRange(min, max);
        slider->setValue(initial);
        bindSlider(key,slider);
        propertiesLayout->addWidget(slider);
        QObject::connect(slider, &QSlider::valueChanged, slider,
                         [value, format](int v) {
                             value->setText(format(v));
                         });
        return slider;
    };

    addWaveSlider("ColumnCount", "Number of Bars", 8, 128, 64, "");
    addWaveSlider("HeightPercent", "Bar Height", 10, 200, 100, "%");
    auto *sensitivitySlider=addWaveSlider("SpectrumSensitivity", "Spectrum Sensitivity", 0, 100, 50, "%");
    sensitivitySlider->setToolTip(tr("Timeline Spectrum response speed: 0% = smoother, 50% = original, 100% = faster. "
        "Does not amplify FFT values or change Bar Height. Applies to Preview and Export."));
    addWaveSlider("ThicknessPercent", "Bar Thickness", 10, 100, 75, "%");
    addWaveSlider("SpectrumParticleSize", "Dancing Particle Size", 1, 100, 35, "%");
    addWaveSlider("GlowPercent", "Glow", 0, 100, 0, "%");
    addWaveSlider("GlowRadius", "Glow Radius", 0, 100, 50, "%");
    addWaveSlider("GlowIntensity", "Glow Intensity", 0, 100, 100, "%");
    QCheckBox *peakHoldToggle = new QCheckBox("Peak Hold (GPU Bars)");
    peakHoldToggle->setChecked(false);
    propertiesLayout->addWidget(peakHoldToggle);

    addWaveSlider("GradientSpeed", "Gradient Speed", 0, 100, 0, "%");
    addWaveSlider("CurveTravelSpeed", "Legacy Waveform Curve Travel Speed", 0, 100, 35, "%");
    addWaveSlider("CurveReleaseSpeed", "Legacy Waveform Straighten Speed", 0, 100, 80, "%");
    auto *linesPanel=new QWidget;
    propertiesLayout->addWidget(linesPanel);
    auto *sharedSpectrumLayout=propertiesLayout;
    propertiesLayout=new QVBoxLayout(linesPanel);
    propertiesLayout->setContentsMargins(0,8,0,4);
    auto *linesTitle=new QLabel("Waveform Lines - Bump");
    linesTitle->setStyleSheet("font-weight:bold;");
    propertiesLayout->addWidget(linesTitle);
    auto *linesHint=new QLabel("Lines uses these controls plus Position, Scale and Opacity. Select Gradient in Color Mode to use the shared gradient editor, interpolation and speed. Shared Bars, Sensitivity and Glow controls do not drive Lines.");
    linesHint->setWordWrap(true);propertiesLayout->addWidget(linesHint);
    addWaveSlider("LinesPoints","Sample points",16,160,64,"");
    addWaveSlider("LinesBumpCount","Bump count",1,2,2,"");
    addWaveSlider("LinesAmplitude","Amplitude",10,250,100,"%");
    addWaveSlider("LinesMoveSpeed","Move speed",1,100,10,"");
    addWaveSlider("LinesShapeSpeed","Shape speed",1,100,10,"");
    addWaveSlider("LinesLag","Phase lag",0,100,12,"");
    addWaveSlider("LinesGlow","Lines Neon",0,100,10,"");
    const auto addLinesColor=[this,effectBindings,&propertiesLayout](const QString &key,const QString &label,const QString &initial){
        auto *button=new QPushButton;
        const auto set=[button,label](const QString &value){
            WfsEffects::setLineColorSwatch(button,label,value);
        };
        set(initial);propertiesLayout->addWidget(button);
        effectBindings->add(key,[button]{return QJsonValue(button->property("linesColor").toString());},
            [set](const QJsonValue &v){set(v.toString());});
        connect(button,&QPushButton::clicked,this,[this,button,set]{
            const auto c=QColorDialog::getColor(QColor(button->property("linesColor").toString()),this,
                tr("Select Lines color"),QColorDialog::ShowAlphaChannel);
            if(c.isValid()){set(c.name(QColor::HexArgb));emit effectPropertiesChanged();}
        });
        return button;
    };
    auto *linesColorAButton=addLinesColor("LinesColorA","Color A","#ffffffff");
    auto *linesColorBButton=addLinesColor("LinesColorB","Color B","#ffffe600");
    propertiesLayout=sharedSpectrumLayout;
    linesPanel->setVisible(visualModeCombo->currentIndex()==1);
    connect(visualModeCombo,qOverload<int>(&QComboBox::currentIndexChanged),linesPanel,
        [linesPanel](int index){linesPanel->setVisible(index==1);});

    // Local alias: class members cannot be captured directly by lambdas.
    auto overlay = editorPalette;
    SpectrumDisplay *previewOverlay = spectrumOverlay;
    connect(rendererModeCombo, qOverload<int>(&QComboBox::currentIndexChanged),
            this, [this, previewOverlay](int index) {
        const bool cpuFallback = (index == 1);
        previewOverlay->setForceCpuFallback(cpuFallback);
        spectrumDisplay->setForceCpuFallback(cpuFallback);
        statusBar()->showMessage(cpuFallback
            ? "Preview renderer: CPU fallback (QPainter)"
            : "Preview renderer: Hybrid GPU (D3D11 composite + readback)", 4000);
    });
    connect(diagnosticsButton, &QPushButton::clicked, this, [this, previewOverlay]() {
        // Capture one consistent text snapshot so the user can inspect it or
        // copy the complete CPU + D3D11 report without opening other panels.
        const auto activity=timelinePlayback && timelinePlayback->active()
            ?timelineAudio->linesProfile():spectrumAnalyzer->linesProfile();
        const auto paint=SpectrumRenderer::linesPaintProfile();
        const QString diagnostics = previewOverlay->diagnosticsText()+QStringLiteral(
            "\n\nLines PCM activity (since audio/region reset)\n"
            "Calls: %1 | raw windows: %2 | last windows: %3 | level: %4\n"
            "Last/avg/max: %5 / %6 / %7 ms\n"
            "Lines paint (GUI thread; includes snapshot draws): %8 calls\n"
            "Last/avg/max: %9 / %10 / %11 ms\n")
            .arg(qulonglong(activity.calls)).arg(qulonglong(activity.reads)).arg(activity.lastReads)
            .arg(activity.lastLevel,0,'f',4).arg(activity.lastMs,0,'f',3)
            .arg(activity.meanMs,0,'f',3).arg(activity.maxMs,0,'f',3)
            .arg(qulonglong(paint.calls)).arg(paint.lastMs,0,'f',3)
            .arg(paint.meanMs,0,'f',3).arg(paint.maxMs,0,'f',3);

        QDialog dialog(this);
        dialog.setWindowTitle("WaveformStudio — Renderer Diagnostics");
        dialog.resize(900, 640);

        auto *dialogLayout = new QVBoxLayout(&dialog);
        auto *textView = new QPlainTextEdit(&dialog);
        textView->setReadOnly(true);
        textView->setLineWrapMode(QPlainTextEdit::NoWrap);
        textView->setPlainText(diagnostics);
        dialogLayout->addWidget(textView, 1);

        auto *buttonLayout = new QHBoxLayout;
        buttonLayout->addStretch();
        auto *copyButton = new QPushButton("Copy all diagnostics", &dialog);
        auto *closeButton = new QPushButton("Close", &dialog);
        buttonLayout->addWidget(copyButton);
        buttonLayout->addWidget(closeButton);
        dialogLayout->addLayout(buttonLayout);

        connect(copyButton, &QPushButton::clicked, &dialog,
                [this, diagnostics, copyButton]() {
            QApplication::clipboard()->setText(diagnostics);
            copyButton->setText("Copied to clipboard");
            statusBar()->showMessage(
                "Renderer diagnostics copied — paste them into the chat", 5000);
        });
        connect(closeButton, &QPushButton::clicked,
                &dialog, &QDialog::accept);
        dialog.exec();
    });

    // Populate the Photoshop-like editable gradient-stop list.
    auto refreshGradientList = [this, overlay, gradientStopsList, gradientEditor, stopPosition]() {
        gradientStopsList->clear();
        const auto stops = overlay->getGradientStops();
        for (int i = 0; i < stops.size(); ++i) {
            const QColor c = stops[i].second;
            auto *item = new QListWidgetItem(
                QString("%1%   %2").arg(qRound(stops[i].first * 100)).arg(c.name().toUpper()),
                gradientStopsList);
            item->setBackground(c);
            item->setForeground((c.lightness() > 140) ? QColor("#202124") : QColor("#FFFFFF"));
            item->setData(Qt::UserRole, i);
        }
        const int selected = qBound(0, overlay->selectedStopIndex, qMax(0,gradientStopsList->count()-1));
        if (gradientStopsList->count() > 0) gradientStopsList->setCurrentRow(selected);
        gradientEditor->stops=stops;
        gradientEditor->selected=selected;
        gradientEditor->refresh();
        QSignalBlocker block(stopPosition);
        if(!stops.isEmpty()) stopPosition->setValue(qRound(stops[selected].first*100));
        emit effectPropertiesChanged();
    };
    refreshGradientList();

    auto updateColorControls = [visualModeCombo,linesColorModeCombo,linesColorAButton,linesColorBButton,
                                 colorModeCombo, colorButton, gradientTitle,
                                 gradientStopsList, gradientEditor, stopPosition, interpolationCombo, presetCombo, savePresetButton, addStopButton, removeStopButton,
                                 changeStopColorButton]() {
        const bool lines=visualModeCombo->currentIndex()==1;
        const bool gradient=lines?linesColorModeCombo->currentIndex()==1:colorModeCombo->currentIndex()==0;
        colorModeCombo->setVisible(!lines);linesColorModeCombo->setVisible(lines);
        linesColorAButton->setVisible(lines&&!gradient);linesColorBButton->setVisible(lines&&!gradient);
        colorButton->setVisible(!lines&&!gradient);
        gradientTitle->setVisible(gradient);
        gradientStopsList->setVisible(false);
        gradientEditor->setVisible(gradient);
        stopPosition->setVisible(gradient);
        interpolationCombo->setVisible(gradient);
        presetCombo->setVisible(gradient);
        savePresetButton->setVisible(gradient);
        addStopButton->setVisible(gradient);
        removeStopButton->setVisible(gradient);
        changeStopColorButton->setVisible(gradient);
    };
    updateColorControls();
    connect(visualModeCombo,qOverload<int>(&QComboBox::currentIndexChanged),this,
        [updateColorControls](int){updateColorControls();});
    connect(linesColorModeCombo,qOverload<int>(&QComboBox::currentIndexChanged),this,
        [updateColorControls](int){updateColorControls();});

    // Live gradient editor: synchronize drag, selection and color edits.
    gradientEditor->changed = [this, overlay, gradientEditor, gradientStopsList, stopPosition]() {
        overlay->setGradientStops(gradientEditor->stops);
        overlay->selectedStopIndex=gradientEditor->selected;
        QSignalBlocker block1(gradientStopsList);
        QSignalBlocker block2(stopPosition);
        gradientStopsList->setCurrentRow(gradientEditor->selected);
        if(gradientEditor->selected>=0 && gradientEditor->selected<gradientEditor->stops.size())
            stopPosition->setValue(qRound(gradientEditor->stops[gradientEditor->selected].first*100));
        emit effectPropertiesChanged();
    };
    gradientEditor->selectionChanged = [overlay, gradientStopsList, stopPosition, gradientEditor](int index) {
        overlay->selectedStopIndex=index;
        QSignalBlocker block(gradientStopsList);
        QSignalBlocker positionBlock(stopPosition);
        gradientStopsList->setCurrentRow(index);
        if(index>=0 && index<gradientEditor->stops.size()) stopPosition->setValue(qRound(gradientEditor->stops[index].first*100));
    };
    gradientEditor->editColor = [this, gradientEditor](int) {
        const int i=gradientEditor->selected;
        if(i<0 || i>=gradientEditor->stops.size()) return;
        const QColor c=QColorDialog::getColor(gradientEditor->stops[i].second,this,"Gradient Stop Color");
        if(c.isValid()) {gradientEditor->stops[i].second=c; gradientEditor->refresh(); if(gradientEditor->changed) gradientEditor->changed();}
    };
    connect(stopPosition,qOverload<int>(&QSpinBox::valueChanged),this,[gradientEditor](int v){
        const int i=gradientEditor->selected;
        if(i<0 || i>=gradientEditor->stops.size()) return;
        const qreal lo=i>0?gradientEditor->stops[i-1].first+0.001:0;
        const qreal hi=i+1<gradientEditor->stops.size()?gradientEditor->stops[i+1].first-0.001:1;
        if(lo>hi)return;
        gradientEditor->stops[i].first=qBound(lo,v/100.0,hi);
        gradientEditor->refresh(); if(gradientEditor->changed) gradientEditor->changed();
    });

    auto applyPreset = [gradientEditor](const QString &name) {
        GradientEditor::Stops stops;
        if(name=="Ocean Blue") stops={{0,QColor("#00D5FF")},{0.5,QColor("#376BFF")},{1,QColor("#D64DFF")}};
        else if(name=="Sunset") stops={{0,QColor("#FFCB52")},{0.5,QColor("#FF5368")},{1,QColor("#8A2BE2")}};
        else if(name=="Neon") stops={{0,QColor("#39FF14")},{0.5,QColor("#00D9FF")},{1,QColor("#FF20C5")}};
        else if(name=="Rainbow") stops={{0,QColor("#FF3030")},{0.25,QColor("#FFD500")},{0.5,QColor("#00DD77")},{0.75,QColor("#307BFF")},{1,QColor("#C03CFF")}};
        else {
            QSettings settings("WaveformStudio","WaveformStudio");
            const QVariantList stored=settings.value("gradients/"+name).toList();
            for(const QVariant &v:stored) {
                const QVariantMap m=v.toMap();
                const QColor c(m.value("color").toString());
                if(c.isValid()) stops.append({m.value("position").toDouble(),c});
            }
        }
        if(stops.size()>=2) gradientEditor->setStops(stops);
    };
    {
        QSettings settings("WaveformStudio","WaveformStudio");
        settings.beginGroup("gradients");
        for(const QString &name:settings.childKeys()) if(presetCombo->findText(name)<0) presetCombo->addItem(name);
        settings.endGroup();
    }
    connect(presetCombo,&QComboBox::currentTextChanged,this,applyPreset);
    connect(savePresetButton,&QPushButton::clicked,this,[this,gradientEditor,presetCombo](){
        bool ok=false;
        const QString name=QInputDialog::getText(this,"Save Gradient Preset","Preset name:",QLineEdit::Normal,QString(),&ok).trimmed();
        if(!ok || name.isEmpty() || name.contains('/')) return;
        QVariantList saved;
        for(const auto &stop:gradientEditor->stops) {
            QVariantMap m; m.insert("position",stop.first); m.insert("color",stop.second.name(QColor::HexArgb)); saved.append(m);
        }
        QSettings settings("WaveformStudio","WaveformStudio");
        settings.setValue("gradients/"+name,saved);
        if(presetCombo->findText(name)<0) presetCombo->addItem(name);
        presetCombo->setCurrentText(name);
    });
    connect(colorModeCombo, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [updateColorControls](int) {
        updateColorControls();
    });
    connect(colorButton, &QPushButton::clicked, this, [this, overlay]() {
        const QColor color = QColorDialog::getColor(overlay->getSolidColor(), this,
                                                      "Choose Spectrum Color");
        if (color.isValid()) { overlay->setSolidColor(color); emit effectPropertiesChanged(); }
    });
    connect(addStopButton, &QPushButton::clicked, this,
            [overlay, refreshGradientList]() {
        overlay->addGradientStop(); refreshGradientList();
    });
    connect(removeStopButton, &QPushButton::clicked, this,
            [overlay, gradientStopsList, refreshGradientList]() {
        const int row = gradientStopsList->currentRow();
        if (!overlay->removeGradientStop(row)) return;
        refreshGradientList();
    });
    connect(changeStopColorButton, &QPushButton::clicked, this,
            [this, overlay, gradientStopsList, refreshGradientList]() {
        const int row = gradientStopsList->currentRow();
        const auto stops = overlay->getGradientStops();
        if (row < 0 || row >= stops.size()) return;
        const QColor color = QColorDialog::getColor(stops[row].second, this,
                                                      "Change Gradient Stop Color");
        if (color.isValid()) { overlay->setGradientStopColor(row, color); refreshGradientList(); }
    });
    connect(gradientStopsList, &QListWidget::currentRowChanged,
            this, [overlay](int row) {
        if (row >= 0) overlay->selectedStopIndex = row;
    });
    connect(xPositionSlider, &QSlider::valueChanged, this,
            [xValueLabel](int value) {
        xValueLabel->setText(QString::number(value) + "%");

    });
    connect(yPositionSlider, &QSlider::valueChanged, this,
            [yValueLabel](int value) {
        yValueLabel->setText(QString::number(value) + "%");

    });
    connect(scaleSlider, &QSlider::valueChanged, this, [scaleValueLabel](int value) {
        scaleValueLabel->setText(QString::number(value) + "%");
    });
    connect(opacitySlider, &QSlider::valueChanged, this, [opacityValueLabel](int value) {
        opacityValueLabel->setText(QString::number(value) + "%");
    });

    // Bokeh has its own page; its controls are not mixed with Spectrum.
    propertiesLayout->addStretch();
    QWidget *bokehPropertiesPage = new QWidget(propertiesStack);
    QVBoxLayout *bokehPropertiesLayout = new QVBoxLayout(bokehPropertiesPage);
    bokehPropertiesLayout->setContentsMargins(2, 4, 2, 4);
    bokehPropertiesLayout->setSpacing(9);
    propertiesStack->addWidget(bokehPropertiesPage);
    propertiesLayout = bokehPropertiesLayout;

    QLabel *bokehTitle = new QLabel("BOKEH OVERLAY");
    bokehTitle->setObjectName("sectionTitle");
    propertiesLayout->addWidget(bokehTitle);
    QCheckBox *bokehToggle = new QCheckBox("Bokeh Overlay");
    propertiesLayout->addWidget(bokehToggle);

    addWaveSlider("BokehCount", "Bokeh Density", 4, 100, 28, "");
    addWaveSlider("BokehSize", "Bokeh Size", 1, 100, 35, "%");
    addWaveSlider("BokehSpeed", "Bokeh Speed", 0, 100, 35, "%");
    addWaveSlider("BokehOpacity", "Bokeh Opacity", 0, 100, 55, "%");
    QComboBox *bokehShapeBox = new QComboBox;
    bokehShapeBox->addItems({"Circle", "Hexagon", "Heart"});
    propertiesLayout->addWidget(new QLabel("Bokeh Shape"));
    propertiesLayout->addWidget(bokehShapeBox);

    addWaveSlider("BokehBlur", "Bokeh Blur", 0, 100, 70, "%");
    addWaveSlider("BokehGlow", "Bokeh Glow", 0, 100, 60, "%");
    addWaveSlider("BokehDepth", "Bokeh Depth", 0, 100, 45, "%");
    addWaveSlider("BokehTwinkle", "Bokeh Twinkle", 0, 100, 22, "%");
    addWaveSlider("BokehAudioSmoothing", "Bokeh Audio Smoothing", 0, 100, 65, "%");
    QComboBox *bokehDirectionBox = new QComboBox;
    bokehDirectionBox->addItems({"Up", "Down", "Right", "Left"});
    propertiesLayout->addWidget(new QLabel("Bokeh Direction"));
    propertiesLayout->addWidget(bokehDirectionBox);

    QCheckBox *bokehGradientToggle = new QCheckBox("Bokeh Two-Color Gradient");
    propertiesLayout->addWidget(bokehGradientToggle);

    QPushButton *bokehSecondColorButton = new QPushButton("Bokeh Outer Color");
    propertiesLayout->addWidget(bokehSecondColorButton);
    connect(bokehSecondColorButton, &QPushButton::clicked, this, [this,overlay]() {
        const QColor chosen = QColorDialog::getColor(overlay->getBokehSecondaryColor(), this, "Bokeh Outer Color");
        if (!chosen.isValid()) return;
        overlay->setBokehSecondaryColor(chosen);

        emit effectPropertiesChanged();
    });
    QCheckBox *bokehReactive = new QCheckBox("Bokeh Audio Reactive");
    propertiesLayout->addWidget(bokehReactive);

    addWaveSlider("BokehSensitivity", "Bokeh Audio Sensitivity", 0, 100, 60, "%");
    QPushButton *bokehColorButton = new QPushButton("Bokeh Color");
    propertiesLayout->addWidget(bokehColorButton);
    connect(bokehColorButton, &QPushButton::clicked, this, [this,overlay]() {
        const QColor chosen = QColorDialog::getColor(overlay->getBokehColor(), this, "Bokeh Color");
        if (!chosen.isValid()) return;
        overlay->setBokehColor(chosen);

        emit effectPropertiesChanged();
    });

    // Whole-frame effects have a dedicated properties page.
    propertiesLayout->addStretch();
    QWidget *frameEffectsPropertiesPage = new QWidget(propertiesStack);
    QVBoxLayout *frameEffectsPropertiesLayout = new QVBoxLayout(frameEffectsPropertiesPage);
    frameEffectsPropertiesLayout->setContentsMargins(2, 4, 2, 4);
    frameEffectsPropertiesLayout->setSpacing(9);
    propertiesStack->addWidget(frameEffectsPropertiesPage);
    propertiesLayout = frameEffectsPropertiesLayout;

    QLabel *frameEffectsTitle = new QLabel("AUDIO ZOOM");
    frameEffectsTitle->setObjectName("sectionTitle");
    propertiesLayout->addWidget(frameEffectsTitle);

    QCheckBox *audioZoomToggle = new QCheckBox("1 · Audio Zoom");
    audioZoomToggle->setToolTip("Zoom the entire video frame with audio energy.");
    propertiesLayout->addWidget(audioZoomToggle);
    addWaveSlider("AudioZoomAmount", "Zoom Amount", 0, 100, 30, "%");
    addWaveSlider("AudioZoomSensitivity", "Zoom Sensitivity", 0, 100, 60, "%");
    addWaveSlider("AudioZoomSmoothing", "Zoom Smoothing", 0, 100, 65, "%");

    propertiesLayout->addStretch();
    QWidget *audioShakePropertiesPage = new QWidget(propertiesStack);
    QVBoxLayout *audioShakePropertiesLayout = new QVBoxLayout(audioShakePropertiesPage);
    audioShakePropertiesLayout->setContentsMargins(2, 4, 2, 4);
    audioShakePropertiesLayout->setSpacing(9);
    propertiesStack->addWidget(audioShakePropertiesPage);
    propertiesLayout = audioShakePropertiesLayout;
    QLabel *audioShakeTitle = new QLabel("AUDIO SHAKE");
    audioShakeTitle->setObjectName("sectionTitle");
    propertiesLayout->addWidget(audioShakeTitle);

    QCheckBox *audioShakeToggle = new QCheckBox("Audio Shake");
    audioShakeToggle->setToolTip("Shake the entire video frame in response to audio.");
    propertiesLayout->addWidget(audioShakeToggle);
    addWaveSlider("AudioShakeAmount", "Shake Amount", 0, 100, 20, "%");
    addWaveSlider("AudioShakeSpeed", "Shake Speed", 0, 100, 50, "%");
    addWaveSlider("AudioShakeHorizontal", "Horizontal Shake", 0, 100, 50, "%");
    addWaveSlider("AudioShakeVertical", "Vertical Shake", 0, 100, 50, "%");
    addWaveSlider("AudioShakeSensitivity", "Shake Sensitivity", 0, 100, 60, "%");
    addWaveSlider("AudioShakeSmoothing", "Shake Smoothing", 0, 100, 70, "%");

    propertiesLayout->addStretch();
    QWidget *exposurePulsePropertiesPage = new QWidget(propertiesStack);
    QVBoxLayout *exposurePulsePropertiesLayout = new QVBoxLayout(exposurePulsePropertiesPage);
    exposurePulsePropertiesLayout->setContentsMargins(2, 4, 2, 4);
    exposurePulsePropertiesLayout->setSpacing(9);
    propertiesStack->addWidget(exposurePulsePropertiesPage);
    propertiesLayout = exposurePulsePropertiesLayout;
    QLabel *exposurePulseTitle = new QLabel("EXPOSURE PULSE");
    exposurePulseTitle->setObjectName("sectionTitle");
    propertiesLayout->addWidget(exposurePulseTitle);

    QCheckBox *exposurePulseToggle = new QCheckBox("Zoom + Exposure Pulse");
    exposurePulseToggle->setToolTip("Combine audio zoom with a soft brightness flash.");
    propertiesLayout->addWidget(exposurePulseToggle);
    addWaveSlider("ExposureZoomAmount", "Pulse Zoom", 0, 100, 20, "%");
    addWaveSlider("ExposureBrightnessAmount", "Brightness Pulse", 0, 100, 25, "%");
    addWaveSlider("ExposureSensitivity", "Pulse Sensitivity", 0, 100, 60, "%");
    addWaveSlider("ExposureSmoothing", "Pulse Smoothing", 0, 100, 70, "%");

    propertiesLayout->addStretch();
    QWidget *edgeGlowPropertiesPage = new QWidget(propertiesStack);
    QVBoxLayout *edgeGlowPropertiesLayout = new QVBoxLayout(edgeGlowPropertiesPage);
    edgeGlowPropertiesLayout->setContentsMargins(2, 4, 2, 4);
    edgeGlowPropertiesLayout->setSpacing(9);
    propertiesStack->addWidget(edgeGlowPropertiesPage);
    propertiesLayout = edgeGlowPropertiesLayout;
    QLabel *edgeGlowTitle = new QLabel("GLOW OVERLAY");
    edgeGlowTitle->setObjectName("sectionTitle");
    propertiesLayout->addWidget(edgeGlowTitle);

    QCheckBox *edgeGlowToggle = new QCheckBox("Rounded Frame Edge Glow");
    edgeGlowToggle->setToolTip("Soft rounded-rectangle glow around the video edges, fading inward with Spectrum-style Gradient colors.");
    propertiesLayout->addWidget(edgeGlowToggle);
    addWaveSlider("EdgeGlowOpacity", "Edge Opacity", 0, 100, 35, "%");
    addWaveSlider("EdgeGlowSpread", "Glow Radius", 5, 20, 12, "%");
    addWaveSlider("EdgeGlowGradientSpeed", "Gradient Speed", 0, 100, 25, "%");
    addWaveSlider("EdgeGlowSensitivity", "Edge Sensitivity", 0, 100, 60, "%");
    addWaveSlider("EdgeGlowSmoothing", "Edge Smoothing", 0, 100, 75, "%");

    propertiesLayout->addWidget(new QLabel("Glow Gradient"));
    GradientEditor *glowGradientEditor = new GradientEditor;
    glowGradientEditor->setStops({
        {0.0, QColor("#00D5FF")}, {0.33, QColor("#376BFF")},
        {0.66, QColor("#D64DFF")}, {1.0, QColor("#00D5FF")}
    });
    propertiesLayout->addWidget(glowGradientEditor);
    glowGradientEditor->changed = [this]() {
        emit effectPropertiesChanged();
    };
    glowGradientEditor->editColor = [this, glowGradientEditor](int index) {
        if (index < 0 || index >= glowGradientEditor->stops.size()) return;
        const QColor selected = QColorDialog::getColor(
            glowGradientEditor->stops[index].second, this, "Edit Glow Gradient Stop");
        if (!selected.isValid()) return;
        glowGradientEditor->stops[index].second = selected;
        glowGradientEditor->refresh();
        if (glowGradientEditor->changed) glowGradientEditor->changed();
    };
    glowGradientEditor->changed();

    propertiesLayout->addStretch();

    QWidget *rainGlassPropertiesPage = new QWidget(propertiesStack);
    QVBoxLayout *rainGlassPropertiesLayout = new QVBoxLayout(rainGlassPropertiesPage);
    rainGlassPropertiesLayout->setContentsMargins(2, 4, 2, 4);
    rainGlassPropertiesLayout->setSpacing(9);
    propertiesStack->addWidget(rainGlassPropertiesPage);
    propertiesLayout = rainGlassPropertiesLayout;
    QLabel *rainGlassTitle = new QLabel("RAIN GLASS");
    rainGlassTitle->setObjectName("sectionTitle");
    propertiesLayout->addWidget(rainGlassTitle);
    QCheckBox *rainGlassToggle = new QCheckBox("Enable Rain Glass");
    propertiesLayout->addWidget(rainGlassToggle);

    addWaveSlider("RainGlassCount", "Droplet Density", 1, 180, 70, "");
    addWaveSlider("RainGlassSize", "Droplet Size", 1, 100, 45, "%");
    addWaveSlider("RainGlassSpeed", "Fall Speed", 0, 100, 55, "%");
    addWaveSlider("RainGlassOpacity", "Opacity", 0, 100, 55, "%");
    addWaveSlider("RainGlassStreakLength", "Streak Length", 0, 100, 35, "%");
    QCheckBox *rainAudioReactiveToggle = new QCheckBox("Audio Reactive");
    propertiesLayout->addWidget(rainAudioReactiveToggle);

    addWaveSlider("RainGlassSensitivity", "Audio Sensitivity", 0, 100, 55, "%");

    propertiesLayout->addStretch();
    QWidget *particlesPropertiesPage = new QWidget(propertiesStack);
    QVBoxLayout *particlesPropertiesLayout = new QVBoxLayout(particlesPropertiesPage);
    particlesPropertiesLayout->setContentsMargins(2, 4, 2, 4);
    particlesPropertiesLayout->setSpacing(9);
    propertiesStack->addWidget(particlesPropertiesPage);
    propertiesLayout = particlesPropertiesLayout;
    QLabel *particlesTitle = new QLabel("PARTICLES OVERLAY");
    particlesTitle->setObjectName("sectionTitle");
    propertiesLayout->addWidget(particlesTitle);
    QCheckBox *particlesToggle = new QCheckBox("Enable Particles");
    propertiesLayout->addWidget(particlesToggle);

    addWaveSlider("ParticleCount", "Particle Count", 1, 180, 45, "");
    addWaveSlider("ParticleSize", "Particle Size", 1, 100, 35, "%");
    addWaveSlider("ParticleSpeed", "Movement Speed", 0, 100, 35, "%");
    addWaveSlider("ParticleOpacity", "Opacity", 0, 100, 65, "%");
    addWaveSlider("ParticleGlow", "Glow", 0, 100, 60, "%");
    addWaveSlider("ParticleTwinkle", "Twinkle", 0, 100, 25, "%");
    QCheckBox *particlesRandomMotionToggle = new QCheckBox("Random Motion");
    particlesRandomMotionToggle->setToolTip("Give each particle an independent drifting path instead of a shared upward flow.");
    propertiesLayout->addWidget(particlesRandomMotionToggle);

    QCheckBox *particlesAudioReactiveToggle = new QCheckBox("Audio Reactive");
    propertiesLayout->addWidget(particlesAudioReactiveToggle);

    addWaveSlider("ParticleSensitivity", "Audio Sensitivity", 0, 100, 55, "%");

    propertiesLayout->addStretch();

    QWidget *unavailablePropertiesPage = new QWidget(propertiesStack);
    QVBoxLayout *unavailablePropertiesLayout = new QVBoxLayout(unavailablePropertiesPage);
    unavailablePropertiesLayout->setContentsMargins(2, 4, 2, 4);
    QLabel *unavailablePropertiesMessage = new QLabel(
        "This effect is listed in the library. Its editable properties will appear here when the effect is implemented.");
    unavailablePropertiesMessage->setWordWrap(true);
    unavailablePropertiesMessage->setStyleSheet("color:#9299A3;padding:8px;");
    unavailablePropertiesLayout->addWidget(unavailablePropertiesMessage);
    unavailablePropertiesLayout->addStretch();
    propertiesStack->addWidget(unavailablePropertiesPage);

    unavailablePropertiesMessage->setText("Select a Spectrum or Overlay clip on the Timeline to edit its properties.");
    propertiesStack->setCurrentIndex(8);
    visualModeCombo->setCurrentIndex(1);
    // Presence on an enabled track controls activation, rather than a second global checkbox.
    for(auto *toggle:{bokehToggle,audioZoomToggle,audioShakeToggle,exposurePulseToggle,
                      edgeGlowToggle,rainGlassToggle,particlesToggle})toggle->hide();

    // Bind controls to the selected clip's base snapshot, independently of playback.
    const auto bindCombo = [this,effectBindings](const QString &key,QComboBox *combo) {
        effectBindings->add(key,[combo] { return QJsonValue(combo->currentIndex()); },
            [combo](const QJsonValue &v) { combo->setCurrentIndex(v.toInt()); });
        connect(combo,qOverload<int>(&QComboBox::currentIndexChanged),this,
            [this] { emit effectPropertiesChanged(); });
    };
    const auto bindCheck = [this,effectBindings](const QString &key,QCheckBox *check) {
        effectBindings->add(key,[check] { return QJsonValue(check->isChecked()?1:0); },
            [check](const QJsonValue &v) { check->setChecked(v.toInt()!=0); });
        connect(check,&QCheckBox::toggled,this,[this] { emit effectPropertiesChanged(); });
    };
    bindSlider("PositionX",xPositionSlider);
    bindSlider("PositionY",yPositionSlider);
    bindSlider("ScalePercent",scaleSlider);
    bindSlider("OpacityPercent",opacitySlider);
    bindCombo("VisualMode",visualModeCombo);
    bindCombo("ColorMode",colorModeCombo);
    bindCombo("LinesColorMode",linesColorModeCombo);
    bindCombo("Interpolation",interpolationCombo);
    bindCombo("BokehShape",bokehShapeBox);
    bindCombo("BokehDirection",bokehDirectionBox);
    bindCheck("PeakHoldEnabled",peakHoldToggle);
    bindCheck("BokehEnabled",bokehToggle);
    bindCheck("BokehGradientEnabled",bokehGradientToggle);
    bindCheck("BokehAudioReactive",bokehReactive);
    bindCheck("AudioZoomEnabled",audioZoomToggle);
    bindCheck("AudioShakeEnabled",audioShakeToggle);
    bindCheck("ExposurePulseEnabled",exposurePulseToggle);
    bindCheck("EdgeGlowEnabled",edgeGlowToggle);
    bindCheck("RainGlassEnabled",rainGlassToggle);
    bindCheck("RainGlassAudioReactive",rainAudioReactiveToggle);
    bindCheck("ParticlesEnabled",particlesToggle);
    bindCheck("ParticleRandomMotion",particlesRandomMotionToggle);
    bindCheck("ParticlesAudioReactive",particlesAudioReactiveToggle);
    effectBindings->add("SolidColor",[overlay] {
        return QJsonValue(overlay->getSolidColor().name(QColor::HexArgb));
    },[overlay](const QJsonValue &v) { overlay->setSolidColor(QColor(v.toString())); });
    effectBindings->add("BokehColor",[overlay] {
        return QJsonValue(overlay->getBokehColor().name(QColor::HexArgb));
    },[this,overlay](const QJsonValue &v) {
        overlay->setBokehColor(QColor(v.toString()));});
    effectBindings->add("BokehSecondaryColor",[overlay] {
        return QJsonValue(overlay->getBokehSecondaryColor().name(QColor::HexArgb));
    },[this,overlay](const QJsonValue &v) {
        overlay->setBokehSecondaryColor(QColor(v.toString()));});
    const auto gradientToJson = [](const GradientEditor::Stops &stops) {
        QJsonArray a;
        for (const auto &stop : stops)
            a.append(QJsonObject{{"position",double(stop.first)},{"color",stop.second.name(QColor::HexArgb)}});
        return QJsonValue(a);
    };
    const auto gradientFromJson = [](const QJsonValue &v) {
        GradientEditor::Stops stops;
        for (const auto entry : v.toArray()) {
            const auto stop=entry.toObject();
            stops.append({qreal(stop.value("position").toDouble()),QColor(stop.value("color").toString())});
        }
        return stops;
    };
    effectBindings->add("SpectrumGradient",[overlay,gradientToJson] {
        return gradientToJson(overlay->getGradientStops());
    },[overlay,refreshGradientList,presetCombo,gradientFromJson](const QJsonValue &v) {
        overlay->selectedStopIndex=0;
        overlay->setGradientStops(gradientFromJson(v));
        refreshGradientList();
        // Actual saved stops, not a machine-local preset name, are authoritative.
        const QSignalBlocker block(presetCombo);
        presetCombo->setCurrentIndex(-1);
    });
    effectBindings->add("EdgeGlowGradient",[glowGradientEditor,gradientToJson] {
        return gradientToJson(glowGradientEditor->stops);
    },[glowGradientEditor,gradientFromJson](const QJsonValue &v) {
        glowGradientEditor->setStops(gradientFromJson(v));
    });
    const QJsonObject effectDefaults = effectBindings->capture();
    sourceEffectState=effectDefaults;
    captureEffectProperties = [this] { return sourceEffectState; };
    effectsList->payload=[this](const QString &name){return WfsEffects::makeClip(name,captureEffectProperties());};
    restoreEffectProperties = [this,effectDefaults](const QJsonObject &state) {
        sourceEffectState=state.isEmpty()?effectDefaults:WfsEffects::withSpectrumSensitivityDefault(state);
        if(!timelineEffectsActive){
            applyEffectState(spectrumOverlay,sourceEffectState,QJsonObject());
            applyEffectState(spectrumDisplay,sourceEffectState,QJsonObject());
        }
    };
    restoreEffectProperties(effectDefaults);
    spectrumOverlay->setTimelineEffectLayers(false,false,{});
    spectrumDisplay->setTimelineEffectLayers(false,false,{});
    // This callback is connected after TimelineWidget exists.
    refreshSelectedEffectProperties=[this,effectBindings,propertiesStack,selectedEffectLabel](bool force){
        const auto selected=timelineWidget->selectedEffectProperties();
        if(!selected.valid){
            editingEffectId=0;editingEffectState=QJsonObject();
            selectedEffectLabel->setText("No effect selected");propertiesStack->setCurrentIndex(8);
            return;
        }
        const int page=selected.type=="Spectrum"?0:selected.type=="Bokeh"?1:selected.type=="AudioZoom"?2:
            selected.type=="AudioShake"?3:selected.type=="ExposurePulse"?4:selected.type=="Glow"?5:
            selected.type=="RainGlass"?6:selected.type=="Particles"?7:8;
        selectedEffectLabel->setText(selected.name+(selected.locked?QStringLiteral(" (Locked)"):QString()));
        propertiesStack->setCurrentIndex(page);
        propertiesStack->currentWidget()->setEnabled(!selected.locked);
        if(!force && editingEffectId==selected.id && editingEffectState==selected.properties)return;
        editingEffectId=selected.id;editingEffectState=selected.properties;
        updatingEffectEditor=true;
        effectBindings->restore(selected.properties);
        updatingEffectEditor=false;
    };
    connect(this,&MainWindow::effectPropertiesChanged,this,[this,effectBindings]{
        if(updatingEffectEditor || !editingEffectId || !timelineWidget)return;
        const auto selected=timelineWidget->selectedEffectProperties();
        if(!selected.valid || selected.id!=editingEffectId || selected.locked)return;
        auto next=selected.properties;
        const auto editor=effectBindings->capture();
        for(auto it=editor.begin();it!=editor.end();++it)
            if(WfsEffects::groupForKey(it.key())==selected.type && it.key()!=WfsEffects::enableKey(selected.type))
                next.insert(it.key(),it.value());
        if(next==selected.properties)return;
        // Do not reset a gradient editor while the mouse is dragging a stop.
        editingEffectState=next;
        if(!timelineWidget->setEffectClipProperties(selected.id,next)){
            refreshSelectedEffectProperties(true);return;
        }
    });

    QScrollArea *propertiesScroll = new QScrollArea;
    propertiesScroll->setWidgetResizable(true);
    propertiesScroll->setFrameShape(QFrame::NoFrame);
    propertiesScroll->setMinimumWidth(230);
    propertiesScroll->setMaximumWidth(340);
    propertiesScroll->setWidget(propertiesPanel);
    workspaceSplitter->addWidget(propertiesScroll);

    workspaceSplitter->setStretchFactor(0, 0);
    workspaceSplitter->setStretchFactor(1, 1);
    workspaceSplitter->setStretchFactor(2, 0);

    workspaceSplitter->setSizes(
        {210, 800, 240}
        );

    // The main workspace is inserted into the vertical splitter below.

    // =========================================================
    // Editable multi-track timeline. Keep the workspace and all following
    // video/effect connections intact.
    QFrame *timelinePanel=new QFrame;timelinePanel->setObjectName("panel");
    timelinePanel->setMinimumHeight(210);timelinePanel->setMaximumHeight(310);
    QVBoxLayout *timelineLayout=new QVBoxLayout(timelinePanel);
    timelineLayout->setContentsMargins(10,8,10,10);
    QHBoxLayout *timelineHeader=new QHBoxLayout;
    QLabel *timelineTitle=new QLabel("TIMELINE");timelineTitle->setObjectName("sectionTitle");
    QPushButton *addTrackButton=new QPushButton("+ Add Track");
    QPushButton *undoTimelineButton=new QPushButton("Undo"),*redoTimelineButton=new QPushButton("Redo");
    QPushButton *timelinePreviewButton=new QPushButton("Timeline Preview");timelinePreviewButton->setCheckable(true);
    timelinePreviewButton->setToolTip("Switch between Timeline playback and the original single-source Preview.");
    QPushButton *zoomOutButton=new QPushButton("−"),*zoomInButton=new QPushButton("+");
    auto *fitTimelineButton=new QPushButton(tr("Fit Timeline"));
    auto *followPlayheadButton=new QPushButton(tr("Follow"));
    followPlayheadButton->setCheckable(true);
    followPlayheadButton->setChecked(false);
    timelineHeader->addWidget(timelineTitle);timelineHeader->addStretch();
    timelineHeader->addWidget(undoTimelineButton);timelineHeader->addWidget(redoTimelineButton);timelineHeader->addWidget(addTrackButton);
    timelineHeader->addWidget(timelinePreviewButton);timelineHeader->addWidget(followPlayheadButton);
    timelineHeader->addWidget(fitTimelineButton);timelineHeader->addWidget(zoomOutButton);timelineHeader->addWidget(zoomInButton);
    timelineLayout->addLayout(timelineHeader);
    timelineWidget=new TimelineWidget;timelineScrollArea=new QScrollArea;
    timelineScrollArea->setWidget(timelineWidget);timelineScrollArea->setWidgetResizable(false);
    timelineScrollArea->setFrameShape(QFrame::NoFrame);timelineLayout->addWidget(timelineScrollArea,1);
    timelineWidget->bindScrollArea(timelineScrollArea);
    QSplitter *verticalWorkspaceSplitter=new QSplitter(Qt::Vertical);
    verticalWorkspaceSplitter->setChildrenCollapsible(false);
    verticalWorkspaceSplitter->addWidget(workspaceSplitter);verticalWorkspaceSplitter->addWidget(timelinePanel);
    verticalWorkspaceSplitter->setStretchFactor(0,3);verticalWorkspaceSplitter->setStretchFactor(1,1);
    verticalWorkspaceSplitter->setSizes({560,250});rootLayout->addWidget(verticalWorkspaceSplitter,1);
    auto *addTrackMenu=new QMenu(addTrackButton);
    for (const auto *kind : {"Video","Audio","Spectrum","Overlay"}) {
        const QString type=QString::fromLatin1(kind);
        connect(addTrackMenu->addAction(type),&QAction::triggered,this,[this,type](){timelineWidget->addTypedTrack(type);});
    }
    addTrackButton->setMenu(addTrackMenu);
    connect(timelineWidget,&TimelineWidget::selectedClipChanged,this,[this]{
        if(refreshSelectedEffectProperties)refreshSelectedEffectProperties(false);
    });
    undoTimelineButton->setEnabled(false);redoTimelineButton->setEnabled(false);
    connect(undoTimelineButton,&QPushButton::clicked,timelineWidget,&TimelineWidget::undo);
    connect(redoTimelineButton,&QPushButton::clicked,timelineWidget,&TimelineWidget::redo);
    connect(timelineWidget,&TimelineWidget::historyChanged,this,[undoTimelineButton,redoTimelineButton](bool canUndo,bool canRedo){undoTimelineButton->setEnabled(canUndo);redoTimelineButton->setEnabled(canRedo);});
    zoomInButton->setToolTip("Zoom in around the Playhead (+ or =)");
    zoomOutButton->setToolTip(tr("Zoom out step by step until all Timeline clips fit (-)."));
    fitTimelineButton->setToolTip(tr("Fit all Timeline clips in the visible width."));
    followPlayheadButton->setToolTip(tr("Follow the Playhead during Timeline playback. Manual scrolling temporarily pauses follow; it resumes after 2 seconds of inactivity. Zoom and Fit keep follow enabled. Timeline editing or scrubbing suspends follow until the next Play or an off/on toggle."));
    connect(fitTimelineButton,&QPushButton::clicked,timelineWidget,&TimelineWidget::fitTimeline);
    connect(followPlayheadButton,&QPushButton::toggled,timelineWidget,&TimelineWidget::setFollowPlayhead);
    connect(zoomInButton,&QPushButton::clicked,this,[this](){timelineWidget->zoomBy(1.25);});
    connect(zoomOutButton,&QPushButton::clicked,this,[this](){timelineWidget->zoomBy(0.8);});
    timelineAudio=new TimelineAudio(this);
    connect(timelineAudio,&TimelineAudio::waveformReady,timelineWidget,&TimelineWidget::setWaveform);
    connect(timelineAudio,&TimelineAudio::notice,this,[this](const QString &message){statusBar()->showMessage(message,7000);});
    connect(timelineAudio,&TimelineAudio::importFailed,this,[this](const QString &reason){
        if(mediaImports_.current()){
            const QString path=*mediaImports_.current();finishMediaImport(path,false,reason);
        }else QMessageBox::warning(this,"Import Audio",reason);
    });
    connect(timelineAudio,&TimelineAudio::imported,this,[this,projectMediaList,updateMediaActionState](const QString &path,qint64 length){
        for(int i=0;i<projectMediaList->count();++i){
            auto *item=projectMediaList->item(i);
            if(item->data(Qt::UserRole).toString()==path){
                projectMediaList->setCurrentItem(item);updateMediaActionState();
                finishMediaImport(path,true);return;
            }
        }
        if(projectMediaList->count()==1 && projectMediaList->item(0)->flags()==Qt::NoItemFlags)projectMediaList->clear();
        auto *item=new QListWidgetItem(QFileInfo(path).fileName(),projectMediaList);
        item->setData(Qt::UserRole,path);item->setData(Qt::UserRole+1,length);
        item->setData(Qt::UserRole+2,QStringLiteral("Audio"));item->setToolTip(path);
        projectMediaList->setCurrentItem(item);updateMediaActionState();
        statusBar()->showMessage("Audio imported. Drag it onto an Audio track.",5000);
        finishMediaImport(path,true);
    });
    timelinePlayback=new TimelinePlayback(this);
    connect(timelineWidget,&TimelineWidget::cutModeChanged,this,[this](bool enabled){
        statusBar()->showMessage(enabled?tr("Cut mode: snaps to clip edges on all tracks. Shift bypasses Snap. S or Esc to exit."):tr("Selection mode"),5000);
    });
    connect(timelineWidget,&TimelineWidget::mediaDropRequested,this,[this,projectMediaList](const QStringList &paths,int track,qint64 start){
        QVector<TimelineWidget::DroppedMedia> media;
        media.reserve(paths.size());
        for(const auto &path:paths){
            const QListWidgetItem *item=nullptr;
            for(int i=0;i<projectMediaList->count();++i)
                if(projectMediaList->item(i)->data(Qt::UserRole).toString()==path){item=projectMediaList->item(i);break;}
            if(!item){statusBar()->showMessage("Media no longer exists in the Project. No clips added.",5000);return;}
            const QString kind=item->data(Qt::UserRole+2).toString();
            if(kind=="Video" && !item->data(Qt::UserRole+3).isValid()){
                if(mediaImportBusy()){statusBar()->showMessage("Finish the current media import before inspecting this video.",5000);return;}
                probeVideo(path);return; // Retry whole batch after legacy audio metadata is resolved.
            }
            media.append(TimelineWidget::DroppedMedia{kind,path,item->text(),item->data(Qt::UserRole+1).toLongLong(),item->data(Qt::UserRole+3).toBool()});
        }
        if(timelineWidget->insertDroppedMediaBatch(media,track,start)){
            timelinePlayback->seek(start);
            statusBar()->showMessage(media.size()==1?"Added to Timeline: "+media.first().name:
                tr("Added %1 Media items to Timeline").arg(media.size()),4000);
        }
    });
    connect(timelineWidget,&TimelineWidget::editRejected,this,[this](const QString &reason){statusBar()->showMessage(reason,5000);});
    connect(timelineWidget,&TimelineWidget::historyChanged,this,[this]{
        if(!timelineWidget->hasActiveGesture() && !timelinePlayback->active())
            timelineAudio->setTimeline(timelineWidget->projectTimeline(),false);
    });
    connect(timelinePreviewButton,&QPushButton::toggled,this,[this,timelinePreviewButton](bool enabled){
        if(enabled)timelinePlayback->enter();else timelinePlayback->leave();
        const QSignalBlocker block(timelinePreviewButton);
        timelinePreviewButton->setChecked(timelinePlayback->active());
    });
    connect(timelinePlayback,&TimelinePlayback::modeChanged,this,[timelinePreviewButton](bool active){
        const QSignalBlocker block(timelinePreviewButton);timelinePreviewButton->setChecked(active);
    });
    connect(timelineWidget,&TimelineWidget::seekRequested,this,[this](qint64 position){
        timelinePlayback->seek(position);
    });
    connect(timelineWidget,&TimelineWidget::scrubRequested,this,[this](qint64 position){
        timelinePlayback->seek(position,true);
    });

    // CONNECT VIDEO CONTROLS
    // =========================================================

    playButton->setToolTip("Play / Pause (Space)");
    connect(
        playButton,
        &QPushButton::clicked,
        this,
        &MainWindow::togglePlayback
        );

    connect(
        startButton,
        &QPushButton::clicked,
        this,
        [this]() {
            if(timelinePlayback->active())timelinePlayback->seek(0);
            else player->setPosition(0);
        }
        );

    connect(
        previousButton,
        &QPushButton::clicked,
        this,
        [this]() {
            if(timelinePlayback->active())timelinePlayback->jump(-5000);
            else player->setPosition(
                qMax(qint64(0), player->position() - 5000)
                );
        }
        );

    connect(
        nextButton,
        &QPushButton::clicked,
        this,
        [this]() {
            if(timelinePlayback->active()){timelinePlayback->jump(5000);return;}
            const qint64 duration = player->duration();

            if (duration > 0) {
                player->setPosition(
                    qMin(duration, player->position() + 5000)
                    );
            }
        }
        );

    connect(
        positionSlider,
        &QSlider::sliderPressed,
        this,
        [this]() {
            isSeeking = true;
        }
        );

    connect(
        positionSlider,
        &QSlider::sliderReleased,
        this,
        [this]() {
            isSeeking = false;
            if(timelinePlayback->active())timelinePlayback->seek(positionSlider->value());
            else player->setPosition(positionSlider->value());
        }
        );

    connect(this,&MainWindow::previewPositionChanged,this,&MainWindow::updatePosition);
    connect(this,&MainWindow::previewDurationChanged,this,&MainWindow::updateDuration);
    connect(this,&MainWindow::previewPlaybackStateChanged,this,&MainWindow::updatePlaybackState);
    bindPreviewPlayerSignals();

    // Spectrum analysis runs asynchronously through FFmpeg.
    spectrumTimer->setInterval(50); // 20 spectrum updates per second
    connect(spectrumTimer, &QTimer::timeout, this, [this]() {
        if(timelinePlayback && timelinePlayback->active())return;
        if (spectrumAnalyzer->isReady() &&
            player->playbackState() == QMediaPlayer::PlayingState) {
            const QVector<float> values = spectrumAnalyzer->spectrumAt(
                static_cast<int>(player->position()), 64);
            spectrumOverlay->setBands(values);
            if(spectrumOverlay->usesLines()){
                const auto pos=player->position();
                spectrumOverlay->setSourceLinesSample(pos/1000.0,
                    spectrumAnalyzer->linesLevel(pos,spectrumOverlay->linesPointCount()));
            }
            spectrumOverlay->advanceGradient(0.05);
        }
    });

    connect(spectrumAnalyzer, &SpectrumAnalyzer::analysisStarted,
            this, [this]() {
        if(timelinePlayback && timelinePlayback->active())return;
        analyzerStatusLabel->setText("Analyzing audio…");
        spectrumDisplay->setBands(QVector<float>());
        spectrumOverlay->setBands(QVector<float>());
        spectrumDisplay->setMessage("Extracting audio for spectrum analysis…");
        spectrumOverlay->setMessage("Analyzing audio spectrum…");
        statusBar()->showMessage("Spectrum Analyzer: extracting audio with FFmpeg…");
    });

    connect(spectrumAnalyzer, &SpectrumAnalyzer::analysisProgress,
            this, [this](int percentage) {
        if(timelinePlayback && timelinePlayback->active())return;
        analyzerStatusLabel->setText(QString("Analyzing %1%").arg(percentage));
        statusBar()->showMessage(QString("Spectrum Analyzer: %1%").arg(percentage));
    });

    connect(spectrumAnalyzer, &SpectrumAnalyzer::analysisFinished,
            this, [this]() {
        if(timelinePlayback && timelinePlayback->active())return;
        analyzerStatusLabel->setText("Ready · 64 bands");
        spectrumDisplay->setMessage(QString());
        spectrumOverlay->setMessage(QString());
        const QVector<float> values = spectrumAnalyzer->spectrumAt(
            static_cast<int>(player->position()), 64);
        spectrumDisplay->setBands(values);
        spectrumOverlay->setBands(values);
        if(spectrumOverlay->usesLines()){
            const auto pos=player->position();
            const double level=spectrumAnalyzer->linesLevel(pos,spectrumOverlay->linesPointCount());
            spectrumOverlay->setSourceLinesSample(pos/1000.0,level);
            spectrumDisplay->setSourceLinesSample(pos/1000.0,level);
        }
        spectrumTimer->start();
        statusBar()->showMessage("Spectrum Analyzer ready — 64 frequency bands", 5000);
    });

    connect(spectrumAnalyzer, &SpectrumAnalyzer::analysisError,
            this, [this](const QString &message) {
        if(timelinePlayback && timelinePlayback->active())return;
        analyzerStatusLabel->setText("Analysis unavailable");
        spectrumDisplay->setBands(QVector<float>());
        spectrumOverlay->setBands(QVector<float>());
        spectrumDisplay->setMessage("Audio analysis failed — see status bar");
        spectrumOverlay->setMessage("Audio analysis failed");
        statusBar()->showMessage("Spectrum Analyzer: " + message, 10000);
    });

    connect(
        exitAction,
        &QAction::triggered,
        this,
        &QWidget::close
        );

    connect(
        legacyExportAction,
        &QAction::triggered,
        this,
        [this]() {
            if(timelineExportRunning)return;
            if(mediaImportBusy()){statusBar()->showMessage("Finish or cancel the media import before exporting.",5000);return;}
            if(timelinePlayback->active()){
                QMessageBox::information(this,"Source Export",
                    "Use Export Timeline for the project, or turn off Timeline Preview for legacy source export.");
                return;
            }
            const QString inputPath = player->source().toLocalFile();
            if (inputPath.isEmpty() || !QFileInfo::exists(inputPath)) {
                QMessageBox::warning(
                    this,
                    "Export Video",
                    "Please import a local video before exporting."
                    );
                return;
            }

            const QString outputPath = QFileDialog::getSaveFileName(
                this,
                "Export MP4 Video",
                QDir::homePath() + "/" +
                    QFileInfo(inputPath).completeBaseName() + "_export.mp4",
                "MP4 Video (*.mp4)"
                );
            if (outputPath.isEmpty())
                return;

            QString finalOutputPath = outputPath;
            if (QFileInfo(finalOutputPath).suffix().isEmpty())
                finalOutputPath += ".mp4";

            bool qualityAccepted = false;
            const QStringList qualityOptions = {
                "High quality (CRF 18)",
                "Balanced (CRF 23)",
                "Smaller file (CRF 28)"
            };
            const QString quality = QInputDialog::getItem(
                this,
                "Export Quality",
                "Choose video quality:",
                qualityOptions,
                1,
                false,
                &qualityAccepted
                );
            if (!qualityAccepted)
                return;

            int crf = 23;
            if (quality.startsWith("High"))
                crf = 18;
            else if (quality.startsWith("Smaller"))
                crf = 28;

            // B3.4.1: selectable hardware encoder; CPU remains available.
            bool encoderAccepted = false;
            const QStringList encoderOptions = {
                "Intel Quick Sync H.264 (GPU)",
                "CPU H.264 (libx264)"
            };
            const QString encoderChoice = QInputDialog::getItem(
                this, "Video Encoder", "Choose video encoder:",
                encoderOptions, 0, false, &encoderAccepted);
            if (!encoderAccepted) return;
            const bool useQsv = (encoderChoice == encoderOptions.first());
            bool rgbaAccepted = false;
            const QStringList rgbaOptions = {
                "Stable: premultiplied render + RGBA conversion",
                "Experimental: direct RGBA render (no conversion)"
            };
            const QString rgbaChoice = QInputDialog::getItem(
                this, "Spectrum Pixel Pipeline", "Choose pixel pipeline:",
                rgbaOptions, 0, false, &rgbaAccepted);
            if (!rgbaAccepted) return;
            const bool directRgba = (rgbaChoice == rgbaOptions.last());
            qDebug().noquote() << "[B3.4.2.2] Pixel pipeline:"
                               << (directRgba ? "direct_rgba" : "stable_conversion");

            // B3.4.2.5: controlled A/B test of one-frame versus two-frame writes.
            // Keep the pixel pipeline and encoder selection unchanged between runs.
            int writeBatchFrames = 2;
            if (directRgba) {
                bool batchAccepted = false;
                const QStringList batchOptions = {
                    "A/B: 1 frame per write (baseline)",
                    "A/B: 2 frames per write (current experiment)"
                };
                const QString batchChoice = QInputDialog::getItem(
                    this, "Pipe Write Batch A/B",
                    "Choose batch size for this export:",
                    batchOptions, 0, false, &batchAccepted);
                if (!batchAccepted) return;
                writeBatchFrames = (batchChoice == batchOptions.first()) ? 1 : 2;
            }
            qDebug().noquote() << "[B3.4.2.5] A/B configuration:"
                               << "write_batch_frames=" << writeBatchFrames;

            // B3.4.2.9: isolate MP4 faststart's finalization cost.
            bool faststartAccepted = false;
            const QStringList faststartOptions = {
                "A: Enable faststart (better progressive playback)",
                "B: Disable faststart (A/B timing test)"
            };
            const QString faststartChoice = QInputDialog::getItem(
                this, "MP4 Faststart A/B",
                "Choose MP4 finalization mode:",
                faststartOptions, 0, false, &faststartAccepted);
            if (!faststartAccepted) return;
            const bool useFaststart = (faststartChoice == faststartOptions.first());
            qDebug().noquote() << "[B3.4.2.9] Faststart A/B:"
                               << (useFaststart ? "enabled" : "disabled");

            const QString ffmpegPath = "C:/ffmpeg/bin/ffmpeg.exe";
            if (!QFileInfo::exists(ffmpegPath)) {
                QMessageBox::critical(
                    this,
                    "FFmpeg Not Found",
                    "FFmpeg was not found at:\n" + ffmpegPath +
                        "\n\nPlease install FFmpeg or update its path in the source."
                    );
                return;
            }

            if(timelinePlayback)timelinePlayback->cancelProxyWork("source-export");
            // Pause live preview during encoding to reduce GPU/CPU load.
            const bool resumePreviewAfterExport =
                player->playbackState() == QMediaPlayer::PlayingState;
            const bool resumeSpectrumTimerAfterExport = spectrumTimer->isActive();
            player->pause();
            spectrumTimer->stop();
            statusBar()->showMessage(
                "Preview paused while exporting to reduce system load.",
                5000
                );

            auto *progress = new QProgressDialog(
                "Preparing video export...",
                "Cancel",
                0,
                100,
                this
                );
            progress->setWindowTitle("Exporting MP4");
            progress->setWindowModality(Qt::WindowModal);
            progress->setMinimumDuration(0);
            progress->setValue(0);

            auto *process = new QProcess(this);
            // Include the setup phase before FFmpeg starts; the existing
            // finish/error paths delete the process and clear this marker.
            process->setProperty("wfsSourceExport",true);
            process->setProcessChannelMode(QProcess::SeparateChannels);

            connect(progress, &QProgressDialog::canceled, process, [process]() {
                if (process->state() != QProcess::NotRunning)
                    process->terminate();
            });

            // Diagnostic clock for FFmpeg's own progress milestones. This is
            // intentionally separate from the frame-feed timer below: it helps
            // distinguish "all raw frames sent" from "FFmpeg reports progress=end".
            auto ffmpegProgressClock = std::make_shared<QElapsedTimer>();
            ffmpegProgressClock->start();
            auto lastReportedOutTimeMs = std::make_shared<qint64>(-1);
            auto ffmpegProgressEndMs = std::make_shared<qint64>(-1);
            auto lastStdoutMs = std::make_shared<qint64>(-1);
            auto lastStderrMs = std::make_shared<qint64>(-1);
            auto muxSummaryMs = std::make_shared<qint64>(-1);
            auto benchMs = std::make_shared<qint64>(-1);
            // A single monotonic clock is shared by Qt and the native Windows waiter.
            auto nativeExitMs = std::make_shared<std::atomic<qint64>>(-1);
            auto nativeWaitStatus = std::make_shared<std::atomic<int>>(-1);
            // B3.4.2.13: GUI event-loop heartbeat. Diagnostics only; it does not
            // participate in export completion or cleanup decisions.
            auto heartbeatCount = std::make_shared<qint64>(0);
            auto heartbeatLastMs = std::make_shared<qint64>(-1);
            auto heartbeatMaxGapMs = std::make_shared<qint64>(0);
            auto heartbeatMaxPostNativeGapMs = std::make_shared<qint64>(0);
            auto heartbeatGapsOver250 = std::make_shared<qint64>(0);
            auto heartbeatGapsOver500 = std::make_shared<qint64>(0);
            auto heartbeatPostNativeGapsOver250 = std::make_shared<qint64>(0);
            auto heartbeatPostNativeGapsOver500 = std::make_shared<qint64>(0);
            auto heartbeatStateAtNative = std::make_shared<int>(-1);
            auto heartbeat = new QTimer(process);
            heartbeat->setInterval(100);
            connect(heartbeat, &QTimer::timeout, process,
                    [process, ffmpegProgressClock, nativeExitMs, heartbeatCount,
                     heartbeatLastMs, heartbeatMaxGapMs, heartbeatMaxPostNativeGapMs,
                     heartbeatGapsOver250, heartbeatGapsOver500,
                     heartbeatPostNativeGapsOver250, heartbeatPostNativeGapsOver500,
                     heartbeatStateAtNative]() {
                const qint64 now = ffmpegProgressClock->elapsed();
                ++(*heartbeatCount);
                if (*heartbeatLastMs >= 0) {
                    const qint64 gap = now - *heartbeatLastMs;
                    *heartbeatMaxGapMs = qMax(*heartbeatMaxGapMs, gap);
                    if (gap > 250) ++(*heartbeatGapsOver250);
                    if (gap > 500) ++(*heartbeatGapsOver500);
                    const qint64 nativeMs = nativeExitMs->load();
                    if (nativeMs >= 0 && now >= nativeMs) {
                        const qint64 postGap = (*heartbeatLastMs < nativeMs)
                            ? now - nativeMs : gap;
                        *heartbeatMaxPostNativeGapMs =
                            qMax(*heartbeatMaxPostNativeGapMs, postGap);
                        if (postGap > 250) ++(*heartbeatPostNativeGapsOver250);
                        if (postGap > 500) ++(*heartbeatPostNativeGapsOver500);
                    }
                }
                *heartbeatLastMs = now;
                if (nativeExitMs->load() >= 0 && *heartbeatStateAtNative < 0)
                    *heartbeatStateAtNative = static_cast<int>(process->state());
            });
            heartbeat->start();

            // B3.4.2.12: a 10 ms GUI-thread probe observes the native exit
            // independently of QProcess::finished, without changing cleanup.
            auto nativeNotificationMs = std::make_shared<qint64>(-1);
            auto nativeProbe = new QTimer(process);
            nativeProbe->setInterval(10);
            connect(nativeProbe, &QTimer::timeout, process,
                    [process, nativeProbe, ffmpegProgressClock, nativeExitMs,
                     nativeWaitStatus, nativeNotificationMs]() {
                if (nativeWaitStatus->load() != 1 || *nativeNotificationMs >= 0)
                    return;
                *nativeNotificationMs = ffmpegProgressClock->elapsed();
                nativeProbe->stop();
                qDebug().noquote() << "[B3.4.2.12] NATIVE EXIT NOTIFICATION"
                    << "native_exit_ms=" << nativeExitMs->load()
                    << "qt_notification_ms=" << *nativeNotificationMs
                    << "notification_lag_ms="
                    << (*nativeNotificationMs - nativeExitMs->load())
                    << "qprocess_state_at_notification=" << int(process->state());
            });
            nativeProbe->start();

            // B4.1.6: record FFmpeg-reported progress at 5% milestones.
            auto lastProgressBucket = std::make_shared<int>(-1);
            connect(process, &QProcess::readyReadStandardOutput, this,
                    [this, process, progress, ffmpegProgressClock,
                     lastReportedOutTimeMs, ffmpegProgressEndMs, lastStdoutMs,
                     lastProgressBucket]() {
                *lastStdoutMs = ffmpegProgressClock->elapsed();
                const QByteArray output = process->readAllStandardOutput();
                const QList<QByteArray> lines = output.split('\n');
                for (const QByteArray &rawLine : lines) {
                    const QByteArray line = rawLine.trimmed();
                    if (line.startsWith("out_time_ms=")) {
                        bool ok = false;
                        const qint64 timeUs = line.mid(12).trimmed().toLongLong(&ok);
                        const qint64 durationMs = player->duration();
                        if (ok) {
                            *lastReportedOutTimeMs = timeUs / 1000;
                            if (durationMs > 0) {
                                const int percent = qBound(
                                    0,
                                    static_cast<int>((*lastReportedOutTimeMs) * 100.0 / durationMs),
                                    99
                                    );
                                progress->setValue(percent);
                                const int bucket = percent / 5;
                                if (bucket > *lastProgressBucket) {
                                    *lastProgressBucket = bucket;
                                    qDebug().noquote() << "[B4.1.6] FFMPEG PROGRESS"
                                        << "elapsed_ms=" << ffmpegProgressClock->elapsed()
                                        << "out_time_ms=" << *lastReportedOutTimeMs
                                        << "duration_ms=" << durationMs
                                        << "ui_percent=" << percent
                                        << "bucket_percent=" << bucket * 5;
                                }
                            }
                        }
                    } else if (line == "progress=end") {
                        *ffmpegProgressEndMs = ffmpegProgressClock->elapsed();
                        qDebug().noquote()
                            << "[B3.4.2.8] FFmpeg progress=end"
                            << "elapsed_ms=" << *ffmpegProgressEndMs
                            << "last_out_time_ms=" << *lastReportedOutTimeMs;
                    }
                }
            });

            connect(process, &QProcess::readyReadStandardError, this,
                    [process, ffmpegProgressClock, lastStderrMs, muxSummaryMs, benchMs]() {
                *lastStderrMs = ffmpegProgressClock->elapsed();
                const QByteArray errors = process->readAllStandardError();
                if (errors.contains("muxing overhead:") && *muxSummaryMs < 0)
                    *muxSummaryMs = *lastStderrMs;
                if (errors.contains("bench: maxrss=") && *benchMs < 0)
                    *benchMs = *lastStderrMs;
                if (!errors.isEmpty())
                    qDebug().noquote() << "FFmpeg:" << QString::fromLocal8Bit(errors);
            });

            // B3.4.2.14: timestamp entry into the first finished slot before
            // any modal dialog can block the slot and delay later diagnostics.
            auto finishedSignalEntryMs = std::make_shared<qint64>(-1);
            connect(process,
                    qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
                    this,
                    [this, process, progress, finalOutputPath, useQsv,
                     resumePreviewAfterExport, resumeSpectrumTimerAfterExport,
                     ffmpegProgressClock, nativeExitMs, finishedSignalEntryMs](
                        int exitCode, QProcess::ExitStatus exitStatus) {
                *finishedSignalEntryMs = ffmpegProgressClock->elapsed();
                const qint64 nativeMsAtEntry = nativeExitMs->load();
                qDebug().noquote() << "[B3.4.2.14] QPROCESS FINISHED ENTRY"
                    << "entry_ms=" << *finishedSignalEntryMs
                    << "native_exit_ms=" << nativeMsAtEntry
                    << "entry_after_native_ms="
                    << (nativeMsAtEntry >= 0
                            ? *finishedSignalEntryMs - nativeMsAtEntry : -1)
                    << "exit_code=" << exitCode
                    << "exit_status=" << static_cast<int>(exitStatus)
                    << "qprocess_state=" << static_cast<int>(process->state())
                    << "bytes_available=" << process->bytesAvailable()
                    << "bytes_to_write=" << process->bytesToWrite();
                progress->setValue(100);
                progress->close();

                if (resumePreviewAfterExport)
                    player->play();
                if (resumeSpectrumTimerAfterExport)
                    spectrumTimer->start();

                if (exitStatus == QProcess::NormalExit && exitCode == 0) {
                    statusBar()->showMessage("MP4 export completed", 5000);
                    QMessageBox::information(
                        this,
                        "Export Complete",
                        "The MP4 video with the configured Spectrum and Bokeh overlays was exported successfully to:\n" +
                            finalOutputPath +
                            "\n\nSpectrum and enabled Bokeh settings are rendered into each export frame."
                        );
                } else {
                    const QString errorText = QString::fromLocal8Bit(
                        process->readAllStandardError()
                        ).trimmed();
                    QMessageBox::warning(
                        this,
                        "Export Failed",
                        (useQsv ? "Intel Quick Sync export failed. Retry with CPU H.264 (libx264).\n\n" : "FFmpeg could not complete the export.\n\n") +
                            (errorText.isEmpty()
                                 ? QString("The operation was cancelled or FFmpeg returned an error.")
                                 : errorText.left(1800))
                        );
                    QFile::remove(finalOutputPath);
                }

                process->deleteLater();
                progress->deleteLater();
            });

            connect(process, &QProcess::errorOccurred, this,
                    [this, process, progress,
                     resumePreviewAfterExport, resumeSpectrumTimerAfterExport](
                        QProcess::ProcessError error) {
                if (error == QProcess::FailedToStart) {
                    progress->close();
                    if (resumePreviewAfterExport)
                        player->play();
                    if (resumeSpectrumTimerAfterExport)
                        spectrumTimer->start();
                    QMessageBox::critical(
                        this,
                        "Could Not Start FFmpeg",
                        "FFmpeg could not be started. Check the FFmpeg path and permissions."
                        );
                    process->deleteLater();
                    progress->deleteLater();
                }
            });

            // Phase 1 visualizer export: generate an audio-reactive bar spectrum
            // from the source audio and composite it over the source video.
            if (!spectrumAnalyzer->isReady()) {
                QMessageBox::warning(
                    this,
                    "Spectrum Analysis Not Ready",
                    "Wait until Spectrum Analyzer finishes analyzing the video's audio, then export again."
                );
                if (resumePreviewAfterExport)
                    player->play();
                if (resumeSpectrumTimerAfterExport)
                    spectrumTimer->start();
                process->deleteLater();
                progress->deleteLater();
                return;
            }

            // B3.3.1: render the Spectrum at the source video's native resolution.
            // This avoids scaling a 960x540 overlay up during export, which can soften
            // thin lines, circular curves, and other fine Spectrum details.
            QSize sourceSize = spectrumDisplay->getVideoSink()->videoSize();
            if (!sourceSize.isValid() || sourceSize.isEmpty())
                sourceSize = QSize(1920, 1080);
            const QSize overlaySize = sourceSize;

            const int exportFps = 30;
            qint64 totalFrames = qMax<qint64>(
                1, (qMax<qint64>(1, player->duration()) * exportFps + 999) / 1000);

            // B3.3.2.1: count actual source-video packets when the source is
            // constant 30 FPS. Container duration can round up by several frames;
            // -shortest then closes stdin before the extra overlay frames arrive.
            // Counting packets avoids decoding the video a second time.
            const QString ffprobePath = QFileInfo(ffmpegPath).dir().filePath("ffprobe.exe");
            if (QFileInfo::exists(ffprobePath)) {
                QProcess probe;
                probe.start(ffprobePath, QStringList{
                    "-v", "error", "-select_streams", "v:0",
                    "-count_packets", "-show_entries",
                    "stream=r_frame_rate,avg_frame_rate,nb_read_packets",
                    "-of", "default=noprint_wrappers=1", inputPath
                });
                if (probe.waitForStarted(3000)) {
                    if (!probe.waitForFinished(15000)) {
                        probe.kill();
                        probe.waitForFinished(1000);
                        qWarning() << "[B3.3.2.1] ffprobe timed out; using duration estimate";
                    } else if (probe.exitStatus() == QProcess::NormalExit &&
                               probe.exitCode() == 0) {
                        const QList<QByteArray> fields =
                            probe.readAllStandardOutput().trimmed().split('\n');
                        QByteArray rate, avgRate;
                        qint64 packetCount = 0;
                        for (const QByteArray &field : fields) {
                            if (field.startsWith("r_frame_rate="))
                                rate = field.mid(sizeof("r_frame_rate=") - 1).trimmed();
                            else if (field.startsWith("avg_frame_rate="))
                                avgRate = field.mid(sizeof("avg_frame_rate=") - 1).trimmed();
                            else if (field.startsWith("nb_read_packets="))
                                packetCount = field.mid(sizeof("nb_read_packets=") - 1)
                                                  .trimmed().toLongLong();
                        }
                        if (rate == "30/1" && avgRate == "30/1" &&
                            packetCount > 0 &&
                            packetCount <= totalFrames + exportFps * 2 &&
                            packetCount >= totalFrames - exportFps * 2) {
                            qDebug() << "[B3.3.2.1] Source packet count:"
                                     << packetCount << "duration estimate:" << totalFrames;
                            totalFrames = packetCount;
                        } else {
                            qDebug() << "[B3.3.2.1] Using duration estimate:"
                                     << totalFrames << "source rate:" << rate
                                     << "average rate:" << avgRate
                                     << "packet count:" << packetCount;
                        }
                    }
                }
            }
            auto frameGenerator = std::make_shared<SpectrumExportFrames>(
                spectrumAnalyzer, spectrumOverlay->exportSettings(),
                overlaySize, exportFps, spectrumOverlay->exportBokehSettings(),
                spectrumOverlay->exportEffectSettings());
            frameGenerator->setGradientSpeed(spectrumOverlay->exportGradientSpeed());
            frameGenerator->setDirectRgba(directRgba);

            // Phase 6D export observability: export intentionally remains on the
            // deterministic sequential CPU SpectrumRenderer path. The D3D11
            // asynchronous staging rings optimize live Preview only; they are
            // not used to generate or reorder FFmpeg rawvideo frames.
            qDebug().noquote() << "[Phase 6D EXPORT PATH]"
                << "renderer=CPU SpectrumRenderer + cached QPainter effect overlays"
                << "bokeh_enabled=" << spectrumOverlay->exportBokehSettings().enabled
                << "rain_glass_enabled=" << spectrumOverlay->exportEffectSettings().rainGlassEnabled
                << "particles_enabled=" << spectrumOverlay->exportEffectSettings().particlesEnabled
                << "glow_enabled=" << spectrumOverlay->exportEffectSettings().glowEnabled
                << "preview_d3d11_async_readback=not_used_by_export"
                << "frame_size=" << overlaySize
                << "fps=" << exportFps
                << "frames=" << totalFrames;

            // The overlay is already rendered at source resolution; do not scale it.
            const QString filterGraph =
                "[1:v]setpts=PTS-STARTPTS,format=yuv420p[base];"
                "[0:v]format=rgba[spec];"
                "[base][spec]overlay=0:0:shortest=1:format=auto,"
                "format=yuv420p[outv]";

            progress->setLabelText("Rendering Spectrum and active Effects into MP4...");
            QStringList arguments = {
                "-y", "-hide_banner", "-nostats", "-benchmark",
                "-progress", "pipe:1",
                "-f", "rawvideo", "-pixel_format", "rgba",
                "-video_size", QString::number(overlaySize.width()) + "x" +
                               QString::number(overlaySize.height()),
                "-framerate", QString::number(exportFps),
                "-i", "pipe:0",
                "-i", inputPath,
                "-filter_complex", filterGraph,
                "-map", "[outv]", "-map", "1:a:0",
                "-c:a", "aac", "-b:a", "192k",
                "-shortest"
            };
            if (useFaststart)
                arguments << "-movflags" << "+faststart";
            arguments << finalOutputPath;

            // QSV global_quality and CPU CRF are not identical scales.
            const int qsvQuality = crf == 18 ? 20 : (crf == 28 ? 30 : 25);
            const QStringList videoCodecArguments = useQsv
                ? QStringList{"-c:v", "h264_qsv", "-preset", "veryfast",
                              "-global_quality", QString::number(qsvQuality),
                              "-pix_fmt", "nv12"}
                : QStringList{"-c:v", "libx264", "-preset", "veryfast",
                              "-crf", QString::number(crf),
                              "-pix_fmt", "yuv420p"};
            const int codecInsertAt = arguments.indexOf("-c:a");
            for (int i = 0; i < videoCodecArguments.size(); ++i)
                arguments.insert(codecInsertAt + i, videoCodecArguments[i]);
            qDebug().noquote() << "[B3.4.1] Encoder:"
                               << (useQsv ? "h264_qsv" : "libx264");

            // B3.3.2.1: event-driven pipe feed. Produce a new frame only after
            // Qt has drained the previous frame, avoiding 10 ms polling.
            struct ExportMetrics {
                QElapsedTimer wall;
                qint64 renderMs = 0;
                qint64 renderNs = 0;
                qint64 renderMaxNs = 0;
                qint64 convertMs = 0;
                qint64 frames = 0;
                qint64 lastReportMs = 0;
                qint64 firstFrameMs = -1;
                qint64 lastFrameQueuedMs = 0;
                qint64 inputCloseRequestedMs = -1;
                qint64 qtBufferDrainedMs = -1;
                qint64 ffmpegFinishedMs = -1;
                qint64 pipeBytes = 0;
                qint64 pipeWriteMs = 0;
                qint64 maxPipeWriteMs = 0;
                qint64 batchBuildMs = 0;
                qint64 batchAppendMs = 0;
                qint64 maxBatchAppendMs = 0;
                qint64 batchCount = 0;
                qint64 renderMaxMs = 0;
                qint64 convertMaxMs = 0;
                qint64 bytesWrittenSignals = 0;
                qint64 bytesWrittenSignalBytes = 0;
                qint64 backpressureChecks = 0;
                qint64 maxQueuedBytes = 0;
                qint64 maxBatchBytes = 0;
                qint64 pumpNoopCount = 0;
                bool inputClosed = false;
                bool feedScheduled = false;
                bool processFinished = false;
            };
            auto metrics = std::make_shared<ExportMetrics>();
            metrics->wall.start();

            auto pump = std::make_shared<std::function<void()>>();
            std::weak_ptr<std::function<void()>> weakPump = pump;
            *pump = [process, frameGenerator, totalFrames, metrics, weakPump, writeBatchFrames]() {
                metrics->feedScheduled = false;
                if (metrics->inputClosed || metrics->processFinished ||
                    process->state() != QProcess::Running) {
                    ++metrics->pumpNoopCount;
                    return;
                }
                const qint64 queuedAtPump = process->bytesToWrite();
                metrics->maxQueuedBytes = qMax(metrics->maxQueuedBytes, queuedAtPump);
                if (queuedAtPump != 0) {
                    ++metrics->backpressureChecks;
                    return;
                }

                if (frameGenerator->nextFrameIndex() >= totalFrames) {
                    metrics->inputClosed = true;
                    metrics->inputCloseRequestedMs = metrics->wall.elapsed();
                    // The pump reaches this branch only when bytesToWrite() is
                    // already zero, so Qt's own write buffer is drained here.
                    metrics->qtBufferDrainedMs = metrics->inputCloseRequestedMs;
                    process->closeWriteChannel();
                    qDebug().noquote() << "[B3.3.2] All overlay frames queued:"
                                       << metrics->frames
                                       << "elapsed_ms=" << metrics->wall.elapsed()
                                       << "render_ms=" << metrics->renderMs
                                       << "convert_ms=" << metrics->convertMs;
                    return;
                }

                // B3.4.2.5 A/B experiment: use a selectable batch size of one or two
                // frames. Keep the maximum batch bounded and preserve raw frame order.
                QElapsedTimer batchBuildTimer;
                batchBuildTimer.start();
                QByteArray batch;

                int framesInBatch = 0;
                while (framesInBatch < writeBatchFrames &&
                       frameGenerator->nextFrameIndex() < totalFrames) {
                    QElapsedTimer step;
                    step.start();
                    QImage overlay = frameGenerator->nextOverlay();
                    const qint64 renderStepNs = step.nsecsElapsed();
                    const qint64 renderStepMs = renderStepNs / 1000000;
                    metrics->renderNs += renderStepNs;
                    metrics->renderMaxNs = qMax(metrics->renderMaxNs, renderStepNs);
                    metrics->renderMs += renderStepMs;
                    metrics->renderMaxMs = qMax(metrics->renderMaxMs, renderStepMs);
                    if (overlay.isNull()) {
                        metrics->inputClosed = true;
                        process->closeWriteChannel();
                        qWarning() << "[B3.3.2] Overlay generator returned an empty frame";
                        return;
                    }

                    step.restart();
                    if (overlay.format() != QImage::Format_RGBA8888)
                        overlay = overlay.convertToFormat(QImage::Format_RGBA8888);
                    const qint64 convertStepMs = step.elapsed();
                    metrics->convertMs += convertStepMs;
                    metrics->convertMaxMs = qMax(metrics->convertMaxMs, convertStepMs);
                    // B4.1.4: reserve the full bounded batch once to avoid
                    // QByteArray growth/reallocation while appending later frames.
                    if (framesInBatch == 0) {
                        const qint64 reserveBytes =
                            overlay.sizeInBytes() * qint64(writeBatchFrames);
                        if (reserveBytes > 0 && reserveBytes <= INT_MAX)
                            batch.reserve(static_cast<int>(reserveBytes));
                    }
                    QElapsedTimer appendTimer;
                    appendTimer.start();
                    batch.append(reinterpret_cast<const char *>(overlay.constBits()),
                                 int(overlay.sizeInBytes()));
                    const qint64 appendMs = appendTimer.elapsed();
                    metrics->batchAppendMs += appendMs;
                    metrics->maxBatchAppendMs = qMax(metrics->maxBatchAppendMs, appendMs);
                    ++framesInBatch;
                }

                if (framesInBatch == 0)
                    return;

                metrics->batchBuildMs += batchBuildTimer.elapsed();
                ++metrics->batchCount;
                metrics->maxBatchBytes = qMax<qint64>(metrics->maxBatchBytes, batch.size());
                QElapsedTimer pipeStepTimer;
                pipeStepTimer.start();
                const qint64 accepted = process->write(batch.constData(), batch.size());
                const qint64 pipeStepMs = pipeStepTimer.elapsed();
                metrics->pipeWriteMs += pipeStepMs;
                metrics->maxPipeWriteMs = qMax(metrics->maxPipeWriteMs, pipeStepMs);
                if (accepted != batch.size()) {
                    metrics->inputClosed = true;
                    qWarning() << "[B3.4.2.5] Batched pipe write failed:" << accepted
                               << "of" << batch.size() << "bytes";
                    if (process->state() == QProcess::Running)
                        process->closeWriteChannel();
                    return;
                }
                if (metrics->firstFrameMs < 0)
                    metrics->firstFrameMs = metrics->wall.elapsed();
                metrics->lastFrameQueuedMs = metrics->wall.elapsed();
                metrics->pipeBytes += accepted;
                metrics->frames += framesInBatch;
                metrics->maxQueuedBytes = qMax(metrics->maxQueuedBytes,
                                                process->bytesToWrite());
                const qint64 elapsed = metrics->wall.elapsed();
                if (elapsed - metrics->lastReportMs >= 10000) {
                    metrics->lastReportMs = elapsed;
                    qDebug().noquote() << "[B3.3.2] export diagnostic:"
                                       << "frames=" << metrics->frames << "/" << totalFrames
                                       << "elapsed_ms=" << elapsed
                                       << "render_ms=" << metrics->renderMs
                                       << "convert_ms=" << metrics->convertMs
                                       << "queued_bytes=" << process->bytesToWrite();
                }
                // If Qt accepted the frame without buffering, schedule the next
                // one asynchronously. Otherwise bytesWritten wakes the pump.
                if (process->bytesToWrite() == 0 && !metrics->feedScheduled) {
                    metrics->feedScheduled = true;
                    QTimer::singleShot(0, process, [weakPump]() {
                        if (auto fn = weakPump.lock()) (*fn)();
                    });
                }
            };

            connect(process, &QProcess::bytesWritten, process,
                    [process, metrics, weakPump](qint64 count) {
                ++metrics->bytesWrittenSignals;
                metrics->bytesWrittenSignalBytes += count;
                const qint64 queuedBytes = process->bytesToWrite();
                metrics->maxQueuedBytes = qMax(metrics->maxQueuedBytes, queuedBytes);
                if (metrics->inputClosed || metrics->feedScheduled ||
                    process->state() != QProcess::Running ||
                    process->bytesToWrite() != 0)
                    return;
                metrics->feedScheduled = true;
                QTimer::singleShot(0, process, [weakPump]() {
                    if (auto fn = weakPump.lock()) (*fn)();
                });
            });
            connect(process, &QProcess::started, process,
                    [process, metrics, weakPump, ffmpegProgressClock,
                     nativeExitMs, nativeWaitStatus]() {
#ifdef Q_OS_WIN
                const DWORD pid = static_cast<DWORD>(process->processId());
                HANDLE nativeHandle = OpenProcess(SYNCHRONIZE, FALSE, pid);
                if (nativeHandle) {
                    nativeWaitStatus->store(0); // Waiting for process termination.
                    std::thread([nativeHandle, ffmpegProgressClock,
                                 nativeExitMs, nativeWaitStatus]() {
                        const DWORD result = WaitForSingleObject(nativeHandle, INFINITE);
                        const qint64 observedMs = ffmpegProgressClock->elapsed();
                        nativeExitMs->store(observedMs);
                        nativeWaitStatus->store(result == WAIT_OBJECT_0 ? 1 : 2);
                        CloseHandle(nativeHandle);
                    }).detach();
                } else {
                    nativeWaitStatus->store(3); // OpenProcess failed.
                }
#else
                nativeWaitStatus->store(4); // Windows-only diagnostic.
#endif
                metrics->feedScheduled = true;
                QTimer::singleShot(0, process, [weakPump]() {
                    if (auto fn = weakPump.lock()) (*fn)();
                });
            });
            connect(process, qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
                    process, [metrics, pump, useQsv, directRgba, totalFrames, writeBatchFrames,
                               ffmpegProgressClock, ffmpegProgressEndMs, lastStdoutMs,
                               lastStderrMs, muxSummaryMs, benchMs, useFaststart,
                               nativeExitMs, nativeWaitStatus, nativeNotificationMs,
                               nativeProbe, heartbeat, heartbeatCount, heartbeatLastMs,
                               heartbeatMaxGapMs, heartbeatMaxPostNativeGapMs,
                               heartbeatGapsOver250, heartbeatGapsOver500,
                               heartbeatPostNativeGapsOver250, heartbeatPostNativeGapsOver500,
                               heartbeatStateAtNative, finishedSignalEntryMs,
                               process](int, QProcess::ExitStatus) {
                nativeProbe->stop();
                heartbeat->stop();
                const qint64 diagnosticSlotMs = ffmpegProgressClock->elapsed();
                // B3.4.2.15: use the first finished-handler entry timestamp,
                // recorded before the modal completion dialog is displayed.
                const qint64 finishedMs = *finishedSignalEntryMs;
                qDebug().noquote() << "[B3.4.2.15] FINISHED TIMESTAMP CORRECTION"
                    << "finished_entry_ms=" << finishedMs
                    << "diagnostic_slot_ms=" << diagnosticSlotMs
                    << "dialog_or_slot_delay_ms="
                    << (finishedMs >= 0 ? diagnosticSlotMs - finishedMs : -1);
                qDebug().noquote() << "[B3.4.2.13] EVENT LOOP HEARTBEAT"
                    << "interval_ms=100"
                    << "ticks=" << *heartbeatCount
                    << "max_gap_ms=" << *heartbeatMaxGapMs
                    << "gaps_over_250ms=" << *heartbeatGapsOver250
                    << "gaps_over_500ms=" << *heartbeatGapsOver500
                    << "native_exit_ms=" << nativeExitMs->load()
                    << "max_post_native_gap_ms=" << *heartbeatMaxPostNativeGapMs
                    << "post_native_gaps_over_250ms=" << *heartbeatPostNativeGapsOver250
                    << "post_native_gaps_over_500ms=" << *heartbeatPostNativeGapsOver500
                    << "qprocess_state_at_native_observation=" << *heartbeatStateAtNative
                    << "qprocess_state_at_finished=" << int(process->state())
                    << "last_heartbeat_ms=" << *heartbeatLastMs
                    << "finished_ms=" << finishedMs;
                const qint64 observedNativeExit = nativeExitMs->load();
                qDebug().noquote() << "[B3.4.2.12] NOTIFICATION A/B SUMMARY"
                    << "native_exit_ms=" << observedNativeExit
                    << "notification_ms=" << *nativeNotificationMs
                    << "finished_ms=" << finishedMs
                    << "notification_to_finished_ms="
                    << (*nativeNotificationMs >= 0 ? finishedMs - *nativeNotificationMs : -1)
                    << "native_to_finished_ms="
                    << (observedNativeExit >= 0 ? finishedMs - observedNativeExit : -1);
                qDebug().noquote() << "[B3.4.2.11] NATIVE PROCESS EXIT"
                    << "native_exit_ms=" << observedNativeExit
                    << "native_wait_status=" << nativeWaitStatus->load()
                    << "qt_finished_ms=" << finishedMs
                    << "native_to_qt_ms="
                    << (observedNativeExit >= 0 ? finishedMs - observedNativeExit : -1)
                    << "progress_end_to_native_ms="
                    << (observedNativeExit >= 0 && *ffmpegProgressEndMs >= 0
                        ? observedNativeExit - *ffmpegProgressEndMs : -1);
                // Windows waiter runs independently of Qt event delivery.
                // A -1 native timestamp means the waiter did not observe exit yet.
                qDebug().noquote() << "[B3.4.2.10] PROCESS EXIT TIMING"
                    << "faststart=" << (useFaststart ? "enabled" : "disabled")
                    << "progress_end_ms=" << *ffmpegProgressEndMs
                    << "last_stdout_ms=" << *lastStdoutMs
                    << "last_stderr_ms=" << *lastStderrMs
                    << "mux_summary_ms=" << *muxSummaryMs
                    << "bench_ms=" << *benchMs
                    << "finished_signal_ms=" << finishedMs
                    << "progress_end_to_finished_ms="
                    << (*ffmpegProgressEndMs >= 0 ? finishedMs - *ffmpegProgressEndMs : -1)
                    << "last_stderr_to_finished_ms="
                    << (*lastStderrMs >= 0 ? finishedMs - *lastStderrMs : -1);
                // These are Qt event-observation times, not FFmpeg-internal timestamps.
                metrics->inputClosed = true;
                // Exclude time spent displaying the modal completion dialog.
                metrics->ffmpegFinishedMs = finishedMs >= 0
                    ? finishedMs : metrics->wall.elapsed();
                metrics->processFinished = true;
                qDebug().noquote() << "[B3.3.2] FFmpeg finished:"
                                   << "frames_queued=" << metrics->frames
                                   << "elapsed_ms=" << metrics->wall.elapsed()
                                   << "render_ms=" << metrics->renderMs
                                   << "convert_ms=" << metrics->convertMs;
                qDebug().noquote()
                    << "[B3.4.2.1] PERFORMANCE SUMMARY"
                    << "encoder=" << (useQsv ? "h264_qsv" : "libx264")
                    << "pixel_pipeline=" << (directRgba ? "direct_rgba" : "stable_conversion")
                    << "write_batch_frames=" << writeBatchFrames
                    << "frames=" << metrics->frames << "/" << totalFrames
                    << "wall_ms=" << (finishedMs >= 0
                            ? finishedMs : metrics->wall.elapsed())
                    << "first_frame_ms=" << metrics->firstFrameMs
                    << "last_frame_queued_ms=" << metrics->lastFrameQueuedMs
                    << "input_close_requested_ms=" << metrics->inputCloseRequestedMs
                    << "qt_buffer_drained_ms=" << metrics->qtBufferDrainedMs
                    << "ffmpeg_finished_ms=" << metrics->ffmpegFinishedMs
                    << "queue_to_close_ms="
                    << (metrics->inputCloseRequestedMs >= 0
                            ? metrics->inputCloseRequestedMs - metrics->lastFrameQueuedMs : -1)
                    << "close_to_qt_drain_ms="
                    << (metrics->inputCloseRequestedMs >= 0 && metrics->qtBufferDrainedMs >= 0
                            ? metrics->qtBufferDrainedMs - metrics->inputCloseRequestedMs : -1)
                    << "qt_drain_to_finish_ms="
                    << (metrics->qtBufferDrainedMs >= 0 && metrics->ffmpegFinishedMs >= 0
                            ? metrics->ffmpegFinishedMs - metrics->qtBufferDrainedMs : -1)
                    << "render_total_ms=" << metrics->renderMs
                    << "render_max_ms=" << metrics->renderMaxMs
                    << "render_avg_ms_per_frame="
                    << (metrics->frames > 0 ? (metrics->renderNs / 1000000.0) / metrics->frames : 0.0)
                    << "render_fps="
                    << (metrics->renderNs > 0 ? metrics->frames * 1000000000.0 / metrics->renderNs : 0.0)
                    << "render_max_precise_ms=" << (metrics->renderMaxNs / 1000000.0)
                    << "convert_total_ms=" << metrics->convertMs
                    << "convert_max_ms=" << metrics->convertMaxMs
                    << "pipe_write_total_ms=" << metrics->pipeWriteMs
                    << "pipe_write_max_ms=" << metrics->maxPipeWriteMs
                     << "batch_build_total_ms=" << metrics->batchBuildMs
                     << "batch_append_total_ms=" << metrics->batchAppendMs
                     << "batch_append_max_ms=" << metrics->maxBatchAppendMs
                     << "batch_count=" << metrics->batchCount
                    << "pipe_bytes=" << metrics->pipeBytes
                    << "batch_max_bytes=" << metrics->maxBatchBytes
                    << "qt_max_queued_bytes=" << metrics->maxQueuedBytes
                    << "bytes_written_signals=" << metrics->bytesWrittenSignals
                    << "bytes_written_signal_bytes=" << metrics->bytesWrittenSignalBytes
                    << "backpressure_checks=" << metrics->backpressureChecks
                    << "pump_noop_count=" << metrics->pumpNoopCount
                    << "ffmpeg_finish_after_last_queue_ms="
                    << ((finishedMs >= 0 ? finishedMs : metrics->wall.elapsed())
                        - metrics->lastFrameQueuedMs);
                // FFmpeg -benchmark prints aggregate user/system CPU time and peak RSS.
                // These measurements overlap with rendering and pipe delivery;
                // they must not be added together as sequential phases.
            });
            statusBar()->showMessage("Starting MP4 Spectrum export...", 3000);
            process->start(ffmpegPath, arguments);
        }
        );

    connect(exportButton,&QPushButton::clicked,this,[this,projectMediaList]{
        if(timelineExportRunning)return;
        for(auto *p:findChildren<QProcess *>(QString(),Qt::FindDirectChildrenOnly))
            if(p->state()!=QProcess::NotRunning){
                QMessageBox::information(this,"Export Timeline","Finish or cancel the current export first.");return;
            }
        if(mediaImportBusy() || timelineWidget->hasActiveGesture()){
            QMessageBox::information(this,"Export Timeline","Finish importing or editing media first.");return;
        }
        QScopedValueRollback<bool> guard(timelineExportRunning,true);
        if(timelinePlayback)timelinePlayback->cancelProxyWork("timeline-export");
        if(timelinePlayback->active())timelinePlayback->pause();
        else player->pause();
        QStringList protectedPaths;
        for(int i=0;i<projectMediaList->count();++i){
            const auto path=projectMediaList->item(i)->data(Qt::UserRole).toString();
            if(!path.isEmpty())protectedPaths.append(path);
        }
        WfsTimelineExport::runDialog(this,timelineWidget->projectTimeline(),protectedPaths,timelineExportWorkerRunning);
    });
    connect(exportAction,&QAction::triggered,exportButton,&QPushButton::click);

    connect(
        newAction,
        &QAction::triggered,
        this,
        [this]() {
            if(timelinePlayback)timelinePlayback->resetForProject();
            spectrumTimer->stop();
            if(timelineAudio)timelineAudio->reset();
            spectrumAnalyzer->resetForProject();

            // The old backend may emit a late valid frame even after stop
            // or an empty source. Isolate it, not merely its last QImage.
            // All player UI signals already use the generation-bound facade.
            spectrumOverlay->bindVideoSink(nullptr);
            auto *oldPlayer=player;
            player=new QMediaPlayer(this);
            bindPreviewPlayerSignals();
            oldPlayer->stop();
            oldPlayer->setVideoOutput(nullptr);
            oldPlayer->setAudioOutput(nullptr);
            delete oldPlayer; // its private QVideoSink is owned by the player
            spectrumOverlay->resetProjectPresentation();
            spectrumDisplay->resetProjectPresentation();
            auto *freshSink=new QVideoSink(player);
            spectrumOverlay->bindVideoSink(freshSink);
            player->setVideoOutput(freshSink);
            player->setAudioOutput(audioOutput);
            isSeeking=false;
            updatePlaybackState(player->playbackState());
            spectrumDisplay->setMessage("Import a video to analyze its audio spectrum");
            spectrumOverlay->setMessage("Drag media to the Timeline to preview");
            analyzerStatusLabel->setText("Waiting for media");

            videoInfoLabel->setText("No video loaded");
            positionSlider->setRange(0, 0);
            positionSlider->setEnabled(false);

            updateTimeLabel(0, 0);
            // This is BEFORE the new document is restored. Old media-list
            // and Timeline model counts are intentionally not sampled here.
            QJsonObject resetState{
                {"phase","before-document-restore"},
                {"playerSourcePresent",!player->source().isEmpty()},
                {"preview",spectrumOverlay->projectPresentationSnapshot()},
                {"sourceAnalyzer",spectrumAnalyzer->resourceSnapshot()}};
            if(timelinePlayback)resetState.insert("playback",timelinePlayback->resourceSnapshot());
            if(timelineAudio)resetState.insert("timelineAudio",timelineAudio->resourceSnapshot());
            resetState.insert("spectrumRawCache",timelineRawCacheSnapshot());
            qInfo().noquote()<<"WFS-OPT4.2a project-reset"
                <<QString::fromUtf8(QJsonDocument(resetState).toJson(QJsonDocument::Compact));

            statusBar()->showMessage(
                "New project started",
                3000
                );
        }
        );

    connect(timelineWidget,&TimelineWidget::effectClipAdded,this,[this](qint64 start){
        timelinePlayback->seek(start); // Show the newly dropped effect at its start, paused.
        statusBar()->showMessage("Effect added. Select its Timeline clip to edit Properties.",4000);
    });
    connect(timelineWidget,&TimelineWidget::editEffectRequested,this,
        [this](quint64,const QString &,const QString &,const QJsonObject &){
            if(refreshSelectedEffectProperties)refreshSelectedEffectProperties(true);
            statusBar()->showMessage("Edit the selected effect in Properties.",3000);
        });

    Q_UNUSED(addTrackButton);
    Q_UNUSED(zoomOutButton);
    Q_UNUSED(zoomInButton);
    Q_UNUSED(editMenu);
    Q_UNUSED(viewMenu);
    // GPU foundation diagnostics; existing CPU video/Spectrum rendering stays intact.
    QAction *gpuDiagnosticsAction = helpMenu->addAction("GPU Renderer Diagnostics...");
    connect(gpuDiagnosticsAction, &QAction::triggered, this, [this]() {
        GpuRenderer &gpu = GpuRenderer::instance();
        gpu.initialize();
        QMessageBox::information(this, "Direct3D 11 Diagnostics", gpu.diagnostics());
    });
    QTimer::singleShot(0, this, [this]() {
        GpuRenderer &gpu = GpuRenderer::instance();
        gpu.initialize();
        statusBar()->showMessage(gpu.isHardwareAccelerated()
            ? "Direct3D 11 hardware device ready | Spectrum Bars: GPU test (Phase 2)"
            : "GPU diagnostics available in Help > GPU Renderer Diagnostics", 9000);
    });
    // OPT-4.1: explicit diagnostic session, off by default. All snapshots
    // read GUI-thread state; never touch decoder/encoder workers, copy
    // image/PCM payloads, or walk cache directories. No retained sample log.
    auto *resourceAction=helpMenu->addAction(tr("Long Project Profiling (5 s)"));
    resourceAction->setCheckable(true);
    longProjectProfileTimer_=new QTimer(this);
    longProjectProfileTimer_->setTimerType(Qt::PreciseTimer);
    longProjectProfileTimer_->setInterval(5000);
    struct ResourceSession {QElapsedTimer clock;qint64 lastMs=-1,sequence=0;};
    const auto session=std::make_shared<ResourceSession>();
    const auto sample=[this,projectMediaList,session](const char *event){
        QElapsedTimer cost;cost.start();
        const qint64 elapsed=session->clock.elapsed();
        const qint64 gap=session->lastMs<0?0:elapsed-session->lastMs;
        session->lastMs=elapsed;
        QJsonObject snapshot{
            {"version",1},{"event",QString::fromLatin1(event)},
            {"seq",++session->sequence},{"elapsedMs",elapsed},{"sampleGapMs",gap},
            {"exportRunning",timelineExportWorkerRunning},{"exportFlowActive",timelineExportRunning},
            {"importBusy",mediaImportBusy()},
            {"qtRuntime",QString::fromLatin1(qVersion())},
#ifdef NDEBUG
            {"ndebug",true},
#else
            {"ndebug",false},
#endif
            {"playerPlaying",player && player->playbackState()==QMediaPlayer::PlayingState}};
        qint64 mediaCount=0;
        for(int i=0;i<projectMediaList->count();++i)
            if(projectMediaList->item(i)->flags()!=Qt::NoItemFlags)++mediaCount;
        snapshot.insert("mediaCount",mediaCount);
        QJsonObject process;
#ifdef Q_OS_WIN
        PROCESS_MEMORY_COUNTERS_EX pm{};
        pm.cb=sizeof(pm);
        if(GetProcessMemoryInfo(GetCurrentProcess(),
            reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pm),sizeof(pm))){
            process.insert("workingSetBytes",qint64(pm.WorkingSetSize));
            process.insert("peakWorkingSetBytes",qint64(pm.PeakWorkingSetSize));
            process.insert("privateCommitBytes",qint64(pm.PrivateUsage));
        }
        DWORD handles=0;
        if(GetProcessHandleCount(GetCurrentProcess(),&handles))
            process.insert("handleCount",qint64(handles));
        MEMORYSTATUSEX memory{};memory.dwLength=sizeof(memory);
        if(GlobalMemoryStatusEx(&memory)){
            process.insert("systemPhysicalBytes",qint64(memory.ullTotalPhys));
            process.insert("systemAvailablePhysicalBytes",qint64(memory.ullAvailPhys));
        }
#endif
        snapshot.insert("process",process); // Empty/absent fields mean unavailable, not zero.
        if(timelineWidget)snapshot.insert("timeline",timelineWidget->resourceSnapshot());
        if(timelinePlayback)snapshot.insert("playback",timelinePlayback->resourceSnapshot());
        if(timelineAudio)snapshot.insert("timelineAudio",timelineAudio->resourceSnapshot());
        if(spectrumAnalyzer)snapshot.insert("sourceAnalyzer",spectrumAnalyzer->resourceSnapshot());
        snapshot.insert("spectrumRawCache",timelineRawCacheSnapshot());
        if(spectrumOverlay)snapshot.insert("preview",spectrumOverlay->projectPresentationSnapshot());
        snapshot.insert("playerSourcePresent",player && !player->source().isEmpty());
        snapshot.insert("sampleBuildMs",double(cost.nsecsElapsed())/1000000.0);
        qInfo().noquote()<<"WFS-OPT4.1"<<QString::fromUtf8(QJsonDocument(snapshot).toJson(QJsonDocument::Compact));
    };
    connect(longProjectProfileTimer_,&QTimer::timeout,this,[sample]{sample("sample");});
    connect(resourceAction,&QAction::toggled,this,[this,session,sample](bool enabled){
        if(enabled){
            if(timelineWidget)timelineWidget->setPaintProfilingEnabled(true);
            session->clock.start();session->lastMs=-1;session->sequence=0;
            sample("start");longProjectProfileTimer_->start();
            statusBar()->showMessage(tr("Long Project Profiling enabled. Copy WFS-OPT4.1 lines from Application Output."),6000);
        }else{
            longProjectProfileTimer_->stop();sample("stop");
            if(timelineWidget)timelineWidget->setPaintProfilingEnabled(false);
            statusBar()->showMessage(tr("Long Project Profiling stopped."),3000);
        }
    });
    Q_UNUSED(helpMenu);
    // Catch workspace shortcuts even when a Timeline/Media/Properties child
    // has focus. Modal dialogs and editable controls keep their own keys.
    qApp->installEventFilter(this);
}

bool MainWindow::eventFilter(QObject *watched,QEvent *event)
{
    if(event->type()!=QEvent::KeyPress || !timelineWidget || timelineExportRunning ||
        QApplication::activeWindow()!=this || QApplication::activeModalWidget() ||
        QApplication::activePopupWidget())
        return QMainWindow::eventFilter(watched,event);

    auto *widget=qobject_cast<QWidget *>(watched);
    if(!widget || widget->window()!=this)return QMainWindow::eventFilter(watched,event);
    for(auto *w=widget;w;w=w->parentWidget()){
        if(qobject_cast<QLineEdit *>(w) || qobject_cast<QTextEdit *>(w) ||
            qobject_cast<QPlainTextEdit *>(w) || qobject_cast<QAbstractSpinBox *>(w) ||
            qobject_cast<QComboBox *>(w) || qobject_cast<QMenuBar *>(w) || qobject_cast<QMenu *>(w))
            return QMainWindow::eventFilter(watched,event);
        if(w==this)break;
    }
    auto *key=static_cast<QKeyEvent *>(event);
    if(key->modifiers() & (Qt::ControlModifier|Qt::AltModifier|Qt::MetaModifier))
        return QMainWindow::eventFilter(watched,event);
    const bool space=key->key()==Qt::Key_Space && !(key->modifiers() & Qt::ShiftModifier);
    const bool zoomIn=key->key()==Qt::Key_Plus || key->key()==Qt::Key_Equal;
    const bool zoomOut=key->key()==Qt::Key_Minus;
    const bool cut=key->key()==Qt::Key_S && key->modifiers()==Qt::NoModifier;
    const bool exitCut=key->key()==Qt::Key_Escape && timelineWidget->cutModeEnabled();
    if(!space && !zoomIn && !zoomOut && !cut && !exitCut)return QMainWindow::eventFilter(watched,event);

    // Do not disturb an in-progress trim/move or scrub gesture.
    if(!timelineWidget->hasActiveGesture()){
        if(space){
            if(!key->isAutoRepeat() &&
                ((timelinePlayback && timelinePlayback->active()) || !player->source().isEmpty() ||
                 WfsVideoPlan::build(timelineWidget->projectTimeline()).end>0))
                togglePlayback();
        }else if(cut){
            if(!key->isAutoRepeat())timelineWidget->toggleCutMode();
        }else if(exitCut)timelineWidget->setCutMode(false);
        else timelineWidget->zoomBy(zoomIn?1.25:0.8);
    }
    event->accept();
    return true;
}

MainWindow::~MainWindow()
{
    if(longProjectProfileTimer_)longProjectProfileTimer_->stop();
    qApp->removeEventFilter(this);
    if(timelinePlayback)timelinePlayback->stopProxyPreparation();
    cancelMediaImports();
    if(timelinePlayback)timelinePlayback->leave(false);
    if(timelineAudio)timelineAudio->reset();
    spectrumTimer->stop();
    spectrumAnalyzer->stop();
    player->stop();
    delete ui;
}

// =============================================================
// OPEN VIDEO
// =============================================================

bool MainWindow::mediaImportBusy() const
{
    return mediaImports_.active()||!pendingTimelineVideoPath.isEmpty()||
        (timelineAudio&&timelineAudio->importPending());
}

void MainWindow::importMedia()
{
    if(timelineExportRunning)return;
    for(auto *process:findChildren<QProcess *>(QString(),Qt::FindDirectChildrenOnly))
        if(process->state()!=QProcess::NotRunning||process->property("wfsSourceExport").toBool()){
            statusBar()->showMessage("Finish or cancel the current export first.",5000);return;
        }
    if(mediaImports_.active()){
        // A nested dialog can deliver a completion signal. Do not start
        // another file until the user has answered this cancellation prompt.
        mediaImportPaused_=true;
        const auto token=mediaImports_.generation();
        const auto answer=QMessageBox::question(this,"Import",
            "Cancel the current import and all remaining files? Already imported media will be kept.");
        mediaImportPaused_=false;
        if(mediaImports_.active()&&mediaImports_.generation()==token){
            if(answer==QMessageBox::Yes){
                cancelMediaImports();statusBar()->showMessage("Import cancelled. Completed media kept.",5000);
            }else scheduleMediaImport();
        }
        return;
    }
    if(!pendingTimelineVideoPath.isEmpty()){
        statusBar()->showMessage("Wait for media inspection to finish.",5000);return;
    }
    if(timelineAudio->importPending()){
        if(QMessageBox::question(this,"Import","Cancel the current pending audio import?")==QMessageBox::Yes)
            timelineAudio->cancelImport();
        return;
    }
    QStringList paths=QFileDialog::getOpenFileNames(this,"Import Media",QDir::homePath(),
        "Media Files (*.mp4 *.m4v *.mov *.mkv *.avi *.wmv *.webm *.mpg *.mpeg *.ts *.wav *.mp3 *.flac *.aac *.m4a *.ogg *.opus *.wma *.aiff *.aif);;"
        "Video Files (*.mp4 *.m4v *.mov *.mkv *.avi *.wmv *.webm *.mpg *.mpeg *.ts);;"
        "Audio Files (*.wav *.mp3 *.flac *.aac *.m4a *.ogg *.opus *.wma *.aiff *.aif);;All Files (*.*)");
    paths.removeDuplicates();
    if(paths.isEmpty())return;
    if(std::size_t(paths.size())>WfsProject::MaxMedia){
        QMessageBox::warning(this,"Import Media","Too many selected files for one project.");return;
    }
    std::vector<QString> batch(paths.begin(),paths.end());
    if(mediaImports_.begin(std::move(batch))){
        mediaImportErrors_.clear();
        if(timelinePlayback)timelinePlayback->cancelProxyWork("media-import");
        scheduleMediaImport();
    }
}

void MainWindow::scheduleMediaImport()
{
    const auto token=mediaImports_.generation();
    QTimer::singleShot(0,this,[this,token]{
        if(mediaImports_.generation()==token)pumpMediaImport();
    });
}

void MainWindow::pumpMediaImport()
{
    if(!mediaImports_.active()||mediaImportPaused_||mediaImports_.current()||
       !pendingTimelineVideoPath.isEmpty()||timelineAudio->importPending())return;
    if(mediaImports_.drained()){
        const QString summary=tr("Import finished: %1 ready (including existing media), %2 failed.")
            .arg(qulonglong(mediaImports_.succeeded())).arg(qulonglong(mediaImports_.failed()));
        const auto errors=mediaImportErrors_;mediaImportErrors_.clear();mediaImports_.stop();
        statusBar()->showMessage(summary,10000);
        if(!errors.isEmpty()){
            QMessageBox::warning(this,tr("Import Media"),summary+"\n\n"+errors.join("\n"));
        }
        return;
    }
    const auto next=mediaImports_.take();if(!next)return;
    const QString path=*next;
    auto *list=findChild<QListWidget *>("projectMediaList");
    if(!list){finishMediaImport(path,false,tr("Media panel unavailable."));return;}
    int assets=0;bool existing=false;
    for(int i=0;i<list->count();++i){
        auto *item=list->item(i);const auto stored=item->data(Qt::UserRole).toString();
        if(stored.isEmpty())continue;
        ++assets;
        if(stored!=path)continue;
        existing=true;
        if(item->data(Qt::UserRole+2).toString()=="Audio"||
           (item->data(Qt::UserRole+2).toString()=="Video"&&item->data(Qt::UserRole+3).isValid())){
            list->setCurrentItem(item);finishMediaImport(path,true);return;
        }
    }
    if(!existing&&std::size_t(assets)>=WfsProject::MaxMedia){
        finishMediaImport(path,false,tr("Project media limit reached."));return;
    }
    if(!QFileInfo(path).isFile()){
        finishMediaImport(path,false,tr("Source file unavailable."));return;
    }
    static const QStringList audioExtensions={"wav","mp3","flac","aac","m4a","ogg","opus","wma","aiff","aif"};
    const QString suffix=QFileInfo(path).suffix().toLower();
    if(audioExtensions.contains(suffix))importAudioFile(path);
    else probeVideo(path,true);
}

void MainWindow::finishMediaImport(const QString &path,bool success,const QString &reason)
{
    if(!mediaImports_.complete(path,success))return;
    if(!success){
        const auto error=QFileInfo(path).fileName()+": "+reason;
        qWarning().noquote()<<"WFS-IMPORT"<<error;
        if(mediaImportErrors_.size()<12)mediaImportErrors_.append(error);
    }
    scheduleMediaImport();
}

void MainWindow::cancelMediaImports()
{
    mediaImports_.stop();mediaImportErrors_.clear();mediaImportPaused_=false;
    cancelVideoProbe();
    if(timelineAudio)timelineAudio->cancelImport();
}

// =============================================================
// PLAY / PAUSE
// =============================================================

void MainWindow::cancelVideoProbe()
{
    pendingTimelineVideoPath.clear();
    if(mediaProbe){
        auto *probe=mediaProbe;mediaProbe=nullptr;
        probe->disconnect(this);probe->stop();probe->deleteLater();
    }
}
void MainWindow::probeVideo(const QString &path,bool allowAudioOnly)
{
    if(!pendingTimelineVideoPath.isEmpty()){
        statusBar()->showMessage("A video is being inspected. Please retry after metadata is ready.",5000);return;
    }
    auto *list=findChild<QListWidget *>("projectMediaList");
    if(!list)return;
    for(int i=0;i<list->count();++i){
        auto *item=list->item(i);
        if(item->data(Qt::UserRole).toString()==path && item->data(Qt::UserRole+2).toString()=="Video" &&
            item->data(Qt::UserRole+3).isValid()){
            list->setCurrentItem(item);statusBar()->showMessage("Media already imported. Drag it onto a Video track.",5000);
            finishMediaImport(path,true);return;
        }
    }
    if(timelinePlayback)timelinePlayback->cancelProxyWork("media-import-video");
    pendingTimelineVideoPath=path;
    auto *probe=new QMediaPlayer(this);mediaProbe=probe;
    const auto finish=[this,probe,path,allowAudioOnly](bool success){
        if(mediaProbe!=probe)return;
        const qint64 length=probe->duration();const bool hasAudio=probe->hasAudio(),hasVideo=probe->hasVideo();
        const bool audioOnly=success && allowAudioOnly && hasAudio && !hasVideo && length>0;
        success=success && hasVideo && length>0 && length<=WfsProject::MaxTime;
        cancelVideoProbe();
        if(audioOnly){importAudioFile(path);return;}
        if(!success){
            const auto reason=tr("Cannot read video metadata.");
            statusBar()->showMessage(reason+" "+QFileInfo(path).fileName(),7000);
            finishMediaImport(path,false,reason);return;
        }
        auto *list=findChild<QListWidget *>("projectMediaList");
        if(!list){finishMediaImport(path,false,tr("Media panel unavailable."));return;}
        QListWidgetItem *item=nullptr;
        for(int i=0;i<list->count();++i)if(list->item(i)->data(Qt::UserRole).toString()==path){item=list->item(i);break;}
        if(!item){
            if(list->count()==1 && list->item(0)->flags()==Qt::NoItemFlags)list->clear();
            item=new QListWidgetItem(QFileInfo(path).fileName(),list);
        }
        item->setData(Qt::UserRole,path);item->setData(Qt::UserRole+1,length);
        item->setData(Qt::UserRole+2,QStringLiteral("Video"));item->setData(Qt::UserRole+3,hasAudio);item->setToolTip(path);
        list->setCurrentItem(item);
        statusBar()->showMessage("Video ready. Drag it onto a Video track.",5000);
        finishMediaImport(path,true);
    };
    const auto check=[this,probe,finish,allowAudioOnly]{
        if(mediaProbe!=probe)return;
        const auto status=probe->mediaStatus();
        if(status==QMediaPlayer::InvalidMedia){finish(false);return;}
        if((status==QMediaPlayer::LoadedMedia || status==QMediaPlayer::BufferedMedia) &&
            probe->duration()>0 && (probe->hasVideo() || (allowAudioOnly && probe->hasAudio())))finish(true);
    };
    connect(probe,&QMediaPlayer::mediaStatusChanged,this,[check]{check();},Qt::QueuedConnection);
    connect(probe,&QMediaPlayer::durationChanged,this,[check]{check();},Qt::QueuedConnection);
    connect(probe,&QMediaPlayer::hasVideoChanged,this,[check]{check();},Qt::QueuedConnection);
    connect(probe,&QMediaPlayer::hasAudioChanged,this,[check]{check();},Qt::QueuedConnection);
    connect(probe,&QMediaPlayer::errorOccurred,this,[finish]{finish(false);},Qt::QueuedConnection);
    QTimer::singleShot(15000,probe,[finish]{finish(false);});
    statusBar()->showMessage("Inspecting video: "+QFileInfo(path).fileName());
    probe->setSource(QUrl::fromLocalFile(path)); // No audio/video output, no play().
}

void MainWindow::importAudioFile(const QString &path)
{
    if(timelineAudio->importPending()){
        statusBar()->showMessage("Wait for the current audio import to finish.",5000);return;
    }
    if(timelinePlayback)timelinePlayback->cancelProxyWork("media-import-audio");
    statusBar()->showMessage("Decoding audio with FFmpeg: "+QFileInfo(path).fileName());
    timelineAudio->importFile(path);
}

void MainWindow::togglePlayback()
{
    if(timelinePlayback && timelinePlayback->active()){timelinePlayback->toggle();return;}
    if (player->source().isEmpty()) {
        if(WfsVideoPlan::build(timelineWidget->projectTimeline()).end>0){
            timelinePlayback->enter();if(timelinePlayback->active())timelinePlayback->toggle();return;
        }
        statusBar()->showMessage("Use File > Import (Ctrl+I), then drag media to the Timeline.",5000);
        return;
    }

    if (player->playbackState()
        == QMediaPlayer::PlayingState) {
        player->pause();
    } else {
        player->play();
    }
}

// =============================================================
// UPDATE PLAYBACK POSITION
// =============================================================

void MainWindow::updatePosition(qint64 position)
{
    if(timelinePlayback && timelinePlayback->active())return;
    if(spectrumOverlay->usesLines() && player->playbackState()!=QMediaPlayer::PlayingState){
        const double level=spectrumAnalyzer->linesLevel(position,spectrumOverlay->linesPointCount());
        spectrumOverlay->setSourceLinesSample(position/1000.0,level);
        spectrumDisplay->setSourceLinesSample(position/1000.0,level);
    }
    if (!isSeeking) {
        QSignalBlocker blocker(positionSlider);

        positionSlider->setValue(
            static_cast<int>(position)
            );
    }

    updateTimeLabel(position, player->duration());
}

// =============================================================
// UPDATE VIDEO DURATION
// =============================================================

void MainWindow::updateDuration(qint64 duration)
{
    if(timelinePlayback && timelinePlayback->active())return;
    positionSlider->setRange(
        0,
        static_cast<int>(
            qMin(duration, qint64(2147483647))
            )
        );

    positionSlider->setEnabled(duration > 0);

    updateTimeLabel(player->position(), duration);


}

// =============================================================
// UPDATE PLAY BUTTON
// =============================================================

void MainWindow::updatePlaybackState(
    QMediaPlayer::PlaybackState state)
{
    if(timelinePlayback && timelinePlayback->active())return;
    if (state == QMediaPlayer::PlayingState) {
        playButton->setText("⏸ Pause");
    } else {
        playButton->setText("▶ Play");
    }
}

void MainWindow::bindPreviewPlayerSignals()
{
    for(const auto &connection:previewPlayerConnections_)QObject::disconnect(connection);
    previewPlayerConnections_.clear();
    const auto token=++previewPlayerGeneration_;
    previewPlayerConnections_<<connect(player,&QMediaPlayer::positionChanged,this,[this,token](qint64 p){
        if(token==previewPlayerGeneration_)emit previewPositionChanged(p);
    })<<connect(player,&QMediaPlayer::durationChanged,this,[this,token](qint64 d){
        if(token==previewPlayerGeneration_)emit previewDurationChanged(d);
    })<<connect(player,&QMediaPlayer::playbackStateChanged,this,[this,token](QMediaPlayer::PlaybackState state){
        if(token==previewPlayerGeneration_)emit previewPlaybackStateChanged(state);
    })<<connect(player,&QMediaPlayer::sourceChanged,this,[this,token](const QUrl &source){
        if(token==previewPlayerGeneration_)emit previewSourceChanged(source);
    })<<connect(player,&QMediaPlayer::mediaStatusChanged,this,[this,token](QMediaPlayer::MediaStatus status){
        if(token==previewPlayerGeneration_)emit previewMediaStatusChanged(status);
    })<<connect(player,&QMediaPlayer::seekableChanged,this,[this,token](bool seekable){
        if(token==previewPlayerGeneration_)emit previewSeekableChanged(seekable);
    })<<connect(player,&QMediaPlayer::errorOccurred,this,[this,token](QMediaPlayer::Error,const QString &message){
        if(token==previewPlayerGeneration_ && !message.isEmpty())
            statusBar()->showMessage("Playback error: "+message,10000);
    });
}

QMediaPlayer *MainWindow::promoteTimelineDecoder(QMediaPlayer *incoming,const QImage &image,
                                                qint64 startUs,qint64 endUs,double rate)
{
    auto *outgoing=player;
    // No source change, setPosition, or video-output reattachment on the
    // incoming player. It is already paused on a validated decoded frame.
    player=incoming;player->setParent(this);
    bindPreviewPlayerSignals();
    spectrumOverlay->bindVideoSink(incoming->videoSink());
    outgoing->pause();outgoing->setAudioOutput(nullptr);
    spectrumOverlay->commitPromotedFrame(image,startUs,endUs,rate);
    return outgoing;
}

QImage MainWindow::committedTimelineFrameImage() const
{
    return spectrumOverlay?spectrumOverlay->committedFrameImage():QImage();
}
void MainWindow::setTimelineSeekImage(const QImage &image,qint64 targetMs,qint64 ptsUs,
                                      const QElapsedTimer &requestClock,int maxVisibleMs,quint64 requestId)
{
    if(spectrumOverlay)spectrumOverlay->setTimelineSeekImage(image,targetMs,ptsUs,requestClock,maxVisibleMs,requestId);
}
bool MainWindow::hasTimelineSeekImage() const
{
    return spectrumOverlay && spectrumOverlay->hasTimelineSeekImage();
}
bool MainWindow::adoptCachedTimelineFrame(qint64 targetMs)
{
    return spectrumOverlay && spectrumOverlay->adoptCachedSinkFrameAt(targetMs);
}
bool MainWindow::committedTimelineFrameMetadata(qint64 &startUs,qint64 &endUs,double &rate) const
{
    return spectrumOverlay && spectrumOverlay->committedFrameMetadata(startUs,endUs,rate);
}
void MainWindow::setTimelineStillPresentation(bool still)
{
    spectrumOverlay->setTimelineStillPresentation(still);
}
void MainWindow::holdTimelineBoundaryFrame()
{
    spectrumOverlay->holdTimelineBoundaryFrame();
}
void MainWindow::clearTimelineBoundaryHold()
{
    spectrumOverlay->clearTimelineBoundaryHold();
}
void MainWindow::setTimelinePreviewBlank(bool blank,const QString &reason,bool resetFrame,bool preserveBoundaryHold)
{
    spectrumOverlay->setTimelineBlank(blank,reason,resetFrame,preserveBoundaryHold);
    qint64 pts=-1,end=-1;double rate=0;
    const bool imageReady=committedTimelineFrameMetadata(pts,end,rate);
    qInfo().noquote()<<"WFS-PREVIEW blank="<<blank<<"resetFrame="<<resetFrame
        <<"imageCommitted="<<imageReady<<"imagePtsUs="<<pts;
}
void MainWindow::clearTimelineAudio()
{
    resetTimelineSpectrum();
    spectrumTimer->stop();spectrumAnalyzer->stop();
    spectrumDisplay->setBands(QVector<float>());
    spectrumOverlay->setBands(QVector<float>());
    analyzerStatusLabel->setText("Timeline | No active video audio");
}

namespace {
using WfsTimelineVisual::effectStops;
using WfsTimelineVisual::spectrumClipSettings;
void applyEffectState(SpectrumDisplay *display,const QJsonObject &state,const QJsonObject &previous)
{
    const auto changed=[&](const char *key){const QString k=QString::fromLatin1(key);return state.value(k)!=previous.value(k);};
        if(changed("ColumnCount"))display->setColumnCount(state.value("ColumnCount").toInt());
        if(changed("HeightPercent"))display->setHeightPercent(state.value("HeightPercent").toInt());
        if(changed("ThicknessPercent"))display->setThicknessPercent(state.value("ThicknessPercent").toInt());
        if(changed("SpectrumParticleSize"))display->setSpectrumParticleSize(state.value("SpectrumParticleSize").toInt());
        if(changed("GlowPercent"))display->setGlowPercent(state.value("GlowPercent").toInt());
        if(changed("GlowRadius"))display->setGlowRadius(state.value("GlowRadius").toInt());
        if(changed("GlowIntensity"))display->setGlowIntensity(state.value("GlowIntensity").toInt());
        if(changed("GradientSpeed"))display->setGradientSpeed(state.value("GradientSpeed").toInt());
        if(changed("CurveTravelSpeed"))display->setCurveTravelSpeed(state.value("CurveTravelSpeed").toInt());
        if(changed("CurveReleaseSpeed"))display->setCurveReleaseSpeed(state.value("CurveReleaseSpeed").toInt());
        if(changed("LinesPoints")||changed("LinesBumpCount")||changed("LinesAmplitude")||
           changed("LinesMoveSpeed")||changed("LinesShapeSpeed")||changed("LinesLag")||
           changed("LinesGlow")||changed("LinesColorA")||changed("LinesColorB")||changed("LinesColorMode"))
            display->setLinesParameters(WfsTimelineVisual::spectrumClipSettings(state,0));
        if(changed("BokehCount"))display->setBokehCount(state.value("BokehCount").toInt());
        if(changed("BokehSize"))display->setBokehSize(state.value("BokehSize").toInt());
        if(changed("BokehSpeed"))display->setBokehSpeed(state.value("BokehSpeed").toInt());
        if(changed("BokehOpacity"))display->setBokehOpacity(state.value("BokehOpacity").toInt());
        if(changed("BokehBlur"))display->setBokehBlur(state.value("BokehBlur").toInt());
        if(changed("BokehGlow"))display->setBokehGlow(state.value("BokehGlow").toInt());
        if(changed("BokehDepth"))display->setBokehDepth(state.value("BokehDepth").toInt());
        if(changed("BokehTwinkle"))display->setBokehTwinkle(state.value("BokehTwinkle").toInt());
        if(changed("BokehAudioSmoothing"))display->setBokehAudioSmoothing(state.value("BokehAudioSmoothing").toInt());
        if(changed("BokehSensitivity"))display->setBokehSensitivity(state.value("BokehSensitivity").toInt());
        if(changed("AudioZoomAmount"))display->setAudioZoomAmount(state.value("AudioZoomAmount").toInt());
        if(changed("AudioZoomSensitivity"))display->setAudioZoomSensitivity(state.value("AudioZoomSensitivity").toInt());
        if(changed("AudioZoomSmoothing"))display->setAudioZoomSmoothing(state.value("AudioZoomSmoothing").toInt());
        if(changed("AudioShakeAmount"))display->setAudioShakeAmount(state.value("AudioShakeAmount").toInt());
        if(changed("AudioShakeSpeed"))display->setAudioShakeSpeed(state.value("AudioShakeSpeed").toInt());
        if(changed("AudioShakeHorizontal"))display->setAudioShakeHorizontal(state.value("AudioShakeHorizontal").toInt());
        if(changed("AudioShakeVertical"))display->setAudioShakeVertical(state.value("AudioShakeVertical").toInt());
        if(changed("AudioShakeSensitivity"))display->setAudioShakeSensitivity(state.value("AudioShakeSensitivity").toInt());
        if(changed("AudioShakeSmoothing"))display->setAudioShakeSmoothing(state.value("AudioShakeSmoothing").toInt());
        if(changed("ExposureZoomAmount"))display->setExposureZoomAmount(state.value("ExposureZoomAmount").toInt());
        if(changed("ExposureBrightnessAmount"))display->setExposureBrightnessAmount(state.value("ExposureBrightnessAmount").toInt());
        if(changed("ExposureSensitivity"))display->setExposureSensitivity(state.value("ExposureSensitivity").toInt());
        if(changed("ExposureSmoothing"))display->setExposureSmoothing(state.value("ExposureSmoothing").toInt());
        if(changed("EdgeGlowOpacity"))display->setEdgeGlowOpacity(state.value("EdgeGlowOpacity").toInt());
        if(changed("EdgeGlowSpread"))display->setEdgeGlowSpread(state.value("EdgeGlowSpread").toInt());
        if(changed("EdgeGlowGradientSpeed"))display->setEdgeGlowGradientSpeed(state.value("EdgeGlowGradientSpeed").toInt());
        if(changed("EdgeGlowSensitivity"))display->setEdgeGlowSensitivity(state.value("EdgeGlowSensitivity").toInt());
        if(changed("EdgeGlowSmoothing"))display->setEdgeGlowSmoothing(state.value("EdgeGlowSmoothing").toInt());
        if(changed("RainGlassCount"))display->setRainGlassCount(state.value("RainGlassCount").toInt());
        if(changed("RainGlassSize"))display->setRainGlassSize(state.value("RainGlassSize").toInt());
        if(changed("RainGlassSpeed"))display->setRainGlassSpeed(state.value("RainGlassSpeed").toInt());
        if(changed("RainGlassOpacity"))display->setRainGlassOpacity(state.value("RainGlassOpacity").toInt());
        if(changed("RainGlassStreakLength"))display->setRainGlassStreakLength(state.value("RainGlassStreakLength").toInt());
        if(changed("RainGlassSensitivity"))display->setRainGlassSensitivity(state.value("RainGlassSensitivity").toInt());
        if(changed("ParticleCount"))display->setParticleCount(state.value("ParticleCount").toInt());
        if(changed("ParticleSize"))display->setParticleSize(state.value("ParticleSize").toInt());
        if(changed("ParticleSpeed"))display->setParticleSpeed(state.value("ParticleSpeed").toInt());
        if(changed("ParticleOpacity"))display->setParticleOpacity(state.value("ParticleOpacity").toInt());
        if(changed("ParticleGlow"))display->setParticleGlow(state.value("ParticleGlow").toInt());
        if(changed("ParticleTwinkle"))display->setParticleTwinkle(state.value("ParticleTwinkle").toInt());
        if(changed("ParticleSensitivity"))display->setParticleSensitivity(state.value("ParticleSensitivity").toInt());
        if(changed("ScalePercent"))display->setScalePercent(state.value("ScalePercent").toInt());
        if(changed("OpacityPercent"))display->setOpacityPercent(state.value("OpacityPercent").toInt());
        if(changed("VisualMode"))display->setVisualMode(state.value("VisualMode").toInt());
        if(changed("Interpolation"))display->setInterpolation(state.value("Interpolation").toInt());
        if(changed("BokehShape"))display->setBokehShape(state.value("BokehShape").toInt());
        if(changed("BokehDirection"))display->setBokehDirection(state.value("BokehDirection").toInt());
        if(changed("PeakHoldEnabled"))display->setPeakHoldEnabled(state.value("PeakHoldEnabled").toInt()!=0);
        if(changed("BokehEnabled"))display->setBokehEnabled(state.value("BokehEnabled").toInt()!=0);
        if(changed("BokehGradientEnabled"))display->setBokehGradientEnabled(state.value("BokehGradientEnabled").toInt()!=0);
        if(changed("BokehAudioReactive"))display->setBokehAudioReactive(state.value("BokehAudioReactive").toInt()!=0);
        if(changed("AudioZoomEnabled"))display->setAudioZoomEnabled(state.value("AudioZoomEnabled").toInt()!=0);
        if(changed("AudioShakeEnabled"))display->setAudioShakeEnabled(state.value("AudioShakeEnabled").toInt()!=0);
        if(changed("ExposurePulseEnabled"))display->setExposurePulseEnabled(state.value("ExposurePulseEnabled").toInt()!=0);
        if(changed("EdgeGlowEnabled"))display->setEdgeGlowEnabled(state.value("EdgeGlowEnabled").toInt()!=0);
        if(changed("RainGlassEnabled"))display->setRainGlassEnabled(state.value("RainGlassEnabled").toInt()!=0);
        if(changed("RainGlassAudioReactive"))display->setRainGlassAudioReactive(state.value("RainGlassAudioReactive").toInt()!=0);
        if(changed("ParticlesEnabled"))display->setParticlesEnabled(state.value("ParticlesEnabled").toInt()!=0);
        if(changed("ParticleRandomMotion"))display->setParticleRandomMotion(state.value("ParticleRandomMotion").toInt()!=0);
        if(changed("ParticlesAudioReactive"))display->setParticlesAudioReactive(state.value("ParticlesAudioReactive").toInt()!=0);
    if(changed("PositionX")||changed("PositionY"))display->setPosition(state.value("PositionX").toInt(),state.value("PositionY").toInt());
    if(changed("ColorMode"))display->setUseGradient(state.value("ColorMode").toInt()==0);
    if(changed("SolidColor"))display->setSolidColor(QColor(state.value("SolidColor").toString()));
    if(changed("BokehColor"))display->setBokehColor(QColor(state.value("BokehColor").toString()));
    if(changed("BokehSecondaryColor"))display->setBokehSecondaryColor(QColor(state.value("BokehSecondaryColor").toString()));
    if(changed("SpectrumGradient"))display->setGradientStops(effectStops(state.value("SpectrumGradient")));
    if(changed("EdgeGlowGradient"))display->setEdgeGlowGradientStops(effectStops(state.value("EdgeGlowGradient")));
}
}
void MainWindow::applyTimelineVideoFrame(const WfsAnimation::VideoFrame &frame)
{
    spectrumOverlay->setTimelineVideoFrame(frame);
}
void MainWindow::enterTimelineEffects()
{
    if(timelineEffectsActive)return;
    appliedEffectState=sourceEffectState;timelineEffectsActive=true;
    effectSelectionValid=false;
}
void MainWindow::leaveTimelineEffects()
{
    if(!timelineEffectsActive)return;
    applyEffectState(spectrumOverlay,sourceEffectState,appliedEffectState);
    applyEffectState(spectrumDisplay,sourceEffectState,appliedEffectState);
    spectrumOverlay->setTimelineOverlayFrame({});
    spectrumDisplay->setTimelineOverlayFrame({});
    spectrumOverlay->setTimelineEffectLayers(false,false,{});
    spectrumDisplay->setTimelineEffectLayers(false,false,{});
    timelineEffectsActive=false;appliedEffectState=QJsonObject();
    resetTimelineSpectrum();
    timelineEffectCache.clear();appliedEffectIds.clear();effectSelectionValid=false;
}
void MainWindow::refreshTimelineEffectCache(const WfsEffectPlan::Plan &plan)
{
    // Decode only when the Timeline model changes, not on every transport tick.
    resetTimelineSpectrum();
    timelineEffectCache.clear();
    for(const auto &item:plan.items)
        timelineEffectCache.insert(quint64(item.id),QJsonDocument::fromJson(QByteArray::fromStdString(item.properties)).object());
    appliedEffectIds.clear();effectSelectionValid=false;
}
void MainWindow::applyTimelineEffects(const WfsEffectPlan::Plan &plan,qint64 position,bool spectrumReady)
{
    if(!timelineEffectsActive)return;
    const bool measureSeek=spectrumReady&&timelineAnalysisSeekPending_;
    QElapsedTimer seekCost;
    WfsTimelineSpectrum::RawProfile rawBefore{};
    const auto measuredEpoch=timelineSpectrumBank.rawEpoch();
    const auto measuredResponses=timelineSpectrumBank.responseResets();
    const auto measuredSeekId=timelineAnalysisSeekId_;
    if(measureSeek){rawBefore=timelineSpectrumBank.rawProfile();seekCost.start();}
    const auto active=plan.at(position);
    QVector<quint64> ids;ids.reserve(qsizetype(active.size()));
    for(const auto *item:active)ids.append(quint64(item->id));
    const bool animated=std::any_of(active.begin(),active.end(),[](const auto *item){return !item->animation.curves.empty();});
    const bool selectionChanged=!effectSelectionValid || ids!=appliedEffectIds || animated;
    QVector<WfsTimelineSpectrum::Layer> layers;
    if(selectionChanged){
        QJsonObject state=sourceEffectState;
        {
            for(const auto *key:{"BokehEnabled","RainGlassEnabled","EdgeGlowEnabled","AudioZoomEnabled",
                "AudioShakeEnabled","ExposurePulseEnabled","ParticlesEnabled","PeakHoldEnabled"})state.insert(key,0);
            bool primary=false;
            for(const auto *item:active){
                const QString type=QString::fromStdString(item->type);
                const auto props=WfsEffects::animatedProperties(timelineEffectCache.value(quint64(item->id)),
                    item->animation,position-item->start,item->end-item->start);
                if(type=="Spectrum"){
                    if(!primary){
                        for(auto it=props.begin();it!=props.end();++it)
                            if(WfsEffects::groupForKey(it.key())==type)state.insert(it.key(),it.value());
                        primary=true;
                    }
                    if(props.value("PeakHoldEnabled").toInt())state.insert("PeakHoldEnabled",1);
                }else{
                    for(auto it=props.begin();it!=props.end();++it)
                        if(WfsEffects::groupForKey(it.key())==type)state.insert(it.key(),it.value());
                    state.insert(WfsEffects::enableKey(type),1);
                }
            }
        }
        if(state!=appliedEffectState){
            applyEffectState(spectrumOverlay,state,appliedEffectState);
            applyEffectState(spectrumDisplay,state,appliedEffectState);
            appliedEffectState=state;
        }
        appliedEffectIds=ids;effectSelectionValid=true;
    }
    std::set<std::uint64_t> spectrumIds;
    const auto sample=[this](WfsTimelineSpectrum::Time at){
        return timelineAudio->spectrumBands(at);
    };
    for(const auto *item:active)if(item->type=="Spectrum"){
        spectrumIds.insert(item->id);
        layers.append(WfsTimelineSpectrum::layerAt(timelineSpectrumBank,*item,
            timelineEffectCache.value(quint64(item->id)),position,sample,spectrumReady,
            [this](qint64 start,qint64 at,int points){return timelineAudio->linesLevel(start,at,points);}));
    }
    if(spectrumReady)timelineSpectrumBank.retain(spectrumIds);
    spectrumOverlay->setTimelineEffectLayers(plan.scheduled,!layers.isEmpty(),layers);
    spectrumDisplay->setTimelineEffectLayers(plan.scheduled,!layers.isEmpty(),layers);
    const auto overlayFrame=WfsTimelineOverlay::frameAt(timelineOverlayBank,active,position,
        [&](WfsTimelineSpectrum::Time at){return timelineSpectrumBank.rawAt(at,sample);},
        [this](std::uint64_t id){return timelineEffectCache.value(quint64(id));},spectrumReady);
    spectrumOverlay->setTimelineOverlayFrame(overlayFrame);
    spectrumDisplay->setTimelineOverlayFrame(overlayFrame);
    // A synchronous UI observer could invalidate the bank; never subtract
    // counters from different epochs or consume a newer seek's marker.
    if(measureSeek&&timelineAnalysisSeekPending_&&measuredEpoch==timelineSpectrumBank.rawEpoch()&&
       measuredResponses==timelineSpectrumBank.responseResets()&&measuredSeekId==timelineAnalysisSeekId_){
        timelineAnalysisSeekPending_=false;
        const auto elapsedUs=seekCost.nsecsElapsed()/1000;
        const auto &raw=timelineSpectrumBank.rawProfile();
        qInfo().noquote()<<"WFS-OPT4.4d seek-effect-refresh"<<"requestId="<<measuredSeekId<<"timelineMs="<<position
            <<"rawEpoch="<<timelineSpectrumBank.rawEpoch()
            <<"responseResets="<<timelineSpectrumBank.responseResets()
            <<"activeEffects="<<active.size()<<"spectrumLayers="<<layers.size()
            <<"rawRequests="<<raw.requests-rawBefore.requests
            <<"rawHits="<<raw.hits-rawBefore.hits<<"rawMisses="<<raw.misses-rawBefore.misses
            <<"elapsedUs="<<elapsedUs<<"rawEntries="<<timelineSpectrumBank.rawSize();
    }
}

QJsonObject MainWindow::timelineRawCacheSnapshot() const
{
    const auto &raw=timelineSpectrumBank.rawProfile();
    return {{"epoch",qint64(timelineSpectrumBank.rawEpoch())},
        {"responseResets",qint64(timelineSpectrumBank.responseResets())},
        {"entries",qint64(timelineSpectrumBank.rawSize())},{"limit",qint64(WfsTimelineSpectrum::RawLimit)},
        {"requests",qint64(raw.requests)},{"hits",qint64(raw.hits)},{"misses",qint64(raw.misses)},
        {"evictions",qint64(raw.evictions)},{"accountingOk",raw.requests==raw.hits+raw.misses&&
            raw.misses==raw.evictions+timelineSpectrumBank.rawSize()},
        {"analysisSamplesReusable",timelineAudio&&timelineAudio->analysisSamplesReusable()}};
}

void MainWindow::resetTimelineSpectrum()
{
    timelineAnalysisSeekPending_=false;timelineAnalysisSeekId_=0;
    timelineSpectrumBank.reset();
    timelineOverlayBank.reset();
}

void MainWindow::resetTimelineSpectrumForSeek(qint64 target,quint64 requestId)
{
    const auto before=timelineSpectrumBank.rawSize();
    const bool reusable=timelineAudio&&timelineAudio->analysisSamplesReusable();
    if(reusable){
        timelineSpectrumBank.resetResponses();
        timelineOverlayBank.reset();
    }else resetTimelineSpectrum();
    timelineAnalysisSeekPending_=true;timelineAnalysisSeekId_=requestId;
    qInfo().noquote()<<"WFS-OPT4.4d seek-analysis-reset"<<"requestId="<<requestId<<"timelineMs="<<target
        <<"reuseAllowed="<<reusable<<"rawBefore="<<before
        <<"rawAfter="<<timelineSpectrumBank.rawSize()<<"rawEpoch="<<timelineSpectrumBank.rawEpoch()
        <<"responseResets="<<timelineSpectrumBank.responseResets();
}
QVector<float> MainWindow::sampleTimelineSpectrum(qint64 position)
{
    // This legacy callback now supplies only band presence/messages.
    // Reuse the existing sample grid rather than compute an extra off-grid FFT.
    const auto at=WfsTimelineSpectrum::sampleTime(WfsTimelineSpectrum::sampleIndex(position));
    return WfsTimelineSpectrum::toVector(timelineSpectrumBank.rawAt(at,
        [this](WfsTimelineSpectrum::Time at){
            return timelineAudio->spectrumBands(at);
        }));
}

void MainWindow::showTimelineSpectrum(const QVector<float> &bands)
{
    spectrumDisplay->setMessage(QString());spectrumOverlay->setMessage(QString());
    spectrumDisplay->setBands(bands);spectrumOverlay->setBands(bands);
    spectrumOverlay->advanceGradient(0.05);
    analyzerStatusLabel->setText("Timeline mix | 64 bands");
}
void MainWindow::analyzeTimelineSource(const QString &path)
{
    spectrumTimer->stop();
    spectrumDisplay->setBands(QVector<float>());
    spectrumOverlay->setBands(QVector<float>());
    spectrumAnalyzer->analyzeFile(path);
}

// =============================================================
// TIME DISPLAY
// =============================================================

QString MainWindow::formatTime(qint64 milliseconds) const
{
    if (milliseconds < 0) {
        milliseconds = 0;
    }

    const qint64 totalSeconds = milliseconds / 1000;

    const qint64 hours = totalSeconds / 3600;
    const qint64 minutes = (totalSeconds % 3600) / 60;
    const qint64 seconds = totalSeconds % 60;

    return QString("%1:%2:%3")
        .arg(hours, 2, 10, QChar('0'))
        .arg(minutes, 2, 10, QChar('0'))
        .arg(seconds, 2, 10, QChar('0'));
}

void MainWindow::updateTimeLabel(
    qint64 position,
    qint64 duration)
{
    timeLabel->setText(
        formatTime(position) +
        " / " +
        formatTime(duration)
        );
}