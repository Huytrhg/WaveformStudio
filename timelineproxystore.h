#ifndef WFS_TIMELINE_PROXY_STORE_H
#define WFS_TIMELINE_PROXY_STORE_H

#include "timelineframecache.h"
#include "timelineproxypolicy.h"
#include <QFuture>
#include <QImage>
#include <QString>
#include <atomic>
#include <memory>
#include <set>
#include <map>

class TimelineProxyStore {
public:
    struct Hit {QImage image; qint64 startUs=-1,endUs=-1;};
    TimelineProxyStore()=default;
    ~TimelineProxyStore();
    TimelineProxyStore(const TimelineProxyStore &)=delete;
    TimelineProxyStore &operator=(const TimelineProxyStore &)=delete;
    void setSources(const std::vector<WfsFrameCache::Source> &sources);
    void prioritize(const WfsFrameCache::Source &source);
    void reset();
    void cancelWork();
    QString status(const WfsFrameCache::Source &source) const;
    QString summary() const;
    // Idle-only metadata check; never read/decode a full pack here.
    void refreshReady();
    // Harvest an asynchronous result and start at most one idle job.
    // Return a short status message for the status bar, never Preview.
    QString poll(bool allowStart);
    bool find(const WfsFrameCache::Source &source,qint64 targetMs,Hit &hit);
private:
    struct Result {
        WfsFrameCache::Source source;
        QString pack,reason;
        std::shared_ptr<const std::vector<WfsProxy::Entry>> index;
        qint64 bytes=0,elapsedMs=0;
        bool reused=false;
    };
    static bool resident(const Result &result);
    static Result prepare(WfsFrameCache::Source source,
                          const std::shared_ptr<std::atomic_bool> &cancel);
    QFuture<Result> work_;
    std::shared_ptr<std::atomic_bool> cancel_;
    WfsFrameCache::Source working_;
    bool jobActive_=false;
    std::vector<WfsFrameCache::Source> desired_;
    std::vector<Result> ready_;
    std::set<QString> attempted_;
    std::map<QString,QString> failed_;
};

#endif
