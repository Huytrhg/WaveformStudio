#include "timelineproxystore.h"
#include <QBuffer>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDataStream>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QUuid>
#include <algorithm>
namespace {
QString cacheKey(const WfsFrameCache::Source &source){
    QCryptographicHash hash(QCryptographicHash::Sha256);
    hash.addData(QByteArray("wfs-indexed-jpeg-v1\0",20));
    hash.addData(QByteArray(source.path.data(),qsizetype(source.path.size())));
    hash.addData(QByteArray(1,'\0'));hash.addData(QByteArray::number(qint64(source.size)));
    hash.addData(QByteArray(1,'\0'));hash.addData(QByteArray::number(qint64(source.modifiedMs)));
    return QString::fromLatin1(hash.result().toHex());
}
}
class ProxyStoreCoverageTest final:public QObject {
    Q_OBJECT
private slots:
    void existingPacksAcrossProject(){
        // Isolate from all production caches and other tests. This fixture
        // exercises the actual disk adoption path without FFmpeg or idle.
        QStandardPaths::setTestModeEnabled(true);
        const auto oldName=QCoreApplication::applicationName();
        QCoreApplication::setApplicationName(QStringLiteral("WfsProxyCoverage-")+QUuid::createUuid().toString(QUuid::WithoutBraces));
        const auto cache=QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
        QVERIFY(!cache.isEmpty());
        struct Cleanup {QString cache,name;~Cleanup(){QDir(cache).removeRecursively();QCoreApplication::setApplicationName(name);}};
        Cleanup cleanup{cache,oldName};
        const auto root=QDir(cache).filePath("wfs-indexed-proxy-v1");
        QTemporaryDir temp;QVERIFY(temp.isValid());
        QImage img(32,24,QImage::Format_RGB32);img.fill(Qt::red);
        QByteArray jpeg;QBuffer buffer(&jpeg);QVERIFY(buffer.open(QIODevice::WriteOnly));
        QVERIFY(img.save(&buffer,"JPEG"));buffer.close();
        std::vector<WfsFrameCache::Source> sources;
        for(int i=0;i<25;++i){
            const auto path=QDir(temp.path()).filePath(QString::number(i)+".mp4");
            QFile file(path);QVERIFY(file.open(QIODevice::WriteOnly));QCOMPARE(file.write("source"),qint64(6));file.close();
            QFileInfo info(path);sources.push_back({path.toUtf8().toStdString(),info.size(),info.lastModified().toMSecsSinceEpoch()});
            if(i==24)continue; // one genuinely unprepared source
            const auto dir=QDir(root).filePath("wfs-p1-"+cacheKey(sources.back()));
            QVERIFY(QDir().mkpath(dir));
            QFile pack(QDir(dir).filePath("frames.mjpg"));QVERIFY(pack.open(QIODevice::WriteOnly));
            QCOMPARE(pack.write(jpeg),qint64(jpeg.size()));pack.close();
            QFile index(QDir(dir).filePath("index.bin"));QVERIFY(index.open(QIODevice::WriteOnly));
            QDataStream out(&index);out.setVersion(QDataStream::Qt_6_0);
            out<<quint32(0x57505331)<<quint32(1)<<qint64(jpeg.size())
                <<qint64(0)<<qint64(1000000)<<qint64(0)<<qint64(jpeg.size());
            QCOMPARE(out.status(),QDataStream::Ok);index.close();
        }
        TimelineProxyStore store;store.setSources(sources);
        QCOMPARE(store.resourceSnapshot().value("desired").toInteger(),qint64(25));
        TimelineProxyStore::Hit hit;
        for(int i=0;i<24;++i){
            store.prioritize(sources[std::size_t(i)]);
            QVERIFY(store.find(sources[std::size_t(i)],500,hit));
            QCOMPARE(hit.reason,QStringLiteral("disk-adopt"));
            QCOMPARE(hit.startUs,qint64(0));QCOMPARE(hit.endUs,qint64(1000000));
            QCOMPARE(hit.image.size(),img.size());
        }
        const auto ready=store.resourceSnapshot();
        QCOMPARE(ready.value("ready").toInteger(),qint64(24));
        QCOMPARE(ready.value("residentIndexSources").toInteger(),qint64(24));
        QCOMPARE(ready.value("foregroundDiskAdoptions").toInteger(),qint64(24));
        QCOMPARE(ready.value("indexEvictions").toInteger(),qint64(0));
        for(int i=23;i>=0;--i){
            store.prioritize(sources[std::size_t(i)]);
            QVERIFY(store.find(sources[std::size_t(i)],500,hit));
            QCOMPARE(hit.reason,QStringLiteral("resident-index"));
        }
        QVERIFY(!store.find(sources[0],1000,hit));QCOMPARE(hit.reason,QStringLiteral("target-outside-index"));
        QVERIFY(!store.find(sources.back(),0,hit));QCOMPARE(hit.reason,QStringLiteral("not-prepared"));
        const auto checks=store.resourceSnapshot().value("diskDiscoveryChecks").toInteger();
        QVERIFY(!store.find(sources.back(),0,hit));
        QCOMPARE(store.resourceSnapshot().value("diskDiscoveryChecks").toInteger(),checks);
        auto reversed=sources;std::reverse(reversed.begin(),reversed.end());store.setSources(reversed);
        QCOMPARE(store.resourceSnapshot().value("ready").toInteger(),qint64(24));
        // A deleted pack must never become an image from a stale index.
        const auto dir=QDir(root).filePath("wfs-p1-"+cacheKey(sources[0]));
        QVERIFY(QFile::remove(QDir(dir).filePath("frames.mjpg")));
        QVERIFY(!store.find(sources[0],0,hit));QCOMPARE(hit.reason,QStringLiteral("cache-missing"));
        QCOMPARE(store.resourceSnapshot().value("ready").toInteger(),qint64(23));
        QCOMPARE(store.resourceSnapshot().value("failed").toInteger(),qint64(1));
        reversed.erase(std::remove_if(reversed.begin(),reversed.end(),[&](const auto &s){return s==sources[0];}),reversed.end());
        store.setSources(reversed);
        QCOMPARE(store.resourceSnapshot().value("failed").toInteger(),qint64(0));
        store.reset();const auto empty=store.resourceSnapshot();
        for(const auto *key:{"desired","ready","failed","residentIndexPayloadBytes","residentIndexSources","foregroundDiskAdoptions","lookupHits","lookupMisses"})
            QCOMPARE(empty.value(key).toInteger(),qint64(0));
        store.setSources(reversed);
        QVERIFY(store.find(sources[1],0,hit));QCOMPARE(hit.reason,QStringLiteral("disk-adopt"));
    }
};
QTEST_GUILESS_MAIN(ProxyStoreCoverageTest)
#include "tst_proxy_store_coverage.moc"
