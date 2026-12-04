#ifndef WFS_TIMELINE_PROXY_STORE_H
#define WFS_TIMELINE_PROXY_STORE_H

#include "timelineframecache.h"
#include "timelineproxypolicy.h"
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
    struct Hit {QImage image; qint64 startUs=-1,endUs=-1;};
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
        for(const auto &r:ready_){
            packBytes+=r.bytes;
            if(r.index)indexEntries+=qint64(r.index->size());
        }
        return {{"desired",qint64(desired_.size())},{"ready",qint64(ready_.size())},
            {"failed",qint64(failed_.size())},{"attempted",qint64(attempted_.size())},
            {"jobActive",jobActive_},{"readyPackDiskBytes",packBytes},
            {"residentIndexEntries",indexEntries},
            {"residentIndexPayloadBytes",indexEntries*qint64(sizeof(WfsProxy::Entry))},
            {"perSourceLimitBytes",qint64(WfsProxy::sourceBytes)},
            {"diskBudgetBytes",diskBudgetBytes_},{"diskDeferred",deferred},
            {"residentSourceLimit",qint64(WfsProxy::maxResidentSources)}};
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
        qint64 bytes=0,elapsedMs=0;
        bool reused=false;
    };
    static QString residentFailure(const Result &result);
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
    std::vector<Result> ready_;
    std::set<QString> attempted_;
    std::map<QString,QString> failed_;
    std::map<QString,unsigned> interruptions_; // Only desired source identities.
    unsigned interruptions(const QString &id) const;
};

#endif
