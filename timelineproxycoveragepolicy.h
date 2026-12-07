#ifndef WFS_TIMELINE_PROXY_COVERAGE_POLICY_H
#define WFS_TIMELINE_PROXY_COVERAGE_POLICY_H
#include <cstddef>
#include <cstdint>
#include <list>
#include <map>
#include <memory>
#include <set>
#include <utility>
#include <vector>
namespace WfsProxyCoverage {
inline constexpr std::size_t IndexBudgetBytes=64u*1024u*1024u;
struct VideoStream {int index=-1,attached=-1;};
enum class Selection { Selected, Missing, AttachedOnly, Ambiguous, Invalid };
struct SelectedStream {Selection state=Selection::Missing;int index=-1;std::size_t ordinal=0;int moving=0,attached=0;};
// Only one moving stream may qualify. Ignore explicitly attached pictures,
// not arbitrary alternate video tracks. The index is the absolute input index.
inline SelectedStream select(const std::vector<VideoStream> &streams){
    SelectedStream result;
    bool invalid=false;std::set<int> indices;
    for(std::size_t i=0;i<streams.size();++i){
        const auto s=streams[i];
        if(s.index<0||!indices.insert(s.index).second||(s.attached!=0&&s.attached!=1))invalid=true;
        if(s.attached==1)++result.attached;
        else if(s.attached==0){++result.moving;result.index=s.index;result.ordinal=i;}
    }
    if(streams.empty())result.state=Selection::Missing;
    else if(result.moving>1)result.state=Selection::Ambiguous;
    else if(invalid)result.state=Selection::Invalid;
    else if(!result.moving)result.state=Selection::AttachedOnly;
    else result.state=Selection::Selected;
    if(result.state!=Selection::Selected)result.index=-1;
    return result;
}
// Retained immutable index payload only. The disk-ready catalog is independent:
// eviction removes no pack, readiness flag or negative-cache information.
template<class Key,class Entry> class IndexCache {
public:
    using Ptr=std::shared_ptr<const std::vector<Entry>>;
    explicit IndexCache(std::size_t budget=IndexBudgetBytes):budget_(budget){}
    Ptr find(const Key &key){
        const auto it=nodes_.find(key);if(it==nodes_.end())return {};
        lru_.splice(lru_.begin(),lru_,it->second.order);return it->second.index;
    }
    bool insert(const Key &key,Ptr index){
        if(!index||index->empty()||index->size()>budget_/sizeof(Entry))return false;
        const auto bytes=index->size()*sizeof(Entry);
        erase(key);
        while(used_>budget_-bytes){erase(lru_.back());++evictions_;}
        lru_.push_front(key);nodes_.emplace(key,Node{std::move(index),lru_.begin()});used_+=bytes;
        return true;
    }
    void erase(const Key &key){
        const auto it=nodes_.find(key);if(it==nodes_.end())return;
        used_-=it->second.index->size()*sizeof(Entry);
        lru_.erase(it->second.order);nodes_.erase(it);
    }
    void clear(){nodes_.clear();lru_.clear();used_=0;evictions_=0;}
    std::size_t size()const{return nodes_.size();}
    std::size_t bytes()const{return used_;}
    std::size_t budget()const{return budget_;}
    std::uint64_t evictions()const{return evictions_;}
private:
    struct Node {Ptr index;typename std::list<Key>::iterator order;};
    std::list<Key> lru_;
    std::map<Key,Node> nodes_;
    std::size_t used_=0,budget_;
    std::uint64_t evictions_=0;
};
}
#endif
