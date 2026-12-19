#ifndef SPECTRUMEXPORTFRAMES_H
#define SPECTRUMEXPORTFRAMES_H

#include "spectrumanalyzer.h"
#include "spectrumrenderer.h"
#include "effectoverlays.h"
#include "bokehvisuals.h"
#include "bokehpreparedpaint.h"

#include <QImage>
#include <QElapsedTimer>
#include <QDebug>
#include <QSize>
#include <QVector>
#include <QtGlobal>
#include <QPolygonF>
#include <QRadialGradient>
#include <QtMath>
#include <cmath>

// B3.2: sequential frame generator for the FFmpeg overlay input.
// No QWidget or video playback dependency. One call = one video frame.
// The encoder integration is a separate step: do not use this on the UI
// thread to pre-render an entire long video.
class SpectrumExportFrames {
public:
    SpectrumExportFrames(SpectrumAnalyzer *analyzer,
                         const SpectrumRenderSettings &settings,
                         const QSize &frameSize,
                         int fps = 30,
                         const BokehExportSettings &bokehSettings = {},
                         const EffectOverlaySettings &effectSettings = {})
        : m_analyzer(analyzer), m_settings(settings), m_size(frameSize),
          m_fps(qMax(1, fps)), m_bokehSettings(bokehSettings),
          m_effectSettings(effectSettings) {}

    void reset() {
        m_nextFrame = 0;
        m_smoothed.clear();
        m_peaks.clear();
        m_peakTicks.clear();
        m_overlayBuffer = QImage();
        m_spectrumBuffer = QImage();
        m_bokehSprite = QImage();
        m_effectOverlayRenderer.reset();
        m_framePulseEnergy = 0.0;
        m_bokehSmoothedEnergy = 0.0;
        m_glowSmoothedEnergy = 0.0;
        m_profileFrames = 0;
        m_profileSpectrumNs = m_profileStateNs = m_profilePaintNs = 0;
        m_profileSpectrumMaxNs = m_profileStateMaxNs = m_profilePaintMaxNs = 0;
    }

    qint64 nextFrameIndex() const { return m_nextFrame; }
    int framesPerSecond() const { return m_fps; }

    QImage nextOverlay() {
        if (!m_analyzer || !m_analyzer->isReady() || m_size.isEmpty())
            return {};
        const qint64 index = m_nextFrame++;
        // B3.3.3: use the presentation timestamp of the output frame.
        // Round to nearest millisecond instead of consistently flooring.
        const qint64 presentationMs =
            (index * 1000 + m_fps / 2) / m_fps;
        const int timeMs = int(qMin<qint64>(
            presentationMs, m_analyzer->durationMs()));
        QElapsedTimer profileClock;
        profileClock.start();
        const QVector<float> target = m_analyzer->spectrumAt(timeMs, 64);
        const qint64 spectrumNs = profileClock.nsecsElapsed();
        profileClock.restart();
        if (target.isEmpty()) return {};
        if (m_smoothed.size() != target.size()) {
            m_smoothed = target;
            m_peaks = target;
            m_peakTicks.fill(0, target.size());
        } else {
            for (int i = 0; i < target.size(); ++i) {
                const float delta = target[i] - m_smoothed[i];
                const float response = delta > 0.0f ? 0.52f :
                    (m_settings.mode == 1
                        ? float(0.08 + 0.92 * m_settings.curveReleaseSpeed / 100.0)
                        : 0.32f);
                m_smoothed[i] = std::abs(delta) < 0.0005f
                    ? target[i] : m_smoothed[i] + delta * response;
                if (m_settings.peakHold) {
                    if (target[i] >= m_peaks[i]) {
                        m_peaks[i] = target[i];
                        m_peakTicks[i] = 8;
                    } else if (m_peakTicks[i] > 0) {
                        --m_peakTicks[i];
                    } else {
                        m_peaks[i] = qMax(m_smoothed[i], m_peaks[i] - 0.008f);
                    }
                }
            }
        }
        SpectrumRenderSettings timed = m_settings;
        if(timed.mode==1){
            timed.linesTime=double(index)/m_fps;
            timed.linesLevel=m_analyzer->linesLevel(timeMs,timed.lines.points);
        }
        // Phase is derived from output time, not the live preview timer.
        // The caller sets gradientPhase to its starting value.
        timed.gradientPhase = std::fmod(
            (timed.mode==1?0.0:m_settings.gradientPhase) +
                (qreal(index) / m_fps) * m_gradientSpeed / 100.0 * 0.45, 2.0);
        timed.curvePhase = std::fmod(
            m_settings.curvePhase + (qreal(index) / m_fps) *
                m_settings.curveTravelSpeed / 100.0 * 0.42, 2.0);
        const qint64 stateNs = profileClock.nsecsElapsed();
        profileClock.restart();
        const QImage::Format outputFormat = m_directRgba
            ? QImage::Format_RGBA8888 : QImage::Format_ARGB32_Premultiplied;
        bool rendered = false;
        const bool hasAmbientEffects = m_effectSettings.rainGlassEnabled ||
            m_effectSettings.particlesEnabled || m_effectSettings.glowEnabled;
        if ((m_bokehSettings.enabled && m_bokehSettings.opacity > 0) || hasAmbientEffects) {
            // Render the Spectrum independently, then composite Bokeh first so
            // the exported layer order matches Preview: video -> Bokeh -> Spectrum.
            rendered = SpectrumRenderer::renderOverlayInto(
                m_spectrumBuffer, m_size, m_smoothed, timed,
                timed.peakHold ? m_peaks : QVector<float>(), outputFormat);
            if (rendered) {
                if (m_overlayBuffer.size() != m_size ||
                    m_overlayBuffer.format() != outputFormat)
                    m_overlayBuffer = QImage(m_size, outputFormat);
                if (m_overlayBuffer.isNull()) return {};
                m_overlayBuffer.fill(Qt::transparent);
                QPainter composite(&m_overlayBuffer);
                composite.setCompositionMode(QPainter::CompositionMode_SourceOver);
                const QRectF effectArea(QPointF(0, 0), QSizeF(m_size));
                const qreal effectTime = qreal(index) / m_fps;
                if (m_bokehSettings.enabled && m_bokehSettings.opacity > 0)
                    paintBokeh(composite, effectArea, target, effectTime);
                const qreal energy = spectrumEnergy(target);
                const qreal glowResponse = 1.0 -
                    (qBound(0, m_effectSettings.glowSmoothing, 100) / 100.0) * 0.90;
                m_glowSmoothedEnergy += (energy - m_glowSmoothedEnergy) * glowResponse;
                m_effectOverlayRenderer.paintRainGlass(composite, effectArea,
                    m_effectSettings, effectTime, energy);
                m_effectOverlayRenderer.paintParticles(composite, effectArea,
                    m_effectSettings, effectTime, energy);
                EffectOverlayRenderer::paintGlow(composite, effectArea,
                    m_effectSettings, m_glowSmoothedEnergy, effectTime);
                composite.drawImage(QPoint(0, 0), m_spectrumBuffer);
                composite.end();
            }
        } else {
            rendered = SpectrumRenderer::renderOverlayInto(
                m_overlayBuffer, m_size, m_smoothed, timed,
                timed.peakHold ? m_peaks : QVector<float>(), outputFormat);
        }
        const qint64 paintNs = profileClock.nsecsElapsed();
        if (!rendered) return {};
        ++m_profileFrames;
        m_profileSpectrumNs += spectrumNs;
        m_profileStateNs += stateNs;
        m_profilePaintNs += paintNs;
        m_profileSpectrumMaxNs = qMax(m_profileSpectrumMaxNs, spectrumNs);
        m_profileStateMaxNs = qMax(m_profileStateMaxNs, stateNs);
        m_profilePaintMaxNs = qMax(m_profilePaintMaxNs, paintNs);
        // Emit occasional cumulative samples without logging every video frame.
        if (m_profileFrames == 1 || m_profileFrames % 100 == 0) {
            qDebug().noquote() << "[B4.1.1] RENDER PROFILE"
                << "frames=" << m_profileFrames
                << "spectrum_total_ms=" << (m_profileSpectrumNs / 1000000.0)
                << "state_total_ms=" << (m_profileStateNs / 1000000.0)
                << "paint_total_ms=" << (m_profilePaintNs / 1000000.0)
                << "spectrum_max_ms=" << (m_profileSpectrumMaxNs / 1000000.0)
                << "state_max_ms=" << (m_profileStateMaxNs / 1000000.0)
                << "paint_max_ms=" << (m_profilePaintMaxNs / 1000000.0);
        }
        return m_overlayBuffer;
    }

    // Timeline export reuses the same CPU Bokeh sprite/painter, without an analyzer.
    void paintBokehLayer(QPainter &p,const QRectF &area,const QVector<float> &bands,
                         qreal time,const BokehExportSettings &s,qreal sharedEnergy=-1.0,
                         WfsBokehPreparedPaint::Renderer *prepared=nullptr)
    {
        if(s.shape!=m_bokehSettings.shape || s.blur!=m_bokehSettings.blur ||
           s.glow!=m_bokehSettings.glow || s.color!=m_bokehSettings.color ||
           s.secondaryColor!=m_bokehSettings.secondaryColor || s.gradientEnabled!=m_bokehSettings.gradientEnabled)
            m_bokehSprite=QImage();
        m_bokehSettings=s;
        paintBokeh(p,area,bands,time,sharedEnergy,prepared);
    }
    void setDirectRgba(bool enabled) { m_directRgba = enabled; }

    void setGradientSpeed(int speed) { m_gradientSpeed = qBound(0, speed, 100); }

private:
    static qreal spectrumEnergy(const QVector<float> &spectrum)
    {
        if (spectrum.isEmpty()) return 0.0;
        qreal sum = 0.0;
        for (float sample : spectrum) {
            const qreal v = qBound(0.0, qreal(sample), 1.0);
            sum += v * v;
        }
        return qBound(0.0, qSqrt(sum / spectrum.size()) * 2.4, 1.0);
    }

    void paintBokeh(QPainter &painter, const QRectF &area,
                    const QVector<float> &spectrum, qreal timeSeconds,qreal sharedEnergy=-1.0,
                    WfsBokehPreparedPaint::Renderer *prepared=nullptr)
    {
        if (!m_bokehSettings.enabled || area.isEmpty() ||
            m_bokehSettings.opacity <= 0 || m_bokehSettings.count <= 0)
            return;

        // Timeline provides a shared, already-smoothed envelope. The legacy
        // source exporter retains its existing local response when absent.
        qreal energy = sharedEnergy>=0.0?qBound(0.0,sharedEnergy,1.0):0.0;
        if (sharedEnergy<0.0 && m_bokehSettings.audioReactive && !spectrum.isEmpty()) {
            qreal sum = 0.0;
            for (float sample : spectrum) {
                const qreal value = qBound(0.0, qreal(sample), 1.0);
                sum += value * value;
            }
            const qreal rawEnergy = qBound(0.0,
                qSqrt(sum / spectrum.size()) * 2.4, 1.0);
            const qreal pulseResponse =
                1.0 - (qBound(0, m_bokehSettings.pulseSmoothing, 100) / 100.0) * 0.90;
            m_framePulseEnergy += (rawEnergy - m_framePulseEnergy) * pulseResponse;
            const qreal gain = 0.25 +
                qBound(0, m_bokehSettings.sensitivity, 100) / 50.0;
            const qreal target = qBound(0.0, m_framePulseEnergy * gain, 1.0);
            const qreal smoothing = m_bokehSettings.audioSmoothing / 100.0;
            const qreal attack = 0.42 - smoothing * 0.32;
            const qreal release = 0.18 - smoothing * 0.14;
            const qreal response = target > m_bokehSmoothedEnergy ? attack : release;
            m_bokehSmoothedEnergy += (target - m_bokehSmoothedEnergy) * response;
            energy = m_bokehSmoothedEnergy;
        }

        if(prepared)prepared->paint(painter,area,m_bokehSettings,timeSeconds,energy,m_bokehSprite);
        else WfsBokehVisual::paint(painter,area,m_bokehSettings,timeSeconds,energy,m_bokehSprite);
    }

    SpectrumAnalyzer *m_analyzer = nullptr; // owned by MainWindow
    SpectrumRenderSettings m_settings;
    BokehExportSettings m_bokehSettings;
    EffectOverlaySettings m_effectSettings;
    EffectOverlayRenderer m_effectOverlayRenderer;
    QSize m_size;
    int m_fps = 30;
    int m_gradientSpeed = 0;
    bool m_directRgba = false;
    qint64 m_nextFrame = 0;
    QVector<float> m_smoothed;
    QVector<float> m_peaks;
    QVector<int> m_peakTicks;
    QImage m_overlayBuffer; // Reused across sequential export frames.
    QImage m_spectrumBuffer;
    QImage m_bokehSprite;
    qreal m_framePulseEnergy = 0.0;
    qreal m_bokehSmoothedEnergy = 0.0;
    qreal m_glowSmoothedEnergy = 0.0;
    qint64 m_profileFrames = 0;
    qint64 m_profileSpectrumNs = 0, m_profileStateNs = 0, m_profilePaintNs = 0;
    qint64 m_profileSpectrumMaxNs = 0, m_profileStateMaxNs = 0, m_profilePaintMaxNs = 0;
};

#endif // SPECTRUMEXPORTFRAMES_H
