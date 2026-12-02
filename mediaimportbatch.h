#ifndef WFS_MEDIA_IMPORT_BATCH_H
#define WFS_MEDIA_IMPORT_BATCH_H
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace WfsImport {
// One in-flight item; the batch remains busy between asynchronous jobs.
// Generation invalidates deferred pumps after cancel or project teardown.
template<class Path> class Batch {
public:
    bool begin(std::vector<Path> paths){
        if(active_ || paths.empty())return false;
        paths_=std::move(paths);next_=succeeded_=failed_=0;
        current_.reset();active_=true;++generation_;return true;
    }
    bool active()const{return active_;}
    std::uint64_t generation()const{return generation_;}
    std::size_t total()const{return paths_.size();}
    std::size_t succeeded()const{return succeeded_;}
    std::size_t failed()const{return failed_;}
    const std::optional<Path>& current()const{return current_;}
    bool drained()const{return active_&&!current_&&next_==paths_.size();}
    std::optional<Path> take(){
        if(!active_||current_||next_==paths_.size())return std::nullopt;
        current_=paths_[next_++];return current_;
    }
    bool complete(const Path &path,bool success){
        if(!active_||!current_||*current_!=path)return false;
        if(success)++succeeded_;else ++failed_;
        current_.reset();return true;
    }
    void stop(){
        active_=false;current_.reset();paths_.clear();next_=succeeded_=failed_=0;++generation_;
    }
private:
    std::vector<Path> paths_;
    std::optional<Path> current_;
    std::size_t next_=0,succeeded_=0,failed_=0;
    std::uint64_t generation_=0;
    bool active_=false;
};
}
#endif
