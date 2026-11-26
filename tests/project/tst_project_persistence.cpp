#include "projectdocument.h"
#include "timelinewidget.h"
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QTemporaryDir>
#include <QDir>
#include <QtTest>
using namespace WfsProject;
namespace {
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
