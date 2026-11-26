#include "timelinewidget.h"
#include "timelinecliprules.h"
#include "clippropertiespanel.h"

#include <QAction>
#include <QBoxLayout>
#include <QScrollArea>
#include <QTimer>
#include <QContextMenuEvent>
#include <QEvent>
#include <QFontMetrics>
#include <QHideEvent>
#include <QKeyEvent>
#include <QKeySequence>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPolygon>
#include <QSizePolicy>
#include <QtMath>
#include <vector>

namespace {
constexpr qint64 maxTime = TimelineClipRules::MaxTimeMs;
void setError(QString *out, const QString &text) { if (out) *out = text; }
}

TimelineWidget::TimelineWidget(QWidget *parent) : QWidget(parent)
{
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Minimum);
    appendTrack(QStringLiteral("Video 1"));
    appendTrack(QStringLiteral("Audio 1"));
    appendTrack(QStringLiteral("Spectrum 1"));
    appendTrack(QStringLiteral("Overlay 1"));
    recordHistory();
    resizeContent();
}

// Integrate with the existing Timeline host after its layout is constructed.
// Keep MainWindow, Preview, Effects and Export source files byte-for-byte intact.
void TimelineWidget::attachPropertiesPanel()
{
    QScrollArea *scroll = nullptr;
    for (QWidget *ancestor = parentWidget(); ancestor; ancestor = ancestor->parentWidget()) {
        scroll = qobject_cast<QScrollArea *>(ancestor);
        if (scroll) break;
    }
    if (!scroll || scroll->widget() != this) return;
    QWidget *host = scroll->parentWidget();
    if (!host) return;
    // Also support projects where the offline patch already integrated the panel.
    if (host->findChild<QWidget *>(QStringLiteral("clipPropertiesPanel"), Qt::FindDirectChildrenOnly))
        return;
    auto *layout = qobject_cast<QBoxLayout *>(host->layout());
    if (!layout || layout->direction() != QBoxLayout::TopToBottom) return;
    const int index = layout->indexOf(scroll);
    if (index < 0) return; // Never restructure an unrelated/nested workspace layout.
    const int stretch = layout->stretch(index);
    QLayoutItem *oldItem = layout->takeAt(index);
    if (!oldItem) return;
    auto *body = new QHBoxLayout;
    body->setObjectName(QStringLiteral("timelineClipPropertiesLayout"));
    body->setContentsMargins(0, 0, 0, 0);
    body->setSpacing(8);
    body->addWidget(scroll, 1);
    body->addWidget(new ClipPropertiesPanel(this, host));
    layout->insertLayout(index, body, stretch);
    delete oldItem; // QWidgetItem does not own/delete the scroll area's widget.
}

int TimelineWidget::appendTrack(const QString &name)
{
    static const QColor colors[] = {QColor("#345B78"), QColor("#386B55"),
        QColor("#59478A"), QColor("#805A35"), QColor("#476D78")};
    Track track;
    track.name = name.isEmpty() ? QString("Track %1").arg(tracks.size() + 1) : name;
    track.color = colors[tracks.size() % 5];
    tracks.append(track);
    return int(tracks.size()) - 1;
}

void TimelineWidget::addTrack(const QString &name)
{
    if (mode != Idle) endDrag(false);
    appendTrack(name);
    recordHistory();
    resizeContent();
    update();
    notifySelection();
}

bool TimelineWidget::insertMedia(int track, const QString &path, const QString &name,
                                qint64 length, bool sourceKnown)
{
    if (track < 0 || track >= tracks.size() || tracks[track].locked) {
        emit editRejected(tr("The destination track is locked or unavailable."));
        return false;
    }
    Clip clip;
    clip.name = name;
    clip.sourcePath = path;
    clip.duration = length;
    clip.sourceDuration = sourceKnown ? length : 0;
    clip.color = tracks[track].color;
    for (const Clip &other : tracks[track].clips)
        clip.start = qMax(clip.start, other.start + other.duration);
    QString error;
    if (!validPlacement(clip, track, 0, &error)) {
        emit editRejected(error);
        return false;
    }
    clip.id = nextClipId++;
    tracks[track].clips.append(clip);
    selectedTrack = track;
    selectedClip = int(tracks[track].clips.size()) - 1;
    duration = qMax(duration, qMin(maxTime, clip.start + clip.duration + 10000));
    // Creating a track and adding its first clip is one undoable operation.
    recordHistory();
    resizeContent();
    update();
    notifySelection();
    return true;
}

void TimelineWidget::addClip(const QString &trackName, const QString &name, qint64 length)
{
    if (mode != Idle) endDrag(false);
    length = qMax<qint64>(500, length); // Preserve the legacy Add Clip default.
    if (length > maxTime) { emit editRejected(tr("Clip duration exceeds 12 hours.")); return; }
    int target = -1;
    for (int i = 0; i < tracks.size(); ++i)
        if (tracks[i].name.startsWith(trackName, Qt::CaseInsensitive)) { target = i; break; }
    const bool created = target < 0;
    if (created) target = appendTrack(trackName);
    // This older API has no source path/metadata: do not invent a source length.
    if (!insertMedia(target, QString(), name, length, false) && created) tracks.removeLast();
}

void TimelineWidget::addImportedVideoClip(const QString &path, const QString &name, qint64 length)
{
    if (path.isEmpty() || length <= 0) return;
    if (mode != Idle) endDrag(false);
    int target = -1;
    for (int i = 0; i < tracks.size(); ++i)
        if (tracks[i].name.compare(QStringLiteral("Video 1"), Qt::CaseInsensitive) == 0) {
            target = i; break;
        }
    if (target >= 0)
        for (const Clip &clip : tracks[target].clips)
            if (clip.sourcePath == path) return; // Automatic import remains deduplicated.
    const bool created = target < 0;
    if (created) target = appendTrack(QStringLiteral("Video 1"));
    if (!insertMedia(target, path, name, length, true) && created) tracks.removeLast();
}

bool TimelineWidget::addMediaClip(const QString &trackName, const QString &path,
                                 const QString &name, qint64 length)
{
    if (path.isEmpty() || length <= 0) return false;
    if (mode != Idle) endDrag(false);
    int target = -1;
    for (int i = 0; i < tracks.size(); ++i)
        if (tracks[i].name.startsWith(trackName, Qt::CaseInsensitive)) { target = i; break; }
    const bool created = target < 0;
    if (created) target = appendTrack(trackName);
    if (!insertMedia(target, path, name, length, true)) {
        if (created) tracks.removeLast();
        return false;
    }
    return true; // Explicit Add to Timeline can create additional instances.
}

bool TimelineWidget::selectionValid() const
{
    return selectedTrack >= 0 && selectedTrack < tracks.size() && selectedClip >= 0 &&
           selectedClip < tracks[selectedTrack].clips.size();
}

quint64 TimelineWidget::selectionId() const
{
    return selectionValid() ? tracks[selectedTrack].clips[selectedClip].id : 0;
}

bool TimelineWidget::selectId(quint64 id)
{
    selectedTrack = selectedClip = -1;
    if (!id) return false;
    for (int t = 0; t < tracks.size(); ++t)
        for (int c = 0; c < tracks[t].clips.size(); ++c)
            if (tracks[t].clips[c].id == id) {
                selectedTrack = t; selectedClip = c; return true;
            }
    return false;
}

int TimelineWidget::trackCount() const { return int(tracks.size()); }
int TimelineWidget::clipCount(int track) const
{
    return track >= 0 && track < tracks.size() ? int(tracks[track].clips.size()) : 0;
}

TimelineWidget::ClipProperties TimelineWidget::propertiesFor(const Clip &clip, int track) const
{
    ClipProperties out;
    if (track < 0 || track >= tracks.size()) return out;
    out.valid = true; out.id = clip.id;
    out.name = clip.name; out.sourcePath = clip.sourcePath; out.trackName = tracks[track].name;
    out.start = clip.start; out.duration = clip.duration; out.end = clip.start + clip.duration;
    out.sourceIn = clip.sourceIn; out.sourceDuration = clip.sourceDuration;
    out.locked = tracks[track].locked;
    return out;
}

TimelineWidget::ClipProperties TimelineWidget::clipProperties(int track, int clip) const
{
    if (track < 0 || track >= tracks.size() || clip < 0 || clip >= tracks[track].clips.size())
        return ClipProperties();
    return propertiesFor(tracks[track].clips[clip], track);
}

TimelineWidget::ClipProperties TimelineWidget::selectedClipProperties() const
{
    if (!selectionValid()) return ClipProperties();
    // The inspector follows a valid drag preview; the model is committed on release only.
    if ((mode == MoveClip || mode == TrimStart || mode == TrimEnd) && dragValid)
        return propertiesFor(dragPreview, dragTargetTrack);
    return clipProperties(selectedTrack, selectedClip);
}

void TimelineWidget::notifySelection()
{
    if (historyIndex >= 0 && historyIndex < history.size())
        history[historyIndex].selectedId = selectionId();
    emit selectedClipChanged();
}

void TimelineWidget::selectClip(int track, int clip)
{
    if (mode != Idle) endDrag(false);
    if (track < 0 || track >= tracks.size() || clip < 0 || clip >= tracks[track].clips.size())
        selectedTrack = selectedClip = -1;
    else { selectedTrack = track; selectedClip = clip; }
    update();
    notifySelection();
}

bool TimelineWidget::validPlacement(const Clip &clip, int track, quint64 excludeId,
                                   QString *error) const
{
    setError(error, QString());
    if (track < 0 || track >= tracks.size()) {
        setError(error, tr("Drop the clip inside a track.")); return false;
    }
    if (tracks[track].locked) {
        setError(error, tr("This track is locked. Unlock it before editing.")); return false;
    }
    std::vector<TimelineClipRules::Range> others;
    others.reserve(static_cast<std::size_t>(tracks[track].clips.size()));
    for (const Clip &other : tracks[track].clips) {
        if (excludeId && other.id == excludeId) continue;
        others.push_back({other.start, other.duration, other.sourceIn, other.sourceDuration});
    }
    const auto result = TimelineClipRules::validate(
        {clip.start, clip.duration, clip.sourceIn, clip.sourceDuration}, others);
    if (result == TimelineClipRules::Error::None) return true;
    setError(error, QString::fromLatin1(TimelineClipRules::errorText(result)));
    return false;
}

bool TimelineWidget::validateSelectedClipTiming(qint64 start, qint64 length, QString *error) const
{
    setError(error, QString());
    if (mode != Idle) { setError(error, tr("Finish the mouse gesture before applying properties.")); return false; }
    if (!selectionValid()) { setError(error, tr("Select a clip first.")); return false; }
    Clip candidate = tracks[selectedTrack].clips[selectedClip];
    candidate.start = start;
    candidate.duration = length;
    // Start moves the clip in the project, not within its source. Duration trims the tail.
    return validPlacement(candidate, selectedTrack, candidate.id, error);
}

bool TimelineWidget::setSelectedClipTiming(qint64 start, qint64 length, QString *error)
{
    QString reason;
    if (!validateSelectedClipTiming(start, length, &reason)) {
        setError(error, reason); emit editRejected(reason); return false;
    }
    setError(error, QString());
    Clip &clip = tracks[selectedTrack].clips[selectedClip];
    if (clip.start == start && clip.duration == length) return true;
    clip.start = start;
    clip.duration = length;
    duration = qMax(duration, qMin(maxTime, start + length + 10000));
    recordHistory();
    resizeContent();
    update();
    notifySelection();
    return true;
}

bool TimelineWidget::modelMatches(const State &state) const
{
    if (duration != state.duration || tracks.size() != state.tracks.size()) return false;
    for (int t = 0; t < tracks.size(); ++t) {
        const Track &a = tracks[t], &b = state.tracks[t];
        if (a.name != b.name || a.color != b.color || a.locked != b.locked ||
            a.visible != b.visible || a.enabled != b.enabled || a.clips.size() != b.clips.size()) return false;
        for (int c = 0; c < a.clips.size(); ++c) {
            const Clip &x = a.clips[c], &y = b.clips[c];
            if (x.id != y.id || x.name != y.name || x.sourcePath != y.sourcePath ||
                x.start != y.start || x.duration != y.duration || x.color != y.color ||
                x.sourceIn != y.sourceIn || x.sourceDuration != y.sourceDuration) return false;
        }
    }
    return true;
}

void TimelineWidget::recordHistory()
{
    // No-op edits must not eat an Undo step or clear an existing Redo branch.
    if (historyIndex >= 0 && historyIndex < history.size() && modelMatches(history[historyIndex])) {
        emit historyChanged(canUndo(), canRedo()); return;
    }
    if (historyIndex >= 0) history.resize(historyIndex + 1);
    State state; state.tracks = tracks; state.duration = duration; state.selectedId = selectionId();
    history.append(state);
    if (history.size() > 100) history.removeFirst();
    historyIndex = int(history.size()) - 1;
    emit historyChanged(canUndo(), canRedo());
}

bool TimelineWidget::canUndo() const { return mode == Idle && historyIndex > 0; }
bool TimelineWidget::canRedo() const
{
    return mode == Idle && historyIndex >= 0 && historyIndex + 1 < history.size();
}

void TimelineWidget::restoreHistoryState()
{
    if (historyIndex < 0 || historyIndex >= history.size()) return;
    resetDrag();
    tracks = history[historyIndex].tracks;
    duration = history[historyIndex].duration;
    selectId(history[historyIndex].selectedId);
    playhead = qBound<qint64>(0, playhead, duration);
    resizeContent();
    update();
    emit historyChanged(canUndo(), canRedo());
    emit selectedClipChanged();
}

void TimelineWidget::undo() { if (canUndo()) { --historyIndex; restoreHistoryState(); } }
void TimelineWidget::redo() { if (canRedo()) { ++historyIndex; restoreHistoryState(); } }

void TimelineWidget::setPlayhead(qint64 position)
{
    if (mode == Scrub) return;
    playhead = qBound<qint64>(0, position, duration);
    update();
}
void TimelineWidget::setTimelineDuration(qint64 length)
{
    if (length > 0) duration = qMax(duration, qMin(maxTime, length));
    resizeContent(); update();
}
void TimelineWidget::zoomBy(qreal factor)
{
    if (!qIsFinite(factor) || factor <= 0) return;
    if (mode != Idle) endDrag(false);
    scale = qBound<qreal>(12, scale * factor, 240);
    resizeContent(); update();
}
qreal TimelineWidget::timeToX(qint64 time) const { return labelW + time / 1000.0 * scale; }
qint64 TimelineWidget::xToTime(qreal x) const
{
    const qreal millis = (x - labelW) * 1000 / scale;
    return qRound64(qBound<qreal>(0, millis, maxTime));
}
int TimelineWidget::trackAt(int y) const
{
    const int track = (y - rulerH) / rowH;
    return y >= rulerH && track >= 0 && track < tracks.size() ? track : -1;
}
int TimelineWidget::clipAt(int x, int y) const
{
    const int track = trackAt(y);
    if (track < 0 || x < labelW) return -1;
    const int localY = y - rulerH - track * rowH;
    if (localY < 5 || localY >= rowH - 5) return -1;
    for (int i = int(tracks[track].clips.size()) - 1; i >= 0; --i) {
        const Clip &clip = tracks[track].clips[i];
        const int left = qRound(timeToX(clip.start));
        const int width = qMax(8, qRound(clip.duration / 1000.0 * scale));
        if (x >= left && x < left + width) return i;
    }
    return -1;
}
void TimelineWidget::resizeContent()
{
    const int w = qMax(900, qRound(timeToX(qMin(maxTime, duration + 30000))));
    const int h = rulerH + int(tracks.size()) * rowH;
    setMinimumSize(w, h); resize(w, h);
}

void TimelineWidget::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.fillRect(rect(), QColor("#17191E"));
    painter.fillRect(QRect(0, 0, width(), rulerH), QColor("#22252B"));
    painter.setFont(QFont("Segoe UI", 8));
    const qint64 step = scale < 28 ? 10000 : 5000;
    const qint64 visibleEnd = qMin(maxTime, duration + 30000);
    for (qint64 time = 0; time <= visibleEnd; time += step) {
        const int x = qRound(timeToX(time));
        painter.setPen(QColor("#AAB1BC"));
        painter.drawText(x + 4, 18, QString("%1s").arg(time / 1000));
    }
    const bool editing = mode == MoveClip || mode == TrimStart || mode == TrimEnd;
    auto drawClip = [&](const Clip &clip, int track, bool selected, qreal opacity, bool ghost) {
        const int y = rulerH + track * rowH;
        const QRect box(qRound(timeToX(clip.start)), y + 5,
                        qMax(8, qRound(clip.duration / 1000.0 * scale)), rowH - 10);
        painter.save(); painter.setOpacity(opacity);
        painter.setPen(QPen(ghost && !dragValid ? QColor("#FF5D67") :
                           (selected ? QColor(Qt::white) : clip.color.lighter(140)),
                           1, ghost ? Qt::DashLine : Qt::SolidLine));
        painter.setBrush(clip.color); painter.drawRoundedRect(box, 4, 4);
        painter.setPen(Qt::white);
        painter.drawText(box.adjusted(6, 0, -6, 0), Qt::AlignVCenter | Qt::AlignLeft, clip.name);
        painter.fillRect(QRect(box.left(), box.top(), 4, box.height()), clip.color.lighter(160));
        painter.fillRect(QRect(box.right()-3, box.top(), 4, box.height()), clip.color.lighter(160));
        painter.restore();
    };
    for (int r = 0; r < tracks.size(); ++r) {
        const Track &track = tracks[r]; const int y = rulerH + r * rowH;
        painter.fillRect(QRect(0, y, labelW, rowH), QColor("#22262D"));
        painter.fillRect(QRect(labelW, y, width()-labelW, rowH), QColor("#191C22"));
        painter.setPen(QColor("#30343D"));
        for (qint64 time = 0; time <= visibleEnd; time += step) {
            const int x = qRound(timeToX(time)); painter.drawLine(x, y, x, y+rowH);
        }
        painter.setPen(QColor("#D9DEE7"));
        painter.drawText(QRect(6,y,46,rowH), Qt::AlignVCenter | Qt::AlignLeft,
            QFontMetrics(painter.font()).elidedText(track.name, Qt::ElideRight, 44));
        auto control = [&](int x, const QString &glyph, bool active) {
            const QRect box(x,y+10,15,22);
            painter.setPen(QPen(active ? QColor("#8AB4F8") : QColor("#59616D"), 1));
            painter.setBrush(active ? QColor("#303B4B") : QColor("#252A32"));
            painter.drawRoundedRect(box,3,3);
            painter.setPen(active ? QColor("#DCE8FF") : QColor("#858D99"));
            painter.drawText(box,Qt::AlignCenter,glyph);
        };
        control(54, track.locked ? QStringLiteral("L") : QStringLiteral("U"), track.locked);
        control(74, track.visible ? QStringLiteral("V") : QStringLiteral("H"), track.visible);
        if (track.name.startsWith("Audio",Qt::CaseInsensitive))
            control(94, track.enabled ? QStringLiteral("\u266A") : QStringLiteral("\u00D7"), track.enabled);
        painter.setPen(QColor("#30343D")); painter.drawLine(0,y+rowH-1,width(),y+rowH-1);
        for (int j = 0; j < track.clips.size(); ++j) {
            qreal opacity = !track.visible || !track.enabled ? 0.32 : 1.0;
            const bool selected = r == selectedTrack && j == selectedClip;
            if (editing && selected) opacity *= 0.35;
            drawClip(track.clips[j], r, selected, opacity, false);
        }
    }
    if (editing && dragTargetTrack >= 0 && dragTargetTrack < tracks.size())
        drawClip(dragPreview, dragTargetTrack, true, 0.72, true);
    const int x = qRound(timeToX(playhead));
    painter.setPen(QPen(QColor("#FF5D67"),2)); painter.drawLine(x,0,x,height());
    painter.setBrush(QColor("#FF5D67"));
    painter.drawPolygon(QPolygon({QPoint(x-6,0),QPoint(x+6,0),QPoint(x,9)}));
}

void TimelineWidget::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton) { QWidget::mousePressEvent(event); return; }
    if (mode != Idle) endDrag(false);
    setFocus(Qt::MouseFocusReason);
    const qreal x = event->position().x(), y = event->position().y();
    if (x >= labelW && (y < rulerH || qAbs(x-timeToX(playhead)) <= 8)) {
        mode = Scrub; playhead = qMin(duration, xToTime(x));
        emit seekRequested(playhead); emit historyChanged(false,false); update(); event->accept(); return;
    }
    const int track = trackAt(qRound(y));
    if (track >= 0 && x < labelW) {
        selectedTrack = track; selectedClip = -1;
        bool changed = false;
        if (y >= rulerH+track*rowH+10 && y <= rulerH+track*rowH+32) {
            if (x >= 54 && x < 72) { tracks[track].locked = !tracks[track].locked; changed = true; }
            else if (x >= 74 && x < 92) { tracks[track].visible = !tracks[track].visible; changed = true; }
            else if (x >= 94 && x < 112 && tracks[track].name.startsWith("Audio",Qt::CaseInsensitive)) {
                tracks[track].enabled = !tracks[track].enabled; changed = true;
            }
        }
        if (changed) recordHistory();
        notifySelection(); update(); event->accept(); return;
    }
    selectClip(track, clipAt(qRound(x),qRound(y)));
    if (selectionValid() && !tracks[selectedTrack].locked) {
        dragOriginal = dragPreview = tracks[selectedTrack].clips[selectedClip];
        const qreal left = timeToX(dragOriginal.start);
        const qreal right = timeToX(dragOriginal.start+dragOriginal.duration);
        // Narrow clips keep a centre area that can still be moved.
        const qreal edge = qMin<qreal>(8, qMax<qreal>(1, (right-left)/3));
        mode = x-left < edge ? TrimStart : (right-x < edge ? TrimEnd : MoveClip);
        origin = event->position(); dragTargetTrack = selectedTrack; dragValid = true; dragError.clear();
        emit historyChanged(false,false);
    }
    event->accept();
}

void TimelineWidget::updateDrag(const QPointF &position)
{
    if (!selectionValid() || (mode != MoveClip && mode != TrimStart && mode != TrimEnd)) return;
    dragPreview = dragOriginal;
    dragTargetTrack = mode == MoveClip ? trackAt(qRound(position.y())) : selectedTrack;
    const qreal deltaReal = (position.x()-origin.x()) * 1000 / scale;
    const qint64 delta = qRound64(qBound<qreal>(-maxTime, deltaReal, maxTime));
    if (mode == MoveClip) {
        dragPreview.start = qBound<qint64>(0, dragOriginal.start+delta, maxTime);
    } else if (mode == TrimStart) {
        qint64 lower = -dragOriginal.start;
        if (dragOriginal.sourceDuration > 0) lower = qMax(lower, -dragOriginal.sourceIn);
        const qint64 change = qBound<qint64>(lower, delta, dragOriginal.duration-1);
        dragPreview.start += change;
        dragPreview.duration -= change;
        // Retain the real in-point; do not allow trimming left before source zero.
        if (dragOriginal.sourceDuration > 0) dragPreview.sourceIn += change;
    } else {
        qint64 upper = maxTime - dragOriginal.start;
        if (dragOriginal.sourceDuration > 0)
            upper = qMin(upper, dragOriginal.sourceDuration-dragOriginal.sourceIn);
        dragPreview.duration = qBound<qint64>(1, dragOriginal.duration+delta, upper);
    }
    if (dragTargetTrack >= 0 && dragTargetTrack < tracks.size())
        dragPreview.color = tracks[dragTargetTrack].color;
    dragValid = !tracks[selectedTrack].locked &&
                validPlacement(dragPreview, dragTargetTrack, dragOriginal.id, &dragError);
    if (tracks[selectedTrack].locked) dragError = tr("The source track is locked.");
    update(); emit selectedClipChanged();
}

void TimelineWidget::mouseMoveEvent(QMouseEvent *event)
{
    if (!(event->buttons() & Qt::LeftButton)) return;
    if (mode == Scrub) {
        playhead = qMin(duration, xToTime(event->position().x()));
        emit seekRequested(playhead); update(); event->accept(); return;
    }
    updateDrag(event->position()); event->accept();
}

void TimelineWidget::resetDrag()
{
    mode = Idle; dragTargetTrack = -1; dragValid = false; dragError.clear();
}

void TimelineWidget::endDrag(bool commit)
{
    const bool editing = mode == MoveClip || mode == TrimStart || mode == TrimEnd;
    bool changed = false;
    QString rejection;
    if (editing && commit && selectionValid()) {
        QString error;
        if (tracks[selectedTrack].clips[selectedClip].id != dragOriginal.id)
            rejection = tr("The selected clip changed during the drag.");
        else if (!dragValid || !validPlacement(dragPreview, dragTargetTrack, dragOriginal.id, &error))
            rejection = !dragError.isEmpty() ? dragError : error;
        else {
            changed = selectedTrack != dragTargetTrack || dragPreview.start != dragOriginal.start ||
                      dragPreview.duration != dragOriginal.duration || dragPreview.sourceIn != dragOriginal.sourceIn;
            if (changed) {
                if (selectedTrack != dragTargetTrack) {
                    tracks[selectedTrack].clips.removeAt(selectedClip);
                    tracks[dragTargetTrack].clips.append(dragPreview);
                    selectedTrack = dragTargetTrack;
                    selectedClip = int(tracks[selectedTrack].clips.size())-1;
                } else tracks[selectedTrack].clips[selectedClip] = dragPreview;
                duration = qMax(duration, qMin(maxTime, dragPreview.start+dragPreview.duration+10000));
            }
        }
    }
    resetDrag();
    if (changed) { recordHistory(); resizeContent(); }
    else emit historyChanged(canUndo(),canRedo());
    update(); notifySelection();
    if (!rejection.isEmpty()) emit editRejected(rejection);
}

void TimelineWidget::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton) { QWidget::mouseReleaseEvent(event); return; }
    if (mode == Scrub) {
        playhead = qMin(duration, xToTime(event->position().x()));
        emit seekRequested(playhead);
    } else updateDrag(event->position());
    endDrag(true); event->accept();
}

void TimelineWidget::deleteSelectedClip()
{
    if (mode != Idle || !selectionValid()) return;
    if (tracks[selectedTrack].locked) { emit editRejected(tr("Unlock this track before deleting its clip.")); return; }
    tracks[selectedTrack].clips.removeAt(selectedClip);
    selectedClip = -1;
    recordHistory(); update(); notifySelection();
}

void TimelineWidget::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape && mode != Idle) {
        endDrag(false); event->accept(); return;
    }
    if (event->matches(QKeySequence::Undo)) { undo(); event->accept(); return; }
    if (event->matches(QKeySequence::Redo) ||
        (event->key() == Qt::Key_Y && event->modifiers() == Qt::ControlModifier)) {
        redo(); event->accept(); return;
    }
    if (event->key() == Qt::Key_Delete || event->key() == Qt::Key_Backspace) {
        if (selectionValid()) { deleteSelectedClip(); event->accept(); return; }
    }
    QWidget::keyPressEvent(event);
}

void TimelineWidget::contextMenuEvent(QContextMenuEvent *event)
{
    if (mode != Idle) endDrag(false);
    const int track = trackAt(event->pos().y());
    const int clip = clipAt(event->pos().x(),event->pos().y());
    if (track < 0) { QWidget::contextMenuEvent(event); return; }
    if (clip < 0) {
        QMenu menu(this);
        QAction *lockAction = menu.addAction(tracks[track].locked ? tr("Unlock Track") : tr("Lock Track"));
        QAction *visibleAction = menu.addAction(tracks[track].visible ? tr("Hide Track") : tr("Show Track"));
        QAction *audioAction = nullptr;
        if (tracks[track].name.startsWith("Audio",Qt::CaseInsensitive))
            audioAction = menu.addAction(tracks[track].enabled ? tr("Disable Audio Track") : tr("Enable Audio Track"));
        QAction *chosen = menu.exec(event->globalPos());
        if (!chosen) { event->accept(); return; } // Dismissal is never an edit.
        if (chosen == lockAction) tracks[track].locked = !tracks[track].locked;
        else if (chosen == visibleAction) tracks[track].visible = !tracks[track].visible;
        else if (audioAction && chosen == audioAction) tracks[track].enabled = !tracks[track].enabled;
        else { event->accept(); return; }
        recordHistory(); update(); notifySelection(); event->accept(); return;
    }
    selectClip(track,clip);
    setFocus(Qt::MouseFocusReason);
    QMenu menu(this);
    QAction *remove = menu.addAction(tr("Delete Clip"));
    remove->setShortcut(QKeySequence::Delete);
    remove->setEnabled(!tracks[track].locked);
    if (menu.exec(event->globalPos()) == remove) deleteSelectedClip();
    event->accept();
}

void TimelineWidget::hideEvent(QHideEvent *event)
{
    if (mode != Idle) endDrag(false);
    QWidget::hideEvent(event);
}

bool TimelineWidget::event(QEvent *event)
{
    if ((event->type() == QEvent::WindowDeactivate || event->type() == QEvent::UngrabMouse) && mode != Idle)
        endDrag(false);
    if ((event->type() == QEvent::Show || event->type() == QEvent::ParentChange) && !propertiesPanelQueued) {
        propertiesPanelQueued = true;
        // The context-bound callback is cancelled automatically if this widget is destroyed.
        QTimer::singleShot(0, this, [this] {
            propertiesPanelQueued = false;
            attachPropertiesPanel();
        });
    }
    return QWidget::event(event);
}
