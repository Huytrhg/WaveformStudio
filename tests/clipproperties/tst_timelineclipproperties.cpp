#include <QtTest>
#include <QApplication>
#include <QScrollArea>
#include <QVBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPushButton>
#include "timelinewidget.h"

class TimelineClipPropertiesTests : public QObject
{
    Q_OBJECT
private:
    static void moveMouse(TimelineWidget &timeline, const QPoint &point,
                          Qt::KeyboardModifiers modifiers=Qt::NoModifier)
    {
        QMouseEvent move(QEvent::MouseMove, QPointF(point),
                         QPointF(timeline.mapToGlobal(point)), Qt::NoButton,
                         Qt::LeftButton, modifiers);
        QApplication::sendEvent(&timeline, &move);
    }
    static void drag(TimelineWidget &timeline, const QPoint &from, const QPoint &to,
                     Qt::KeyboardModifiers modifiers=Qt::NoModifier)
    {
        QTest::mousePress(&timeline,Qt::LeftButton,modifiers,from);
        moveMouse(timeline,to,modifiers);
        QTest::mouseRelease(&timeline,Qt::LeftButton,modifiers,to);
    }

private slots:

    void multiDeleteAndRippleDelete()
    {
        TimelineWidget w;w.show();QApplication::processEvents();
        using M=TimelineWidget::DroppedMedia;
        QVERIFY(w.insertDroppedMediaBatch({M{"Video","a.mp4","A",2000,true},M{"Video","b.mp4","B",2000,true},
            M{"Video","c.mp4","C",2000,true},M{"Video","d.mp4","D",2000,true}},0,0));
        const auto selectTwo=[&]{
            w.selectClip(0,0);
            QTest::mouseClick(&w,Qt::LeftButton,Qt::ControlModifier,QPoint(356,91)); // C audio at 5s.
        };
        selectTwo();
        QTest::keyClick(&w,Qt::Key_Delete);
        QCOMPARE(w.clipCount(0),2);QCOMPARE(w.clipCount(1),2);
        QCOMPARE(w.clipProperties(0,0).start,2000LL);QCOMPARE(w.clipProperties(0,1).start,6000LL);
        w.undo();QCOMPARE(w.clipCount(0),4);QCOMPARE(w.clipCount(1),4);
        w.redo();QCOMPARE(w.clipCount(0),2);w.undo();
        selectTwo();
        QTest::keyClick(&w,Qt::Key_Delete,Qt::ShiftModifier);
        QCOMPARE(w.clipCount(0),2);QCOMPARE(w.clipCount(1),2);
        QCOMPARE(w.clipProperties(0,0).start,0LL);QCOMPARE(w.clipProperties(1,0).start,0LL);
        QCOMPARE(w.clipProperties(0,1).start,2000LL);QCOMPARE(w.clipProperties(1,1).start,2000LL);
        WfsProject::Document doc;doc.timeline=w.projectTimeline();QVERIFY(WfsProject::validate(doc));
        w.undo();QCOMPARE(w.clipCount(0),4);QCOMPARE(w.clipCount(1),4);
        w.redo();QCOMPARE(w.clipCount(0),2);
    }
    void lockedMultiDeleteIsAtomic()
    {
        TimelineWidget w;w.show();QApplication::processEvents();
        using M=TimelineWidget::DroppedMedia;
        QVERIFY(w.insertDroppedMediaBatch({M{"Video","a.mp4","A",2000,true},M{"Video","b.mp4","B",2000,true}},0,0));
        QTest::mouseClick(&w,Qt::LeftButton,Qt::NoModifier,QPoint(60,91));
        w.selectClip(0,0);
        QTest::mouseClick(&w,Qt::LeftButton,Qt::ControlModifier,QPoint(260,49));
        QSignalSpy rejected(&w,&TimelineWidget::editRejected);
        QTest::keyClick(&w,Qt::Key_Delete);
        QTest::keyClick(&w,Qt::Key_Delete,Qt::ShiftModifier);
        QCOMPARE(rejected.count(),2);QCOMPARE(w.clipCount(0),2);QCOMPARE(w.clipCount(1),2);
        w.undo(); // Undo only the lock; neither failed deletion created a step.
        QCOMPARE(w.clipCount(0),2);QVERIFY(!w.clipProperties(1,0).locked);
    }
    void timelineUsesFullWidthWithoutInspector()
    {
        QWidget host;auto *layout=new QVBoxLayout(&host);auto *scroll=new QScrollArea(&host);
        scroll->setWidget(new TimelineWidget);layout->addWidget(scroll);
        host.show();QApplication::processEvents();
        QCOMPARE(layout->count(),1);
        QVERIFY(host.findChildren<QWidget *>("clipPropertiesPanel").isEmpty());
    }
    void clickAndScrubUseSeparateSeekSignals()
    {
        TimelineWidget w;w.show();QApplication::processEvents();
        w.addImportedVideoClip("a.mp4","A",10000);
        QSignalSpy immediate(&w,&TimelineWidget::seekRequested);
        QSignalSpy intermediate(&w,&TimelineWidget::scrubRequested);
        QVERIFY(immediate.isValid());QVERIFY(intermediate.isValid());
        // Ruler starts at x=116, 48 pixels/second. Press is immediate,
        // intermediate moves are coalesced, and release sends final target.
        QTest::mousePress(&w,Qt::LeftButton,Qt::NoModifier,QPoint(164,10));
        QCOMPARE(immediate.count(),1);QCOMPARE(intermediate.count(),0);
        QCOMPARE(immediate.at(0).at(0).toLongLong(),1000LL);
        moveMouse(w,QPoint(212,10));
        QCOMPARE(immediate.count(),1);QCOMPARE(intermediate.count(),1);
        QCOMPARE(intermediate.at(0).at(0).toLongLong(),2000LL);
        QTest::mouseRelease(&w,Qt::LeftButton,Qt::NoModifier,QPoint(260,10));
        QCOMPARE(immediate.count(),2);QCOMPARE(intermediate.count(),1);
        QCOMPARE(immediate.at(1).at(0).toLongLong(),3000LL);
        QCOMPARE(w.playheadPosition(),3000LL);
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
    void audioEditsAndUndo()
    {
        TimelineWidget w;w.addImportedVideoClip("a.mp4","A",10000);
        QVERIFY(w.detachSelectedAudio());QCOMPARE(w.clipCount(1),1);
        QVERIFY(w.projectTimeline().tracks[0].clips[0].audioDetached);
        QVERIFY(w.setSelectedAudioFades(1000,2000));
        QVERIFY(w.setTrackVolume(1,75));QVERIFY(w.toggleTrackSolo(1));
        QVERIFY(w.projectTimeline().tracks[1].solo);
        w.undo();QVERIFY(!w.projectTimeline().tracks[1].solo);
        w.undo();QCOMPARE(w.projectTimeline().tracks[1].volume,100);
        w.undo();QCOMPARE(w.projectTimeline().tracks[1].clips[0].fadeIn,WfsProject::Time(0));
        w.undo();QCOMPARE(w.clipCount(1),0);
        QVERIFY(!w.projectTimeline().tracks[0].clips[0].audioDetached);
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
    void snappingDefaultsOnShiftBypassesAndExactPropertiesRemainExact()
    {
        TimelineWidget w;w.show();QApplication::processEvents();
        w.addImportedVideoClip("a.mp4","A",10000);
        QVERIFY(w.setSelectedClipTiming(3000,3000));w.setPlayhead(1000);
        QVERIFY(w.snappingEnabled());
        // Move start from 3s to near 1s (5px away), then snap exactly.
        drag(w,QPoint(300,49),QPoint(209,49));
        QCOMPARE(w.selectedClipProperties().start,1000LL);
        QVERIFY(w.setSelectedClipTiming(3000,3000));
        drag(w,QPoint(300,49),QPoint(209,49),Qt::ShiftModifier);
        QCOMPARE(w.selectedClipProperties().start,1104LL);
        QVERIFY(w.snappingEnabled());
        QVERIFY(w.setSelectedClipTiming(1037,3000));
        QCOMPARE(w.selectedClipProperties().start,1037LL);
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
