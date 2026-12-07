#ifndef TIMELINEWIDGET_H
#define TIMELINEWIDGET_H

#include <QWidget>
#include <QElapsedTimer>
#include <QPointer>
#include <QDialog>
#include <QColor>
#include <QVector>
#include <QString>
#include <QPoint>
#include <QCursor>
#include <QHash>
#include <QSet>
#include <QRect>
#include <QStringList>
#include <QJsonObject>
#include "projectrules.h"
#include "timelinealignment.h"
#include "timelinepaintpolicy.h"
#include "timelinewaveform.h"
#include "timelineripple.h"

class QMouseEvent;
class QTimer;
class QScrollArea;
class QKeyEvent;
class QContextMenuEvent;
class QPaintEvent;
class QHideEvent;
class QDragEnterEvent;
class QDragMoveEvent;
class QDropEvent;

class TimelineWidget : public QWidget
{
    Q_OBJECT
public:
    struct ClipProperties {
        bool valid = false;
        quint64 id = 0;
        QString name, sourcePath, trackName;
        qint64 start = 0, duration = 0, end = 0;
        qint64 sourceIn = 0, sourceDuration = 0;
        bool locked = false;
    };

    explicit TimelineWidget(QWidget *parent = nullptr);
    bool canUndo() const;
    bool canRedo() const;
    void undo();
    void redo();
    void addTrack(const QString &name = QString());
    bool addTypedTrack(const QString &kind, const QString &name = QString());
    bool renameTrack(int track, const QString &name);
    bool removeTrack(int track);
    bool moveTrack(int track, int destination);
    QString trackKind(int track) const;
    void selectTrack(int track);
    bool splitSelectedClip();
    bool cutModeEnabled() const{return cutMode_;}
    void setCutMode(bool enabled);
    void toggleCutMode(){setCutMode(!cutMode_);}
    bool duplicateSelectedClip();
    bool copySelectedClip();
    bool cutSelectedClip();
    bool pasteClip();
    bool rippleDeleteSelectedClip();
    bool rippleDeleteGap(int track,qint64 position);
    bool setTrackVolume(int track, int volume);
    bool toggleTrackSolo(int track);
    bool setSelectedAudioFades(qint64 fadeIn, qint64 fadeOut);
    bool detachSelectedAudio();
    bool canUnlinkSelected() const;
    bool unlinkSelected();
    bool insertDroppedMedia(const QString &kind,const QString &path,const QString &name,qint64 length,
                            bool hasAudio,int target,qint64 start);
    struct DroppedMedia { QString kind,path,name; qint64 length=0; bool hasAudio=false; };
    bool insertDroppedMediaBatch(const QVector<DroppedMedia> &media,int target,qint64 start);
    bool addEffectClip(const QString &type,const QString &name,const QJsonObject &properties,
                       qint64 start,qint64 length,int target=-1);
    struct EffectSelection {
        bool valid=false,locked=false;
        quint64 id=0;
        QString type,name;
        QJsonObject properties;
    };
    EffectSelection selectedEffectProperties() const;
    bool setEffectClipProperties(quint64 id,const QJsonObject &properties);
    bool setClipAnimation(quint64 id,const WfsAnimation::Settings &animation);
    void showSelectedAnimationControls();
    void setWaveform(const QString &path, const WfsWaveform::Ptr &waveform);
    void clearWaveforms();
    bool snappingEnabled() const { return true; }
    void addClip(const QString &track, const QString &name, qint64 duration);
    void addImportedVideoClip(const QString &sourcePath, const QString &name, qint64 duration);
    bool addMediaClip(const QString &track, const QString &sourcePath,
                      const QString &name, qint64 duration);
    void setPlayhead(qint64 position,bool timelineRunning=false);
    void bindScrollArea(QScrollArea *area);
    void fitTimeline();
    void setFollowPlayhead(bool enabled);
    void endPlaybackFollow();
    qint64 playheadPosition() const { return playhead; }
    void setTimelineDuration(qint64 duration);
    void zoomBy(qreal factor);
    void setPaintProfilingEnabled(bool enabled);

    // OPT-4.1: GUI-thread, read-only logical counts. Never copy or serialize
    // the project, detach implicitly shared history, or scan waveform samples.
    QJsonObject resourceSnapshot() const {
        qint64 clips=0,keyframes=0,storedKeyframes=0,clipEndMs=0,historyClipRefs=0,waveformBytes=0,waveformBins=0;
        for(const auto &track:tracks){
            clips+=track.clips.size();
            for(const auto &clip:track.clips){
                clipEndMs=qMax(clipEndMs,clip.start+clip.duration);
                for(const auto &curve:clip.animation.curves){
                    storedKeyframes+=qint64(curve.second.size());
                    keyframes+=qint64(WfsAnimation::visibleKeyCount(clip.animation,curve.second,clip.duration));
                }
            }
        }
        for(const auto &state:history)
            for(const auto &track:state.tracks)historyClipRefs+=track.clips.size();
        for(auto it=waveforms.cbegin();it!=waveforms.cend();++it){
            if(it.value()){waveformBytes+=qint64(it.value()->payloadBytes());waveformBins+=qint64(it.value()->bins());}
        }
        return {{"tracks",qint64(tracks.size())},{"clips",clips},{"keyframes",keyframes},{"storedKeyframes",storedKeyframes},
            {"durationMs",duration},{"clipEndMs",clipEndMs},{"playheadMs",playhead},
            {"historyStates",qint64(history.size())},{"historyIndex",historyIndex},
            {"historyClipRefs",historyClipRefs},{"waveformSources",qint64(waveforms.size())},
            {"waveformPayloadBytes",waveformBytes},{"waveformBaseBins",waveformBins},{"waveformBinMs",qint64(WfsWaveform::BinMs)},{"zoomPxPerSec",double(scale)},
            {"gesture",mode!=Idle},
            {"paint",QJsonObject{
                {"enabled",paintProfiling_},{"events",paintProfile_.events},
                {"indexRebuilds",paintProfile_.indexRebuilds},
                {"indexBuildNs",paintProfile_.indexBuildNs},
                {"clipUniverse",paintProfile_.clipUniverse},
                {"clipCandidates",paintProfile_.clipCandidates},
                {"clipsDrawn",paintProfile_.clipsDrawn},
                {"waveformColumns",paintProfile_.waveformColumns},
                {"waveformNodes",paintProfile_.waveformNodes},{"waveformLines",paintProfile_.waveformLines},
                {"waveformBatches",paintProfile_.waveformBatches},{"waveformNs",paintProfile_.waveformNs},
                {"rulerTicks",paintProfile_.rulerTicks},
                {"totalPaintNs",paintProfile_.totalPaintNs},
                {"maxPaintNs",paintProfile_.maxPaintNs}}}};
    }

    WfsProject::Timeline projectTimeline() const;
    bool restoreProjectTimeline(const WfsProject::Timeline &state, QString *error = nullptr);
    bool hasActiveGesture() const;

    ClipProperties selectedClipProperties() const;
    ClipProperties clipProperties(int track, int clip) const;
    int trackCount() const;
    int clipCount(int track) const;
    void selectClip(int track, int clip);
    bool validateSelectedClipTiming(qint64 start, qint64 duration, QString *error = nullptr) const;
    bool setSelectedClipTiming(qint64 start, qint64 duration, QString *error = nullptr);

signals:
    void cutModeChanged(bool enabled);
    void seekRequested(qint64 position);
    void scrubRequested(qint64 position);
    void mediaDropRequested(const QStringList &paths,int track,qint64 start);
    void effectClipAdded(qint64 start);
    void historyChanged(bool canUndo, bool canRedo);
    void selectedClipChanged();
    void editRejected(const QString &reason);
    void editEffectRequested(quint64 id,const QString &type,const QString &name,const QJsonObject &properties);

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void keyPressEvent(QKeyEvent *) override;
    void contextMenuEvent(QContextMenuEvent *) override;
    void hideEvent(QHideEvent *) override;
    void leaveEvent(QEvent *) override;
    void dragEnterEvent(QDragEnterEvent *) override;
    void dragMoveEvent(QDragMoveEvent *) override;
    void dropEvent(QDropEvent *) override;
    void mouseDoubleClickEvent(QMouseEvent *) override;
    bool event(QEvent *) override;
    bool eventFilter(QObject *,QEvent *) override;

private:
    struct Clip {
        quint64 id = 0;
        QString name, sourcePath;
        qint64 start = 0, duration = 10000;
        qint64 sourceIn = 0, sourceDuration = 0;
        QColor color;
        qint64 fadeIn=0, fadeOut=0;
        bool audioDetached=false;
        QString effectType;
        QJsonObject effectProperties;
        WfsAnimation::Settings animation;
        quint64 linkedId=0;
    };
    struct Track {
        QString name, kind;
        QColor color;
        QVector<Clip> clips;
        bool locked = false, visible = true, enabled = true;
        int volume=100;
        bool solo=false;
    };
    struct State {
        QVector<Track> tracks;
        qint64 duration = 60000;
        quint64 selectedId = 0;
    };
    enum DragMode { Idle, MoveClip, TrimStart, TrimEnd, Scrub, Marquee };

    int trackAt(int y) const;
    int clipAt(int x, int y) const;
    qreal timeToX(qint64 time) const;
    qint64 xToTime(qreal x) const;
    void resizeContent();
    void invalidatePaintIndexes();
    void ensurePaintIndexes();
    QScrollArea *scrollArea() const;
    qint64 fitEnd() const;
    qreal fitScale() const;
    void applyZoom(qreal nextScale,bool alignStart);
    void suspendFollow(const char *reason);
    void suspendFollowForManualScroll();
    void clearFollowHold();
    void followPlayhead();
    void closeAnimationPanel();
    void syncAnimationPanel();
    void syncAnimationPanelTime();
    int appendTrack(const QString &name, const QString &kind = QString());
    int findTrack(const QString &name) const;
    bool trackNameAvailable(const QString &name, int except = -1) const;
    bool rejectEdit(const QString &reason);
    void commitEdit();
    bool canAllocateClip() const;
    bool insertClipCopy(int track, Clip clip);
    bool insertLinkedCopies(int target,Clip primary,Clip partner,const QString &kind,int preferred=-1);
    void snapDrag();
    QSet<quint64> selectionIds() const;
    void setSelectionIds(QSet<quint64> ids,quint64 preferred=0);
    void updateMarquee(const QPointF &position);
    void updateGroupDrag(const QPointF &position,Qt::KeyboardModifiers modifiers);
    bool groupPlacement(qint64 delta,int shift,QString *error) const;
    void finishGroupDrag(bool commit);
    bool insertDroppedMediaOne(const DroppedMedia &media,int target,qint64 start,QString &error);
    void updateAlignmentGuides();
    bool insertMedia(int track, const QString &path, const QString &name, qint64 duration,
                     bool sourceKnown);
    bool selectionValid() const;
    quint64 selectionId() const;
    bool selectId(quint64 id);
    ClipProperties propertiesFor(const Clip &clip, int track) const;
    bool validPlacement(const Clip &clip, int track, quint64 excludeId, QString *error) const;
    bool locateClip(quint64 id,int &track,int &index) const;
    bool linkedPlacement(const Clip &clip,int track,QString *error) const;
    void applyLinkedTiming(const Clip &clip);
    bool hasRoomFor(int count) const;
    bool splitClipAt(int track,int clip,qint64 at);
    WfsRipple::Track rippleTrack(int track) const;
    void selectGapAt(int track,qint64 at);
    bool applyRipple(int track,quint64 removeId,qint64 at);
    DragMode trimModeFor(const Clip &clip,qreal x) const;
    void setCutGuide(int x);
    void clearPointerFeedback();
    qint64 cutTimeAt(qreal x,Qt::KeyboardModifiers modifiers) const;
    void updatePointerFeedback(const QPointF &position,Qt::KeyboardModifiers modifiers=Qt::NoModifier);
    void trimScrollTick();
    void updateDrag(const QPointF &position, Qt::KeyboardModifiers modifiers);
    void endDrag(bool commit);
    void resetDrag();
    void deleteSelectedClip();
    bool deleteGroup(bool ripple);
    void recordHistory();
    void restoreHistoryState();
    bool modelMatches(const State &state) const;
    void notifySelection();

    QVector<Track> tracks;
    // View-only, derived geometry: no Clip copies, waveform or history payload.
    std::vector<WfsTimelinePaint::ClipIndex> paintIndexes_;
    qreal paintIndexScale_=0;
    struct PaintProfile {
        qint64 events=0,indexRebuilds=0,indexBuildNs=0;
        qint64 clipUniverse=0,clipCandidates=0,clipsDrawn=0,waveformColumns=0,rulerTicks=0;
        qint64 totalPaintNs=0,maxPaintNs=0;
        qint64 waveformNodes=0,waveformLines=0,waveformBatches=0,waveformNs=0;
    } paintProfile_;
    bool paintProfiling_=false;
    QVector<State> history;
    int historyIndex = -1;
    quint64 nextClipId = 1;
    qint64 duration = 60000, playhead = 0;
    qreal scale = 48;
    enum class FollowHold { None, ManualScroll, TimelineInteraction };
    bool followEnabled_=false,followRunning_=false;
    FollowHold followHold_=FollowHold::None;
    QElapsedTimer followManualIdle_;
    QPointer<QDialog> animationPanel_;
    int labelW = 116, rulerH = 28, rowH = 42;
    int selectedTrack = -1, selectedClip = -1, dragTargetTrack = -1;
    DragMode mode = Idle;
    std::optional<WfsRipple::Gap> selectedGap_;
    bool cutMode_=false;
    int cutGuideX_=-1;
    QCursor trimCursor_;
    QPointF origin;
    // Transient selection; saved project schema retains one primary ID.
    QSet<quint64> groupIds_,marqueePrevious_;
    quint64 marqueePrimary_=0;
    int marqueeTrack_=-1;
    std::optional<WfsRipple::Gap> marqueeGap_;
    bool marqueeAdd_=false,marqueeMoved_=false,groupDragged_=false;
    QRect marqueeRect_;
    qint64 groupDelta_=0;
    int groupShift_=0;
    QTimer *trimScrollTimer_=nullptr;
    QPoint trimGlobal_;
    Qt::KeyboardModifiers trimModifiers_=Qt::NoModifier;
    qint64 trimViewEnd_=0;
    Clip dragOriginal, dragPreview;
    bool dragValid = false;
    QString dragError;
    QHash<QString,WfsWaveform::Ptr> waveforms;
    qint64 snapGuide = -1;
    std::vector<WfsAlignment::Guide> alignmentGuides;
    Clip clipboardClip,clipboardPartner;
    QString clipboardKind;
    bool clipboardValid = false;
};
#endif
