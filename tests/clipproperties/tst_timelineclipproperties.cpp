#include <QtTest>
#include <QApplication>
#include <QScrollArea>
#include <QVBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPushButton>
#include "timelinewidget.h"
#include "clippropertiespanel.h"

class TimelineClipPropertiesTests : public QObject
{
    Q_OBJECT
private:
    static void moveMouse(TimelineWidget &timeline, const QPoint &point)
    {
        QMouseEvent move(QEvent::MouseMove, QPointF(point),
                         QPointF(timeline.mapToGlobal(point)), Qt::NoButton,
                         Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(&timeline, &move);
    }
    static void drag(TimelineWidget &timeline, const QPoint &from, const QPoint &to)
    {
        QTest::mousePress(&timeline,Qt::LeftButton,Qt::NoModifier,from);
        moveMouse(timeline,to);
        QTest::mouseRelease(&timeline,Qt::LeftButton,Qt::NoModifier,to);
    }

private slots:
    void attachesInspectorToLegacyTimelineLayout()
    {
        QWidget host;
        auto *layout = new QVBoxLayout(&host);
        layout->addWidget(new QLabel("TIMELINE", &host));
        auto *scroll = new QScrollArea(&host);
        auto *timeline = new TimelineWidget;
        scroll->setWidget(timeline); scroll->setWidgetResizable(false);
        layout->addWidget(scroll, 1);
        host.resize(1000, 340); host.show();
        QTRY_VERIFY(host.findChild<QWidget *>("clipPropertiesPanel"));
        QCOMPARE(layout->count(), 2);
        QLayout *body = layout->itemAt(1)->layout();
        QVERIFY(body); QCOMPARE(body->count(), 2);
        QCOMPARE(body->itemAt(0)->widget(), static_cast<QWidget *>(scroll));
        timeline->addImportedVideoClip("a.mp4", "A", 30000);
        auto *field = host.findChild<QLineEdit *>("clipDuration");
        QVERIFY(field); QCOMPARE(field->text(), QString("00:00:30.000"));
        host.hide(); host.show(); QApplication::processEvents();
        QCOMPARE(host.findChildren<QWidget *>("clipPropertiesPanel").size(), 1);
    }
    void explicitInspectorIntegrationIsNotDuplicated()
    {
        QWidget host;
        auto *layout = new QVBoxLayout(&host);
        auto *body = new QHBoxLayout;
        auto *scroll = new QScrollArea(&host);
        auto *timeline = new TimelineWidget;
        scroll->setWidget(timeline); body->addWidget(scroll, 1);
        body->addWidget(new ClipPropertiesPanel(timeline, &host));
        layout->addLayout(body, 1);
        host.resize(1000, 340); host.show(); QApplication::processEvents();
        QCOMPARE(host.findChildren<QWidget *>("clipPropertiesPanel").size(), 1);
        QCOMPARE(layout->count(), 1); QCOMPARE(body->count(), 2);
    }
    void unrelatedHostLayoutIsNotRewritten()
    {
        QWidget host;
        auto *layout = new QHBoxLayout(&host);
        auto *scroll = new QScrollArea(&host);
        scroll->setWidget(new TimelineWidget);
        layout->addWidget(scroll);
        host.show(); QApplication::processEvents();
        QCOMPARE(layout->count(), 1);
        QVERIFY(host.findChildren<QWidget *>("clipPropertiesPanel").isEmpty());
    }
    void importedMetadataAndMultipleInstances()
    {
        TimelineWidget w;
        QCOMPARE(w.trackCount(),4);
        w.addImportedVideoClip("a.mp4","A",10000);
        auto p = w.selectedClipProperties();
        QVERIFY(p.valid); QCOMPARE(p.start,0LL); QCOMPARE(p.duration,10000LL);
        QCOMPARE(p.sourceDuration,10000LL); QCOMPARE(p.sourceIn,0LL);
        w.addImportedVideoClip("a.mp4","A",10000);
        QCOMPARE(w.clipCount(0),1);
        QVERIFY(w.addMediaClip("Video","a.mp4","A",10000));
        QCOMPARE(w.clipCount(0),2);
        QCOMPARE(w.selectedClipProperties().start,10000LL);
        QVERIFY(w.clipProperties(0,0).id != w.clipProperties(0,1).id);
    }
    void numericEditIsOneHistoryStep()
    {
        TimelineWidget w;
        w.addImportedVideoClip("a.mp4","A",10000);
        const quint64 id = w.selectedClipProperties().id;
        QString error;
        QVERIFY(w.setSelectedClipTiming(2000,5000,&error));
        QCOMPARE(w.selectedClipProperties().end,7000LL);
        w.undo();
        QCOMPARE(w.selectedClipProperties().start,0LL);
        QCOMPARE(w.selectedClipProperties().duration,10000LL);
        QCOMPARE(w.selectedClipProperties().id,id);
        w.redo();
        QCOMPARE(w.selectedClipProperties().end,7000LL);
        QCOMPARE(w.selectedClipProperties().sourceIn,0LL);
    }
    void invalidValuesDoNotMutateHistory()
    {
        TimelineWidget w;
        w.addImportedVideoClip("a.mp4","A",10000);
        w.addImportedVideoClip("b.mp4","B",10000);
        w.selectClip(0,0);
        QString error;
        QVERIFY(!w.setSelectedClipTiming(-1,1000,&error));
        QVERIFY(!w.setSelectedClipTiming(0,0,&error));
        QVERIFY(!w.setSelectedClipTiming(0,10001,&error));
        QVERIFY(!w.setSelectedClipTiming(5000,10000,&error));
        QVERIFY(error.contains("overlap",Qt::CaseInsensitive));
        QCOMPARE(w.clipProperties(0,0).start,0LL);
        QCOMPARE(w.clipProperties(0,0).duration,10000LL);
        w.undo(); // Last actual edit is still B's insertion.
        QCOMPARE(w.clipCount(0),1);
    }
    void noOpAndClickPreserveRedo()
    {
        TimelineWidget w; w.show(); QApplication::processEvents();
        w.addImportedVideoClip("a.mp4","A",10000);
        QVERIFY(w.setSelectedClipTiming(1000,5000));
        w.undo(); QVERIFY(w.canRedo());
        QVERIFY(w.setSelectedClipTiming(0,10000));
        QVERIFY(w.canRedo());
        QTest::mouseClick(&w,Qt::LeftButton,Qt::NoModifier,QPoint(260,49));
        QVERIFY(w.canRedo());
        w.redo(); QCOMPARE(w.selectedClipProperties().start,1000LL);
    }
    void leftTrimKeepsSourceBounds()
    {
        TimelineWidget w; w.show(); QApplication::processEvents();
        w.addImportedVideoClip("a.mp4","A",10000);
        w.setPlayhead(20000); // Avoid the playhead hit area at the clip's first edge.
        drag(w,QPoint(118,49),QPoint(358,49)); // +240px = 5s at 48px/s.
        auto p = w.selectedClipProperties();
        QCOMPARE(p.start,5000LL); QCOMPARE(p.duration,5000LL);
        QCOMPARE(p.sourceIn,5000LL); QCOMPARE(p.end,10000LL);
        QVERIFY(!w.setSelectedClipTiming(5000,5001));
        QVERIFY(w.setSelectedClipTiming(15000,5000));
        QCOMPARE(w.selectedClipProperties().sourceIn,5000LL);
        w.undo(); w.undo();
        QCOMPARE(w.selectedClipProperties().start,0LL);
        QCOMPARE(w.selectedClipProperties().sourceIn,0LL);
        QCOMPARE(w.selectedClipProperties().duration,10000LL);
    }
    void rightTrimAndCancelledDrag()
    {
        TimelineWidget w; w.show(); QApplication::processEvents();
        w.addImportedVideoClip("a.mp4","A",10000); w.setPlayhead(20000);
        drag(w,QPoint(594,49),QPoint(354,49));
        QCOMPARE(w.selectedClipProperties().duration,5000LL);
        QTest::mousePress(&w,Qt::LeftButton,Qt::NoModifier,QPoint(200,49));
        moveMouse(w,QPoint(440,49));
        QTest::keyClick(&w,Qt::Key_Escape);
        QTest::mouseRelease(&w,Qt::LeftButton,Qt::NoModifier,QPoint(440,49));
        QCOMPARE(w.selectedClipProperties().start,0LL);
        w.undo(); QCOMPARE(w.selectedClipProperties().duration,10000LL);
    }
    void crossTrackAndUndoSelection()
    {
        TimelineWidget w; w.show(); QApplication::processEvents();
        w.addImportedVideoClip("a.mp4","A",10000); w.setPlayhead(20000);
        drag(w,QPoint(260,49),QPoint(260,91));
        QCOMPARE(w.clipCount(0),0); QCOMPARE(w.clipCount(1),1);
        QCOMPARE(w.selectedClipProperties().trackName,QString("Audio 1"));
        QCOMPARE(w.selectedClipProperties().sourceDuration,10000LL);
        w.undo(); QCOMPARE(w.selectedClipProperties().trackName,QString("Video 1"));
        w.redo(); QCOMPARE(w.selectedClipProperties().trackName,QString("Audio 1"));
    }
    void lockedTrackRejectsPropertiesAndDeletion()
    {
        TimelineWidget w; w.show(); QApplication::processEvents();
        w.addImportedVideoClip("a.mp4","A",10000);
        QTest::mouseClick(&w,Qt::LeftButton,Qt::NoModifier,QPoint(60,49));
        w.selectClip(0,0);
        QVERIFY(w.selectedClipProperties().locked);
        QVERIFY(!w.setSelectedClipTiming(1000,5000));
        QTest::keyClick(&w,Qt::Key_Delete);
        QCOMPARE(w.clipCount(0),1);
        w.undo(); w.selectClip(0,0);
        QVERIFY(!w.selectedClipProperties().locked);
    }
    void overlappingDropIsCancelled()
    {
        TimelineWidget w; w.show(); QApplication::processEvents();
        w.addImportedVideoClip("a.mp4","A",10000);
        w.addImportedVideoClip("b.mp4","B",10000); w.setPlayhead(30000);
        w.selectClip(0,0);
        drag(w,QPoint(260,49),QPoint(500,49)); // A would become [5s,15s), colliding with B.
        QCOMPARE(w.clipProperties(0,0).start,0LL);
        QCOMPARE(w.clipProperties(0,1).start,10000LL);
        w.undo(); QCOMPARE(w.clipCount(0),1); // Invalid drop did not consume a history step.
    }
    void shortClipAndUnknownSource()
    {
        TimelineWidget w;
        w.addImportedVideoClip("short.mp4","Short",250);
        QVERIFY(w.setSelectedClipTiming(0,1));
        QCOMPARE(w.selectedClipProperties().duration,1LL);
        w.addClip("Audio","Placeholder",2000);
        QCOMPARE(w.selectedClipProperties().sourceDuration,0LL);
        QVERIFY(w.setSelectedClipTiming(0,4000));
    }
    void panelFollowsSelectionAndUndo()
    {
        TimelineWidget w;
        ClipPropertiesPanel panel(&w);
        auto *start = panel.findChild<QLineEdit*>("clipStart");
        auto *length = panel.findChild<QLineEdit*>("clipDuration");
        auto *end = panel.findChild<QLineEdit*>("clipEnd");
        auto *apply = panel.findChild<QPushButton*>("applyClipProperties");
        QVERIFY(start && length && end && apply);
        QVERIFY(!start->isEnabled());
        w.addImportedVideoClip("a.mp4","A",10000);
        QVERIFY(start->isEnabled()); QVERIFY(end->isReadOnly());
        start->setText("00:00:05.000"); length->setText("00:00:01.234");
        QCOMPARE(end->text(),QString("00:00:06.234")); QVERIFY(apply->isEnabled());
        apply->click(); QCOMPARE(w.selectedClipProperties().duration,1234LL);
        QVERIFY(!apply->isEnabled());
        w.undo(); QCOMPARE(start->text(),QString("00:00:00.000"));
        QCOMPARE(length->text(),QString("00:00:10.000"));
        w.redo(); QCOMPARE(end->text(),QString("00:00:06.234"));
    }
    void staleDraftIsNotAppliedToNextSelection()
    {
        TimelineWidget w;
        ClipPropertiesPanel panel(&w);
        w.addImportedVideoClip("a.mp4","A",10000);
        w.addImportedVideoClip("b.mp4","B",10000);
        w.selectClip(0,0);
        auto *start = panel.findChild<QLineEdit*>("clipStart");
        auto *apply = panel.findChild<QPushButton*>("applyClipProperties");
        start->setText("00:00:00.123");
        w.selectClip(0,1);
        QCOMPARE(start->text(),QString("00:00:10.000"));
        QVERIFY(!apply->isEnabled()); apply->click();
        QCOMPARE(w.clipProperties(0,0).start,0LL);
        QCOMPARE(w.clipProperties(0,1).start,10000LL);
    }
    void typedTrackManagement()
    {
        TimelineWidget w;
        QVERIFY(w.addTypedTrack("Audio","Music"));
        QCOMPARE(w.trackCount(),5); QCOMPARE(w.trackKind(4),QString("Audio"));
        QVERIFY(w.renameTrack(4,"Background Music"));
        QVERIFY(!w.renameTrack(4,"Video 1"));
        QVERIFY(w.moveTrack(4,1)); QCOMPARE(w.trackKind(1),QString("Audio"));
        w.undo(); QCOMPARE(w.trackKind(4),QString("Audio"));
        w.redo(); QVERIFY(w.removeTrack(1)); QCOMPARE(w.trackCount(),4);
        w.undo(); QCOMPARE(w.trackKind(1),QString("Audio"));
    }
    void splitDuplicateAndClipboard()
    {
        TimelineWidget w;w.addImportedVideoClip("a.mp4","A",10000);
        w.setPlayhead(4000);QVERIFY(w.splitSelectedClip());
        QCOMPARE(w.clipCount(0),2);QCOMPARE(w.clipProperties(0,0).duration,4000LL);
        QCOMPARE(w.selectedClipProperties().start,4000LL);
        QCOMPARE(w.selectedClipProperties().duration,6000LL);
        QCOMPARE(w.selectedClipProperties().sourceIn,4000LL);
        QVERIFY(w.clipProperties(0,0).id!=w.clipProperties(0,1).id);
        w.undo();QCOMPARE(w.clipCount(0),1);w.redo();
        QVERIFY(w.duplicateSelectedClip());QCOMPARE(w.selectedClipProperties().start,10000LL);
        QVERIFY(w.copySelectedClip());
        w.selectTrack(1);w.setPlayhead(2000);QVERIFY(w.pasteClip());
        QCOMPARE(w.selectedClipProperties().sourceIn,4000LL);
        QCOMPARE(w.selectedClipProperties().start,2000LL);
        QVERIFY(!w.pasteClip());QCOMPARE(w.clipCount(1),1);
        QVERIFY(w.cutSelectedClip());QCOMPARE(w.clipCount(1),0);
        w.undo();QCOMPARE(w.clipCount(1),1);
    }
    void rippleDeleteOnlySelectedTrack()
    {
        TimelineWidget w;w.addImportedVideoClip("a.mp4","A",10000);
        w.addImportedVideoClip("b.mp4","B",10000);
        QVERIFY(w.setSelectedClipTiming(15000,10000));
        w.addClip("Audio","audio",20000);
        w.selectClip(0,0);QVERIFY(w.rippleDeleteSelectedClip());
        QCOMPARE(w.clipCount(0),1);QCOMPARE(w.clipProperties(0,0).start,5000LL);
        QCOMPARE(w.clipProperties(1,0).start,0LL);
        w.undo();QCOMPARE(w.clipCount(0),2);QCOMPARE(w.clipProperties(0,1).start,15000LL);
    }
    void lockedTrackProtectsNewEdits()
    {
        TimelineWidget w;w.show();QApplication::processEvents();
        w.addImportedVideoClip("a.mp4","A",10000);w.setPlayhead(5000);
        QTest::mouseClick(&w,Qt::LeftButton,Qt::NoModifier,QPoint(60,49));
        w.selectClip(0,0);
        QVERIFY(w.copySelectedClip());QVERIFY(!w.cutSelectedClip());
        QVERIFY(!w.splitSelectedClip());QVERIFY(!w.duplicateSelectedClip());
        QVERIFY(!w.pasteClip());QVERIFY(!w.rippleDeleteSelectedClip());
        QVERIFY(!w.removeTrack(0));QVERIFY(!w.renameTrack(0,"Renamed"));QVERIFY(!w.moveTrack(0,1));
        QCOMPARE(w.clipCount(0),1);QCOMPARE(w.trackCount(),4);
    }
    void snappingIsOptionalAndExactPropertiesRemainExact()
    {
        TimelineWidget w;w.show();QApplication::processEvents();
        w.addImportedVideoClip("a.mp4","A",10000);
        QVERIFY(w.setSelectedClipTiming(3000,3000));w.setPlayhead(1000);
        w.setSnappingEnabled(true);
        // Move start from 3s to near 1s (5px away), then snap exactly.
        drag(w,QPoint(300,49),QPoint(209,49));
        QCOMPARE(w.selectedClipProperties().start,1000LL);
        QVERIFY(w.setSelectedClipTiming(1037,3000));
        QCOMPARE(w.selectedClipProperties().start,1037LL);
        w.setSnappingEnabled(false);
        QVERIFY(!w.snappingEnabled());
    }
    void historyStillHasBoundedSize()
    {
        TimelineWidget w;
        w.addImportedVideoClip("a.mp4","A",1000);
        for (qint64 i=1; i<=120; ++i) QVERIFY(w.setSelectedClipTiming(i*1000,1000));
        int undos=0;
        while (w.canUndo()) { w.undo(); ++undos; }
        QCOMPARE(undos,99);
    }
};
QTEST_MAIN(TimelineClipPropertiesTests)
#include "tst_timelineclipproperties.moc"
