#include "timelinewidget.h"
#include "timelineviewpolicy.h"
#include <QDebug>
#include "timelinealignment.h"
#include "timelinecliprules.h"
#include "effectprojectstate.h"
#include "animationeditor.h"
#include <QJsonDocument>
#include <QJsonArray>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QMimeData>

#include <QAction>
#include <QApplication>
#include <QBoxLayout>
#include <QScrollArea>
#include <QScrollBar>
#include <QTimer>
#include <QContextMenuEvent>
#include <QEvent>
#include <QFontMetrics>
#include <QHideEvent>
#include <QKeyEvent>
#include <QKeySequence>
#include <QInputDialog>
#include <QLineEdit>
#include <QMessageBox>
#include <limits>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPixmap>
#include <QPaintEvent>
#include <QPolygon>
#include <QRegion>
#include <QSizePolicy>
#include <QtMath>
#include <vector>
#include <array>

namespace {
constexpr qint64 maxTime = TimelineClipRules::MaxTimeMs;
constexpr qint64 followManualIdleMs = 2000;
void setError(QString *out, const QString &text) { if (out) *out = text; }
QCursor makeTrimCursor()
{
    QPixmap pixmap(32,32);pixmap.fill(Qt::transparent);
    {
        QPainter p(&pixmap);p.setRenderHint(QPainter::Antialiasing,true);
        const auto draw=[&]{
            p.drawLine(3,16,11,16);p.drawLine(3,16,8,11);p.drawLine(3,16,8,21);
            p.drawLine(21,16,29,16);p.drawLine(29,16,24,11);p.drawLine(29,16,24,21);
            p.drawLine(14,7,14,25);p.drawLine(18,7,18,25);
        };
        p.setPen(QPen(Qt::black,3,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));draw();
        p.setPen(QPen(Qt::white,1.5,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));draw();
    }
    return QCursor(pixmap,16,16);
}
}

TimelineWidget::TimelineWidget(QWidget *parent) : QWidget(parent)
{
    setMouseTracking(true);
    trimScrollTimer_=new QTimer(this);
    trimScrollTimer_->setInterval(30);
    connect(trimScrollTimer_,&QTimer::timeout,this,&TimelineWidget::trimScrollTick);
    trimCursor_=makeTrimCursor();
    setAcceptDrops(true);
    setFocusPolicy(Qt::StrongFocus);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Minimum);
    appendTrack(QStringLiteral("Video 1"));
    appendTrack(QStringLiteral("Audio 1"));
    appendTrack(QStringLiteral("Spectrum 1"));
    appendTrack(QStringLiteral("Overlay 1"));
    recordHistory();
    resizeContent();
    connect(this,&TimelineWidget::selectedClipChanged,this,&TimelineWidget::syncAnimationPanel);
    connect(this,&TimelineWidget::historyChanged,this,[this]{syncAnimationPanelTime();});
}

void TimelineWidget::closeAnimationPanel()
{
    auto *panel=static_cast<WfsAnimationUi::Panel *>(animationPanel_.data());
    animationPanel_.clear();
    if(panel)panel->retire();
}

void TimelineWidget::syncAnimationPanel()
{
    auto *panel=static_cast<WfsAnimationUi::Panel *>(animationPanel_.data());
    if(!panel||!panel->live())return;
    if(!groupIds_.isEmpty()||!selectionValid()||selectionId()!=panel->clipId()){
        closeAnimationPanel();return;
    }
    const auto &track=std::as_const(tracks)[selectedTrack];
    const auto &clip=track.clips[selectedClip];
    const auto type=clip.effectType.isEmpty()?QStringLiteral("Video"):clip.effectType;
    if(track.locked||type!=panel->type()||(clip.effectType.isEmpty()&&(track.kind!="Video"||clip.sourcePath.isEmpty()))){
        closeAnimationPanel();return;
    }
    panel->setInteractionBlocked(mode!=Idle);
    panel->syncModel(clip.name,clip.effectProperties,clip.start,clip.duration,clip.animation,playhead,followRunning_);
}

void TimelineWidget::syncAnimationPanelTime()
{
    auto *panel=static_cast<WfsAnimationUi::Panel *>(animationPanel_.data());
    if(panel&&panel->live()){
        panel->setInteractionBlocked(mode!=Idle);
        panel->syncTime(playhead,followRunning_);
    }
}

void TimelineWidget::showSelectedAnimationControls()
{
    if(!groupIds_.isEmpty()||!selectionValid()||mode!=Idle)return;
    const auto &track=std::as_const(tracks)[selectedTrack];
    const auto &clip=track.clips[selectedClip];
    if(track.locked||(clip.effectType.isEmpty()&&(track.kind!="Video"||clip.sourcePath.isEmpty())))return;
    const auto id=clip.id;
    auto *current=static_cast<WfsAnimationUi::Panel *>(animationPanel_.data());
    if(current&&current->live()&&current->clipId()==id){
        syncAnimationPanel();
        if(animationPanel_==current&&current->live()){current->show();current->raise();current->activateWindow();return;}
    }
    closeAnimationPanel();
    const auto canUse=[this,id]{
        auto *panel=static_cast<WfsAnimationUi::Panel *>(animationPanel_.data());
        return panel&&panel->live()&&panel->clipId()==id&&mode==Idle&&groupIds_.isEmpty()&&selectionValid()&&
            selectionId()==id&&!std::as_const(tracks)[selectedTrack].locked&&isEnabled()&&
            !QApplication::activeModalWidget();
    };
    auto *panel=new WfsAnimationUi::Panel(this,id,clip.name,
        clip.effectType.isEmpty()?QStringLiteral("Video"):clip.effectType,
        clip.effectProperties,clip.start,clip.duration,clip.animation,
        [this,id,canUse](const WfsAnimation::Settings &s){
            return canUse()&&!followRunning_&&setClipAnimation(id,s);
        },
        [this,canUse](qint64 absolute,bool coalesced)->qint64{
            if(!canUse())return -1;
            // Only user navigation emits a seek, never passive panel refresh.
            setPlayhead(absolute,false);
            if(coalesced)emit scrubRequested(playhead);else emit seekRequested(playhead);
            return playhead;
        });
    animationPanel_=panel;
    panel->syncTime(playhead,followRunning_,true);panel->show();
}

int TimelineWidget::appendTrack(const QString &name, const QString &kind)
{
    static const QColor colors[] = {QColor("#345B78"), QColor("#386B55"),
        QColor("#59478A"), QColor("#805A35"), QColor("#476D78")};
    Track track;
    track.name = name.isEmpty() ? QString("Track %1").arg(tracks.size() + 1) : name;
    track.kind = kind.isEmpty() ? QString::fromStdString(WfsProject::inferTrackKind(track.name.toUtf8().toStdString())) : kind;
    const int colorIndex = track.kind=="Video" ? 0 : track.kind=="Audio" ? 1 : track.kind=="Spectrum" ? 2 : 3;
    track.color = colors[colorIndex];
    tracks.append(track);
    return int(tracks.size()) - 1;
}

bool TimelineWidget::rejectEdit(const QString &reason)
{
    emit editRejected(reason); return false;
}

void TimelineWidget::commitEdit()
{
    recordHistory(); resizeContent(); update(); notifySelection();
}

bool TimelineWidget::trackNameAvailable(const QString &name, int except) const
{
    if (!WfsProject::validText(name.toUtf8().toStdString()) || name.trimmed().isEmpty()) return false;
    for (int i=0; i<tracks.size(); ++i)
        if (i!=except && tracks[i].name.compare(name,Qt::CaseInsensitive)==0) return false;
    return true;
}

int TimelineWidget::findTrack(const QString &name) const
{
    if (name.isEmpty()) return -1;
    // The four reserved kind names are requests for a typed track, even
    // when another track has been renamed to one of those names.
    const bool kindRequest=name.compare("Video",Qt::CaseInsensitive)==0 ||
        name.compare("Audio",Qt::CaseInsensitive)==0 ||
        name.compare("Spectrum",Qt::CaseInsensitive)==0 ||
        name.compare("Overlay",Qt::CaseInsensitive)==0;
    if (kindRequest) {
        for (int i=0; i<tracks.size(); ++i)
            if (tracks[i].kind.compare(name,Qt::CaseInsensitive)==0) return i;
        return -1;
    }
    for (int i=0; i<tracks.size(); ++i)
        if (tracks[i].name.compare(name,Qt::CaseInsensitive)==0) return i;
    return -1;
}

QString TimelineWidget::trackKind(int track) const
{
    return track>=0 && track<tracks.size()?tracks[track].kind:QString();
}

void TimelineWidget::selectTrack(int track)
{
    if (mode!=Idle) endDrag(false);
    selectedGap_.reset();groupIds_.clear();
    selectedTrack=track>=0 && track<tracks.size()?track:-1;
    selectedClip=-1; update(); notifySelection();
}

void TimelineWidget::addTrack(const QString &name)
{
    addTypedTrack(QString::fromStdString(WfsProject::inferTrackKind(name.toUtf8().toStdString())),name);
}

bool TimelineWidget::addTypedTrack(const QString &kind, const QString &name)
{
    if (mode!=Idle) return rejectEdit(tr("Finish the mouse gesture first."));
    if (!WfsProject::validTrackKind(kind.toStdString())) return rejectEdit(tr("Invalid track type."));
    if (std::size_t(tracks.size())>=WfsProject::MaxTracks) return rejectEdit(tr("Track limit reached."));
    QString label=name.trimmed();
    if (label.isEmpty()) {
        int n=1;
        do { label=QString("%1 %2").arg(kind).arg(n++); } while (!trackNameAvailable(label));
    }
    if (!trackNameAvailable(label)) return rejectEdit(tr("Track name must be valid and unique."));
    selectedTrack=appendTrack(label,kind); selectedClip=-1;
    commitEdit(); return true;
}

bool TimelineWidget::renameTrack(int track, const QString &name)
{
    if (mode!=Idle || track<0 || track>=tracks.size()) return rejectEdit(tr("Select a track first."));
    if (tracks[track].locked) return rejectEdit(tr("Unlock the track before renaming."));
    const QString label=name.trimmed();
    if (!trackNameAvailable(label,track)) return rejectEdit(tr("Track name must be valid and unique."));
    if (tracks[track].name==label) return true;
    tracks[track].name=label; commitEdit(); return true;
}

bool TimelineWidget::removeTrack(int track)
{
    if (mode!=Idle || track<0 || track>=tracks.size()) return rejectEdit(tr("Select a track first."));
    if (tracks[track].locked) return rejectEdit(tr("Unlock the track before deleting."));
    if (tracks.size()<=1) return rejectEdit(tr("Keep at least one track."));
    for(const auto &clip:tracks[track].clips)if(clip.linkedId)return rejectEdit(tr("Unlink the clips before deleting this track."));
    const quint64 id=selectionId();
    const int previousTrack=selectedTrack;
    tracks.removeAt(track);
    if (!selectId(id)) {
        if (previousTrack>=0) selectedTrack=qMin(previousTrack-(previousTrack>track?1:0),int(tracks.size())-1);
    }
    commitEdit(); return true;
}

bool TimelineWidget::moveTrack(int track, int destination)
{
    if (mode!=Idle || track<0 || track>=tracks.size() || destination<0 || destination>=tracks.size())
        return rejectEdit(tr("Invalid track position."));
    if (track==destination) return true;
    // Do not move a locked track, or displace any locked track in the traversed range.
    for (int i=qMin(track,destination);i<=qMax(track,destination);++i)
        if (tracks[i].locked) return rejectEdit(tr("Unlock the affected tracks before reordering."));
    const quint64 id=selectionId();
    const int previousTrack=selectedTrack;
    tracks.move(track,destination);
    if (!selectId(id)) {
        selectedTrack=previousTrack;
        if (previousTrack==track) selectedTrack=destination;
        else if (track<previousTrack && previousTrack<=destination) --selectedTrack;
        else if (destination<=previousTrack && previousTrack<track) ++selectedTrack;
    }
    commitEdit(); return true;
}

bool TimelineWidget::canAllocateClip() const
{
    if (nextClipId==0 || nextClipId>quint64((std::numeric_limits<qint64>::max)())) return false;
    std::size_t count=0;
    for (const auto &track : tracks) count+=std::size_t(track.clips.size());
    return count<WfsProject::MaxClips;
}

bool TimelineWidget::hasRoomFor(int count) const
{
    std::size_t used=0;
    for(const auto &t:tracks)used+=std::size_t(t.clips.size());
    return count>0 && used+std::size_t(count)<=WfsProject::MaxClips && nextClipId>0 &&
        nextClipId<=quint64((std::numeric_limits<qint64>::max)())-quint64(count-1);
}
bool TimelineWidget::locateClip(quint64 id,int &track,int &index) const
{
    if(id)for(int t=0;t<tracks.size();++t)for(int i=0;i<tracks[t].clips.size();++i)
        if(tracks[t].clips[i].id==id){track=t;index=i;return true;}
    return false;
}
bool TimelineWidget::linkedPlacement(const Clip &clip,int track,QString *error) const
{
    if(!clip.linkedId)return true;
    int pt=-1,pc=-1,st=-1,sc=-1;
    if(!locateClip(clip.linkedId,pt,pc) || !locateClip(clip.id,st,sc) ||
        track<0 || track>=tracks.size() || tracks[track].kind!=tracks[st].kind ||
        tracks[st].locked || tracks[pt].locked){
        setError(error,tr("Linked clips require unlocked matching tracks. Unlink to edit separately."));return false;
    }
    Clip partner=tracks[pt].clips[pc];
    if(partner.duration!=clip.duration||partner.sourceIn!=clip.sourceIn){
        if(!WfsAnimation::reframe(partner.animation,partner.duration,mode==TrimStart?clip.start-partner.start:0)){
            setError(error,tr("Keyframe time limit reached."));return false;
        }
    }
    partner.start=clip.start;partner.duration=clip.duration;partner.sourceIn=clip.sourceIn;
    return validPlacement(partner,pt,partner.id,error);
}
void TimelineWidget::applyLinkedTiming(const Clip &clip)
{
    int t=-1,i=-1;
    if(locateClip(clip.linkedId,t,i)){
        auto &p=tracks[t].clips[i];
        if(p.duration!=clip.duration||p.sourceIn!=clip.sourceIn){
            // linkedPlacement already validated this exact operation.
            const bool ok=WfsAnimation::reframe(p.animation,p.duration,mode==TrimStart?clip.start-p.start:0);
            Q_ASSERT(ok);if(!ok)return;
        }
        p.start=clip.start;p.duration=clip.duration;p.sourceIn=clip.sourceIn;
    }
}
bool TimelineWidget::canUnlinkSelected() const
{
    if(mode!=Idle || !groupIds_.isEmpty() || !selectionValid() || tracks[selectedTrack].locked)return false;
    int t=-1,i=-1;
    return locateClip(tracks[selectedTrack].clips[selectedClip].linkedId,t,i) && !tracks[t].locked;
}
bool TimelineWidget::unlinkSelected()
{
    if(!canUnlinkSelected())return rejectEdit(tr("Select a linked clip and unlock both tracks."));
    auto &clip=tracks[selectedTrack].clips[selectedClip];int t=-1,i=-1;
    locateClip(clip.linkedId,t,i);
    tracks[t].clips[i].linkedId=0;clip.linkedId=0;
    commitEdit();return true;
}
bool TimelineWidget::insertDroppedMedia(const QString &kind,const QString &path,const QString &name,qint64 length,
                                        bool hasAudio,int target,qint64 start)
{
    return insertDroppedMediaBatch({DroppedMedia{kind,path,name,length,hasAudio}},target,start);
}

bool TimelineWidget::insertDroppedMediaBatch(const QVector<DroppedMedia> &media,int target,qint64 start)
{
    if(mode!=Idle || media.isEmpty() || std::size_t(media.size())>WfsProject::MaxMedia ||
       target<0 || target>=tracks.size() || tracks[target].locked ||
       (tracks[target].kind!="Video" && tracks[target].kind!="Audio"))
        return rejectEdit(tr("Drop media onto a compatible unlocked track."));
    const QString targetKind=tracks[target].kind;
    bool matches=false;
    int needed=0;
    qint64 end=start;
    for(const auto &m:media){
        if((m.kind!="Video" && m.kind!="Audio") || m.path.isEmpty() ||
           !WfsProject::validText(m.path.toUtf8().toStdString()) ||
           !WfsProject::validText(m.name.toUtf8().toStdString()) ||
           TimelineClipRules::validate({end,m.length,0,m.length})!=TimelineClipRules::Error::None ||
           m.length>maxTime)
            return rejectEdit(tr("Invalid media metadata or insufficient Timeline duration. No clips were added."));
        matches|=m.kind==targetKind;
        needed+=m.kind=="Video"&&m.hasAudio?2:1;
        end+=m.length;
    }
    if(!matches || !hasRoomFor(needed))
        return rejectEdit(tr("Choose a matching track with room for the selected media."));
    // No signals/history while staging: roll back all clips, tracks and IDs
    // on any conflict. The entire successful drop is one Undo step.
    const auto beforeTracks=tracks;
    const auto beforeDuration=duration;
    const auto beforeNextId=nextClipId;
    const int beforeTrack=selectedTrack,beforeClip=selectedClip;
    QString error;
    QSet<quint64> inserted;
    qint64 at=start;
    for(const auto &m:media){
        int destination=target;
        if(m.kind!=targetKind){
            destination=-1;
            Clip candidate;candidate.start=at;candidate.duration=m.length;candidate.sourceDuration=m.length;
            for(int i=0;i<tracks.size();++i)
                if(tracks[i].kind==m.kind && validPlacement(candidate,i,0,nullptr)){destination=i;break;}
            if(destination<0 && std::size_t(tracks.size())<WfsProject::MaxTracks){
                QString label;int n=1;do{label=QString("%1 %2").arg(m.kind).arg(n++);}while(!trackNameAvailable(label));
                destination=appendTrack(label,m.kind);
            }
        }
        if(!insertDroppedMediaOne(m,destination,at,error)){
            tracks=beforeTracks;duration=beforeDuration;nextClipId=beforeNextId;
            selectedTrack=beforeTrack;selectedClip=beforeClip;
            return rejectEdit(error+tr(" No clips were added."));
        }
        const auto &c=std::as_const(tracks)[selectedTrack].clips[selectedClip];
        inserted.insert(c.id);if(c.linkedId)inserted.insert(c.linkedId);
        at+=m.length;
    }
    const auto primary=selectionId();
    recordHistory();setSelectionIds(inserted,primary);
    resizeContent();update();notifySelection();
    return true;
}

bool TimelineWidget::insertDroppedMediaOne(const DroppedMedia &media,int target,qint64 start,QString &error)
{
    const bool pair=media.kind=="Video" && media.hasAudio;
    if(target<0 || target>=tracks.size() || tracks[target].kind!=media.kind){
        error=tr("No compatible track is available.");return false;
    }
    Clip c;c.name=media.name;c.sourcePath=media.path;c.start=start;c.duration=media.length;c.sourceDuration=media.length;
    if(!validPlacement(c,target,0,&error))return false;
    int audioTrack=-1;
    Clip audio=c;
    if(pair){
        audio.name+=tr(" (Audio)");
        if(!WfsProject::validText(audio.name.toUtf8().toStdString())){
            error=tr("The linked Audio name is too long.");return false;
        }
        for(int i=0;i<tracks.size();++i)if(tracks[i].kind=="Audio" && validPlacement(audio,i,0,nullptr)){
            audioTrack=i;break;
        }
        if(audioTrack<0){
            if(std::size_t(tracks.size())>=WfsProject::MaxTracks){error=tr("No available Audio track.");return false;}
            QString label;int n=1;do{label=QString("Audio %1").arg(n++);}while(!trackNameAvailable(label));
            audioTrack=appendTrack(label,"Audio");
        }
        c.audioDetached=true;
    }
    c.id=nextClipId++;c.color=tracks[target].color;
    if(pair){
        audio.id=nextClipId++;audio.color=tracks[audioTrack].color;
        c.linkedId=audio.id;audio.linkedId=c.id;
        tracks[audioTrack].clips.append(audio);
    }
    tracks[target].clips.append(c);selectedTrack=target;selectedClip=int(tracks[target].clips.size())-1;
    duration=qMax(duration,qMin(maxTime,start+media.length+10000));
    return true;
}

bool TimelineWidget::insertLinkedCopies(int target,Clip primary,Clip partner,const QString &kind,int preferred)
{
    if(!hasRoomFor(2) || target<0 || target>=tracks.size() || tracks[target].kind!=kind ||
        (kind!="Video" && kind!="Audio"))return rejectEdit(tr("Choose a matching track with room for the linked pair."));
    QString error;
    if(!validPlacement(primary,target,0,&error))return rejectEdit(error);
    const QString other=kind=="Video"?QStringLiteral("Audio"):QStringLiteral("Video");
    partner.start=primary.start;partner.duration=primary.duration;partner.sourceIn=primary.sourceIn;
    int destination=-1;
    if(preferred>=0 && preferred<tracks.size() && tracks[preferred].kind==other &&
        validPlacement(partner,preferred,0,nullptr))destination=preferred;
    if(destination<0)for(int i=0;i<tracks.size();++i)
        if(tracks[i].kind==other && validPlacement(partner,i,0,nullptr)){destination=i;break;}
    if(destination<0){
        if(std::size_t(tracks.size())>=WfsProject::MaxTracks)return rejectEdit(tr("No space for linked partner."));
        QString label;int n=1;do{label=QString("%1 %2").arg(other).arg(n++);}while(!trackNameAvailable(label));
        destination=appendTrack(label,other);
    }
    primary.id=nextClipId++;partner.id=nextClipId++;
    primary.linkedId=partner.id;partner.linkedId=primary.id;
    primary.color=tracks[target].color;partner.color=tracks[destination].color;
    tracks[target].clips.append(primary);tracks[destination].clips.append(partner);
    selectedTrack=target;selectedClip=int(tracks[target].clips.size())-1;
    duration=qMax(duration,qMin(maxTime,primary.start+primary.duration+10000));
    commitEdit();return true;
}

bool TimelineWidget::insertClipCopy(int track, Clip clip)
{
    if (!canAllocateClip()) return rejectEdit(tr("Clip limit reached."));
    clip.linkedId=0;
    QString error;
    if (!validPlacement(clip,track,0,&error)) return rejectEdit(error);
    clip.id=nextClipId++; clip.color=tracks[track].color;
    tracks[track].clips.append(clip);
    selectedTrack=track; selectedClip=int(tracks[track].clips.size())-1;
    duration=qMax(duration,qMin(maxTime,clip.start+clip.duration+10000));
    commitEdit(); return true;
}

bool TimelineWidget::splitSelectedClip()
{
    if(!groupIds_.isEmpty())return rejectEdit(tr("Select one clip for this command. Multiple selection supports group movement."));
    if (mode!=Idle || !selectionValid()) return rejectEdit(tr("Select a clip and position the Playhead inside it."));
    return splitClipAt(selectedTrack,selectedClip,playhead);
}

bool TimelineWidget::splitClipAt(int track,int clip,qint64 at)
{
    if(mode!=Idle || track<0 || track>=tracks.size() || clip<0 || clip>=tracks[track].clips.size())return false;
    if(tracks[track].locked)return rejectEdit(tr("Unlock the track before splitting."));
    if(!canAllocateClip())return rejectEdit(tr("Clip limit reached."));
    const Clip original=tracks[track].clips[clip];
    TimelineClipRules::Range left,right;
    if(!TimelineClipRules::split({original.start,original.duration,original.sourceIn,original.sourceDuration},at,left,right))
        return rejectEdit(tr("The cut position must be strictly inside the clip."));
    int pt=-1,pc=-1;
    if(original.linkedId && (!hasRoomFor(2) || !locateClip(original.linkedId,pt,pc) || tracks[pt].locked))
        return rejectEdit(tr("Unlock both linked tracks before splitting."));
    Clip a=original,b=original,pa,pb;
    if(!WfsAnimation::reframe(a.animation,original.duration,0)||
       !WfsAnimation::reframe(b.animation,original.duration,left.duration))
        return rejectEdit(tr("Keyframe time limit reached."));
    if(original.linkedId){
        pa=tracks[pt].clips[pc];pb=pa;
        if(!WfsAnimation::reframe(pa.animation,pa.duration,0)||
           !WfsAnimation::reframe(pb.animation,pb.duration,left.duration))
            return rejectEdit(tr("Keyframe time limit reached."));
    }
    a.duration=left.duration;
    a.animation.fadeOut=0;b.animation.fadeIn=0;
    if(!a.animation.fadeIn)a.animation.transition=0;
    if(!b.animation.fadeOut)b.animation.transition=0;
    a.fadeOut=0;b.fadeIn=0;
    a.fadeIn=qMin(a.fadeIn,a.duration);
    b.start=right.start; b.duration=right.duration; b.sourceIn=right.sourceIn; b.id=nextClipId++;
    b.fadeOut=qMin(b.fadeOut,b.duration);
    if(original.linkedId){
        pa.duration=left.duration;pa.fadeOut=0;pa.fadeIn=qMin(pa.fadeIn,pa.duration);
        pa.animation.fadeOut=0;if(!pa.animation.fadeIn)pa.animation.transition=0;
        pb.start=right.start;pb.duration=right.duration;pb.sourceIn=right.sourceIn;pb.id=nextClipId++;
        pb.fadeIn=0;pb.fadeOut=qMin(pb.fadeOut,pb.duration);
        pb.animation.fadeIn=0;if(!pb.animation.fadeOut)pb.animation.transition=0;
        b.linkedId=pb.id;pb.linkedId=b.id;
        tracks[pt].clips[pc]=pa;tracks[pt].clips.insert(pc+1,pb);
    }
    auto &clips=tracks[track].clips;
    clips[clip]=a;clips.insert(clip+1,b);
    selectedTrack=track;selectedClip=clip+1;
    commitEdit(); return true;
}

bool TimelineWidget::duplicateSelectedClip()
{
    if(!groupIds_.isEmpty())return rejectEdit(tr("Select one clip for this command. Multiple selection supports group movement."));
    if (mode!=Idle || !selectionValid()) return rejectEdit(tr("Select a clip first."));
    if (tracks[selectedTrack].locked) return rejectEdit(tr("Unlock the track before duplicating."));
    Clip copy=tracks[selectedTrack].clips[selectedClip];
    int pt=-1,pc=-1;
    if(copy.linkedId && (!locateClip(copy.linkedId,pt,pc) || tracks[pt].locked))
        return rejectEdit(tr("Unlock both linked tracks before duplicating."));
    std::vector<TimelineClipRules::Range> occupied;
    for (const auto &c : tracks[selectedTrack].clips)
        occupied.push_back({c.start,c.duration,c.sourceIn,c.sourceDuration});
    if(pt>=0)for(const auto &c:tracks[pt].clips)occupied.push_back({c.start,c.duration,c.sourceIn,c.sourceDuration});
    TimelineClipRules::Time start=0;
    if (!TimelineClipRules::firstFreeStart(copy.start+copy.duration,copy.duration,std::move(occupied),start))
        return rejectEdit(tr("No space remains for a duplicate within the Timeline limit."));
    copy.start=start;
    if(pt>=0)return insertLinkedCopies(selectedTrack,copy,tracks[pt].clips[pc],tracks[selectedTrack].kind,pt);
    return insertClipCopy(selectedTrack,copy);
}

bool TimelineWidget::copySelectedClip()
{
    if(!groupIds_.isEmpty())return rejectEdit(tr("Select one clip for this command. Multiple selection supports group movement."));
    if (mode!=Idle || !selectionValid()) return rejectEdit(tr("Select a clip first."));
    const Clip selected=tracks[selectedTrack].clips[selectedClip];
    Clip partner;int t=-1,i=-1;
    if(selected.linkedId){
        if(!locateClip(selected.linkedId,t,i))return rejectEdit(tr("Linked partner is missing."));
        partner=tracks[t].clips[i];
    }
    clipboardClip=selected;clipboardPartner=partner;clipboardKind=tracks[selectedTrack].kind;clipboardValid=true;
    return true;
}

bool TimelineWidget::cutSelectedClip()
{
    if(!groupIds_.isEmpty())return rejectEdit(tr("Select one clip for this command. Multiple selection supports group movement."));
    if (mode!=Idle || !selectionValid()) return rejectEdit(tr("Select a clip first."));
    if (tracks[selectedTrack].locked || (tracks[selectedTrack].clips[selectedClip].linkedId && !canUnlinkSelected()))
        return rejectEdit(tr("Unlock both affected tracks before cutting."));
    if (!copySelectedClip()) return false;
    deleteSelectedClip(); return true;
}

bool TimelineWidget::pasteClip()
{
    if(!groupIds_.isEmpty())return rejectEdit(tr("Select one clip for this command. Multiple selection supports group movement."));
    if (mode!=Idle || !clipboardValid) return rejectEdit(tr("Copy or cut a clip first."));
    if (selectedTrack<0 || selectedTrack>=tracks.size()) return rejectEdit(tr("Select a destination track first."));
    Clip copy=clipboardClip; copy.start=playhead;
    if(copy.linkedId)return insertLinkedCopies(selectedTrack,copy,clipboardPartner,clipboardKind);
    return insertClipCopy(selectedTrack,copy);
}

WfsRipple::Track TimelineWidget::rippleTrack(int track) const
{
    WfsRipple::Track out;
    if(track<0||track>=tracks.size())return out;
    out.locked=tracks[track].locked;
    out.clips.reserve(std::size_t(tracks[track].clips.size()));
    for(const auto &c:tracks[track].clips)
        out.clips.push_back({c.id,c.linkedId,c.start,c.start+c.duration});
    return out;
}

void TimelineWidget::selectGapAt(int track,qint64 at)
{
    selectTrack(track);
    if(track>=0&&track<tracks.size())selectedGap_=WfsRipple::gapAt(rippleTrack(track),at);
    update();
}

bool TimelineWidget::rippleDeleteSelectedClip()
{
    if(mode!=Idle)return rejectEdit(tr("Finish the Timeline gesture first."));
    if(!groupIds_.isEmpty())return deleteGroup(true);
    if(selectionValid())return applyRipple(selectedTrack,selectionId(),0);
    if(selectedGap_)return rippleDeleteGap(selectedTrack,selectedGap_->start);
    return rejectEdit(tr("Select a clip or an empty gap between clips first."));
}

bool TimelineWidget::rippleDeleteGap(int track,qint64 position)
{
    return applyRipple(track,0,position);
}

bool TimelineWidget::applyRipple(int track,quint64 removeId,qint64 at)
{
    if(mode!=Idle)return rejectEdit(tr("Finish the Timeline gesture first."));
    if(track<0||track>=tracks.size())return rejectEdit(tr("Select a valid Timeline track."));
    std::vector<WfsRipple::Track> model;
    model.reserve(std::size_t(tracks.size()));
    for(int t=0;t<tracks.size();++t)model.push_back(rippleTrack(t));
    const auto edit=WfsRipple::plan(model,std::size_t(track),removeId,at);
    if(!edit){
        using E=WfsRipple::Error;
        switch(edit.error){
        case E::NoGap:return rejectEdit(tr("Ripple Delete needs an empty gap between two clips."));
        case E::Locked:return rejectEdit(tr("Unlock the track before ripple deleting."));
        case E::LinkedLocked:return rejectEdit(tr("Unlock affected linked tracks before ripple deleting."));
        case E::Overlap:return rejectEdit(tr("Ripple Delete would overlap another clip on a linked track. No clips were changed."));
        default:return rejectEdit(tr("Invalid clip or linked timing. No clips were changed."));
        }
    }
    std::unordered_map<WfsRipple::Id,WfsRipple::Change> changes;
    for(const auto &c:edit.changes)changes.emplace(c.id,c);
    // Validate first, stage the entire edit, then publish once. Keep the
    // source in-point, length, fades, keyframes and reciprocal IDs intact.
    auto next=tracks;
    for(auto &t:next)for(int i=int(t.clips.size())-1;i>=0;--i){
        const auto change=changes.find(t.clips[i].id);
        if(change==changes.end())continue;
        if(change->second.remove)t.clips.removeAt(i);
        else t.clips[i].start=qint64(change->second.start);
    }
    tracks.swap(next);
    selectedTrack=track;selectedClip=-1;selectedGap_.reset();
    // Preserve unrelated tracks, the project canvas and Playhead.
    commitEdit();return true;
}

bool TimelineWidget::addEffectClip(const QString &type,const QString &name,const QJsonObject &properties,
                                   qint64 start,qint64 length,int target)
{
    if(mode!=Idle || !canAllocateClip())return rejectEdit(tr("Timeline busy or clip limit reached."));
    const QString kind=QString::fromStdString(WfsProject::effectTrackKind(type.toStdString()));
    QString error;
    if(kind.isEmpty() || !WfsProject::validText(name.toUtf8().toStdString()) || !WfsEffects::validate(properties,&error) ||
        QJsonDocument(properties).toJson(QJsonDocument::Compact).size()>1024*1024 ||
        TimelineClipRules::validate({start,length,0,0})!=TimelineClipRules::Error::None)
        return rejectEdit(tr("Invalid effect properties or timing."));
    Clip clip;clip.name=name;clip.start=start;clip.duration=length;
    clip.effectType=type;clip.effectProperties=properties;
    bool created=false;
    if(target<0){
        if(selectedTrack>=0 && selectedTrack<tracks.size() && tracks[selectedTrack].kind==kind &&
            validPlacement(clip,selectedTrack,0,nullptr))target=selectedTrack;
        else for(int i=0;i<tracks.size();++i)
            if(tracks[i].kind==kind && validPlacement(clip,i,0,nullptr)){target=i;break;}
        if(target<0){
            if(std::size_t(tracks.size())>=WfsProject::MaxTracks)return rejectEdit(tr("Track limit reached."));
            QString label;int n=1;do{label=QString("%1 %2").arg(kind).arg(n++);}while(!trackNameAvailable(label));
            target=appendTrack(label,kind);created=true;
        }
    }
    if(!insertClipCopy(target,clip)){if(created)tracks.removeLast();return false;}
    emit effectClipAdded(start);
    return true;
}
TimelineWidget::EffectSelection TimelineWidget::selectedEffectProperties() const
{
    if(!groupIds_.isEmpty()||!selectionValid())return {};
    const auto &track=tracks[selectedTrack];const auto &clip=track.clips[selectedClip];
    if(clip.effectType.isEmpty())return {};
    return {true,track.locked,clip.id,clip.effectType,clip.name,clip.effectProperties};
}
bool TimelineWidget::setEffectClipProperties(quint64 id,const QJsonObject &properties)
{
    if(mode!=Idle)return rejectEdit(tr("Finish the mouse gesture first."));
    QString error;
    if(!WfsEffects::validate(properties,&error) ||
       QJsonDocument(properties).toJson(QJsonDocument::Compact).size()>1024*1024)
        return rejectEdit(tr("Invalid effect properties."));
    for(auto &track:tracks)for(auto &clip:track.clips)if(clip.id==id){
        if(track.locked || clip.effectType.isEmpty())return rejectEdit(tr("Select an unlocked Effect Clip."));
        if(clip.effectProperties==properties)return true;
        clip.effectProperties=properties;commitEdit();return true;
    }
    return rejectEdit(tr("Effect clip no longer exists."));
}
void TimelineWidget::dragEnterEvent(QDragEnterEvent *event)
{
    if(event->mimeData()->hasFormat("application/x-wfs-effect") || event->mimeData()->hasFormat("application/x-wfs-media") ||
       event->mimeData()->hasFormat("application/x-wfs-media-list")){
        suspendFollow("timeline-drop");event->acceptProposedAction();
    }
}
void TimelineWidget::dragMoveEvent(QDragMoveEvent *event)
{
    const int track=trackAt(int(event->position().y()));
    if((event->mimeData()->hasFormat("application/x-wfs-media") || event->mimeData()->hasFormat("application/x-wfs-media-list")) && track>=0 && !tracks[track].locked &&
        (tracks[track].kind=="Video" || tracks[track].kind=="Audio") && event->position().x()>=labelW){event->acceptProposedAction();return;}
    if(event->mimeData()->hasFormat("application/x-wfs-effect") && track>=0 &&
       (tracks[track].kind=="Spectrum" || tracks[track].kind=="Overlay") &&
       !tracks[track].locked && event->position().x()>=labelW)event->acceptProposedAction();
    else event->ignore();
}
void TimelineWidget::dropEvent(QDropEvent *event)
{
    if(event->mimeData()->hasFormat("application/x-wfs-media") || event->mimeData()->hasFormat("application/x-wfs-media-list")){
        const int track=trackAt(int(event->position().y()));
        if(mode!=Idle || track<0 || tracks[track].locked || event->position().x()<labelW ||
           (tracks[track].kind!="Video" && tracks[track].kind!="Audio")){event->ignore();return;}
        QStringList paths;
        if(event->mimeData()->hasFormat("application/x-wfs-media-list")){
            const auto bytes=event->mimeData()->data("application/x-wfs-media-list");
            if(bytes.size()>4*1024*1024){event->ignore();return;}
            QJsonParseError error;
            const auto doc=QJsonDocument::fromJson(bytes,&error);
            if(error.error!=QJsonParseError::NoError || !doc.isArray() ||
               std::size_t(doc.array().size())>WfsProject::MaxMedia){event->ignore();return;}
            QSet<QString> seen;
            const auto array=doc.array();
            for(const auto &value:array){
                const auto path=value.toString();
                if(!value.isString() || !WfsProject::validText(path.toUtf8().toStdString()) || seen.contains(path)){
                    event->ignore();return;
                }
                seen.insert(path);paths.append(path);
            }
        }else{
            const auto bytes=event->mimeData()->data("application/x-wfs-media");
            if(bytes.size()>131072){event->ignore();return;}
            paths.append(QString::fromUtf8(bytes));
        }
        if(paths.isEmpty() || paths.first().isEmpty()){event->ignore();return;}
        emit mediaDropRequested(paths,track,xToTime(event->position().x()));event->acceptProposedAction();
        return;
    }
    const auto bytes=event->mimeData()->data("application/x-wfs-effect");
    if(bytes.size()>1024*1024 || event->position().x()<labelW)return;
    const auto obj=QJsonDocument::fromJson(bytes).object();
    const int track=trackAt(int(event->position().y()));
    const qint64 start=xToTime(event->position().x());
    const qint64 length=qMin<qint64>(10000,maxTime-start);
    if(track>=0 && addEffectClip(obj.value("type").toString(),obj.value("name").toString(),
        obj.value("properties").toObject(),start,length,track))event->acceptProposedAction();
}
void TimelineWidget::mouseDoubleClickEvent(QMouseEvent *event)
{
    if(cutMode_ && event->button()==Qt::LeftButton){event->accept();return;}
    if(mode!=Idle)endDrag(false);
    const int track=trackAt(int(event->position().y())),clip=clipAt(int(event->position().x()),int(event->position().y()));
    if(track>=0 && clip>=0 && !tracks[track].locked && !tracks[track].clips[clip].effectType.isEmpty()){
        selectClip(track,clip);const auto c=tracks[track].clips[clip];
        emit editEffectRequested(c.id,c.effectType,c.name,c.effectProperties);event->accept();return;
    }
    QWidget::mouseDoubleClickEvent(event);
}

bool TimelineWidget::setClipAnimation(quint64 id,const WfsAnimation::Settings &animation)
{
    if(mode!=Idle)return rejectEdit(tr("Finish the mouse gesture first."));
    for(auto &track:tracks)for(auto &clip:track.clips)if(clip.id==id){
        const bool video=track.kind=="Video" && !clip.sourcePath.isEmpty();
        if(track.locked || (!video && clip.effectType.isEmpty()) || animation.curves.size()>128 ||
            animation.fadeIn<0 || animation.fadeOut<0 || animation.fadeIn>maxTime || animation.fadeOut>maxTime ||
            animation.transition<0 || animation.transition>1 ||
            !WfsEffects::validateAnimation(video?QStringLiteral("Video"):clip.effectType,animation))
            return rejectEdit(tr("Invalid animation or locked track."));
        if(clip.animation==animation)return true;
        clip.animation=animation;commitEdit();return true;
    }
    return rejectEdit(tr("Clip no longer exists."));
}
bool TimelineWidget::setTrackVolume(int track,int volume)
{
    if(mode!=Idle || track<0 || track>=tracks.size() || tracks[track].locked ||
        (tracks[track].kind!="Audio" && tracks[track].kind!="Video") || volume<0 || volume>200)
        return rejectEdit(tr("Invalid volume or locked track."));
    if(tracks[track].volume==volume)return true;
    tracks[track].volume=volume;commitEdit();return true;
}

bool TimelineWidget::toggleTrackSolo(int track)
{
    if(mode!=Idle || track<0 || track>=tracks.size() || tracks[track].kind!="Audio" || tracks[track].locked)
        return rejectEdit(tr("Select an unlocked Audio track."));
    tracks[track].solo=!tracks[track].solo;commitEdit();return true;
}

bool TimelineWidget::setSelectedAudioFades(qint64 fadeIn,qint64 fadeOut)
{
    if(!groupIds_.isEmpty())return rejectEdit(tr("Select one clip for this command. Multiple selection supports group movement."));
    if(mode!=Idle || !selectionValid() || tracks[selectedTrack].locked ||
        tracks[selectedTrack].kind!="Audio")return rejectEdit(tr("Select an unlocked Audio clip."));
    auto &c=tracks[selectedTrack].clips[selectedClip];
    if(fadeIn<0 || fadeOut<0 || fadeIn>c.duration || fadeOut>c.duration)
        return rejectEdit(tr("Fade lengths must fit inside the clip."));
    c.fadeIn=fadeIn;c.fadeOut=fadeOut;commitEdit();return true;
}

bool TimelineWidget::detachSelectedAudio()
{
    if(!groupIds_.isEmpty())return rejectEdit(tr("Select one clip for this command. Multiple selection supports group movement."));
    if(mode!=Idle || !selectionValid() || tracks[selectedTrack].kind!="Video" || tracks[selectedTrack].locked)
        return rejectEdit(tr("Select an unlocked Video clip."));
    const int sourceTrack=selectedTrack, sourceClip=selectedClip;
    Clip audio=tracks[sourceTrack].clips[sourceClip];
    if(audio.sourcePath.isEmpty() || audio.audioDetached || audio.sourceDuration<=0)
        return rejectEdit(tr("The clip has no known source or its audio is already detached."));
    if(!canAllocateClip())return rejectEdit(tr("Clip limit reached."));
    int destination=-1;
    for(int i=0;i<tracks.size();++i)
        if(tracks[i].kind=="Audio" && validPlacement(audio,i,0,nullptr)){destination=i;break;}
    if(destination<0){
        if(std::size_t(tracks.size())>=WfsProject::MaxTracks)return rejectEdit(tr("Track limit reached."));
        QString name;int n=1;do{name=QString("Audio %1").arg(n++);}while(!trackNameAvailable(name));
        destination=appendTrack(name,"Audio");
    }
    audio.id=nextClipId++;audio.name+=tr(" (Audio)");audio.color=tracks[destination].color;
    audio.audioDetached=false;audio.fadeIn=audio.fadeOut=0;audio.animation=WfsAnimation::Settings{};
    tracks[sourceTrack].clips[sourceClip].audioDetached=true;
    tracks[destination].clips.append(audio);
    selectedTrack=destination;selectedClip=int(tracks[destination].clips.size())-1;
    commitEdit();return true;
}

void TimelineWidget::setWaveform(const QString &path,const WfsWaveform::Ptr &waveform)
{
    if(waveform)waveforms.insert(path,waveform);else waveforms.remove(path);
    update();
}
void TimelineWidget::clearWaveforms()
{
    waveforms.clear();update();
}

bool TimelineWidget::insertMedia(int track, const QString &path, const QString &name,
                                qint64 length, bool sourceKnown)
{
    if (track < 0 || track >= tracks.size() || tracks[track].locked) {
        emit editRejected(tr("The destination track is locked or unavailable."));
        return false;
    }
    if (!canAllocateClip()) return rejectEdit(tr("Clip limit reached."));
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
    int target = findTrack(trackName);
    const bool created = target < 0;
    if (created) {
        if (std::size_t(tracks.size())>=WfsProject::MaxTracks) { rejectEdit(tr("Track limit reached.")); return; }
        const QString kind=QString::fromStdString(WfsProject::inferTrackKind(trackName.toUtf8().toStdString()));
        QString label=trackName.trimmed();int n=1;
        if (label.isEmpty() || !trackNameAvailable(label))
            do { label=QString("%1 %2").arg(kind).arg(n++); } while(!trackNameAvailable(label));
        target=appendTrack(label,kind);
    }
    // This older API has no source path/metadata: do not invent a source length.
    if (!insertMedia(target, QString(), name, length, false) && created) tracks.removeLast();
}

void TimelineWidget::addImportedVideoClip(const QString &path, const QString &name, qint64 length)
{
    if (path.isEmpty() || length <= 0) return;
    if (mode != Idle) endDrag(false);
    // Prefer Video 1, then the first typed Video track even if renamed.
    int target = -1;
    for (int i=0;i<tracks.size();++i) {
        if (tracks[i].kind!="Video") continue;
        if (target<0) target=i;
        if (tracks[i].name.compare(QStringLiteral("Video 1"),Qt::CaseInsensitive)==0) {target=i;break;}
    }
    for (const auto &track : tracks)
        for (const auto &clip : track.clips)
            if (clip.sourcePath==path) return; // Automatic import stays deduplicated after moves/splits.
    const bool created = target < 0;
    if (created) {
        if (std::size_t(tracks.size())>=WfsProject::MaxTracks) { rejectEdit(tr("Track limit reached.")); return; }
        QString label="Video 1";int n=2;
        while(!trackNameAvailable(label)) label=QString("Video %1").arg(n++);
        target=appendTrack(label,"Video");
    }
    if (!insertMedia(target, path, name, length, true) && created) tracks.removeLast();
}

bool TimelineWidget::addMediaClip(const QString &trackName, const QString &path,
                                 const QString &name, qint64 length)
{
    if (path.isEmpty() || length <= 0) return false;
    if (mode != Idle) endDrag(false);
    int target = findTrack(trackName);
    // The Media button passes a type, not a display name. Prefer a matching type.
    if (WfsProject::validTrackKind(trackName.toStdString())) {
        target=-1;
        if (selectedTrack>=0 && selectedTrack<tracks.size() && tracks[selectedTrack].kind==trackName)
            target=selectedTrack;
        else for (int i=0;i<tracks.size();++i)
            if (tracks[i].kind==trackName) { target=i; break; }
    }
    const bool created = target < 0;
    if (created) {
        if (std::size_t(tracks.size())>=WfsProject::MaxTracks) return rejectEdit(tr("Track limit reached."));
        const QString kind=QString::fromStdString(WfsProject::inferTrackKind(trackName.toUtf8().toStdString()));
        QString label=trackName;int n=1;
        if (label.isEmpty() || !trackNameAvailable(label))
            do { label=QString("%1 %2").arg(kind).arg(n++); } while(!trackNameAvailable(label));
        target=appendTrack(label,kind);
    }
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
    selectedGap_.reset();groupIds_.clear();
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

QSet<quint64> TimelineWidget::selectionIds() const
{
    if(!groupIds_.isEmpty())return groupIds_;
    QSet<quint64> ids;
    if(selectionValid()){
        const auto &clip=tracks[selectedTrack].clips[selectedClip];
        ids.insert(clip.id);if(clip.linkedId)ids.insert(clip.linkedId);
    }
    return ids;
}

void TimelineWidget::setSelectionIds(QSet<quint64> ids,quint64 preferred)
{
    QSet<quint64> valid;
    quint64 first=0;
    for(const auto &track:std::as_const(tracks))for(const auto &clip:track.clips)
        if(ids.contains(clip.id)){
            if(!first)first=clip.id;
            valid.insert(clip.id);if(clip.linkedId)valid.insert(clip.linkedId);
        }
    selectId(valid.contains(preferred)?preferred:first);
    if(selectionValid()){
        const auto &clip=std::as_const(tracks)[selectedTrack].clips[selectedClip];
        // One linked pair retains the original single-selection behaviour.
        if(valid.size()>(clip.linkedId?2:1))groupIds_=std::move(valid);
    }
}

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
    if (!groupIds_.isEmpty() || !selectionValid()) return ClipProperties();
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
    selectedGap_.reset();groupIds_.clear();
    if (track < 0 || track >= tracks.size()) selectedTrack = selectedClip = -1;
    else { selectedTrack = track; selectedClip = clip>=0 && clip<tracks[track].clips.size()?clip:-1; }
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
    if(!clip.animation.empty() && clip.effectType.isEmpty() && tracks[track].kind!="Video"){
        setError(error,tr("Animated video clips require a Video track."));return false;
    }
    if(!clip.effectType.isEmpty() &&
       QString::fromStdString(WfsProject::effectTrackKind(clip.effectType.toStdString()))!=tracks[track].kind){
        setError(error,tr("Effect clips require a matching Spectrum or Overlay track."));return false;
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
    if (!groupIds_.isEmpty() || !selectionValid()) { setError(error, tr("Select one clip first.")); return false; }
    Clip candidate = tracks[selectedTrack].clips[selectedClip];
    candidate.start = start;
    candidate.duration = length;
    // Start moves the clip in the project, not within its source. Duration trims the tail.
    return validPlacement(candidate, selectedTrack, candidate.id, error) && linkedPlacement(candidate,selectedTrack,error);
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
    if(clip.duration!=length&&!WfsAnimation::reframe(clip.animation,clip.duration,0)){
        const auto reason=tr("Keyframe time limit reached.");setError(error,reason);emit editRejected(reason);return false;
    }
    clip.start = start;
    clip.duration = length;
    applyLinkedTiming(clip);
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
        if (a.name != b.name || a.kind != b.kind || a.color != b.color || a.locked != b.locked ||
            a.visible != b.visible || a.enabled != b.enabled || a.volume!=b.volume || a.solo!=b.solo || a.clips.size() != b.clips.size()) return false;
        for (int c = 0; c < a.clips.size(); ++c) {
            const Clip &x = a.clips[c], &y = b.clips[c];
            if (x.id != y.id || x.name != y.name || x.sourcePath != y.sourcePath ||
                x.start != y.start || x.duration != y.duration || x.color != y.color ||
                x.sourceIn != y.sourceIn || x.sourceDuration != y.sourceDuration || x.fadeIn!=y.fadeIn ||
                x.fadeOut!=y.fadeOut || x.audioDetached!=y.audioDetached || x.effectType!=y.effectType ||
                x.effectProperties!=y.effectProperties || x.animation!=y.animation || x.linkedId!=y.linkedId) return false;
        }
    }
    return true;
}

void TimelineWidget::recordHistory()
{
    selectedGap_.reset();groupIds_.clear();
    // All committed clip/track changes (including project replacement)
    // pass here before painting. Drop the old derived geometry.
    invalidatePaintIndexes();
    // No-op edits must not eat an Undo step or clear an existing Redo branch.
    if (historyIndex >= 0 && historyIndex < history.size() && modelMatches(history[historyIndex])) {
        emit historyChanged(canUndo(), canRedo()); return;
    }
    suspendFollow("timeline-edit");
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
    suspendFollow("timeline-history");
    resetDrag();
    tracks = history[historyIndex].tracks;
    invalidatePaintIndexes();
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

QScrollArea *TimelineWidget::scrollArea() const
{
    auto *viewport=parentWidget();
    auto *area=viewport?qobject_cast<QScrollArea *>(viewport->parentWidget()):nullptr;
    return area && area->widget()==this && area->viewport()==viewport?area:nullptr;
}

void TimelineWidget::bindScrollArea(QScrollArea *area)
{
    if(!area || area!=scrollArea())return;
    area->viewport()->installEventFilter(this);
    auto *bar=area->horizontalScrollBar();
    // User actions, not valueChanged: programmatic follow, restore and zoom
    // must not feed back into the manual-scroll suspension.
    connect(bar,&QScrollBar::sliderPressed,this,&TimelineWidget::suspendFollowForManualScroll);
    connect(bar,&QScrollBar::sliderReleased,this,&TimelineWidget::suspendFollowForManualScroll);
    connect(bar,&QScrollBar::actionTriggered,this,[this](int){suspendFollowForManualScroll();});
    resizeContent();
}

bool TimelineWidget::eventFilter(QObject *watched,QEvent *event)
{
    auto *area=scrollArea();
    if(area && watched==area->viewport() && event->type()==QEvent::Resize){
        // Resize the canvas floor after scrollbar layout settles. Fit is
        // a one-shot view command, not a persistent auto-zoom mode.
        QTimer::singleShot(0,this,[this]{if(mode==Idle)resizeContent();});
    }
    return QWidget::eventFilter(watched,event);
}

void TimelineWidget::setFollowPlayhead(bool enabled)
{
    if(followEnabled_==enabled)return;
    followEnabled_=enabled;
    clearFollowHold();
    qInfo().noquote()<<"WFS-OPT4.3a.1 follow"<<"state="<<(enabled?"enabled":"disabled")<<"reason= user-toggle";
    if(enabled && followRunning_)followPlayhead();
}

void TimelineWidget::clearFollowHold()
{
    followHold_=FollowHold::None;
    followManualIdle_.invalidate();
}

void TimelineWidget::endPlaybackFollow()
{
    const bool wasRunning=followRunning_;
    followRunning_=false;
    clearFollowHold();
    if(wasRunning)syncAnimationPanelTime();
}

void TimelineWidget::suspendFollow(const char *reason)
{
    // Editing/scrubbing/menu holds retain the existing explicit-resume policy.
    // In particular, a subsequent scrollbar action must not turn an edit hold
    // into an automatic resume while the user's Timeline interaction is active.
    if(!followEnabled_ || !followRunning_ || followHold_==FollowHold::TimelineInteraction)return;
    followHold_=FollowHold::TimelineInteraction;
    followManualIdle_.invalidate();
    qInfo().noquote()<<"WFS-OPT4.3a.1 follow state= suspended reason="<<reason;
}

void TimelineWidget::suspendFollowForManualScroll()
{
    if(!followEnabled_ || !followRunning_ || followHold_==FollowHold::TimelineInteraction)return;
    if(followHold_!=FollowHold::ManualScroll)
        qInfo().noquote()<<"WFS-OPT4.3a.1 follow state= suspended reason= manual-scroll";
    followHold_=FollowHold::ManualScroll;
    // Each user action (including thumb release) restarts the quiet interval.
    followManualIdle_.start();
}

void TimelineWidget::followPlayhead()
{
    if(!followEnabled_ || !followRunning_ || mode!=Idle || !isVisible() ||
       followHold_==FollowHold::TimelineInteraction)return;
    auto *area=scrollArea();if(!area)return;
    auto *bar=area->horizontalScrollBar();
    // A stationary held thumb is still an active user gesture. Never scroll
    // underneath it, even after the nominal quiet interval expires.
    if(bar->isSliderDown()){suspendFollowForManualScroll();return;}
    if(followHold_==FollowHold::ManualScroll){
        if(!followManualIdle_.isValid() || followManualIdle_.elapsed()<followManualIdleMs)return;
        clearFollowHold();
        qInfo().noquote()<<"WFS-OPT4.3a.1 follow state= resumed reason= idle-timeout";
    }
    const int relativeX=mapTo(area->viewport(),QPoint(qRound(timeToX(playhead)),0)).x();
    const int oldValue=bar->value();
    const int next=WfsTimelineView::followScroll(relativeX,area->viewport()->width(),oldValue,bar->maximum());
    if(next==oldValue)return;
    // View movement only. Never emit a seek, edit the model, or change
    // the transport position from a scrollbar update.
    bar->setValue(next);
    qInfo().noquote()<<"WFS-OPT4.3a.1 follow-scroll"<<"playheadMs="<<playhead
        <<"from="<<oldValue<<"to="<<bar->value()<<"viewportWidth="<<area->viewport()->width();
}

void TimelineWidget::setPlayhead(qint64 position,bool timelineRunning)
{
    if(!timelineRunning)endPlaybackFollow();
    else if(!followRunning_){
        followRunning_=true;clearFollowHold();
        if(followEnabled_)qInfo().noquote()<<"WFS-OPT4.3a.1 follow state= playback-start";
    }
    if(mode==Scrub)return;
    const qint64 next=qBound<qint64>(0,position,duration);
    if(next!=playhead){
        const int oldX=qRound(timeToX(playhead)),newX=qRound(timeToX(next));
        playhead=next;
        if(oldX!=newX){
            update(QRect(oldX-9,0,19,height()));
            update(QRect(newX-9,0,19,height()));
        }
    }
    if(timelineRunning)followPlayhead();
    syncAnimationPanelTime();
}
void TimelineWidget::setTimelineDuration(qint64 length)
{
    if (length > 0) duration = qMax(duration, qMin(maxTime, length));
    resizeContent(); update();
}
qint64 TimelineWidget::fitEnd() const
{
    qint64 end=0;
    for(const auto &track:tracks)
        for(const auto &clip:track.clips)end=qMax(end,clip.start+clip.duration);
    // Ignore accumulated edit headroom when fitting actual clips.
    return end>0?end:qMax<qint64>(1000,duration);
}
qreal TimelineWidget::fitScale() const
{
    const auto *area=scrollArea();
    return area?WfsTimelineView::fitZoom(fitEnd(),area->viewport()->width(),labelW):0;
}
void TimelineWidget::fitTimeline()
{
    if(mode!=Idle)return;
    const auto next=fitScale();
    if(!WfsTimelineView::validZoom(next))return;
    // Fit is a synchronous view command, not a user-scroll or edit hold.
    // The next playback update follows at the new scale if needed.
    applyZoom(next,true);
    qInfo().noquote()<<"WFS-OPT4.3a fit"<<"clipEndMs="<<fitEnd()<<"zoomPxPerSec="<<scale
        <<"viewportWidth="<<scrollArea()->viewport()->width();
}
void TimelineWidget::zoomBy(qreal factor)
{
    if(mode!=Idle || !qIsFinite(factor) || factor<=0)return;
    const auto fit=fitScale();
    const auto next=WfsTimelineView::zoomBy(scale,factor,fit);
    const bool alignStart=factor<1 && WfsTimelineView::validZoom(fit) &&
        (next<=fit || qFuzzyCompare(next,fit));
    // Preserve follow intent and any existing manual-scroll quiet interval.
    // Programmatic anchor changes do not start a new suspension.
    applyZoom(next,alignStart);
}
void TimelineWidget::applyZoom(qreal nextScale,bool alignStart)
{
    auto *area=scrollArea();
    if(qFuzzyCompare(scale,nextScale)){
        if(alignStart && area)area->horizontalScrollBar()->setValue(0);
        return;
    }
    auto *viewport=area?area->viewport():nullptr;
    int anchor=0;
    if(viewport){
        anchor=mapTo(viewport,QPoint(qRound(timeToX(playhead)),0)).x();
        // At detail zoom preserve the visible playhead anchor, or center it.
        if(anchor<0 || anchor>=viewport->width())anchor=viewport->width()/2;
    }
    scale=nextScale;
    resizeContent();
    if(area){
        auto *bar=area->horizontalScrollBar();
        if(alignStart)bar->setValue(0);
        else{
            const int newX=mapTo(viewport,QPoint(qRound(timeToX(playhead)),0)).x();
            bar->setValue(bar->value()+newX-anchor);
        }
    }
    if(underMouse())updatePointerFeedback(mapFromGlobal(QCursor::pos()),QApplication::keyboardModifiers());
    else clearPointerFeedback();
    update();
    qInfo().noquote()<<"WFS-OPT4.3a zoom"<<"zoomPxPerSec="<<scale
        <<"clipEndMs="<<fitEnd()<<"alignedStart="<<alignStart;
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
        const int width = WfsAlignment::clipWidth(clip.start,clip.start+clip.duration,scale,labelW);
        if (x >= left && x < left + width) return i;
    }
    return -1;
}
TimelineWidget::DragMode TimelineWidget::trimModeFor(const Clip &clip,qreal x) const
{
    const qreal left=timeToX(clip.start),right=timeToX(clip.start+clip.duration);
    // At overview scale a sub-6px clip has no usable pair of trim handles.
    // Keep it selectable/movable; zoom in for precision trim.
    if(scale<WfsTimelineView::legacyMinZoom && right-left<6)return MoveClip;
    const qreal edge=qMin<qreal>(8,qMax<qreal>(1,(right-left)/3));
    return x-left<edge?TrimStart:(right-x<edge?TrimEnd:MoveClip);
}
void TimelineWidget::setCutGuide(int x)
{
    if(cutGuideX_==x)return;
    if(cutGuideX_>=0)update(QRect(cutGuideX_-2,0,5,height()));
    cutGuideX_=x;
    if(x>=0)update(QRect(x-2,0,5,height()));
}
void TimelineWidget::clearPointerFeedback()
{
    setCutGuide(-1);if(mode==Idle)unsetCursor();
}
qint64 TimelineWidget::cutTimeAt(qreal x,Qt::KeyboardModifiers modifiers) const
{
    const qint64 raw=xToTime(x);
    if(modifiers & Qt::ShiftModifier)return raw;
    const qint64 threshold=WfsTimelineView::snapThreshold(scale);
    qint64 best=raw,distance=threshold+1;
    for(const auto &track:tracks)for(const auto &clip:track.clips)
        for(const qint64 edge:{clip.start,clip.start+clip.duration}){
            const auto d=qAbs(edge-raw);
            if(d<=threshold && d<distance){distance=d;best=edge;}
        }
    return best;
}

void TimelineWidget::updatePointerFeedback(const QPointF &position,Qt::KeyboardModifiers modifiers)
{
    if(mode!=Idle)return;
    const int x=qRound(position.x()),y=qRound(position.y());
    if(x<labelW||x>=width()||y<0||y>=height()){
        clearPointerFeedback();return;
    }
    if(cutMode_){
        setCursor(Qt::CrossCursor);setCutGuide(qRound(timeToX(cutTimeAt(position.x(),modifiers))));return;
    }
    setCutGuide(-1);
    const int track=trackAt(y),index=clipAt(x,y);
    if(track>=0&&index>=0&&!tracks[track].locked){
        const auto &clip=tracks[track].clips[index];
        int pt=-1,pc=-1;
        const bool unlocked=!clip.linkedId||(locateClip(clip.linkedId,pt,pc)&&!tracks[pt].locked);
        const auto hit=trimModeFor(clip,position.x());
        if(unlocked&&(hit==TrimStart||hit==TrimEnd)){setCursor(trimCursor_);return;}
    }
    unsetCursor();
}
void TimelineWidget::setCutMode(bool enabled)
{
    if(mode!=Idle||cutMode_==enabled)return;
    cutMode_=enabled;clearPointerFeedback();
    if(underMouse())updatePointerFeedback(mapFromGlobal(QCursor::pos()),QApplication::keyboardModifiers());
    emit cutModeChanged(cutMode_);
}
void TimelineWidget::resizeContent()
{
    const auto *area=scrollArea();
    const int floor=area?qMax(1,area->viewport()->width()):900;
    const int w=qMax(floor,qCeil(timeToX(qMax(qMin(maxTime,duration+30000),trimViewEnd_))));
    // Keep the existing padded editing canvas and at least the viewport.
    // Fitting clips changes only the scale/scroll, not project duration.
    const int h = rulerH + int(tracks.size()) * rowH;
    if(minimumSize()!=QSize(w,h))setMinimumSize(w,h);
    if(size()!=QSize(w,h))resize(w,h);
}

void TimelineWidget::setPaintProfilingEnabled(bool enabled)
{
    if(enabled && !paintProfiling_)paintProfile_={};
    paintProfiling_=enabled;
}

void TimelineWidget::invalidatePaintIndexes()
{
    paintIndexes_.clear();
    paintIndexScale_=0;
}

void TimelineWidget::ensurePaintIndexes()
{
    if(paintIndexScale_==scale && paintIndexes_.size()==std::size_t(tracks.size()))return;
    QElapsedTimer clock;
    if(paintProfiling_)clock.start();
    paintIndexes_.clear();
    paintIndexes_.resize(std::size_t(tracks.size()));
    const auto &model=std::as_const(tracks);
    for(int r=0;r<model.size();++r){
        std::vector<WfsTimelinePaint::Span> spans;
        spans.reserve(std::size_t(model[r].clips.size()));
        for(const auto &clip:model[r].clips)
            spans.push_back(WfsTimelinePaint::clipSpan(clip.start,clip.start+clip.duration,scale,labelW));
        paintIndexes_[std::size_t(r)].rebuild(spans);
    }
    paintIndexScale_=scale;
    if(paintProfiling_){
        ++paintProfile_.indexRebuilds;
        paintProfile_.indexBuildNs+=clock.nsecsElapsed();
    }
}

namespace {
std::vector<WfsTimelinePaint::Span> dirtyColumns(const QRegion &region)
{
    std::vector<WfsTimelinePaint::Span> spans;
    spans.reserve(std::size_t(region.rectCount()));
    for(const QRect &r:region)
        spans.push_back({r.left(),WfsTimelinePaint::Position(r.right())+1});
    return WfsTimelinePaint::mergeSpans(std::move(spans));
}
}

void TimelineWidget::paintEvent(QPaintEvent *event)
{
    const bool profile=paintProfiling_;
    QElapsedTimer paintClock;
    if(profile)paintClock.start();
    const QRegion &dirtyRegion=event->region();
    ensurePaintIndexes();
    const auto &model=std::as_const(tracks);
    const quint64 selectedPartner=selectionValid()?model[selectedTrack].clips[selectedClip].linkedId:0;
    const bool groupMoving=mode==MoveClip && !groupIds_.isEmpty();
    QPainter painter(this);
    painter.setClipRegion(dirtyRegion);
    painter.fillRect(rect(), QColor("#17191E"));
    painter.fillRect(QRect(0, 0, width(), rulerH), QColor("#22252B"));
    painter.setFont(QFont("Segoe UI", 8));
    const int spacing=qMax(80,QFontMetrics(painter.font()).horizontalAdvance(QStringLiteral("720:00"))+16);
    const qint64 step=WfsTimelineView::rulerStep(scale,spacing);
    // Do not use the bounding box of disjoint old/new playhead strips:
    // a distant seek otherwise walks the entire ruler between them.
    const QRect dirtyBounds=dirtyRegion.boundingRect();
    std::vector<WfsTimelinePaint::Span> tickRanges;
    for(const auto &span:dirtyColumns(dirtyRegion)){
        const qint64 first=xToTime(span.start-100)/step;
        const qint64 end=qMin(qMin(maxTime,duration+30000),xToTime(span.end-1+100)+step);
        if(first<=end/step)tickRanges.push_back({first,end/step+1});
    }
    std::vector<qint64> ticks;
    for(const auto &span:WfsTimelinePaint::mergeSpans(std::move(tickRanges)))
        for(auto i=span.start;i<span.end;++i)ticks.push_back(i*step);
    if(profile)paintProfile_.rulerTicks+=qint64(ticks.size());
    if(dirtyRegion.intersects(QRect(0,0,width(),rulerH))){
        painter.setPen(QColor("#AAB1BC"));
        for(const auto time:ticks)
            painter.drawText(qRound(timeToX(time))+4,18,QString::fromStdString(WfsTimelineView::rulerLabel(time,step)));
    }
    const bool editing = mode == MoveClip || mode == TrimStart || mode == TrimEnd;
    struct AudioOutline {QRect box;qreal opacity;QColor color;};
    QVector<AudioOutline> audioOutlines;
    auto drawClip = [&](const Clip &clip, int track, bool selected, qreal opacity, bool ghost) {
        const int y = rulerH + track * rowH;
        const QRect box(qRound(timeToX(clip.start)), y + 5,
                        WfsAlignment::clipWidth(clip.start,clip.start+clip.duration,scale,labelW), rowH - 10);
        if(!dirtyRegion.intersects(box.adjusted(-2,-2,2,2)))return;
        if(profile)++paintProfile_.clipsDrawn;
        painter.save(); painter.setOpacity(opacity);
        const bool audio=model[track].kind=="Audio";
        if(audio){
            // Keep the full waveform area. Only selected audio receives
            // the external one-pixel outline, painted after neighboring clips.
            painter.setPen(Qt::NoPen);
            painter.setBrush(ghost&&!dragValid?QColor("#9a434a"):clip.color);
            painter.drawRect(box);
            if(selected)audioOutlines.append(AudioOutline{box,opacity,ghost&&!dragValid?QColor("#FF5D67"):QColor(Qt::white)});
        }else{
            painter.setPen(QPen(ghost && !dragValid ? QColor("#FF5D67") :
                               (selected ? QColor(Qt::white) : clip.color.lighter(140)),
                               1, ghost ? Qt::DashLine : Qt::SolidLine));
            painter.setBrush(clip.color);painter.drawRoundedRect(box,4,4);
        }
        painter.setPen(Qt::white);
        if(audio){
            const QRect area=box.adjusted(0,15,0,0);
            painter.save();painter.setClipRect(area,Qt::IntersectClip);
            const auto it=waveforms.constFind(clip.sourcePath);
            if(it!=waveforms.cend() && it.value() && !area.isEmpty()){
                QElapsedTimer waveClock;if(profile)waveClock.start();
                const auto &wave=*it.value();
                const QRect visible=area.intersected(painter.viewport()).intersected(rect());
                painter.setPen(QColor("#b6f0ce"));
                // Each raster column covers the complete corresponding
                // source interval, including the final rounded pixel.
                // Keep dirty-strip culling and batch only bounded line arrays.
                std::array<QLine,512> lines;
                int count=0;
                std::uint64_t nodes=0;
                const auto flush=[&]{
                    if(!count)return;
                    painter.drawLines(lines.data(),count);
                    if(profile){++paintProfile_.waveformBatches;paintProfile_.waveformLines+=count;}
                    count=0;
                };
                for(const auto &span:dirtyColumns(dirtyRegion.intersected(visible))){
                    if(profile)paintProfile_.waveformColumns+=span.end-span.start;
                    for(int x=int(span.start);x<span.end;++x){
                        const auto range=WfsWaveform::columnRange(clip.sourceIn,clip.duration,box.width(),x-box.left());
                        const auto peak=wave.query(range,profile?&nodes:nullptr);
                        if(!peak.valid)continue;
                        const int amp=qRound(double(peak.peak)*area.height()/(2.0*WfsWaveform::FullScale));
                        lines[std::size_t(count++)]=QLine(x,area.center().y()-amp,x,area.center().y()+amp);
                        if(count==int(lines.size()))flush();
                    }
                    flush();
                }
                if(profile){paintProfile_.waveformNodes+=qint64(nodes);paintProfile_.waveformNs+=waveClock.nsecsElapsed();}
            }
            painter.restore();
            painter.setPen(Qt::white);
            painter.drawText(box.adjusted(6,0,-6,-(rowH-25)),Qt::AlignLeft|Qt::AlignVCenter,
                QFontMetrics(painter.font()).elidedText(clip.name,Qt::ElideRight,qMax(0,box.width()-12)));
        }else{
            const QString label=clip.linkedId?clip.name+tr(" [Linked]"):(clip.audioDetached?clip.name+tr(" [Audio detached]"):clip.name);
            painter.drawText(box.adjusted(6,0,-6,0),Qt::AlignVCenter|Qt::AlignLeft,label);
        }
        if(clip.linkedId){painter.setPen(QColor("#d3f2ff"));painter.drawText(box.adjusted(4,0,-6,-2),Qt::AlignRight|Qt::AlignBottom,QStringLiteral("AV"));}
        if(!clip.animation.empty()){
            painter.setPen(Qt::NoPen);painter.setBrush(QColor("#ffd86b"));
            std::set<WfsAnimation::Position> positions;
            for(const auto &curve:clip.animation.curves)for(const auto &key:curve.second)
                if(WfsAnimation::visibleKey(clip.animation,key,clip.duration))positions.insert(key.position);
            const auto keyDomain=WfsAnimation::domainEnd(clip.animation,clip.duration);
            for(auto pos:positions){
                const int x=box.left()+qRound((box.width()-1)*double(pos)/keyDomain),y=box.bottom()-6;
                QPolygon diamond;diamond<<QPoint(x,y-3)<<QPoint(x+3,y)<<QPoint(x,y+3)<<QPoint(x-3,y);
                painter.drawPolygon(diamond);
            }
            painter.setBrush(QColor(0,0,0,90));
            const int in=qRound(box.width()*double(std::min(clip.animation.fadeIn,WfsProject::Time(clip.duration)))/clip.duration);
            const int out=qRound(box.width()*double(std::min(clip.animation.fadeOut,WfsProject::Time(clip.duration)))/clip.duration);
            if(in>0){QPolygon p;p<<box.topLeft()<<QPoint(box.left()+in,box.top())<<box.bottomLeft();painter.drawPolygon(p);}
            if(out>0){QPolygon p;p<<box.topRight()<<QPoint(box.right()-out,box.top())<<box.bottomRight();painter.drawPolygon(p);}
        }
        // Non-audio clip outlines and all existing trim hit areas are retained.
        painter.restore();
    };
    for (int r = 0; r < model.size(); ++r) {
        const Track &track = model[r]; const int y = rulerH + r * rowH;
        if(y+rowH<dirtyBounds.top() || y>dirtyBounds.bottom())continue;
        const QRegion rowDirty=dirtyRegion.intersected(QRect(0,y,width(),rowH));
        if(rowDirty.isEmpty())continue;
        painter.fillRect(QRect(0, y, labelW, rowH), r==selectedTrack ? QColor("#343e4c") : QColor("#22262D"));
        painter.fillRect(QRect(labelW, y, width()-labelW, rowH), QColor("#191C22"));
        if(r==selectedTrack&&selectedGap_){
            const int left=qRound(timeToX(selectedGap_->start)),right=qRound(timeToX(selectedGap_->end));
            if(right>left)painter.fillRect(QRect(left,y+5,right-left,rowH-10),QColor("#354458"));
        }
        painter.setPen(QColor("#30343D"));
        for (const auto time:ticks) {
            const int x = qRound(timeToX(time)); painter.drawLine(x, y, x, y+rowH);
        }
        if(rowDirty.intersects(QRect(0,y,labelW,rowH))){
        painter.setPen(QColor("#D9DEE7"));
        painter.drawText(QRect(6,y+2,46,20), Qt::AlignVCenter | Qt::AlignLeft,
            QFontMetrics(painter.font()).elidedText(track.name, Qt::ElideRight, 44));
        painter.setPen(QColor("#9ba6b6"));
        painter.drawText(QRect(6,y+21,46,17), Qt::AlignVCenter | Qt::AlignLeft,
            QFontMetrics(painter.font()).elidedText(track.kind=="Audio" && track.solo ? QStringLiteral("Audio S") : track.kind, Qt::ElideRight, 44));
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
        if (track.kind=="Audio")
            control(94, track.enabled ? QStringLiteral("\u266A") : QStringLiteral("\u00D7"), track.enabled);
        }
        painter.setPen(QColor("#30343D")); painter.drawLine(0,y+rowH-1,width(),y+rowH-1);
        const auto candidates=paintIndexes_[std::size_t(r)].candidates(dirtyColumns(rowDirty));
        if(profile){
            paintProfile_.clipUniverse+=track.clips.size();
            paintProfile_.clipCandidates+=qint64(candidates.size());
        }
        for(const auto index:candidates){
            const int j=int(index);
            qreal opacity = !track.visible || !track.enabled ? 0.32 : 1.0;
            const bool selected = groupIds_.contains(track.clips[j].id) ||
                (r == selectedTrack && j == selectedClip) ||
                (selectedPartner && selectedPartner==track.clips[j].id);
            if (editing && selected) opacity *= 0.35;
            drawClip(track.clips[j], r, selected, opacity, false);
        }
    }
    if(groupMoving){
        for(int r=0;r<model.size();++r)for(const auto &clip:model[r].clips){
            if(!groupIds_.contains(clip.id))continue;
            const int to=r+groupShift_;
            if(to<0||to>=model.size())continue;
            Clip ghost=clip;ghost.start+=groupDelta_;ghost.color=model[to].color;
            drawClip(ghost,to,true,0.72,true);
        }
    }else if (editing && dragTargetTrack >= 0 && dragTargetTrack < model.size())
        drawClip(dragPreview, dragTargetTrack, true, 0.72, true);
    if(editing && !groupMoving && dragOriginal.linkedId){int t=-1,i=-1;if(locateClip(dragOriginal.linkedId,t,i)){
        Clip ghost=model[t].clips[i];
        if(dragValid&&(ghost.duration!=dragPreview.duration||ghost.sourceIn!=dragPreview.sourceIn))
            WfsAnimation::reframe(ghost.animation,ghost.duration,mode==TrimStart?dragPreview.start-ghost.start:0);
        ghost.start=dragPreview.start;ghost.duration=dragPreview.duration;ghost.sourceIn=dragPreview.sourceIn;
        drawClip(ghost,t,true,0.72,true);}}
    // Exterior stroke: never reduce the selected clip's waveform rect.
    // At touching clips the vertical stroke serves as a one-pixel divider.
    for(const auto &outline:audioOutlines){
        const auto &box=outline.box;
        painter.save();painter.setOpacity(outline.opacity);
        painter.fillRect(QRect(box.x()-1,box.y()-1,box.width()+2,1),outline.color);
        painter.fillRect(QRect(box.x()-1,box.y()+box.height(),box.width()+2,1),outline.color);
        painter.fillRect(QRect(box.x()-1,box.y(),1,box.height()),outline.color);
        painter.fillRect(QRect(box.x()+box.width(),box.y(),1,box.height()),outline.color);
        painter.restore();
    }
    const int x = qRound(timeToX(playhead));
    painter.setPen(QPen(QColor("#FF5D67"),2)); painter.drawLine(x,0,x,height());
    painter.setBrush(QColor("#FF5D67"));
    painter.drawPolygon(QPolygon({QPoint(x-6,0),QPoint(x+6,0),QPoint(x,9)}));
    if(editing && dragValid){
        if(snapGuide>=0){
            const int guide=qRound(timeToX(snapGuide));
            painter.setPen(QPen(QColor("#72d7bd"),1,Qt::DashLine));
            painter.drawLine(guide,0,guide,height());
        }
        // Draw both aligned edges, with a distinct Premiere-style vertical guide.
        for(const auto &alignment:alignmentGuides){
            const int guide=WfsAlignment::pixel(alignment.time,scale,labelW);
            painter.setPen(QPen(QColor("#8AB4F8"),alignment.exact?2:1,
                alignment.exact?Qt::SolidLine:Qt::DashLine));
            painter.drawLine(guide,rulerH,guide,height());
            painter.setPen(QPen(QColor("#8AB4F8"),1));
            painter.drawLine(guide-4,rulerH,guide+4,rulerH);
        }
    }
    if(cutMode_ && cutGuideX_>=labelW){
        QPen guide(QColor("#e6e8ec"),1,Qt::DashLine);
        guide.setCosmetic(true);painter.setPen(guide);
        painter.drawLine(cutGuideX_,0,cutGuideX_,height());
    }
    if(mode==Marquee && marqueeMoved_){
        painter.setPen(QPen(QColor("#8AB4F8"),1,Qt::DashLine));
        painter.setBrush(QColor(138,180,248,38));painter.drawRect(marqueeRect_);
    }
    if(profile){
        painter.end();
        const auto ns=paintClock.nsecsElapsed();
        ++paintProfile_.events;
        paintProfile_.totalPaintNs+=ns;
        paintProfile_.maxPaintNs=qMax(paintProfile_.maxPaintNs,ns);
    }
}

void TimelineWidget::mousePressEvent(QMouseEvent *event)
{
    suspendFollow("timeline-interaction");
    if (event->button() != Qt::LeftButton) { QWidget::mousePressEvent(event); return; }
    if (mode != Idle) endDrag(false);
    setFocus(Qt::MouseFocusReason);
    const qreal x = event->position().x(), y = event->position().y();
    if(cutMode_ && x>=labelW){
        updatePointerFeedback(event->position(),event->modifiers());
        const int track=trackAt(qRound(y)),clip=clipAt(qRound(x),qRound(y));
        const auto at=cutTimeAt(x,event->modifiers());
        if(track>=0&&clip>=0){
            const auto &c=std::as_const(tracks)[track].clips[clip];
            // An existing boundary is not an additional split.
            if(at>c.start && at<c.start+c.duration)splitClipAt(track,clip,at);
        }
        event->accept();return;
    }
    if (x >= labelW && (y < rulerH || (!(event->modifiers() & Qt::ControlModifier) && qAbs(x-timeToX(playhead)) <= 8 && clipAt(qRound(x),qRound(y))<0))) {
        selectedGap_.reset();
        mode = Scrub; playhead = qMin(duration, xToTime(x));
        syncAnimationPanelTime();
        emit seekRequested(playhead); emit historyChanged(false,false); update(); event->accept(); return;
    }
    const int track = trackAt(qRound(y));
    if (track >= 0 && x < labelW) {
        selectedGap_.reset();groupIds_.clear();
        selectedTrack = track; selectedClip = -1;
        bool changed = false;
        if (y >= rulerH+track*rowH+10 && y <= rulerH+track*rowH+32) {
            if (x >= 54 && x < 72) { tracks[track].locked = !tracks[track].locked; changed = true; }
            else if (x >= 74 && x < 92) { tracks[track].visible = !tracks[track].visible; changed = true; }
            else if (x >= 94 && x < 112 && tracks[track].kind=="Audio") {
                tracks[track].enabled = !tracks[track].enabled; changed = true;
            }
        }
        if (changed) recordHistory();
        notifySelection(); update(); event->accept(); return;
    }
    const int hit=clipAt(qRound(x),qRound(y));
    const bool add=event->modifiers().testFlag(Qt::ControlModifier);
    if(hit<0 && track>=0 && x>=labelW){
        marqueePrevious_=selectionIds();marqueePrimary_=selectionId();
        marqueeTrack_=selectedTrack;marqueeGap_=selectedGap_;
        marqueeAdd_=add;marqueeMoved_=false;origin=event->position();
        marqueeRect_=QRect();mode=Marquee;unsetCursor();
        emit historyChanged(false,false);event->accept();return;
    }
    if(track>=0 && hit>=0){
        const auto &c=std::as_const(tracks)[track].clips[hit];
        const auto id=c.id,partner=c.linkedId;
        if(add){
            auto ids=selectionIds();
            if(ids.contains(id)){ids.remove(id);if(partner)ids.remove(partner);}
            else {ids.insert(id);if(partner)ids.insert(partner);}
            setSelectionIds(ids,id);update();notifySelection();event->accept();return;
        }
        if(!groupIds_.isEmpty() && groupIds_.contains(id)){
            setSelectionIds(groupIds_,id);notifySelection();
        }else selectClip(track,hit);
    }else selectClip(track,hit);
    if (selectionValid() && !tracks[selectedTrack].locked) {
        dragOriginal = dragPreview = tracks[selectedTrack].clips[selectedClip];
        mode=groupIds_.isEmpty()?trimModeFor(dragOriginal,x):MoveClip;
        if(mode==TrimStart||mode==TrimEnd){
            setCursor(trimCursor_);trimGlobal_=event->globalPosition().toPoint();
            trimModifiers_=event->modifiers();trimScrollTimer_->start();
        }else unsetCursor();
        origin = event->position(); dragTargetTrack = selectedTrack; dragValid = true; dragError.clear();
        groupDelta_=0;groupShift_=0;groupDragged_=false;
        if(groupIds_.isEmpty())updateAlignmentGuides();
        update();emit historyChanged(false,false);
    }
    event->accept();
}

void TimelineWidget::updateDrag(const QPointF &position, Qt::KeyboardModifiers modifiers)
{
    if(mode==MoveClip && !groupIds_.isEmpty()){updateGroupDrag(position,modifiers);return;}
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
    snapGuide=-1;
    // Snap is always on for mouse edits; Shift temporarily bypasses it.
    if (delta!=0 && !(modifiers & Qt::ShiftModifier)) snapDrag();
    dragValid = !tracks[selectedTrack].locked &&
                validPlacement(dragPreview, dragTargetTrack, dragOriginal.id, &dragError) &&
                linkedPlacement(dragPreview,dragTargetTrack,&dragError);
    if(dragValid&&(dragPreview.duration!=dragOriginal.duration||dragPreview.sourceIn!=dragOriginal.sourceIn)&&
       !WfsAnimation::reframe(dragPreview.animation,dragOriginal.duration,mode==TrimStart?dragPreview.start-dragOriginal.start:0)){
        dragValid=false;dragError=tr("Keyframe time limit reached.");
    }
    if (tracks[selectedTrack].locked) dragError = tr("The source track is locked.");
    updateAlignmentGuides();
    update(); emit selectedClipChanged();
}

void TimelineWidget::updateAlignmentGuides()
{
    alignmentGuides.clear();
    if(!dragValid || dragTargetTrack<0 || dragTargetTrack>=tracks.size())return;
    std::vector<WfsAlignment::Edge> edges;
    for(int t=0;t<tracks.size();++t){
        if(t==dragTargetTrack)continue;
        for(const auto &clip:tracks[t].clips)
            edges.push_back({t,std::uint64_t(clip.id),WfsAlignment::Time(clip.start),WfsAlignment::Time(clip.start+clip.duration)});
    }
    alignmentGuides=WfsAlignment::guides(dragPreview.start,dragPreview.start+dragPreview.duration,
        dragTargetTrack,dragOriginal.id,dragOriginal.linkedId,edges,scale,labelW);
}

// Snap a moving edge to the Playhead, zero, or another clip edge on any track.
// Try closest candidates first; invalid snaps are skipped.
void TimelineWidget::snapDrag()
{
    if (dragTargetTrack<0 || dragTargetTrack>=tracks.size() || tracks[dragTargetTrack].locked) return;
    struct Candidate { qint64 distance, edge, offset; };
    std::vector<Candidate> candidates;
    const qint64 threshold=WfsTimelineView::snapThreshold(scale);
    const auto consider=[&](qint64 edge,qint64 movingEdge) {
        const qint64 offset=edge-movingEdge;
        if (qAbs(offset)<=threshold) candidates.push_back({qAbs(offset),edge,offset});
    };
    const auto target=[&](qint64 edge) {
        if (mode==MoveClip || mode==TrimStart) consider(edge,dragPreview.start);
        if (mode==MoveClip || mode==TrimEnd) consider(edge,dragPreview.start+dragPreview.duration);
    };
    target(0); target(playhead);
    // Keep the original destination-track priority on exact distance ties.
    const auto considerTrack=[&](int track){
        for(const auto &c:tracks[track].clips){
            if(c.id==dragOriginal.id || c.id==dragOriginal.linkedId)continue;
            target(c.start);target(c.start+c.duration);
        }
    };
    considerTrack(dragTargetTrack);
    for(int t=0;t<tracks.size();++t)if(t!=dragTargetTrack)considerTrack(t);
    std::stable_sort(candidates.begin(),candidates.end(),[](const Candidate &a,const Candidate &b){return a.distance<b.distance;});
    for (const auto &snap : candidates) {
        Clip adjusted=dragPreview;
        if (mode==MoveClip) adjusted.start+=snap.offset;
        else if (mode==TrimStart) {
            adjusted.start+=snap.offset; adjusted.duration-=snap.offset;
            if (adjusted.sourceDuration>0) adjusted.sourceIn+=snap.offset;
        } else if (mode==TrimEnd) adjusted.duration+=snap.offset;
        if (validPlacement(adjusted,dragTargetTrack,dragOriginal.id,nullptr) && linkedPlacement(adjusted,dragTargetTrack,nullptr)) {
            dragPreview=adjusted; snapGuide=snap.edge; return;
        }
    }
}


void TimelineWidget::updateMarquee(const QPointF &position)
{
    if(!marqueeMoved_ && (position-origin).manhattanLength()<QApplication::startDragDistance())return;
    marqueeMoved_=true;
    const QPoint a(qMax(labelW,qRound(origin.x())),qMax(rulerH,qRound(origin.y())));
    const QPoint b(qBound(labelW,qRound(position.x()),qMax(labelW,width()-1)),
                   qBound(rulerH,qRound(position.y()),qMax(rulerH,height()-1)));
    marqueeRect_=QRect(a,b).normalized();
    QSet<quint64> ids=marqueeAdd_?marqueePrevious_:QSet<quint64>{};
    for(int r=0;r<tracks.size();++r)for(const auto &c:std::as_const(tracks)[r].clips){
        const QRect box(qRound(timeToX(c.start)),rulerH+r*rowH+5,
            WfsAlignment::clipWidth(c.start,c.start+c.duration,scale,labelW),rowH-10);
        if(marqueeRect_.intersects(box)){ids.insert(c.id);if(c.linkedId)ids.insert(c.linkedId);}
    }
    setSelectionIds(ids,marqueePrimary_);update();
}

bool TimelineWidget::groupPlacement(qint64 delta,int shift,QString *error) const
{
    setError(error,QString());
    std::vector<std::vector<TimelineClipRules::Range>> occupied(static_cast<std::size_t>(tracks.size()));
    for(int r=0;r<tracks.size();++r)for(const auto &c:tracks[r].clips){
        const bool moving=groupIds_.contains(c.id);
        const int to=moving?r+shift:r;
        if(moving&&(to<0||to>=tracks.size()||tracks[r].locked||tracks[to].locked||
                   tracks[r].kind!=tracks[to].kind)){
            setError(error,tr("Group move requires unlocked matching track types. No clips changed."));return false;
        }
        const TimelineClipRules::Range range{c.start+(moving?delta:0),c.duration,c.sourceIn,c.sourceDuration};
        if(moving&&TimelineClipRules::validate(range)!=TimelineClipRules::Error::None){
            setError(error,tr("Group move exceeds Timeline or source bounds."));return false;
        }
        occupied[std::size_t(to)].push_back(range);
    }
    for(auto &ranges:occupied){
        std::sort(ranges.begin(),ranges.end(),[](const auto &a,const auto &b){return a.start<b.start;});
        for(std::size_t i=1;i<ranges.size();++i)
            if(ranges[i].start<ranges[i-1].start+ranges[i-1].duration){
                setError(error,tr("Group move would overlap another clip. No clips changed."));return false;
            }
    }
    return true;
}

void TimelineWidget::updateGroupDrag(const QPointF &position,Qt::KeyboardModifiers modifiers)
{
    if(!groupDragged_ && (position-origin).manhattanLength()<QApplication::startDragDistance())return;
    groupDragged_=true;
    qint64 first=maxTime,last=0;
    for(const auto &track:std::as_const(tracks))for(const auto &c:track.clips)
        if(groupIds_.contains(c.id)){first=qMin(first,c.start);last=qMax(last,c.start+c.duration);}
    const qint64 raw=qRound64(qBound<qreal>(-maxTime,(position.x()-origin.x())*1000/scale,maxTime));
    groupDelta_=qBound<qint64>(-first,raw,maxTime-last);
    dragTargetTrack=trackAt(qRound(position.y()));
    groupShift_=dragTargetTrack<0?0:dragTargetTrack-selectedTrack;
    snapGuide=-1;alignmentGuides.clear();
    // Primary clip edges snap to external targets; one delta for all clips.
    if(dragTargetTrack>=0 && raw!=0 && !(modifiers&Qt::ShiftModifier)){
        struct Candidate{qint64 distance,edge,offset;};
        std::vector<Candidate> candidates;
        const auto threshold=WfsTimelineView::snapThreshold(scale);
        const auto consider=[&](qint64 edge){
            for(const qint64 moving:{dragOriginal.start+groupDelta_,dragOriginal.start+dragOriginal.duration+groupDelta_}){
                const auto offset=edge-moving;
                if(qAbs(offset)<=threshold)candidates.push_back({qAbs(offset),edge,offset});
            }
        };
        consider(0);consider(playhead);
        for(const auto &track:std::as_const(tracks))for(const auto &c:track.clips)
            if(!groupIds_.contains(c.id)){consider(c.start);consider(c.start+c.duration);}
        std::stable_sort(candidates.begin(),candidates.end(),[](const auto &a,const auto &b){return a.distance<b.distance;});
        QSet<qint64> tried;
        for(const auto &c:candidates){
            if(tried.contains(c.offset))continue;
            if(tried.size()>=32)break;
            tried.insert(c.offset);
            if(groupPlacement(groupDelta_+c.offset,groupShift_,nullptr)){
                groupDelta_+=c.offset;snapGuide=c.edge;break;
            }
        }
    }
    dragValid=dragTargetTrack>=0 && groupPlacement(groupDelta_,groupShift_,&dragError);
    if(dragTargetTrack<0)dragError=tr("Drop the selected group inside compatible tracks.");
    update();
}

void TimelineWidget::finishGroupDrag(bool commit)
{
    const auto ids=groupIds_;
    const auto primary=selectionId();
    QString error;
    bool changed=false;
    if(commit && groupDragged_){
        if(!dragValid || !groupPlacement(groupDelta_,groupShift_,&error)){
            if(!dragError.isEmpty())error=dragError;
        }else if(groupDelta_!=0 || groupShift_!=0){
            auto next=tracks;
            if(groupShift_==0){
                for(auto &track:next)for(auto &c:track.clips)if(ids.contains(c.id))c.start+=groupDelta_;
            }else{
                for(auto &track:next)for(int i=int(track.clips.size())-1;i>=0;--i)
                    if(ids.contains(track.clips[i].id))track.clips.removeAt(i);
                for(int r=0;r<tracks.size();++r)for(const auto &c:std::as_const(tracks)[r].clips)if(ids.contains(c.id)){
                    Clip moved=c;moved.start+=groupDelta_;moved.color=next[r+groupShift_].color;
                    next[r+groupShift_].clips.append(moved);
                }
            }
            tracks.swap(next);
            for(const auto &track:std::as_const(tracks))for(const auto &c:track.clips)if(ids.contains(c.id))
                duration=qMax(duration,qMin(maxTime,c.start+c.duration+10000));
            selectId(primary);changed=true;
        }
    }
    const bool collapse=commit&&!groupDragged_;
    resetDrag();
    if(changed){recordHistory();setSelectionIds(ids,primary);resizeContent();}
    else {
        if(collapse)selectId(primary);
        emit historyChanged(canUndo(),canRedo());
    }
    update();notifySelection();
    if(underMouse())updatePointerFeedback(mapFromGlobal(QCursor::pos()),QApplication::keyboardModifiers());
    else clearPointerFeedback();
    if(!error.isEmpty())emit editRejected(error);
}


void TimelineWidget::trimScrollTick()
{
    if((mode!=TrimStart && mode!=TrimEnd)||!dragValid||!selectionValid())return;
    auto *area=scrollArea();if(!area)return;
    auto *viewport=area->viewport();auto *bar=area->horizontalScrollBar();
    const auto vp=viewport->mapFromGlobal(trimGlobal_);
    constexpr int band=24;
    if(viewport->width()<band*2 || vp.y()<-band || vp.y()>viewport->height()+band)return;
    const int direction=vp.x()<band?-1:vp.x()>=viewport->width()-band?1:0;
    if(!direction)return;
    const int distance=direction<0?vp.x():viewport->width()-1-vp.x();
    int step=qBound(1,(band-distance)/2+2,18);
    // Legal delta for either trim handle, constrained by the source,
    // project and neighbouring clips on both linked tracks.
    qint64 lower=mode==TrimStart?-dragOriginal.start:1-dragOriginal.duration;
    qint64 upper=mode==TrimStart?dragOriginal.duration-1:maxTime-dragOriginal.start-dragOriginal.duration;
    if(dragOriginal.sourceDuration>0){
        if(mode==TrimStart)lower=qMax(lower,-dragOriginal.sourceIn);
        else upper=qMin(upper,dragOriginal.sourceDuration-dragOriginal.sourceIn-dragOriginal.duration);
    }
    const auto constrain=[&](int r){
        for(const auto &c:std::as_const(tracks)[r].clips){
            if(c.id==dragOriginal.id||c.id==dragOriginal.linkedId)continue;
            if(mode==TrimStart && c.start+c.duration<=dragOriginal.start)
                lower=qMax(lower,c.start+c.duration-dragOriginal.start);
            if(mode==TrimEnd && c.start>=dragOriginal.start+dragOriginal.duration)
                upper=qMin(upper,c.start-dragOriginal.start-dragOriginal.duration);
        }
    };
    if(tracks[selectedTrack].locked)return;
    constrain(selectedTrack);
    if(dragOriginal.linkedId){
        int r=-1,i=-1;if(!locateClip(dragOriginal.linkedId,r,i)||tracks[r].locked)return;
        constrain(r);
    }
    const qreal raw=(mapFromGlobal(trimGlobal_).x()-origin.x())*1000/scale;
    const qreal remaining=direction<0?raw-lower:upper-raw;
    step=qMin(step,qFloor(qMax<qreal>(0,remaining)*scale/1000));
    if(step<=0)return;
    if(direction>0 && bar->maximum()-bar->value()<step){
        const int right=mapFrom(viewport,QPoint(viewport->width()-1,0)).x();
        trimViewEnd_=qMax(trimViewEnd_,xToTime(right+step+band+1));
        resizeContent();
    }
    const int before=bar->value();
    bar->setValue(before+direction*step);
    if(bar->value()!=before)updateDrag(mapFromGlobal(trimGlobal_),trimModifiers_);
}

void TimelineWidget::mouseMoveEvent(QMouseEvent *event)
{
    if(mode==Idle){updatePointerFeedback(event->position(),event->modifiers());event->accept();return;}
    if (!(event->buttons() & Qt::LeftButton)) return;
    if(mode==Marquee){updateMarquee(event->position());event->accept();return;}
    if(mode==TrimStart||mode==TrimEnd){trimGlobal_=event->globalPosition().toPoint();trimModifiers_=event->modifiers();}
    if (mode == Scrub) {
        playhead = qMin(duration, xToTime(event->position().x()));
        syncAnimationPanelTime();
        emit scrubRequested(playhead); update(); event->accept(); return;
    }
    updateDrag(event->position(), event->modifiers()); event->accept();
}

void TimelineWidget::resetDrag()
{
    if(trimScrollTimer_)trimScrollTimer_->stop();trimViewEnd_=0;
    marqueeRect_=QRect();marqueePrevious_.clear();marqueeGap_.reset();marqueeMoved_=false;
    groupDelta_=0;groupShift_=0;groupDragged_=false;
    mode = Idle; dragTargetTrack = -1; dragValid = false; dragError.clear(); snapGuide=-1; alignmentGuides.clear();
}

void TimelineWidget::endDrag(bool commit)
{
    if(mode==MoveClip && !groupIds_.isEmpty()){finishGroupDrag(commit);return;}
    if(mode==Marquee){
        const bool gapClick=commit&&!marqueeMoved_&&!marqueeAdd_;
        const int track=trackAt(qRound(origin.y()));const auto at=xToTime(origin.x());
        if(!commit){
            setSelectionIds(marqueePrevious_,marqueePrimary_);
            if(!marqueePrimary_){selectedTrack=marqueeTrack_;selectedClip=-1;selectedGap_=marqueeGap_;}
        }
        resetDrag();emit historyChanged(canUndo(),canRedo());
        if(gapClick)selectGapAt(track,at);
        else {update();notifySelection();}
        return;
    }
    const bool expanded=trimViewEnd_>0;
    const bool editing = mode == MoveClip || mode == TrimStart || mode == TrimEnd;
    bool changed = false;
    QString rejection;
    if (editing && commit && selectionValid()) {
        QString error;
        if (tracks[selectedTrack].clips[selectedClip].id != dragOriginal.id)
            rejection = tr("The selected clip changed during the drag.");
        else if (!dragValid || !validPlacement(dragPreview, dragTargetTrack, dragOriginal.id, &error) ||
                 !linkedPlacement(dragPreview,dragTargetTrack,&error))
            rejection = !dragError.isEmpty() ? dragError : error;
        else {
            changed = selectedTrack != dragTargetTrack || dragPreview.start != dragOriginal.start ||
                      dragPreview.duration != dragOriginal.duration || dragPreview.sourceIn != dragOriginal.sourceIn;
            if (changed) {
                applyLinkedTiming(dragPreview);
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
    else {if(expanded)resizeContent();emit historyChanged(canUndo(),canRedo());}
    update(); notifySelection();
    if(underMouse())updatePointerFeedback(mapFromGlobal(QCursor::pos()),QApplication::keyboardModifiers());
    else clearPointerFeedback();
    if (!rejection.isEmpty()) emit editRejected(rejection);
}

void TimelineWidget::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton) { QWidget::mouseReleaseEvent(event); return; }
    if(mode==Idle){updatePointerFeedback(event->position(),event->modifiers());event->accept();return;}
    if(mode==Marquee){updateMarquee(event->position());endDrag(true);event->accept();return;}
    if (mode == Scrub) {
        playhead = qMin(duration, xToTime(event->position().x()));
        syncAnimationPanelTime();
        emit seekRequested(playhead);
    } else updateDrag(event->position(), event->modifiers());
    endDrag(true); event->accept();
}

bool TimelineWidget::deleteGroup(bool ripple)
{
    if(mode!=Idle || groupIds_.isEmpty() || !selectionValid())return false;
    std::vector<WfsRipple::Track> model;
    model.reserve(std::size_t(tracks.size()));
    for(int t=0;t<tracks.size();++t)model.push_back(rippleTrack(t));
    std::vector<WfsRipple::Id> ids;
    ids.reserve(std::size_t(groupIds_.size()));
    for(const auto id:groupIds_)ids.push_back(id);
    const auto edit=WfsRipple::planSelection(model,ids,ripple);
    if(!edit){
        using E=WfsRipple::Error;
        switch(edit.error){
        case E::Locked:
        case E::LinkedLocked:
            return rejectEdit(tr("Unlock all affected tracks and linked partners. No clips were changed."));
        case E::Overlap:
            return rejectEdit(tr("Ripple Delete would overlap or reorder another clip. No clips were changed."));
        default:
            return rejectEdit(tr("Invalid selection or linked timing. No clips were changed."));
        }
    }
    std::unordered_map<WfsRipple::Id,WfsRipple::Change> changes;
    for(const auto &c:edit.changes)changes.emplace(c.id,c);
    // Stage all removals and moves, preserving the remaining clip payloads
    // (source timing, fades, animation, effects and links). Publish once.
    auto next=tracks;
    for(auto &track:next){
        const auto &before=std::as_const(track.clips);
        if(std::none_of(before.cbegin(),before.cend(),[&](const Clip &c){return changes.count(c.id)!=0;}))continue;
        QVector<Clip> kept;kept.reserve(before.size());
        for(const auto &c:before){
            const auto action=changes.find(c.id);
            if(action!=changes.end() && action->second.remove)continue;
            kept.append(c);
            if(action!=changes.end())kept.last().start=qint64(action->second.start);
        }
        track.clips.swap(kept);
    }
    tracks.swap(next);
    selectedClip=-1;groupIds_.clear();selectedGap_.reset();
    commitEdit();return true;
}

void TimelineWidget::deleteSelectedClip()
{
    if (mode != Idle || !selectionValid()) return;
    if(!groupIds_.isEmpty()){deleteGroup(false);return;}
    if (tracks[selectedTrack].locked) { emit editRejected(tr("Unlock this track before deleting its clip.")); return; }
    const auto id=tracks[selectedTrack].clips[selectedClip].linkedId;
    if(id){int t=-1,i=-1;if(!locateClip(id,t,i) || tracks[t].locked){emit editRejected(tr("Unlock both linked tracks before deleting."));return;}
        tracks[t].clips.removeAt(i);}
    tracks[selectedTrack].clips.removeAt(selectedClip);
    selectedClip = -1;
    recordHistory(); update(); notifySelection();
}

void TimelineWidget::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape && mode != Idle) {
        endDrag(false); event->accept(); return;
    }
    if(event->key()==Qt::Key_Escape && cutMode_){setCutMode(false);event->accept();return;}
    if (event->matches(QKeySequence::Undo)) { undo(); event->accept(); return; }
    if (event->matches(QKeySequence::Redo) ||
        (event->key() == Qt::Key_Y && event->modifiers() == Qt::ControlModifier)) {
        redo(); event->accept(); return;
    }
    if (event->matches(QKeySequence::Copy)) { copySelectedClip(); event->accept(); return; }
    // Shift+Delete is also a platform-standard Cut shortcut. The Timeline's
    // explicit Ripple Delete binding takes precedence; Ctrl+X still cuts.
    if (event->key()==Qt::Key_Delete && event->modifiers()==Qt::ShiftModifier) { rippleDeleteSelectedClip(); event->accept(); return; }
    if (event->matches(QKeySequence::Cut)) { cutSelectedClip(); event->accept(); return; }
    if (event->matches(QKeySequence::Paste)) { pasteClip(); event->accept(); return; }
    if (event->key()==Qt::Key_D && event->modifiers()==Qt::ControlModifier) { duplicateSelectedClip(); event->accept(); return; }
    if(event->key()==Qt::Key_S && event->modifiers()==Qt::NoModifier){
        if(!event->isAutoRepeat())toggleCutMode();
        event->accept();return;
    }
    if (event->key() == Qt::Key_Delete || event->key() == Qt::Key_Backspace) {
        if (selectionValid()) { deleteSelectedClip(); event->accept(); return; }
    }
    QWidget::keyPressEvent(event);
}

void TimelineWidget::contextMenuEvent(QContextMenuEvent *event)
{
    suspendFollow("timeline-menu");
    if (mode != Idle) endDrag(false);
    const int track=trackAt(event->pos().y());
    const int clip=clipAt(event->pos().x(),event->pos().y());
    if (track<0) { QWidget::contextMenuEvent(event); return; }
    setFocus(Qt::MouseFocusReason);
    if (clip<0) {
        if(event->pos().x()>=labelW)selectGapAt(track,xToTime(event->pos().x()));
        else selectTrack(track);
        QMenu menu(this);
        QAction *rippleGap=nullptr;
        const auto gap=selectedGap_;
        if(gap){
            rippleGap=menu.addAction(tr("Ripple Delete"));
            rippleGap->setShortcut(QKeySequence(QStringLiteral("Shift+Delete")));
            rippleGap->setEnabled(!tracks[track].locked);
            menu.addSeparator();
        }
        auto *add=menu.addMenu(tr("Add Track"));
        for (const auto *kind : {"Video","Audio","Spectrum","Overlay"}) {
            const QString type=QString::fromLatin1(kind);
            connect(add->addAction(type),&QAction::triggered,this,[this,type]{addTypedTrack(type);});
        }
        menu.addSeparator();
        auto *rename=menu.addAction(tr("Rename Track..."));
        auto *remove=menu.addAction(tr("Delete Track..."));
        auto *up=menu.addAction(tr("Move Track Up"));
        auto *down=menu.addAction(tr("Move Track Down"));
        const bool unlocked=!tracks[track].locked;
        rename->setEnabled(unlocked);remove->setEnabled(unlocked && tracks.size()>1);
        up->setEnabled(unlocked && track>0 && !tracks[track-1].locked);
        down->setEnabled(unlocked && track+1<tracks.size() && !tracks[track+1].locked);
        auto *lockAction=menu.addAction(unlocked?tr("Lock Track"):tr("Unlock Track"));
        auto *visibleAction=menu.addAction(tracks[track].visible?tr("Hide Track"):tr("Show Track"));
        QAction *audioAction=nullptr,*soloAction=nullptr,*volumeAction=nullptr;
        if (tracks[track].kind=="Audio"){
            audioAction=menu.addAction(tracks[track].enabled?tr("Mute Audio Track"):tr("Unmute Audio Track"));
            soloAction=menu.addAction(tracks[track].solo?tr("Disable Solo"):tr("Solo Audio Track"));
            soloAction->setEnabled(unlocked);
        }
        if(tracks[track].kind=="Audio" || tracks[track].kind=="Video"){
            volumeAction=menu.addAction(tr("Volume (%1%)...").arg(tracks[track].volume));
            volumeAction->setEnabled(unlocked);
        }
        menu.addSeparator();
        auto *paste=menu.addAction(tr("Paste Clip at Playhead")); paste->setShortcut(QKeySequence::Paste);
        paste->setEnabled(unlocked && clipboardValid);
        QAction *chosen=menu.exec(event->globalPos());
        // Submenu actions add directly; no further action after a dismissed menu.
        if(chosen&&chosen==rippleGap&&gap)rippleDeleteGap(track,gap->start);
        else if (chosen==rename) {
            bool ok=false;
            const auto label=QInputDialog::getText(this,tr("Rename Track"),tr("Track name:"),QLineEdit::Normal,tracks[track].name,&ok);
            if (ok) renameTrack(track,label);
        } else if (chosen==remove) {
            if (QMessageBox::question(this,tr("Delete Track"),
                tr("Delete this track and its %1 clip(s)? Media files are not deleted.").arg(tracks[track].clips.size()),
                QMessageBox::Yes|QMessageBox::No,QMessageBox::No)==QMessageBox::Yes) removeTrack(track);
        } else if (chosen==up) moveTrack(track,track-1);
        else if (chosen==down) moveTrack(track,track+1);
        else if (chosen==paste) pasteClip();
        else if(chosen && chosen==soloAction)toggleTrackSolo(track);
        else if(chosen && chosen==volumeAction){
            bool ok=false;const int volume=QInputDialog::getInt(this,tr("Track Volume"),tr("Volume (%)"),
                tracks[track].volume,0,200,1,&ok);
            if(ok)setTrackVolume(track,volume);
        }
        else if (chosen && (chosen==lockAction || chosen==visibleAction || chosen==audioAction)) {
            if (chosen==lockAction) tracks[track].locked=!tracks[track].locked;
            else if (chosen==visibleAction) tracks[track].visible=!tracks[track].visible;
            else tracks[track].enabled=!tracks[track].enabled;
            commitEdit();
        }
        event->accept(); return;
    }
    // Right-click inside the existing selection must not collapse it.
    if(!groupIds_.isEmpty() && groupIds_.contains(tracks[track].clips[clip].id)){
        const auto ids=groupIds_;
        QMenu menu(this);
        auto *remove=menu.addAction(tr("Delete Selected Clips"));
        remove->setShortcut(QKeySequence::Delete);
        auto *ripple=menu.addAction(tr("Ripple Delete Selected Clips"));
        ripple->setShortcut(QKeySequence(QStringLiteral("Shift+Delete")));
        const auto *chosen=menu.exec(event->globalPos());
        if(mode==Idle && groupIds_==ids){
            if(chosen==remove)deleteGroup(false);
            else if(chosen==ripple)deleteGroup(true);
        }
        event->accept();return;
    }
    selectClip(track,clip);
    QMenu menu(this);
    auto *split=menu.addAction(tr("Split at Playhead"));
    auto *duplicate=menu.addAction(tr("Duplicate Clip")); duplicate->setShortcut(QKeySequence(QStringLiteral("Ctrl+D")));
    menu.addSeparator();
    auto *copy=menu.addAction(tr("Copy Clip")); copy->setShortcut(QKeySequence::Copy);
    auto *cut=menu.addAction(tr("Cut Clip")); cut->setShortcut(QKeySequence::Cut);
    auto *paste=menu.addAction(tr("Paste Clip at Playhead")); paste->setShortcut(QKeySequence::Paste);
    menu.addSeparator();
    auto *remove=menu.addAction(tr("Delete Clip")); remove->setShortcut(QKeySequence::Delete);
    auto *ripple=menu.addAction(tr("Ripple Delete (Track + Linked Clips)")); ripple->setShortcut(QKeySequence(QStringLiteral("Shift+Delete")));
    const bool unlocked=!tracks[track].locked;
    const Clip c=tracks[track].clips[clip];
    split->setEnabled(unlocked && playhead>c.start && playhead<c.start+c.duration);
    duplicate->setEnabled(unlocked); cut->setEnabled(unlocked); paste->setEnabled(unlocked && clipboardValid);
    remove->setEnabled(unlocked); ripple->setEnabled(unlocked);
    QAction *fadeAction=nullptr,*detachAction=nullptr,*restoreAudioAction=nullptr,*effectAction=nullptr;
    if(!c.effectType.isEmpty()){
        effectAction=menu.addAction(tr("Edit Effect Properties..."));effectAction->setEnabled(unlocked);
    }
    if(tracks[track].kind=="Audio"){
        fadeAction=menu.addAction(tr("Audio Fade In / Out..."));fadeAction->setEnabled(unlocked);
    }else if(tracks[track].kind=="Video"){
        detachAction=menu.addAction(tr("Detach Audio"));
        detachAction->setEnabled(unlocked && !c.audioDetached && !c.sourcePath.isEmpty() && c.sourceDuration>0);
        if(c.audioDetached && !c.linkedId){restoreAudioAction=menu.addAction(tr("Restore Embedded Audio"));restoreAudioAction->setEnabled(unlocked);}
    }
    QAction *unlinkAction=nullptr;
    if(tracks[track].kind=="Video" || tracks[track].kind=="Audio"){
        unlinkAction=menu.addAction(tr("Unlink"));unlinkAction->setEnabled(canUnlinkSelected());
    }
    QAction *animationAction=nullptr;
    if(!c.effectType.isEmpty() || (tracks[track].kind=="Video" && !c.sourcePath.isEmpty())){
        animationAction=menu.addAction(c.effectType.isEmpty()?tr("Video Transform / Transition / Keyframes..."):tr("Effect Keyframes..."));
        animationAction->setEnabled(unlocked);
    }
    const auto selectedId=selectionId();
    auto *chosen=menu.exec(event->globalPos());
    if(chosen && chosen==unlinkAction && selectionId()==selectedId)unlinkSelected();
    else if(chosen && chosen==animationAction && selectionId()==selectedId){
        showSelectedAnimationControls();
    }else if(chosen && chosen==effectAction && selectionId()==selectedId){
        emit editEffectRequested(c.id,c.effectType,c.name,c.effectProperties);
    }else if(chosen && chosen==fadeAction && selectionId()==selectedId && selectionValid()){
        bool ok=false;const int limit=int(c.duration);
        const int in=QInputDialog::getInt(this,tr("Audio Fade In"),tr("Fade in (ms)"),
            int(qMin(c.fadeIn,c.duration)),0,limit,1,&ok);
        if(ok){
            const int out=QInputDialog::getInt(this,tr("Audio Fade Out"),tr("Fade out (ms)"),
                int(qMin(c.fadeOut,c.duration)),0,limit,1,&ok);
            if(ok && selectionId()==selectedId)setSelectedAudioFades(in,out);
        }
    }else if(chosen && chosen==detachAction && selectionId()==selectedId)detachSelectedAudio();
    else if(chosen && chosen==restoreAudioAction && selectionId()==selectedId && selectionValid() && !tracks[selectedTrack].locked){
        tracks[selectedTrack].clips[selectedClip].audioDetached=false;commitEdit();
    }
    else if (chosen==split) splitSelectedClip();
    else if (chosen==duplicate) duplicateSelectedClip();
    else if (chosen==copy) copySelectedClip();
    else if (chosen==cut) cutSelectedClip();
    else if (chosen==paste) pasteClip();
    else if (chosen==remove) deleteSelectedClip();
    else if (chosen==ripple) rippleDeleteSelectedClip();
    event->accept();
}

void TimelineWidget::hideEvent(QHideEvent *event)
{
    closeAnimationPanel();
    if (mode != Idle) endDrag(false);
    clearPointerFeedback();QWidget::hideEvent(event);
}

void TimelineWidget::leaveEvent(QEvent *event)
{
    clearPointerFeedback();QWidget::leaveEvent(event);
}
bool TimelineWidget::event(QEvent *event)
{
    if ((event->type() == QEvent::WindowDeactivate || event->type() == QEvent::UngrabMouse) && mode != Idle)
        endDrag(false);
    if(event->type()==QEvent::WindowDeactivate)clearPointerFeedback();
    const bool result=QWidget::event(event);
    if(mode==Idle && (event->type()==QEvent::Enter || event->type()==QEvent::Move ||
       event->type()==QEvent::Resize) && underMouse())updatePointerFeedback(mapFromGlobal(QCursor::pos()),QApplication::keyboardModifiers());
    return result;
}
