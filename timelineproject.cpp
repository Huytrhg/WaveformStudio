#include "timelinewidget.h"
#include "projectrules.h"
#include "effectprojectstate.h"
#include <QJsonDocument>

namespace {
std::string projectText(const QString &text) { return text.toUtf8().toStdString(); }
QString qtText(const std::string &text) { return QString::fromUtf8(text.data(), int(text.size())); }
}

bool TimelineWidget::hasActiveGesture() const { return mode != Idle; }

WfsProject::Timeline TimelineWidget::projectTimeline() const
{
    WfsProject::Timeline out;
    out.duration = duration; out.playhead = playhead; out.zoom = scale; out.selectedId = selectionId();
    for (const Track &track : tracks) {
        WfsProject::Track t;
        t.name = projectText(track.name); t.color = projectText(track.color.name(QColor::HexArgb));
        t.kind = projectText(track.kind);
        t.locked = track.locked; t.visible = track.visible; t.enabled = track.enabled;
        t.volume=track.volume;t.solo=track.solo;
        for (const Clip &clip : track.clips) {
            WfsProject::Clip c;
            c.id = clip.id; c.name = projectText(clip.name); c.path = projectText(clip.sourcePath);
            c.color = projectText(clip.color.name(QColor::HexArgb));
            c.timing = {clip.start, clip.duration, clip.sourceIn, clip.sourceDuration};
            c.fadeIn=clip.fadeIn;c.fadeOut=clip.fadeOut;c.audioDetached=clip.audioDetached;
            c.effectType=projectText(clip.effectType);c.animation=clip.animation;c.linkedId=clip.linkedId;
            if(!clip.effectType.isEmpty())c.effectJson=QJsonDocument(clip.effectProperties).toJson(QJsonDocument::Compact).toStdString();
            t.clips.push_back(std::move(c));
        }
        out.tracks.push_back(std::move(t));
    }
    return out;
}

bool TimelineWidget::restoreProjectTimeline(const WfsProject::Timeline &saved, QString *error)
{
    if (error) error->clear();
    if (hasActiveGesture()) {
        if (error) *error = tr("Finish the Timeline gesture before opening a project.");
        return false;
    }
    WfsProject::Document check; check.timeline = saved;
    std::string reason;
    if (!WfsProject::validate(check, &reason)) {
        if (error) *error = qtText(reason);
        return false;
    }
    QVector<Track> replacement;
    replacement.reserve(int(saved.tracks.size()));
    quint64 next = 1;
    for (const auto &t : saved.tracks) {
        Track track;
        track.name = qtText(t.name); track.color = QColor(qtText(t.color));
        track.kind = qtText(WfsProject::effectiveTrackKind(t));
        track.locked = t.locked; track.visible = t.visible; track.enabled = t.enabled;
        track.volume=t.volume;track.solo=t.solo;
        for (const auto &c : t.clips) {
            Clip clip;
            clip.id = c.id; clip.name = qtText(c.name); clip.sourcePath = qtText(c.path);
            clip.start = c.timing.start; clip.duration = c.timing.duration;
            clip.sourceIn = c.timing.sourceIn; clip.sourceDuration = c.timing.sourceDuration;
            clip.color = QColor(qtText(c.color));
            clip.fadeIn=c.fadeIn;clip.fadeOut=c.fadeOut;clip.audioDetached=c.audioDetached;
            clip.effectType=qtText(c.effectType);clip.animation=c.animation;clip.linkedId=c.linkedId;
            if(!WfsEffects::validateAnimation(clip.effectType.isEmpty()?QStringLiteral("Video"):clip.effectType,clip.animation)){
                if(error)*error=tr("Invalid animation data.");return false;
            }
            if(!c.effectType.empty()){
                clip.effectProperties=QJsonDocument::fromJson(QByteArray::fromStdString(c.effectJson)).object();
                if(!WfsEffects::validate(clip.effectProperties,error))return false;
                clip.effectProperties=WfsEffects::withSpectrumSensitivityDefault(clip.effectProperties);
            }
            track.clips.append(clip); next = qMax(next, clip.id + quint64(1));
        }
        replacement.append(track);
    }
    // Commit only after validation/construction. Never merge a loaded project into the current one.
    closeAnimationPanel();
    endPlaybackFollow();
    resetDrag();setCutMode(false);clearPointerFeedback();tracks.swap(replacement);nextClipId=next;
    clipboardValid=false; clipboardClip=Clip();clipboardPartner=Clip();clipboardKind.clear();waveforms.clear();
    duration = saved.duration; playhead = saved.playhead; scale = saved.zoom;
    selectId(saved.selectedId);
    history.clear(); historyIndex = -1;
    recordHistory(); // A new project/session has one clean baseline, not the previous project's Undo stack.
    resizeContent(); update(); emit selectedClipChanged();
    return true;
}
