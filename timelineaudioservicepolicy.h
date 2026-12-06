#ifndef WFS_TIMELINE_AUDIO_SERVICE_POLICY_H
#define WFS_TIMELINE_AUDIO_SERVICE_POLICY_H
#include <chrono>
#include <cstdint>
#include <mutex>
#include <utility>
namespace WfsAudioService {
constexpr std::size_t PlaybackBlocks=48, AnalysisBlocks=16;
constexpr std::int64_t MaxSyncAgeUs=100000, ProfileIntervalUs=250000;
inline std::int64_t nowUs(){
    return std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}
struct Transport {
    std::int64_t positionMs=-1,stampUs=-1;
    float volume=1.0f;
};
inline bool fresh(std::int64_t stamp,std::int64_t now){
    return stamp>=0&&now>=stamp&&now-stamp<=MaxSyncAgeUs;
}
// A bounded latest-value mailbox. Real-time service uses tryRead/tryPublish:
// it never waits for a GUI-held mailbox lock. Destruction of replaced values
// happens outside the lock. Only lifecycle barriers use blocking calls.
template<class T> class Latest {
    mutable std::mutex mutex_;
    T value_{};
    std::uint64_t version_=0;
public:
    void publish(T value){
        std::lock_guard<std::mutex> guard(mutex_);using std::swap;swap(value_,value);++version_;
    }
    bool tryPublish(T value){
        std::unique_lock<std::mutex> guard(mutex_,std::try_to_lock);
        if(!guard.owns_lock())return false;
        using std::swap;swap(value_,value);++version_;return true;
    }
    T read()const{std::lock_guard<std::mutex> guard(mutex_);return value_;}
    bool tryRead(std::uint64_t &version,T &out)const{
        T next{};std::uint64_t seen;
        {
            std::unique_lock<std::mutex> guard(mutex_,std::try_to_lock);
            if(!guard.owns_lock()||version==version_)return false;
            next=value_;seen=version_;
        }
        out=std::move(next);version=seen;return true;
    }
};
}
#endif
