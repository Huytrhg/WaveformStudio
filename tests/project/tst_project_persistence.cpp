#include "projectdocument.h"
#include "effectprojectstate.h"
#include "timelinewidget.h"
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QTemporaryDir>
#include <QDir>
#include <QScrollArea>
#include <QScrollBar>
#include <QImage>
#include <QToolButton>
#include <QPushButton>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QComboBox>
#include <QtTest>
using namespace WfsProject;
namespace {
WfsWaveform::Ptr constantWaveform(int durationMs,int magnitude){
    const auto frames=qint64(durationMs)*WfsWaveform::FramesPerMs;
    const unsigned sample=unsigned(magnitude==32768?-32768:magnitude)&65535;
    std::vector<unsigned char> pcm(std::size_t(frames*4));
    for(std::size_t i=0;i<pcm.size();i+=2){pcm[i]=sample&255;pcm[i+1]=sample>>8;}
    WfsWaveform::Builder builder(frames);
    if(!builder.append(pcm.data(),pcm.size()))return {};
    return builder.finish();
}
void put(const QString &p) { QFile f(p); if (f.open(QIODevice::WriteOnly)) f.write("source bytes"); }
QByteArray bytes(const QString &p) { QFile f(p); if (!f.open(QIODevice::ReadOnly)) return {}; return f.readAll(); }
Document sample(const QString &dir) {
    auto d=emptyDocument();const auto path=QDir(dir).filePath("source.mp4");put(path);
    Clip c;c.id=1;c.name="Sample";c.path=path.toStdString();c.color="#ff123456";c.timing={5000,20000,5000,30000};
    d.timeline.tracks[0].clips.push_back(c);d.timeline.selectedId=1;d.timeline.zoom=96;d.timeline.playhead=6000;
    d.media.push_back({"Sample",c.path,"Video",30000});d.previewPath=c.path;d.previewPosition=10000;return d;
}
QJsonObject root(const Document &d,const QString &p){return QJsonDocument::fromJson(encode(d,p)).object();}
void replaceClip(QJsonObject &r,const QJsonObject &clip){
    auto t=r["timeline"].toObject();auto tracks=t["tracks"].toArray();auto track=tracks[0].toObject();
    auto clips=track["clips"].toArray();clips[0]=clip;track["clips"]=clips;tracks[0]=track;t["tracks"]=tracks;r["timeline"]=t;
}
QJsonObject firstClip(const QJsonObject &r){return r["timeline"].toObject()["tracks"].toArray()[0].toObject()["clips"].toArray()[0].toObject();}
}
class ProjectPersistenceTest : public QObject {
    Q_OBJECT
private slots:
    void resourceSnapshotIsReadOnly(){
        QTemporaryDir dir;QVERIFY(dir.isValid());auto doc=sample(dir.path());QString error;
        auto &clip=doc.timeline.tracks[0].clips[0];
        clip.animation.curves["VideoScale"]={{0,100,0},{10000,120,0}};
        TimelineWidget timeline;
        QVERIFY2(timeline.restoreProjectTimeline(doc.timeline,&error),qPrintable(error));
        const auto waveform=constantWaveform(4000,16384);QVERIFY(waveform);
        timeline.setWaveform(QString::fromStdString(clip.path),waveform);
        auto initial=timeline.resourceSnapshot();
        QCOMPARE(initial.value("tracks").toInteger(),qint64(doc.timeline.tracks.size()));
        QCOMPARE(initial.value("clips").toInteger(),qint64(1));
        QCOMPARE(initial.value("keyframes").toInteger(),qint64(2));
        QCOMPARE(initial.value("clipEndMs").toInteger(),qint64(25000));
        QCOMPARE(initial.value("waveformSources").toInteger(),qint64(1));
        QCOMPARE(initial.value("waveformPayloadBytes").toInteger(),qint64(waveform->payloadBytes()));
        QCOMPARE(initial.value("waveformBaseBins").toInteger(),qint64(800));
        QCOMPARE(initial.value("historyStates").toInteger(),qint64(1));
        QCOMPARE(initial.value("historyClipRefs").toInteger(),qint64(1));
        QVERIFY(!timeline.canUndo());
        QVERIFY2(timeline.setSelectedClipTiming(6000,19000,&error),qPrintable(error));
        const auto changed=timeline.resourceSnapshot();
        QCOMPARE(changed.value("historyStates").toInteger(),qint64(2));
        QCOMPARE(changed.value("historyClipRefs").toInteger(),qint64(2));
        QCOMPARE(changed.value("clips").toInteger(),qint64(1));
        QCOMPARE(changed.value("keyframes").toInteger(),qint64(1));
        QCOMPARE(changed.value("storedKeyframes").toInteger(),qint64(2));
        for(int i=0;i<3;++i)QCOMPARE(timeline.resourceSnapshot(),changed);
        QVERIFY(timeline.canUndo());QVERIFY(!timeline.canRedo());
        timeline.undo();QVERIFY(timeline.canRedo());
        const auto undone=timeline.resourceSnapshot();
        QCOMPARE(undone.value("historyStates").toInteger(),qint64(2));
        QCOMPARE(undone.value("historyIndex").toInteger(),qint64(0));
        QCOMPARE(timeline.selectedClipProperties().start,qint64(5000));
        timeline.clearWaveforms();
        QCOMPARE(timeline.resourceSnapshot().value("waveformPayloadBytes").toInteger(),qint64(0));
        QVERIFY(timeline.canRedo());
    }
    void linesOptionalProperties(){
        auto old=WfsEffects::propertiesForStorage(WfsEffects::defaultProperties());
        QVERIFY(!old.contains("LinesPoints"));QVERIFY(!old.contains("LinesColorA"));
        QVERIFY(!old.contains("LinesColorMode"));
        QString error;QVERIFY2(WfsEffects::validate(old,&error),qPrintable(error));
        auto restored=WfsEffects::withSpectrumSensitivityDefault(old);
        QCOMPARE(restored.value("LinesPoints").toInt(),64);
        QCOMPARE(restored.value("LinesColorMode").toInt(),0);
        QCOMPARE(restored.value("LinesColorB").toString(),QStringLiteral("#ffffe600"));
        restored.insert("LinesPoints",160);restored.insert("LinesBumpCount",1);
        restored.insert("LinesColorA","#ff123456");restored.insert("LinesColorMode",1);
        QVERIFY2(WfsEffects::validate(restored,&error),qPrintable(error));
        const auto stored=WfsEffects::propertiesForStorage(restored);
        QCOMPARE(WfsEffects::withSpectrumSensitivityDefault(stored),restored);
        auto invalid=restored;invalid.insert("LinesColorMode",2);QVERIFY(!WfsEffects::validate(invalid,&error));
        restored.insert("LinesPoints",161);QVERIFY(!WfsEffects::validate(restored,&error));
    }
    void roundTripAndUndo() {
        QTemporaryDir dir;QVERIFY(dir.isValid());auto original=sample(dir.path());QString error;
        const QString p=dir.filePath("project.wfsproject");Document loaded;
        QVERIFY2(write(p,original,&error),qPrintable(error));QVERIFY2(read(p,&loaded,&error),qPrintable(error));
        QCOMPARE(contentFingerprint(original),contentFingerprint(loaded));
        TimelineWidget timeline;QVERIFY(timeline.restoreProjectTimeline(loaded.timeline,&error));
        QVERIFY(!timeline.canUndo());QVERIFY(!timeline.canRedo());
        QCOMPARE(timeline.selectedClipProperties().sourceIn,qint64(5000));
        QCOMPARE(timeline.selectedClipProperties().end,qint64(25000));
        QCOMPARE(timeline.projectTimeline().zoom,96.0);
        QVERIFY(timeline.setSelectedClipTiming(6000,19000,&error));QVERIFY(timeline.canUndo());timeline.undo();
        QCOMPARE(timeline.selectedClipProperties().start,qint64(5000));timeline.redo();
        QCOMPARE(timeline.selectedClipProperties().start,qint64(6000));
        auto invalid=loaded.timeline;invalid.tracks[0].clips[0].timing.duration=-1;
        const auto before=timeline.selectedClipProperties();QVERIFY(!timeline.restoreProjectTimeline(invalid,&error));
        QCOMPARE(timeline.selectedClipProperties().start,before.start);
        loaded.timeline.tracks[0].locked=true;loaded.timeline.tracks[0].visible=false;
        QVERIFY(timeline.restoreProjectTimeline(loaded.timeline,&error));
        QVERIFY(timeline.selectedClipProperties().locked);QVERIFY(!timeline.setSelectedClipTiming(0,1000,&error));
        QVERIFY(!timeline.projectTimeline().tracks[0].visible);
    }
    void malformedIsTransactional() {
        QTemporaryDir dir;auto doc=sample(dir.path());auto r=root(doc,dir.filePath("p.wfsproject"));
        Document unchanged=doc;QString error;
        const auto reject=[&](const QJsonObject &bad){
            const bool ok=decode(QJsonDocument(bad).toJson(),dir.filePath("p.wfsproject"),&unchanged,&error);
            return !ok&&!error.isEmpty()&&contentFingerprint(unchanged)==contentFingerprint(doc);
        };
        auto b=r;b["version"]=2;QVERIFY(reject(b));b=r;b["media"]=true;QVERIFY(reject(b));
        b=r;b.remove("preview");QVERIFY(reject(b));
        auto c=firstClip(r);c["duration"]=1.5;b=r;replaceClip(b,c);QVERIFY(reject(b));
        c=firstClip(r);c["id"]=1;b=r;replaceClip(b,c);QVERIFY(reject(b));
        c=firstClip(r);c["sourceIn"]=-1;b=r;replaceClip(b,c);QVERIFY(reject(b));
        c=firstClip(r);c["duration"]=26000;b=r;replaceClip(b,c);QVERIFY(reject(b));
        c=firstClip(r);c.remove("color");b=r;replaceClip(b,c);QVERIFY(reject(b));
        QVERIFY(!decode("not JSON",dir.filePath("p.wfsproject"),&unchanged,&error));
        QCOMPARE(contentFingerprint(unchanged),contentFingerprint(doc));
    }
    void writeFailureKeepsPreviousAndProtectsMedia() {
        QTemporaryDir dir;auto doc=sample(dir.path());const auto p=dir.filePath("p.wfsproject");QString error;
        QVERIFY(write(p,doc,&error));const auto old=bytes(p);auto bad=doc;bad.timeline.tracks[0].clips[0].timing.duration=-1;
        QVERIFY(!write(p,bad,&error));QCOMPARE(bytes(p),old);
        const auto source=QString::fromStdString(doc.previewPath);const auto oldSource=bytes(source);
        QVERIFY(!write(source,doc,&error));QCOMPARE(bytes(source),oldSource);
        QVERIFY(!write(dir.path(),doc,&error));QCOMPARE(bytes(p),old);
    }
    void pathsRelocateAndMissingAreRetained() {
        QTemporaryDir a,b;auto doc=sample(a.path());QString error;Document decoded;
        const auto json=encode(doc,a.filePath("p.wfsproject"));put(b.filePath("source.mp4"));
        QVERIFY(decode(json,b.filePath("p.wfsproject"),&decoded,&error));
        QCOMPARE(QString::fromStdString(decoded.previewPath),b.filePath("source.mp4"));
        QVERIFY(QFile::remove(b.filePath("source.mp4")));
        QVERIFY(decode(json,b.filePath("p.wfsproject"),&decoded,&error));
        QCOMPARE(QString::fromStdString(decoded.previewPath),a.filePath("source.mp4"));
        QVERIFY(QFile::remove(a.filePath("source.mp4")));
        QVERIFY(decode(json,b.filePath("p.wfsproject"),&decoded,&error));QCOMPARE(missingSources(decoded).size(),1);
        QVERIFY(!decoded.timeline.tracks[0].clips[0].path.empty());
    }
    void relinkUpdatesEveryReferenceAndRoundTrips() {
        QTemporaryDir dir;QVERIFY(dir.isValid());auto doc=sample(dir.path());QString error;
        const QString old=QString::fromStdString(doc.previewPath);
        const QString moved=dir.filePath("relocated.mp4");
        QVERIFY(QFile::rename(old,moved));
        auto second=doc.timeline.tracks[0].clips[0];second.id=2;second.timing.start=30000;
        doc.timeline.tracks[0].clips.push_back(second);
        doc.timeline.tracks[0].locked=true;
        const auto oldTiming=doc.timeline.tracks[0].clips[0].timing;
        QCOMPARE(missingSources(doc).size(),1);
        QVERIFY2(relinkMissingSource(doc,old,moved,&error),qPrintable(error));
        QVERIFY(missingSources(doc).isEmpty());
        QCOMPARE(QString::fromStdString(doc.media[0].path),moved);
        QCOMPARE(QString::fromStdString(doc.previewPath),moved);
        QCOMPARE(QString::fromStdString(doc.timeline.tracks[0].clips[0].path),moved);
        QCOMPARE(QString::fromStdString(doc.timeline.tracks[0].clips[1].path),moved);
        QCOMPARE(doc.timeline.tracks[0].clips[0].timing.start,oldTiming.start);
        QCOMPARE(doc.timeline.tracks[0].clips[0].timing.duration,oldTiming.duration);
        QCOMPARE(doc.timeline.tracks[0].clips[0].timing.sourceIn,oldTiming.sourceIn);
        QCOMPARE(doc.timeline.tracks[0].clips[0].timing.sourceDuration,oldTiming.sourceDuration);
        QCOMPARE(doc.timeline.tracks[0].clips[1].id,std::uint64_t(2));
        QVERIFY(doc.timeline.tracks[0].locked);
        QCOMPARE(doc.timeline.selectedId,std::uint64_t(1));
        QCOMPARE(doc.previewPosition,Time(10000));
        const QString project=dir.filePath("p.wfsproject");
        Document loaded;
        QVERIFY2(write(project,doc,&error),qPrintable(error));
        QVERIFY2(read(project,&loaded,&error),qPrintable(error));
        QCOMPARE(contentFingerprint(doc),contentFingerprint(loaded));
        QCOMPARE(QString::fromStdString(loaded.previewPath),moved);
    }
    void relinkRejectsInvalidTargetsWithoutMutation() {
        QTemporaryDir dir;QVERIFY(dir.isValid());auto doc=sample(dir.path());QString error;
        const QString old=QString::fromStdString(doc.previewPath);
        const QString used=dir.filePath("used.mp4");put(used);
        doc.media.push_back({"Other",used.toStdString(),"Video",30000});
        const QString free=dir.filePath("free.mp4");put(free);
        QVERIFY(!relinkMissingSource(doc,old,free,&error)); // Still online.
        QVERIFY(QFile::remove(old));
        const QString project=dir.filePath("p.wfsproject");put(project);
        const auto before=encode(doc,project);
        for(const QString &target : QStringList{QString(),dir.path(),old,used,project}) {
            QVERIFY(!relinkMissingSource(doc,old,target,&error));
            QVERIFY(!error.isEmpty());
            QCOMPARE(encode(doc,project),before);
        }
        QVERIFY(!relinkMissingSource(doc,dir.filePath("unreferenced.mp4"),free,&error));
        QCOMPARE(encode(doc,project),before);
        QVERIFY(relinkMissingSource(doc,old,free,&error));
        QCOMPARE(QString::fromStdString(doc.media[1].path),used);
    }
    void relinkSupportsRemovedMediaAndPreviewOnly() {
        QTemporaryDir dir;QVERIFY(dir.isValid());auto doc=sample(dir.path());QString error;
        const QString old=QString::fromStdString(doc.previewPath);
        const QString moved=dir.filePath("relocated.mp4");
        QVERIFY(QFile::rename(old,moved));
        doc.media.clear();doc.previewPath.clear();doc.previewPosition=0;
        QVERIFY(relinkMissingSource(doc,old,moved,&error)); // Timeline-only source.
        QVERIFY(doc.media.empty());
        QCOMPARE(QString::fromStdString(doc.timeline.tracks[0].clips[0].path),moved);
        auto preview=emptyDocument();preview.previewPath=old.toStdString();
        QVERIFY(relinkMissingSource(preview,old,moved,&error));
        QVERIFY(preview.media.empty());
        QCOMPARE(QString::fromStdString(preview.previewPath),moved);
    }
    void effectsRoundTripAndFingerprint() {
        QTemporaryDir dir;QVERIFY(dir.isValid());auto doc=sample(dir.path());QString error;
        const QString path=dir.filePath("effects.wfsproject");
        auto state=WfsEffects::defaultProperties();
        state["VisualMode"]=4;state["GlowRadius"]=73;state["BokehEnabled"]=1;
        state["BokehColor"]="#ff123456";state["ParticlesEnabled"]=1;state["AudioShakeEnabled"]=1;
        state["SpectrumGradient"]=QJsonArray{
            QJsonObject{{"position",0.0},{"color","#ff123456"}},
            QJsonObject{{"position",0.375},{"color","#ffeeddcc"}},
            QJsonObject{{"position",1.0},{"color","#ff445566"}}};
        QVERIFY2(WfsEffects::validate(state,&error),qPrintable(error));
        auto old=doc;
        doc.effectsJson=QJsonDocument(state).toJson(QJsonDocument::Compact).toStdString();
        QVERIFY(contentFingerprint(old)!=contentFingerprint(doc));
        QVERIFY2(write(path,doc,&error),qPrintable(error));
        Document loaded;QVERIFY2(read(path,&loaded,&error),qPrintable(error));
        QCOMPARE(root(loaded,path).value("version").toInt(),EffectSchemaVersion);
        QVERIFY(QJsonDocument::fromJson(QByteArray::fromStdString(loaded.effectsJson)).object()==state);
        QCOMPARE(contentFingerprint(loaded),contentFingerprint(doc));
        QVERIFY(decode(encode(old,path),path,&loaded,&error));QVERIFY(loaded.effectsJson.empty());
    }
    void spectrumSensitivityCompatibility() {
        QTemporaryDir dir;QVERIFY(dir.isValid());QString error;
        const QString path=dir.filePath("sensitivity.wfsproject");
        auto doc=sample(dir.path());auto state=WfsEffects::defaultProperties();
        QCOMPARE(state.value("SpectrumSensitivity").toInt(),50);
        auto legacy=state;legacy.remove("SpectrumSensitivity");
        QVERIFY(WfsEffects::validate(legacy,&error));
        for(const auto &invalid:{QJsonValue(-1),QJsonValue(101),QJsonValue(50.5),QJsonValue(true),QJsonValue("50"),QJsonValue(QJsonValue::Null)}){
            auto bad=state;bad.insert("SpectrumSensitivity",invalid);
            QVERIFY(!WfsEffects::validate(bad,&error));
        }
        auto bad=legacy;bad.remove("HeightPercent");
        QVERIFY(!WfsEffects::validate(bad,&error));
        bad=legacy;bad["UnknownProperty"]=50;
        QVERIFY(!WfsEffects::validate(bad,&error));
        doc.effectsJson=QJsonDocument(legacy).toJson(QJsonDocument::Compact).toStdString();
        TimelineWidget timeline;QVERIFY(timeline.restoreProjectTimeline(doc.timeline,&error));
        QVERIFY(timeline.addEffectClip("Spectrum","A",legacy,0,5000,2));
        const auto first=timeline.selectedEffectProperties();QVERIFY(first.valid);
        auto fast=state;fast["SpectrumSensitivity"]=100;
        QVERIFY(timeline.addEffectClip("Spectrum","B",fast,5000,5000,2));
        const auto second=timeline.selectedEffectProperties();QVERIFY(second.valid);
        doc.timeline=timeline.projectTimeline();
        auto old=root(doc,path);
        QVERIFY(!old.value("effects").toObject().contains("SpectrumSensitivity"));
        const auto clips=old.value("timeline").toObject().value("tracks").toArray().at(2).toObject().value("clips").toArray();
        QVERIFY(!clips.at(0).toObject().value("effectProperties").toObject().contains("SpectrumSensitivity"));
        QCOMPARE(clips.at(1).toObject().value("effectProperties").toObject().value("SpectrumSensitivity").toInt(),100);
        Document loaded;QVERIFY2(decode(encode(doc,path),path,&loaded,&error),qPrintable(error));
        QCOMPARE(QJsonDocument::fromJson(QByteArray::fromStdString(loaded.effectsJson)).object().value("SpectrumSensitivity").toInt(),50);
        QCOMPARE(contentFingerprint(doc),contentFingerprint(loaded));
        QVERIFY(timeline.restoreProjectTimeline(loaded.timeline,&error));
        timeline.selectClip(2,0);
        QCOMPARE(timeline.selectedEffectProperties().properties.value("SpectrumSensitivity").toInt(),50);
        auto slow=state;slow["SpectrumSensitivity"]=0;
        QVERIFY(timeline.setEffectClipProperties(first.id,slow));
        timeline.selectClip(2,1);
        QCOMPARE(timeline.selectedEffectProperties().properties.value("SpectrumSensitivity").toInt(),100);
        timeline.undo();timeline.selectClip(2,0);
        QCOMPARE(timeline.selectedEffectProperties().properties.value("SpectrumSensitivity").toInt(),50);
        timeline.redo();timeline.selectClip(2,0);
        QCOMPARE(timeline.selectedEffectProperties().properties.value("SpectrumSensitivity").toInt(),0);
        doc.timeline=timeline.projectTimeline();QVERIFY(write(path,doc,&error));
        QVERIFY(read(path,&loaded,&error));
        QVERIFY(timeline.restoreProjectTimeline(loaded.timeline,&error));
        timeline.selectClip(2,0);
        QCOMPARE(timeline.selectedEffectProperties().properties.value("SpectrumSensitivity").toInt(),0);
    }
    void invalidEffectsDoNotReplaceProject() {
        QTemporaryDir dir;QVERIFY(dir.isValid());auto doc=sample(dir.path());QString error;
        const auto state=WfsEffects::defaultProperties();
        doc.effectsJson=QJsonDocument(state).toJson(QJsonDocument::Compact).toStdString();
        const auto path=dir.filePath("p.wfsproject");
        QVERIFY(write(path,doc,&error));const auto original=bytes(path);
        auto saved=root(doc,path);Document unchanged=doc;
        const auto rejects=[&](const QJsonObject &bad){
            auto r=saved;r["effects"]=bad;
            return !decode(QJsonDocument(r).toJson(),path,&unchanged,&error)
                && encode(unchanged,path)==encode(doc,path);
        };
        auto bad=state;bad["VisualMode"]=5;QVERIFY(rejects(bad));
        bad=state;bad["BokehEnabled"]=true;QVERIFY(rejects(bad));
        bad=state;bad["GlowRadius"]=10.5;QVERIFY(rejects(bad));
        bad=state;bad["SolidColor"]="not a color";QVERIFY(rejects(bad));
        bad=state;bad["SpectrumGradient"]=QJsonArray{};QVERIFY(rejects(bad));
        bad=state;bad.remove("OpacityPercent");QVERIFY(rejects(bad));
        bad=state;bad["Unknown"]=1;QVERIFY(rejects(bad));
        bad=state;bad["EdgeGlowGradient"]=QJsonArray{
            QJsonObject{{"position",0.8},{"color","#ffabcdef"}},
            QJsonObject{{"position",0.2},{"color","#ffabcdef"}}};QVERIFY(rejects(bad));
        auto invalid=doc;invalid.effectsJson=QJsonDocument(bad).toJson(QJsonDocument::Compact).toStdString();
        QVERIFY(!write(path,invalid,&error));QCOMPARE(bytes(path),original);
    }
    void typedTrackSchemaAndLegacyMigration() {
        QTemporaryDir dir;QVERIFY(dir.isValid());QString error;
        auto legacy=sample(dir.path());const QString path=dir.filePath("typed.wfsproject");
        Document loaded;
        QVERIFY(decode(encode(legacy,path),path,&loaded,&error));
        TimelineWidget timeline;QVERIFY(timeline.restoreProjectTimeline(loaded.timeline,&error));
        QCOMPARE(timeline.trackKind(0),QString("Video"));QCOMPARE(timeline.trackKind(1),QString("Audio"));
        QVERIFY(timeline.renameTrack(1,"Music"));
        QVERIFY(timeline.moveTrack(1,0));
        auto typed=legacy;typed.timeline=timeline.projectTimeline();
        typed.effectsJson=QJsonDocument(WfsEffects::defaultProperties()).toJson(QJsonDocument::Compact).toStdString();
        QVERIFY2(write(path,typed,&error),qPrintable(error));QVERIFY2(read(path,&loaded,&error),qPrintable(error));
        QCOMPARE(root(loaded,path).value("version").toInt(),TrackSchemaVersion);
        QCOMPARE(QString::fromStdString(loaded.timeline.tracks[0].name),QString("Music"));
        QCOMPARE(QString::fromStdString(loaded.timeline.tracks[0].kind),QString("Audio"));
        QVERIFY(timeline.restoreProjectTimeline(loaded.timeline,&error));
        QCOMPARE(timeline.trackKind(0),QString("Audio"));QVERIFY(!timeline.canUndo());
        QVERIFY(!timeline.pasteClip()); // Clipboard is session-local and reset on Open.
        auto bad=root(typed,path);auto t=bad["timeline"].toObject();auto tracks=t["tracks"].toArray();
        auto track=tracks[0].toObject();track["kind"]="Invalid";tracks[0]=track;t["tracks"]=tracks;bad["timeline"]=t;
        const auto before=encode(loaded,path);
        QVERIFY(!decode(QJsonDocument(bad).toJson(),path,&loaded,&error));QCOMPARE(encode(loaded,path),before);
    }
    void audioSchemaRoundTrip() {
        QTemporaryDir dir;QVERIFY(dir.isValid());QString error;
        auto doc=sample(dir.path());const QString path=dir.filePath("audio.wfsproject");
        TimelineWidget timeline;QVERIFY(timeline.restoreProjectTimeline(doc.timeline,&error));
        timeline.selectClip(0,0);QVERIFY(timeline.detachSelectedAudio());
        QVERIFY(timeline.setTrackVolume(1,60));QVERIFY(timeline.toggleTrackSolo(1));
        QVERIFY(timeline.setSelectedAudioFades(500,1000));
        doc.timeline=timeline.projectTimeline();
        doc.effectsJson=QJsonDocument(WfsEffects::defaultProperties()).toJson(QJsonDocument::Compact).toStdString();
        Document loaded;QVERIFY2(write(path,doc,&error),qPrintable(error));
        QVERIFY2(read(path,&loaded,&error),qPrintable(error));
        QCOMPARE(root(loaded,path).value("version").toInt(),AudioSchemaVersion);
        QCOMPARE(loaded.timeline.tracks[1].volume,60);QVERIFY(loaded.timeline.tracks[1].solo);
        QVERIFY(loaded.timeline.tracks[0].clips[0].audioDetached);
        QCOMPARE(loaded.timeline.tracks[1].clips[0].timing.sourceIn,doc.timeline.tracks[0].clips[0].timing.sourceIn);
        QCOMPARE(loaded.timeline.tracks[1].clips[0].fadeIn,Time(500));
        QCOMPARE(loaded.timeline.tracks[1].clips[0].fadeOut,Time(1000));
        QCOMPARE(contentFingerprint(loaded),contentFingerprint(doc));
        auto bad=root(doc,path);auto t=bad["timeline"].toObject();auto tracks=t["tracks"].toArray();
        auto track=tracks[1].toObject();track["volume"]=201;tracks[1]=track;t["tracks"]=tracks;bad["timeline"]=t;
        const auto before=encode(loaded,path);
        QVERIFY(!decode(QJsonDocument(bad).toJson(),path,&loaded,&error));QCOMPARE(encode(loaded,path),before);
    }
    void effectClipsRoundTripAndEditing() {
        QTemporaryDir dir;QVERIFY(dir.isValid());QString error;
        auto doc=sample(dir.path());const QString path=dir.filePath("effects-v5.wfsproject");
        TimelineWidget timeline;QVERIFY(timeline.restoreProjectTimeline(doc.timeline,&error));
        auto state=WfsEffects::defaultProperties();state["VisualMode"]=4;
        QVERIFY(timeline.addEffectClip("Spectrum","Dancing Particles",state,1000,4000));
        const auto id=timeline.selectedClipProperties().id;
        state["PositionY"]=25;QVERIFY(timeline.setEffectClipProperties(id,state));
        auto changed=timeline.projectTimeline();timeline.undo();
        QVERIFY(timeline.projectTimeline().tracks[2].clips[0].effectJson!=changed.tracks[2].clips[0].effectJson);
        timeline.redo();QVERIFY(timeline.copySelectedClip());
        timeline.selectTrack(0);timeline.setPlayhead(30000);QVERIFY(!timeline.pasteClip());
        QVERIFY(timeline.addEffectClip("Glow","Glow",WfsEffects::defaultProperties(),2000,5000));
        doc.timeline=timeline.projectTimeline();Document loaded;
        QVERIFY2(write(path,doc,&error),qPrintable(error));
        QVERIFY2(read(path,&loaded,&error),qPrintable(error));
        QCOMPARE(root(loaded,path).value("version").toInt(),EffectClipSchemaVersion);
        QCOMPARE(contentFingerprint(doc),contentFingerprint(loaded));
        const auto &c=loaded.timeline.tracks[2].clips[0];
        QCOMPARE(QString::fromStdString(c.effectType),QString("Spectrum"));
        QVERIFY(QJsonDocument::fromJson(QByteArray::fromStdString(c.effectJson)).object()==state);
        QVERIFY(timeline.restoreProjectTimeline(loaded.timeline,&error));QVERIFY(!timeline.canUndo());
        auto bad=root(doc,path);auto t=bad["timeline"].toObject();auto tracks=t["tracks"].toArray();
        auto track=tracks[2].toObject();auto clips=track["clips"].toArray();auto clip=clips[0].toObject();
        clip["effectProperties"]=QJsonObject{};clips[0]=clip;track["clips"]=clips;tracks[2]=track;t["tracks"]=tracks;bad["timeline"]=t;
        const auto before=encode(loaded,path);
        QVERIFY(!decode(QJsonDocument(bad).toJson(),path,&loaded,&error));QCOMPARE(encode(loaded,path),before);
    }
    void effectControlsLiveCommitAndNavigation(){
        QTemporaryDir dir;auto doc=sample(dir.path());QString error;
        QScrollArea area;auto *timeline=new TimelineWidget;
        area.setWidgetResizable(false);area.setWidget(timeline);area.resize(800,260);
        timeline->bindScrollArea(&area);area.show();
        QVERIFY2(timeline->restoreProjectTimeline(doc.timeline,&error),qPrintable(error));
        QSignalSpy seek(timeline,&TimelineWidget::seekRequested),scrub(timeline,&TimelineWidget::scrubRequested);
        timeline->showSelectedAnimationControls();
        auto *panel=timeline->findChild<QDialog *>("wfsEffectControls");QVERIFY(panel&&panel->isVisible());
        auto *scale=panel->findChild<QSpinBox *>("VideoScale.value");
        auto *previous=panel->findChild<QToolButton *>("VideoScale.previous");
        auto *next=panel->findChild<QToolButton *>("VideoScale.next");
        auto *key=panel->findChild<QToolButton *>("VideoScale.key");
        auto *position=panel->findChild<QDoubleSpinBox *>("keyframePosition");
        auto *end=panel->findChild<QPushButton *>("keyframeEnd");
        auto *fade=panel->findChild<QSpinBox *>("transitionIn");
        QVERIFY(scale&&previous&&next&&key&&position&&end&&fade);
        QCOMPARE(scale->value(),100);QCOMPARE(seek.count(),0);QVERIFY(!timeline->canUndo());
        scale->setValue(125);
        auto model=[&]{return timeline->projectTimeline().tracks[0].clips[0].animation;};
        QCOMPARE(model().curves.at("VideoScale").front().position,WfsAnimation::Position(500));
        QCOMPARE(model().curves.at("VideoScale").front().value,125);
        timeline->setPlayhead(15000);QCOMPARE(scale->value(),125);QCOMPARE(seek.count(),0);
        scale->setValue(175);
        QCOMPARE(model().curves.at("VideoScale").size(),std::size_t(2));
        previous->click();QCOMPARE(timeline->playheadPosition(),qint64(6000));QCOMPARE(scale->value(),125);
        next->click();QCOMPARE(timeline->playheadPosition(),qint64(15000));QCOMPARE(scale->value(),175);
        end->click();QCOMPARE(timeline->playheadPosition(),qint64(24999));QCOMPARE(position->value(),100.0);
        key->click();QCOMPARE(model().curves.at("VideoScale").back().position,WfsAnimation::Position(10000));
        fade->setValue(500);QCOMPARE(model().fadeIn,std::int64_t(500));
        timeline->undo();QCOMPARE(fade->value(),0);timeline->redo();QCOMPARE(fade->value(),500);
        timeline->setPlayhead(17000,true);QVERIFY(!scale->isEnabled());
        timeline->setPlayhead(18000,false);QVERIFY(scale->isEnabled());
        const auto before=model();timeline->showSelectedAnimationControls();
        QCOMPARE(timeline->findChildren<QDialog *>("wfsEffectControls").size(),qsizetype(1));
        QCOMPARE(seek.count(),3);QCOMPARE(scrub.count(),0);QVERIFY(model()==before);
        timeline->selectClip(0,-1);QVERIFY(!panel->isVisible());
        QCoreApplication::sendPostedEvents(nullptr,QEvent::DeferredDelete);
        timeline->selectClip(0,0);timeline->showSelectedAnimationControls();
        QPointer<QDialog> replacement=timeline->findChild<QDialog *>("wfsEffectControls");
        QVERIFY(replacement&&replacement->isVisible());
        QVERIFY(timeline->restoreProjectTimeline(doc.timeline,&error));
        QVERIFY(!replacement||!replacement->isVisible());QVERIFY(model().empty());
    }
    void keyframeTimingSplitTrimAndRoundTrip(){
        QTemporaryDir dir;QVERIFY(dir.isValid());QString error;
        auto doc=sample(dir.path());
        auto &source=doc.timeline.tracks[0].clips[0];
        source.animation.curves["VideoScale"]={{1000,100,1},{3000,160,0},{8000,220,2}};
        source.animation.curves["VideoOpacity"]={{0,100,2},{5000,50,0},{10000,100,0}};
        const auto original=source.animation;
        const auto oldDuration=source.timing.duration;
        TimelineWidget w;QVERIFY2(w.restoreProjectTimeline(doc.timeline,&error),qPrintable(error));
        w.setPlayhead(15000);QVERIFY(w.splitSelectedClip());
        const auto split=w.projectTimeline();
        const auto &left=split.tracks[0].clips[0],&right=split.tracks[0].clips[1];
        QVERIFY(left.animation.anchored&&right.animation.anchored);
        QCOMPARE(right.timing.sourceIn,Time(15000));
        QCOMPARE(left.animation.curves.at("VideoScale")[1].position,WfsAnimation::Position(60000000));
        QCOMPARE(right.animation.curves.at("VideoScale")[1].position,WfsAnimation::Position(-40000000));
        QCOMPARE(right.animation.curves.at("VideoScale")[2].position,WfsAnimation::Position(60000000));
        QCOMPARE(w.resourceSnapshot().value("keyframes").toInteger(),qint64(7)); // exact cut key at both touching edges
        QCOMPARE(w.resourceSnapshot().value("storedKeyframes").toInteger(),qint64(12));
        for(Time ms=0;ms<oldDuration;ms+=17){
            const auto &clip=ms<10000?left:right;
            const auto frame=WfsAnimation::videoAt(clip.animation,ms<10000?ms:ms-10000,10000);
            const auto expected=WfsAnimation::videoAt(original,ms,oldDuration);
            QVERIFY(std::abs(frame.scale-expected.scale)<1e-9);
            QVERIFY(std::abs(frame.opacity-expected.opacity)<1e-9);
        }
        w.showSelectedAnimationControls();
        auto *panel=w.findChild<QDialog *>("wfsEffectControls");QVERIFY(panel);
        auto *next=panel->findChild<QToolButton *>("VideoScale.next");
        auto *previous=panel->findChild<QToolButton *>("VideoScale.previous");
        QVERIFY(next&&previous);QVERIFY(!previous->isEnabled());QVERIFY(next->isEnabled());
        next->click();QCOMPARE(w.playheadPosition(),qint64(21000));
        panel->close();
        w.undo();QVERIFY(w.projectTimeline().tracks[0].clips[0].animation==original);
        w.redo();QVERIFY(w.projectTimeline().tracks[0].clips[1].animation==right.animation);
        w.selectClip(0,1);QVERIFY(w.setSelectedClipTiming(15000,4000,&error));
        QCOMPARE(w.resourceSnapshot().value("keyframes").toInteger(),qint64(5));
        QCOMPARE(w.projectTimeline().tracks[0].clips[1].animation.curves.at("VideoScale")[2].position,WfsAnimation::Position(60000000));
        QVERIFY(w.setSelectedClipTiming(15000,10000,&error));
        QCOMPARE(w.resourceSnapshot().value("keyframes").toInteger(),qint64(7));
        doc.timeline=w.projectTimeline();const auto path=dir.filePath("anchored-v8.wfsproject");Document loaded;
        QVERIFY2(write(path,doc,&error),qPrintable(error));QVERIFY2(read(path,&loaded,&error),qPrintable(error));
        QCOMPARE(root(loaded,path).value("version").toInt(),AnchoredAnimationSchemaVersion);
        QCOMPARE(contentFingerprint(doc),contentFingerprint(loaded));
        QVERIFY(loaded.timeline.tracks[0].clips[1].animation==right.animation);
        auto bad=root(doc,path);bad["version"]=LinkedMediaSchemaVersion;
        const auto before=encode(loaded,path);
        QVERIFY(!decode(QJsonDocument(bad).toJson(),path,&loaded,&error));QCOMPARE(encode(loaded,path),before);
    }
    void linkedAudioSplitPreservesVideoKeys(){
        QTemporaryDir dir;const auto path=dir.filePath("linked.mp4");put(path);QString error;
        TimelineWidget w;QVERIFY(w.insertDroppedMedia("Video",path,"Linked",10000,true,0,0));
        WfsAnimation::Settings s;s.curves["VideoScale"]={{1000,100,1},{4000,180,0}};
        const auto id=w.projectTimeline().tracks[0].clips[0].id;QVERIFY(w.setClipAnimation(id,s));
        w.selectClip(1,0);w.setPlayhead(5000);QVERIFY(w.splitSelectedClip());
        auto split=w.projectTimeline();
        QCOMPARE(split.tracks[0].clips.size(),std::size_t(2));QCOMPARE(split.tracks[1].clips.size(),std::size_t(2));
        const auto &right=split.tracks[0].clips[1];
        QVERIFY(right.animation.anchored);
        QCOMPARE(WfsAnimation::visibleKeyCount(right.animation,right.animation.curves.at("VideoScale"),5000),std::size_t(0));
        QCOMPARE(WfsAnimation::videoAt(right.animation,0,5000).scale,180.0);
        QCOMPARE(w.resourceSnapshot().value("keyframes").toInteger(),qint64(2));
        w.selectClip(1,1);QVERIFY(w.setSelectedClipTiming(5000,3000,&error));
        QCOMPARE(w.projectTimeline().tracks[0].clips[1].timing.duration,Time(3000));
        QCOMPARE(WfsAnimation::videoAt(w.projectTimeline().tracks[0].clips[1].animation,1000,3000).scale,180.0);
        w.undo();QCOMPARE(w.projectTimeline().tracks[0].clips[1].timing.duration,Time(5000));
    }
    void animationSchemaRoundTrip() {
        QTemporaryDir dir;QVERIFY(dir.isValid());QString error;
        auto doc=sample(dir.path());const QString path=dir.filePath("animation-v6.wfsproject");
        TimelineWidget timeline;QVERIFY(timeline.restoreProjectTimeline(doc.timeline,&error));
        WfsAnimation::Settings transform;transform.curves["VideoScale"]={{0,100,1},{10000,180,0}};
        transform.fadeIn=1000;transform.fadeOut=2000;transform.transition=1;
        QVERIFY(timeline.setClipAnimation(1,transform));
        QVERIFY(timeline.projectTimeline().tracks[0].clips[0].animation==transform);
        timeline.undo();QVERIFY(timeline.projectTimeline().tracks[0].clips[0].animation.empty());
        timeline.redo();QVERIFY(timeline.projectTimeline().tracks[0].clips[0].animation==transform);
        QVERIFY(timeline.addEffectClip("Spectrum","Bars",WfsEffects::defaultProperties(),1000,4000));
        WfsAnimation::Settings animation;animation.curves["OpacityPercent"]={{0,0,0},{10000,100,0}};
        QVERIFY(timeline.setClipAnimation(timeline.selectedClipProperties().id,animation));
        doc.timeline=timeline.projectTimeline();Document loaded;
        QVERIFY2(write(path,doc,&error),qPrintable(error));QVERIFY2(read(path,&loaded,&error),qPrintable(error));
        QCOMPARE(root(loaded,path).value("version").toInt(),AnimationSchemaVersion);
        QVERIFY(loaded.timeline.tracks[0].clips[0].animation==transform);
        QVERIFY(loaded.timeline.tracks[2].clips[0].animation==animation);
        QCOMPARE(contentFingerprint(doc),contentFingerprint(loaded));
        QVERIFY(timeline.restoreProjectTimeline(loaded.timeline,&error));
        auto bad=root(doc,path);auto clip=firstClip(bad);auto data=clip["animation"].toObject();
        data["transition"]=3;clip["animation"]=data;replaceClip(bad,clip);
        const auto before=encode(loaded,path);
        QVERIFY(!decode(QJsonDocument(bad).toJson(),path,&loaded,&error));QCOMPARE(encode(loaded,path),before);
        bad=root(doc,path);bad["version"]=5;
        QVERIFY(!decode(QJsonDocument(bad).toJson(),path,&loaded,&error));
        QCOMPARE(encode(loaded,path),before);
    }
    void rippleGapAndLinkedClip(){
        QTemporaryDir dir;QVERIFY(dir.isValid());QString error;
        TimelineWidget w;const auto a=dir.filePath("a.mp4"),b=dir.filePath("b.mp4"),c=dir.filePath("c.mp4");
        put(a);put(b);put(c);
        QVERIFY(w.insertDroppedMedia("Video",a,"A",4000,true,0,0));
        QVERIFY(w.insertDroppedMedia("Video",b,"B",2000,true,0,7000));
        QVERIFY(w.insertDroppedMedia("Video",c,"C",2000,true,0,11000));
        w.setPlayhead(1234);
        const auto before=w.projectTimeline();
        // Select the 4..7s gap, then Shift+Delete; 48 px/s, label width 116.
        QTest::mouseClick(&w,Qt::LeftButton,Qt::NoModifier,QPoint(356,49));
        QTest::keyClick(&w,Qt::Key_Delete,Qt::ShiftModifier);
        QCOMPARE(w.clipCount(0),3);QCOMPARE(w.clipCount(1),3);
        for(int track:{0,1}){
            QCOMPARE(w.clipProperties(track,0).start,qint64(0));
            QCOMPARE(w.clipProperties(track,1).start,qint64(4000));
            QCOMPARE(w.clipProperties(track,2).start,qint64(8000));
            QCOMPARE(w.clipProperties(track,1).sourceIn,qint64(0));
        }
        QCOMPARE(w.playheadPosition(),qint64(1234));
        auto doc=emptyDocument();doc.timeline=w.projectTimeline();
        std::string reason;QVERIFY2(WfsProject::validate(doc,&reason),reason.c_str());
        w.undo();QCOMPARE(w.clipProperties(0,1).start,qint64(7000));
        QCOMPARE(w.clipProperties(1,1).start,qint64(7000));
        w.redo();QCOMPARE(w.clipProperties(0,1).start,qint64(4000));
        QVERIFY(w.rippleDeleteGap(1,7000));QCOMPARE(w.clipProperties(0,2).start,qint64(6000));
        w.selectClip(0,1);QTest::keyClick(&w,Qt::Key_Delete,Qt::ShiftModifier);
        QCOMPARE(w.clipCount(0),2);QCOMPARE(w.clipCount(1),2);
        QCOMPARE(w.clipProperties(0,1).start,qint64(4000));QCOMPARE(w.clipProperties(1,1).start,qint64(4000));
        doc.timeline=w.projectTimeline();QVERIFY2(WfsProject::validate(doc,&reason),reason.c_str());
        auto locked=before;locked.tracks[1].locked=true;
        QVERIFY(w.restoreProjectTimeline(locked,&error));
        QVERIFY(!w.rippleDeleteGap(0,5000));QVERIFY(!w.canUndo());
        QCOMPARE(w.clipProperties(0,1).start,qint64(7000));
        QCOMPARE(w.clipProperties(1,1).start,qint64(7000));
        auto collision=before;auto independent=collision.tracks[1].clips[0];
        independent.id=1000;independent.linkedId=0;independent.timing={4000,2000,0,4000};
        collision.tracks[1].clips.push_back(independent);
        QVERIFY(w.restoreProjectTimeline(collision,&error));
        QVERIFY(!w.rippleDeleteGap(0,5000));QVERIFY(!w.canUndo());
        QCOMPARE(w.clipProperties(0,1).start,qint64(7000));
        QCOMPARE(w.clipCount(1),4);
        QVERIFY(!w.rippleDeleteGap(0,20000));QVERIFY(!w.canUndo());
    }
    void audioSelectionOutlineOutsideWaveform(){
        TimelineWidget w;
        QVERIFY(w.insertDroppedMedia("Video","source.mp4","Clip",4000,true,0,0));
        const auto waveform=constantWaveform(4000,32768);QVERIFY(waveform);
        w.setPlayhead(0);w.setWaveform("source.mp4",waveform);
        w.selectClip(0,0);
        QImage selected(w.size(),QImage::Format_ARGB32_Premultiplied);selected.fill(Qt::transparent);
        w.render(&selected);
        w.selectClip(-1,-1);
        QImage ordinary(w.size(),QImage::Format_ARGB32_Premultiplied);ordinary.fill(Qt::transparent);
        w.render(&ordinary);
        // Audio box: (116,75), 192x32. Exterior top/bottom at 74/107.
        QCOMPARE(selected.pixelColor(200,74),QColor(Qt::white));
        QCOMPARE(selected.pixelColor(200,107),QColor(Qt::white));
        QVERIFY(ordinary.pixelColor(200,74)!=QColor(Qt::white));
        for(int y=90;y<=106;++y)QCOMPARE(selected.pixelColor(200,y),ordinary.pixelColor(200,y));
    }
    void pointerCutMode(){
        QTemporaryDir dir;QVERIFY(dir.isValid());QString error;
        TimelineWidget w;const QString source=dir.filePath("cut.mp4");put(source);
        QVERIFY(w.insertDroppedMedia("Video",source,"Video",10000,true,0,0));
        w.setPlayhead(1234);
        QSignalSpy seeks(&w,&TimelineWidget::seekRequested);
        QTest::keyClick(&w,Qt::Key_S);QVERIFY(w.cutModeEnabled());
        // Default label width 116, scale 48px/s, video row 28..69.
        QTest::mouseClick(&w,Qt::LeftButton,Qt::NoModifier,QPoint(116,49));
        QCOMPARE(w.clipCount(0),1);QCOMPARE(w.clipCount(1),1);
        QTest::mouseClick(&w,Qt::LeftButton,Qt::NoModifier,QPoint(308,49));
        QCOMPARE(w.clipCount(0),2);QCOMPARE(w.clipCount(1),2);
        QCOMPARE(w.clipProperties(0,0).duration,qint64(4000));
        QCOMPARE(w.clipProperties(0,1).start,qint64(4000));
        QCOMPARE(w.clipProperties(1,1).sourceIn,qint64(4000));
        QCOMPARE(w.playheadPosition(),qint64(1234));QCOMPARE(seeks.size(),0);
        auto doc=emptyDocument();doc.timeline=w.projectTimeline();
        std::string reason;QVERIFY2(WfsProject::validate(doc,&reason),reason.c_str());
        w.undo();QCOMPARE(w.clipCount(0),1);QCOMPARE(w.clipCount(1),1);
        w.redo();QCOMPARE(w.clipCount(0),2);QCOMPARE(w.clipCount(1),2);
        QVERIFY(w.cutModeEnabled());QTest::keyClick(&w,Qt::Key_S);QVERIFY(!w.cutModeEnabled());
        doc.timeline.tracks[1].locked=true;
        QVERIFY(w.restoreProjectTimeline(doc.timeline,&error));
        QTest::keyClick(&w,Qt::Key_S);
        QTest::mouseClick(&w,Qt::LeftButton,Qt::NoModifier,QPoint(212,49));
        QCOMPARE(w.clipCount(0),2);QCOMPARE(w.clipCount(1),2);QVERIFY(!w.canUndo());
        QTest::keyClick(&w,Qt::Key_Escape);QVERIFY(!w.cutModeEnabled());
        w.setCutMode(true);QVERIFY(w.restoreProjectTimeline(doc.timeline,&error));QVERIFY(!w.cutModeEnabled());
    }
    void linkedMediaEditingAndSaveLoad() {
        QTemporaryDir dir;QVERIFY(dir.isValid());QString error;
        TimelineWidget w;const QString source=dir.filePath("video.mp4");put(source);
        QVERIFY(w.insertDroppedMedia("Video",source,"Video",10000,true,0,0));
        auto t=w.projectTimeline();QCOMPARE(w.clipCount(0),1);QCOMPARE(w.clipCount(1),1);
        QVERIFY(t.tracks[0].clips[0].audioDetached);
        QCOMPARE(t.tracks[0].clips[0].linkedId,t.tracks[1].clips[0].id);
        QCOMPARE(t.tracks[1].clips[0].linkedId,t.tracks[0].clips[0].id);
        QVERIFY(w.canUnlinkSelected());
        QVERIFY(w.setSelectedClipTiming(2000,8000,&error));
        QCOMPARE(w.clipProperties(1,0).start,qint64(2000));QCOMPARE(w.clipProperties(1,0).duration,qint64(8000));
        w.undo();QCOMPARE(w.clipProperties(1,0).start,qint64(0));w.redo();
        w.selectClip(1,0);QVERIFY(w.setSelectedClipTiming(3000,7000,&error));
        QCOMPARE(w.clipProperties(0,0).start,qint64(3000));QCOMPARE(w.clipProperties(0,0).duration,qint64(7000));
        w.setPlayhead(6000);QVERIFY(w.splitSelectedClip());
        QCOMPARE(w.clipCount(0),2);QCOMPARE(w.clipCount(1),2);
        QCOMPARE(w.clipProperties(0,1).sourceIn,qint64(3000));
        auto doc=emptyDocument();doc.timeline=w.projectTimeline();doc.media.push_back({"Video",source.toStdString(),"Video",10000,1});
        const QString path=dir.filePath("linked.wfsproject");Document loaded;
        QVERIFY2(write(path,doc,&error),qPrintable(error));QVERIFY2(read(path,&loaded,&error),qPrintable(error));
        QCOMPARE(root(loaded,path).value("version").toInt(),LinkedMediaSchemaVersion);
        QCOMPARE(contentFingerprint(doc),contentFingerprint(loaded));QCOMPARE(loaded.media[0].hasAudio,1);
        QVERIFY(w.restoreProjectTimeline(loaded.timeline,&error));QVERIFY(w.canUnlinkSelected());
        QVERIFY(w.duplicateSelectedClip());QCOMPARE(w.clipCount(0),3);QCOMPARE(w.clipCount(1),3);
        QVERIFY(w.copySelectedClip());w.setPlayhead(30000);QVERIFY(w.pasteClip());
        QCOMPARE(w.clipCount(0),4);QCOMPARE(w.clipCount(1),4);
        QVERIFY(w.unlinkSelected());QVERIFY(!w.canUnlinkSelected());
        const auto before=w.clipProperties(0,3).start;
        w.selectClip(1,3);QVERIFY(w.setSelectedClipTiming(40000,4000,&error));
        QCOMPARE(w.clipProperties(0,3).start,before);
        w.undo();w.undo();QVERIFY(w.canUnlinkSelected());
        auto locked=w.projectTimeline();locked.tracks[0].locked=true;
        QVERIFY(w.restoreProjectTimeline(locked,&error));w.selectClip(1,3);
        QVERIFY(!w.setSelectedClipTiming(50000,4000,&error));QVERIFY(!w.unlinkSelected());
        auto bad=loaded;bad.timeline.tracks[0].clips[0].linkedId=9999;
        QVERIFY(!decode(encode(bad,path),path,&loaded,&error));
        TimelineWidget silent;QVERIFY(silent.insertDroppedMedia("Video",source,"Silent",10000,false,0,0));
        QCOMPARE(silent.clipCount(1),0);QVERIFY(!silent.canUnlinkSelected());
    }
    void effectPropertiesFollowSelection() {
        TimelineWidget w;
        auto a=WfsEffects::defaultProperties(),b=a;b["PositionY"]=15;
        QVERIFY(w.addEffectClip("Spectrum","A",a,0,5000,2));
        const auto first=w.selectedEffectProperties();QVERIFY(first.valid);
        QVERIFY(w.addEffectClip("Spectrum","B",b,5000,5000,2));
        const auto second=w.selectedEffectProperties();QVERIFY(second.valid);QVERIFY(first.id!=second.id);
        QCOMPARE(second.properties.value("PositionY").toInt(),15);
        w.selectClip(2,0);QVERIFY(w.selectedEffectProperties().properties==a);
        a["OpacityPercent"]=40;QVERIFY(w.setEffectClipProperties(first.id,a));
        w.selectClip(2,1);QVERIFY(w.selectedEffectProperties().properties==b);
        w.undo();w.selectClip(2,0);QCOMPARE(w.selectedEffectProperties().properties.value("OpacityPercent").toInt(),92);
        w.selectTrack(0);QVERIFY(!w.selectedEffectProperties().valid);
    }
    void zoomKeepsPlayheadAnchor() {
        QScrollArea area;auto *timeline=new TimelineWidget;
        area.setWidgetResizable(false);area.setWidget(timeline);area.resize(640,240);area.show();
        QCoreApplication::processEvents();
        timeline->setPlayhead(20000);
        auto *bar=area.horizontalScrollBar();bar->setValue(700);
        const auto x=[&]{
            // TimelineWidget's fixed 116-pixel header and pixels-per-second zoom.
            return timeline->mapTo(area.viewport(),QPoint(qRound(116+20*timeline->projectTimeline().zoom),0)).x();
        };
        const int before=x();QVERIFY(before>=0 && before<area.viewport()->width());
        timeline->zoomBy(1.25);QCoreApplication::processEvents();
        QCOMPARE(timeline->projectTimeline().zoom,60.0);QVERIFY(qAbs(x()-before)<=1);
        timeline->zoomBy(0.8);QCoreApplication::processEvents();
        QCOMPARE(timeline->projectTimeline().zoom,48.0);QVERIFY(qAbs(x()-before)<=1);
        bar->setValue(0);QVERIFY(x()>=area.viewport()->width());
        timeline->zoomBy(1.25);QCoreApplication::processEvents();
        QVERIFY(qAbs(x()-area.viewport()->width()/2)<=1);
        QCOMPARE(timeline->playheadPosition(),qint64(20000));QVERIFY(!timeline->canUndo());
        timeline->setPlayhead(0);bar->setValue(0);timeline->zoomBy(0.001);
        const auto minimum=std::min(12.0,WfsTimelineView::fitZoom(60000,area.viewport()->width(),116));
        QVERIFY(qAbs(timeline->projectTimeline().zoom-minimum)<1e-6);QCOMPARE(bar->value(),0);
        timeline->zoomBy(1000);QCOMPARE(timeline->projectTimeline().zoom,240.0);
        QCOMPARE(timeline->playheadPosition(),qint64(0));
    }
    void fitLongTimelineAndPersistOverview(){
        QTemporaryDir dir;QVERIFY(dir.isValid());auto doc=sample(dir.path());QString error;
        doc.timeline.duration=2000000; // Deliberately longer than the actual clips.
        auto &clip=doc.timeline.tracks[0].clips[0];
        clip.timing={0,1447174,0,1447174};
        doc.timeline.playhead=1200000;
        QScrollArea area;auto *w=new TimelineWidget;
        area.setWidgetResizable(false);area.setWidget(w);area.resize(900,240);w->bindScrollArea(&area);
        area.show();QCoreApplication::processEvents();
        QVERIFY2(w->restoreProjectTimeline(doc.timeline,&error),qPrintable(error));
        QCoreApplication::processEvents();
        // Normalize legacy track kinds through the actual restored model.
        doc.timeline=w->projectTimeline();
        const auto original=contentFingerprint(doc);
        QSignalSpy seek(w,&TimelineWidget::seekRequested),scrub(w,&TimelineWidget::scrubRequested);
        auto *bar=area.horizontalScrollBar();bar->setValue(bar->maximum());
        double last=w->projectTimeline().zoom;
        for(int i=0;i<100;++i){
            w->zoomBy(0.8);QCoreApplication::processEvents();
            const auto now=w->projectTimeline().zoom;
            QVERIFY(now<=last);
            if(now==last)break;
            last=now;
        }
        QVERIFY(last<1.0);QCOMPARE(bar->value(),0);
        QVERIFY(qRound(116+1447.174*last)<area.viewport()->width());
        QCOMPARE(w->playheadPosition(),qint64(1200000));
        QVERIFY(!w->canUndo());QCOMPARE(seek.count(),0);QCOMPARE(scrub.count(),0);
        w->zoomBy(1.25);QVERIFY(w->projectTimeline().zoom>last);
        w->fitTimeline();QCoreApplication::processEvents();
        QCOMPARE(bar->value(),0);
        auto fitted=doc;fitted.timeline=w->projectTimeline();
        QCOMPARE(contentFingerprint(fitted),original);
        const auto path=dir.filePath("overview.wfsproject");Document loaded;
        QVERIFY2(write(path,fitted,&error),qPrintable(error));
        QVERIFY2(read(path,&loaded,&error),qPrintable(error));
        QCOMPARE(loaded.timeline.zoom,fitted.timeline.zoom);
        QVERIFY(w->restoreProjectTimeline(loaded.timeline,&error));
        QCOMPARE(w->projectTimeline().zoom,fitted.timeline.zoom);
        area.resize(640,240);QCoreApplication::processEvents();
        w->fitTimeline();QCoreApplication::processEvents();
        QVERIFY(qRound(116+1447.174*w->projectTimeline().zoom)<area.viewport()->width());
        QCOMPARE(w->playheadPosition(),qint64(1200000));
    }
    void followPlaybackWithoutSeekOrEdit(){
        QScrollArea area;auto *w=new TimelineWidget;
        area.setWidgetResizable(false);area.setWidget(w);area.resize(640,240);w->bindScrollArea(&area);
        area.show();QCoreApplication::processEvents();
        w->setTimelineDuration(1800000);
        auto *bar=area.horizontalScrollBar();QVERIFY(bar->maximum()>0);
        QSignalSpy seek(w,&TimelineWidget::seekRequested),scrub(w,&TimelineWidget::scrubRequested);
        w->setPlayhead(20000,true);QCOMPARE(bar->value(),0); // Off by default.
        w->setFollowPlayhead(true);QVERIFY(bar->value()>0);
        const int first=bar->value();
        w->setPlayhead(20100,true);QCOMPARE(bar->value(),first);
        w->setPlayhead(40000,true);QVERIFY(bar->value()>first); // No self-suspension.
        bar->triggerAction(QAbstractSlider::SliderSingleStepSub);
        const int manual=bar->value();
        w->setPlayhead(80000,true);QCOMPARE(bar->value(),manual);
        w->setPlayhead(80000,false);QCOMPARE(bar->value(),manual);
        w->setPlayhead(80000,true);QVERIFY(bar->value()>manual);
        w->zoomBy(1.25);const int zoomed=bar->value();
        w->setPlayhead(120000,true);QVERIFY(bar->value()>zoomed);
        w->zoomBy(0.8);const int zoomedOut=bar->value();
        w->setPlayhead(135000,true);QVERIFY(bar->value()>zoomedOut);
        // Programmatic scrolling must not feed back into the manual hold.
        bar->setValue(0);w->setPlayhead(135000,true);QVERIFY(bar->value()>0);
        w->endPlaybackFollow();const int paused=bar->value();
        w->setPlayhead(140000,false);QCOMPARE(bar->value(),paused);
        QCOMPARE(seek.count(),0);QCOMPARE(scrub.count(),0);QVERIFY(!w->canUndo());
        w->setPlayhead(140000,true);
        const int beforeGesture=bar->value();
        const QPoint point(beforeGesture+area.viewport()->width()/2,12);
        QTest::mousePress(w,Qt::LeftButton,Qt::NoModifier,point);
        QVERIFY(w->hasActiveGesture());
        w->setPlayhead(180000,true);QCOMPARE(bar->value(),beforeGesture);
        QTest::mouseRelease(w,Qt::LeftButton,Qt::NoModifier,point);
        QVERIFY(!w->hasActiveGesture());
        const int afterGesture=bar->value();
        w->setPlayhead(180000,true);QCOMPARE(bar->value(),afterGesture);
        QCOMPARE(seek.count(),2);QCOMPARE(scrub.count(),0);QVERIFY(!w->canUndo());
    }
    void followManualScrollIdleRecovery(){
        QScrollArea area;auto *w=new TimelineWidget;
        area.setWidgetResizable(false);area.setWidget(w);area.resize(640,240);w->bindScrollArea(&area);
        area.show();QCoreApplication::processEvents();
        w->setTimelineDuration(1800000);
        auto *bar=area.horizontalScrollBar();QVERIFY(bar->maximum()>0);
        QSignalSpy seek(w,&TimelineWidget::seekRequested),scrub(w,&TimelineWidget::scrubRequested);
        w->setFollowPlayhead(true);w->setPlayhead(20000,true);
        QVERIFY(bar->value()>0);
        bar->triggerAction(QAbstractSlider::SliderSingleStepSub);
        int manual=bar->value();
        w->setPlayhead(80000,true);QCOMPARE(bar->value(),manual);
        // Repeated actions restart the idle clock, not just the initial hold.
        QTest::qWait(1100);
        bar->triggerAction(QAbstractSlider::SliderSingleStepSub);manual=bar->value();
        QTest::qWait(1100);
        w->setPlayhead(90000,true);QCOMPARE(bar->value(),manual);
        QTest::qWait(1100);
        w->setPlayhead(90000,true);QVERIFY(bar->value()>manual);
        // Holding a scrollbar thumb stationary must never cause a snap back.
        bar->setSliderDown(true);
        bar->setSliderPosition(bar->value()-100);manual=bar->value();
        QTest::qWait(2100);
        w->setPlayhead(140000,true);QCOMPARE(bar->value(),manual);
        bar->setSliderDown(false);manual=bar->value();
        w->setPlayhead(140000,true);QCOMPARE(bar->value(),manual);
        QTest::qWait(2100);
        w->setPlayhead(140000,true);QVERIFY(bar->value()>manual);
        // Disabling while suspended cancels recovery; only explicit enable resumes.
        bar->triggerAction(QAbstractSlider::SliderSingleStepSub);manual=bar->value();
        w->setFollowPlayhead(false);
        QTest::qWait(2100);
        w->setPlayhead(180000,true);QCOMPARE(bar->value(),manual);
        w->setFollowPlayhead(true);QVERIFY(bar->value()>manual);
        // A pending hold cannot leak into another playback run.
        bar->triggerAction(QAbstractSlider::SliderSingleStepSub);manual=bar->value();
        w->endPlaybackFollow();w->setPlayhead(240000,false);QCOMPARE(bar->value(),manual);
        w->setPlayhead(240000,true);QVERIFY(bar->value()>manual);
        // A timeline edit/gesture hold cannot be downgraded into a timed scroll hold.
        const QPoint point(bar->value()+area.viewport()->width()/2,12);
        QTest::mousePress(w,Qt::LeftButton,Qt::NoModifier,point);
        QVERIFY(w->hasActiveGesture());
        QTest::mouseRelease(w,Qt::LeftButton,Qt::NoModifier,point);
        QVERIFY(!w->hasActiveGesture());
        bar->triggerAction(QAbstractSlider::SliderSingleStepSub);manual=bar->value();
        QTest::qWait(2100);
        w->setPlayhead(300000,true);QCOMPARE(bar->value(),manual);
        QCOMPARE(seek.count(),2);QCOMPARE(scrub.count(),0);QVERIFY(!w->canUndo());
    }
    void followFitKeepsPlaybackIntent(){
        QScrollArea area;auto *w=new TimelineWidget;
        area.setWidgetResizable(false);area.setWidget(w);area.resize(640,240);w->bindScrollArea(&area);
        area.show();QCoreApplication::processEvents();
        w->setTimelineDuration(1800000);
        auto *bar=area.horizontalScrollBar();
        QSignalSpy seek(w,&TimelineWidget::seekRequested),scrub(w,&TimelineWidget::scrubRequested);
        w->setFollowPlayhead(true);w->setPlayhead(20000,true);QVERIFY(bar->value()>0);
        w->fitTimeline();QCoreApplication::processEvents();QCOMPARE(bar->value(),0);
        w->setPlayhead(120000,true);QCOMPARE(bar->value(),0);
        w->zoomBy(1.25);QCoreApplication::processEvents();
        const int zoomed=bar->value();
        w->setPlayhead(1790000,true);QVERIFY(bar->value()>zoomed);
        QCOMPARE(w->playheadPosition(),qint64(1790000));
        QCOMPARE(seek.count(),0);QCOMPARE(scrub.count(),0);QVERIFY(!w->canUndo());
    }
    void indexedPaintTracksCommittedGeometry(){
        QTemporaryDir dir;auto doc=sample(dir.path());QString error;
        const auto prototype=doc.timeline.tracks[0].clips.front();
        doc.timeline.tracks[0].clips.clear();
        for(int i=0;i<1000;++i){
            auto clip=prototype;clip.id=i+1;clip.timing={i*4000,4000,0,30000};
            doc.timeline.tracks[0].clips.push_back(clip);
        }
        doc.timeline.duration=4000000;doc.timeline.zoom=240;doc.timeline.playhead=1000000;
        QScrollArea area;auto *w=new TimelineWidget;
        area.setWidgetResizable(false);area.setWidget(w);area.resize(640,240);w->bindScrollArea(&area);
        area.show();QCoreApplication::processEvents();
        w->setPaintProfilingEnabled(true);
        QVERIFY2(w->restoreProjectTimeline(doc.timeline,&error),qPrintable(error));
        auto *bar=area.horizontalScrollBar();bar->setValue(240000);
        w->update();QCoreApplication::processEvents();
        const auto stats=[&]{return w->resourceSnapshot().value("paint").toObject();};
        const auto first=stats();
        QVERIFY(first.value("events").toInteger()>0);
        QVERIFY(first.value("indexRebuilds").toInteger()>0);
        QVERIFY(first.value("clipUniverse").toInteger()>=1000);
        QVERIFY(first.value("clipCandidates").toInteger()<first.value("clipUniverse").toInteger());
        const auto rebuilds=first.value("indexRebuilds").toInteger();
        w->setPlayhead(1000100);w->update();QCoreApplication::processEvents();
        QCOMPARE(stats().value("indexRebuilds").toInteger(),rebuilds);
        w->zoomBy(0.8);w->update();QCoreApplication::processEvents();
        QVERIFY(stats().value("indexRebuilds").toInteger()>rebuilds);
        auto count=stats().value("indexRebuilds").toInteger();
        w->selectClip(0,0);QVERIFY(w->setSelectedClipTiming(0,3000,&error));
        w->update();QCoreApplication::processEvents();
        QVERIFY(stats().value("indexRebuilds").toInteger()>count);
        count=stats().value("indexRebuilds").toInteger();
        w->undo();w->update();QCoreApplication::processEvents();
        QVERIFY(stats().value("indexRebuilds").toInteger()>count);
        count=stats().value("indexRebuilds").toInteger();
        w->redo();w->update();QCoreApplication::processEvents();
        QVERIFY(stats().value("indexRebuilds").toInteger()>count);
        auto empty=emptyDocument();
        QVERIFY(w->restoreProjectTimeline(empty.timeline,&error));
        w->update();QCoreApplication::processEvents();
        const auto before=stats().value("clipCandidates").toInteger();
        w->update();QCoreApplication::processEvents();
        QCOMPARE(stats().value("clipCandidates").toInteger(),before);
        w->setPaintProfilingEnabled(false);
        const auto events=stats().value("events").toInteger();
        w->update();QCoreApplication::processEvents();
        QCOMPARE(stats().value("events").toInteger(),events);
    }
    void idsAndNavigationFingerprint() {
        QTemporaryDir dir;auto doc=sample(dir.path());doc.timeline.tracks[0].clips[0].id=9007199254740993ULL;
        doc.timeline.selectedId=9007199254740993ULL;Document loaded;QString error;
        QVERIFY(decode(encode(doc,dir.filePath("p.wfsproject")),dir.filePath("p.wfsproject"),&loaded,&error));
        QCOMPARE(loaded.timeline.tracks[0].clips[0].id,doc.timeline.selectedId);
        auto edited=doc;edited.timeline.playhead=555;edited.timeline.zoom=24;edited.timeline.scrollX=500;
        edited.timeline.selectedId=0;edited.previewPosition=22;QCOMPARE(contentFingerprint(doc),contentFingerprint(edited));
        edited.timeline.tracks[0].locked=true;QVERIFY(contentFingerprint(doc)!=contentFingerprint(edited));
    }
};
QTEST_MAIN(ProjectPersistenceTest)
#include "tst_project_persistence.moc"
