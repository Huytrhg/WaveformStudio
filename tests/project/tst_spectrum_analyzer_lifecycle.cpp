#include "spectrumanalyzer.h"
#include <QCoreApplication>
#include <QPointer>
#include <QSignalSpy>
#include <QTest>
#include <QThread>
#include <cstdio>
#include <cstring>

class SpectrumAnalyzerLifecycleTest final : public QObject
{
    Q_OBJECT
private:
    static void verifyEmpty(SpectrumAnalyzer &analyzer)
    {
        const auto snapshot=analyzer.resourceSnapshot();
        QVERIFY(!snapshot.value("ready").toBool());
        QVERIFY(!snapshot.value("parsing").toBool());
        QCOMPARE(snapshot.value("durationMs").toInteger(),qint64(0));
        QCOMPARE(snapshot.value("pcmPayloadBytes").toInteger(),qint64(0));
        QCOMPARE(snapshot.value("pcmCapacityBytes").toInteger(),qint64(0));
        QVERIFY(analyzer.spectrumAt(0).isEmpty());
        QCOMPARE(analyzer.linesLevel(0,64),0.0);
    }

private slots:
    void completedStopVersusProjectReset()
    {
        SpectrumAnalyzer analyzer;
        QSignalSpy finished(&analyzer,&SpectrumAnalyzer::analysisFinished);
        QSignalSpy errors(&analyzer,&SpectrumAnalyzer::analysisError);
        analyzer.startAnalysisProcess(QCoreApplication::applicationFilePath(),
                                      {"--wfs-pcm"});
        QTRY_COMPARE_WITH_TIMEOUT(finished.size(),1,5000);
        QCOMPARE(errors.size(),0);
        QVERIFY(analyzer.isReady());
        const auto retained=analyzer.resourceSnapshot();
        QCOMPARE(retained.value("pcmPayloadBytes").toInteger(),qint64(65536));
        QVERIFY(analyzer.durationMs()>0);
        QCOMPARE(analyzer.spectrumAt(0).size(),64);
        analyzer.stop(); // Completed Source PCM remains available on ordinary stop.
        QVERIFY(analyzer.isReady());
        QCOMPARE(analyzer.resourceSnapshot().value("pcmPayloadBytes"),
                 retained.value("pcmPayloadBytes"));
        analyzer.resetForProject();
        verifyEmpty(analyzer);
        analyzer.resetForProject(); // Idempotent, including no process.
        verifyEmpty(analyzer);
        QCOMPARE(finished.size(),1);
        QCOMPARE(errors.size(),0);
    }

    void resetDuringDecodeAndStartNewGeneration()
    {
        SpectrumAnalyzer analyzer;
        QSignalSpy finished(&analyzer,&SpectrumAnalyzer::analysisFinished);
        QSignalSpy errors(&analyzer,&SpectrumAnalyzer::analysisError);
        analyzer.startAnalysisProcess(QCoreApplication::applicationFilePath(),
                                      {"--wfs-pcm-wait"});
        QTRY_COMPARE_WITH_TIMEOUT(analyzer.resourceSnapshot().value("pcmPayloadBytes").toInteger(),
                                  qint64(65536),5000);
        QPointer<QProcess> old(analyzer.process);
        QVERIFY(old && old->state()!=QProcess::NotRunning);
        analyzer.resetForProject();
        verifyEmpty(analyzer);
        QCOMPARE(finished.size(),0);
        QCOMPARE(errors.size(),0);
        analyzer.startAnalysisProcess(QCoreApplication::applicationFilePath(),
                                      {"--wfs-pcm"});
        QTRY_COMPARE_WITH_TIMEOUT(finished.size(),1,5000);
        QTRY_VERIFY_WITH_TIMEOUT(old.isNull(),5000);
        QCOMPARE(errors.size(),0);
        QCOMPARE(analyzer.resourceSnapshot().value("pcmPayloadBytes").toInteger(),qint64(65536));
        analyzer.resetForProject();
        verifyEmpty(analyzer);
    }

    void cancelSynchronouslyOnStarted()
    {
        SpectrumAnalyzer analyzer;
        QSignalSpy finished(&analyzer,&SpectrumAnalyzer::analysisFinished);
        QSignalSpy errors(&analyzer,&SpectrumAnalyzer::analysisError);
        connect(&analyzer,&SpectrumAnalyzer::analysisStarted,&analyzer,
                [&analyzer]{analyzer.resetForProject();});
        analyzer.startAnalysisProcess(QCoreApplication::applicationFilePath(),
                                      {"--wfs-pcm"});
        verifyEmpty(analyzer);
        QTest::qWait(50);
        QCOMPARE(finished.size(),0);
        QCOMPARE(errors.size(),0);
    }
};

int main(int argc,char **argv)
{
    // Deterministic PCM producer: the same executable is launched by QProcess.
    // Zeros contain no newline bytes, including on Windows text stdout.
    if(argc==2 && (std::strcmp(argv[1],"--wfs-pcm")==0 ||
                   std::strcmp(argv[1],"--wfs-pcm-wait")==0)){
        const char pcm[65536]={};
        if(std::fwrite(pcm,1,sizeof(pcm),stdout)!=sizeof(pcm) ||
           std::fflush(stdout)!=0)return 1;
        if(std::strcmp(argv[1],"--wfs-pcm-wait")==0)QThread::msleep(30000);
        return 0;
    }
    QCoreApplication app(argc,argv);
    SpectrumAnalyzerLifecycleTest test;
    return QTest::qExec(&test,argc,argv);
}
#include "tst_spectrum_analyzer_lifecycle.moc"
