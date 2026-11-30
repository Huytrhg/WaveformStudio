#include "../../timelineframecache.h"
#include <cstdlib>
#include <iostream>
#include <memory>
#include <random>
#include <vector>
#include <algorithm>

using namespace WfsFrameCache;
static std::size_t checks=0;
static void expect(bool ok,const char *message){
    ++checks;
    if(!ok){std::cerr<<"FAIL: "<<message<<'\n';std::exit(1);}
}
int main(){
    const Source a{"a.mp4",1000,123}, b{"b.mp4",1000,123},
                 replaced{"a.mp4",1000,124}, resized{"a.mp4",1001,123};
    Cache<int> c(12,3);Cache<int>::Hit hit;
    expect(c.insert(a,0,16667,1,4),"valid frame");
    expect(c.insert(a,33333,50000,2,4),"paced frame with hole");
    expect(c.find(a,0,hit)&&hit.image==1,"zero frame");
    expect(c.find(a,16,hit)&&hit.image==1,"last whole millisecond");
    expect(!c.find(a,17,hit)&&hit.startUs==-1,"no guessed frame in paced hole");
    expect(!c.find(a,33,hit),"no rounding into future frame");
    expect(c.find(a,34,hit)&&hit.image==2,"60fps interval");
    expect(!c.find(a,50,hit),"exclusive end");
    expect(!c.find(b,0,hit),"other source isolation");
    expect(!c.find(replaced,0,hit),"mtime invalidates lookup");
    expect(!c.find(resized,0,hit),"size invalidates lookup");
    expect(c.insert(b,0,50000,3,4),"second source");
    expect(c.find(a,0,hit),"touch LRU");
    expect(c.insert(a,50000,100000,4,4),"evict oldest");
    expect(!c.find(a,34,hit)&&c.size()==3&&c.bytes()==12,"correct LRU victim");
    expect(c.find(b,10,hit)&&hit.image==3,"same PTS different file");
    expect(c.insert(b,0,60000,5,2),"replace duplicate start");
    expect(c.size()==3&&c.bytes()==10,"replacement byte accounting");
    expect(c.find(b,55,hit)&&hit.image==5,"new interval replaces old");
    expect(!c.insert(a,-1,50000,6,4),"unknown start");
    expect(!c.insert(a,1,-1,6,4),"unknown end");
    expect(!c.insert(a,1,1,6,4),"empty interval");
    expect(!c.insert({},0,10,6,4),"invalid source");
    expect(!c.insert(a,0,10,6,0),"empty payload");
    expect(!c.insert(a,0,10,6,13),"oversized entry");
    expect(c.bytes()==10&&c.size()==3,"bad insert does not evict");
    c.clear();expect(c.bytes()==0&&c.size()==0&&!c.find(a,0,hit),"clear");
    Cache<int> countOnly(100,1);
    expect(countOnly.insert(a,0,1000,1,1)&&countOnly.insert(b,0,1000,2,1),"count cap");
    expect(countOnly.size()==1&&!countOnly.find(a,0,hit),"count eviction");
    Cache<int> disabled(100,0);expect(!disabled.insert(a,0,1000,1,1),"zero limit");
    expect(!covers(-1,0,1000),"negative target");
    expect(!covers(std::numeric_limits<std::int64_t>::max(),0,1000),"overflow target");
    expect(covers(1,1000,2000)&&!covers(2,1000,2000),"half-open exact");
    expect(!covers(0,-1,1000)&&!covers(0,0,-1),"no unknown timestamps");
    expect(seekAction(false,false,false,false,false)==SeekAction::Dispatch,"click immediate");
    expect(seekAction(true,false,true,false,false)==SeekAction::Defer,"drag debounce");
    expect(seekAction(false,true,true,true,false)==SeekAction::DispatchPending,"release flushes latest");
    expect(seekAction(true,true,true,true,false)==SeekAction::Keep,"duplicate drag");
    expect(seekAction(false,true,true,false,false)==SeekAction::Keep,"duplicate click");
    expect(seekAction(false,true,true,false,true)==SeekAction::Dispatch,"interrupt moving wait");
    expect(seekAction(false,true,false,false,false)==SeekAction::Dispatch,"gap or first click");
    for(int mask=0;mask<32;++mask){
        const bool co=mask&1,same=mask&2,requested=mask&4,pending=mask&8,interrupt=mask&16;
        const auto action=seekAction(co,same,requested,pending,interrupt);
        if(interrupt||!same||(!requested&&!pending))expect(action==(co?SeekAction::Defer:SeekAction::Dispatch),"new request matrix");
        else if(pending)expect(action==(co?SeekAction::Keep:SeekAction::DispatchPending),"pending matrix");
        else expect(action==SeekAction::Keep,"duplicate matrix");
    }
    // Independent vector LRU reference, deterministic mixed source/PTS workload.
    struct Row{int src,frame,value;std::size_t bytes;};
    const Source sources[]={a,b,replaced,resized};
    std::vector<Row> model;
    Cache<int> stress(101,9);std::mt19937 rng(20261130u);
    std::size_t modelBytes=0;
    for(int i=0;i<50000;++i){
        const int src=int(rng()%4),frame=int(rng()%30);
        const auto start=std::int64_t(frame)*40000;
        if(rng()%3){
            const std::size_t bytes=1+rng()%20;
            auto it=std::find_if(model.begin(),model.end(),[&](const Row &r){return r.src==src&&r.frame==frame;});
            if(it!=model.end()){modelBytes-=it->bytes;model.erase(it);}
            while(model.size()>=9||modelBytes+bytes>101){modelBytes-=model.back().bytes;model.pop_back();}
            model.insert(model.begin(),{src,frame,i,bytes});modelBytes+=bytes;
            expect(stress.insert(sources[src],start,start+20000,i,bytes),"stress insert");
        }else{
            const int offset=int(rng()%40);
            auto it=std::find_if(model.begin(),model.end(),[&](const Row &r){return r.src==src&&r.frame==frame&&offset<20;});
            const bool found=stress.find(sources[src],frame*40+offset,hit);
            expect(found==(it!=model.end()),"stress exact hit or miss");
            if(found){const auto row=*it;expect(hit.image==row.value,"stress payload identity");model.erase(it);model.insert(model.begin(),row);}
        }
        expect(stress.bytes()==modelBytes&&stress.size()==model.size(),"stress byte/count accounting");
        expect(stress.bytes()<=101&&stress.size()<=9,"stress budgets");
        if(i%1009==0){stress.clear();model.clear();modelBytes=0;}
    }
    Cache<std::shared_ptr<int>> shared(4,1);
    auto payload=std::make_shared<int>(42);
    expect(shared.insert(a,0,1000,payload,4),"shared image value");
    Cache<std::shared_ptr<int>>::Hit sharedHit;
    expect(shared.find(a,0,sharedHit)&&sharedHit.image==payload,"shared, not copied payload");
    shared.clear();expect(*sharedHit.image==42,"presentation owns independent lifetime");
    std::cout<<"PASS "<<checks<<" frame cache and seek dispatch checks\n";
}
