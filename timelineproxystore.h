#ifndef WFS_TIMELINE_PROXY_STORE_H
#define WFS_TIMELINE_PROXY_STORE_H

#include "timelineframecache.h"
#include "timelineproxypolicy.h"
#include "timelineproxycoveragepolicy.h"
#include <QFuture>
#include <QElapsedTimer>
#include <QImage>
#include <QJsonObject>
#include <QString>
#include <atomic>
#include <memory>
#include <set>
#include <map>

class TimelineProxyStore {
public:
    struct Hit {QImage image; qint64 startUs=-1,endUs=-1;QString reason;};
    static QString sourceId(const WfsFrameCache::Source &source);
    TimelineProxyStore();
    ~TimelineProxyStore();
    TimelineProxyStore(const TimelineProxyStore &)=delete;
    TimelineProxyStore &operator=(const TimelineProxyStore &)=delete;
    void setSources(const std::vector<WfsFrameCache::Source> &sources);
    void prioritize(const WfsFrameCache::Source &source);
    void reset(const char *reason="project-reset");
    void cancelWork(const char *reason="foreground-request");
    // Only for status/diagnostics. Does not grant permission to start a job.
    bool hasPendingWork() const {
        return jobActive_ || ready_.size()+failed_.size()<desired_.size();
    }
    QString status(const WfsFrameCache::Source &source) const;
    QString summary() const;
    // GUI-thread metadata only: no filesystem walk, future wait or pack read.
    QJsonObject resourceSnapshot() const {
        qint64 packBytes=0,indexEntries=0,deferred=0;
        for(const auto &f:failed_)if(f.second==QStringLiteral("disk-budget-deferred") ||
            f.second==QStringLiteral("disk-free-space-deferred"))++deferred;
        for(const auto &pair:ready_){
            packBytes+=pair.second.bytes;indexEntries+=pair.second.frames;
        }
        return {{"desired",qint64(desired_.size())},{"ready",qint64(ready_.size())},
            {"failed",qint64(failed_.size())},{"attempted",qint64(attempted_.size())},
            {"jobActive",jobActive_},{"readyPackDiskBytes",packBytes},
            {"catalogIndexEntries",indexEntries},
            {"residentIndexEntries",qint64(indices_.bytes()/sizeof(WfsProxy::Entry))},
            {"residentIndexPayloadBytes",qint64(indices_.bytes())},
            {"residentIndexSources",qint64(indices_.size())},
            {"residentIndexBudgetBytes",qint64(indices_.budget())},
            {"indexEvictions",qint64(indices_.evictions())},
            {"indexReloads",qint64(indexReloads_)},{"foregroundDiskAdoptions",qint64(diskAdoptions_)},
            {"diskDiscoveryChecks",qint64(diskChecks_)},
            {"lookupHits",qint64(lookupHits_)},{"lookupMisses",qint64(lookupMisses_)},
            {"perSourceLimitBytes",qint64(WfsProxy::sourceBytes)},
            {"diskBudgetBytes",diskBudgetBytes_},{"diskDeferred",deferred}};
    }
    // Idle-only metadata check; never read/decode a full pack here.
    void refreshReady();
    // Harvest an asynchronous result and start at most one idle job.
    // Return a short status message for the status bar, never Preview.
    QString poll(bool allowStart,qint64 idleMs);
    bool waitingForRetry(qint64 idleMs) const;
    bool find(const WfsFrameCache::Source &source,qint64 targetMs,Hit &hit);
private:
    struct Result {
        WfsFrameCache::Source source;
        QString pack,reason;
        std::shared_ptr<const std::vector<WfsProxy::Entry>> index;
        qint64 bytes=0,elapsedMs=0,frames=0;
        bool reused=false;
    };
    static QString residentFailure(const Result &result);
    bool publishReady(Result result);
    void invalidateReady(const QString &id,const QString &reason);
    bool discoverExisting(const WfsFrameCache::Source &source,const QString &id,QString &reason);
    static Result prepare(WfsFrameCache::Source source,
                          const std::shared_ptr<std::atomic_bool> &cancel,quint64 jobId,
                          qint64 diskBudget,const std::set<QString> &protectedKeys);
    const qint64 diskBudgetBytes_;
    QFuture<Result> work_;
    std::shared_ptr<std::atomic_bool> cancel_;
    WfsFrameCache::Source working_;
    bool jobActive_=false;
    quint64 jobId_=0; // Monotonic per store; not reset on New/Open.
    QElapsedTimer jobClock_;
    QString cancellationReason_;
    qint64 cancelRequestAgeMs_=-1;
    std::vector<WfsFrameCache::Source> desired_;
    // Disk-ready metadata is independent from bounded resident indexes.
    // Catalog entries retain no index shared_ptr after publication.
    std::map<QString,Result> ready_;
    std::set<QString> desiredKeys_,diskChecked_;
    WfsProxyCoverage::IndexCache<QString,WfsProxy::Entry> indices_;
    QString validateAfter_;
    quint64 indexReloads_=0,diskAdoptions_=0,diskChecks_=0,lookupHits_=0,lookupMisses_=0;
    std::set<QString> attempted_;
    std::map<QString,QString> failed_;
    std::map<QString,unsigned> interruptions_; // Only desired source identities.
    unsigned interruptions(const QString &id) const;
};

#endif
