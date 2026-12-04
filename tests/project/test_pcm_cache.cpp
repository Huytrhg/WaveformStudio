#include "timelinepcmcache.h"
#include <cstdlib>
#include <iostream>
#include <random>
#include <vector>
using namespace WfsPcmCache;
static int checks=0;
static void check(bool ok,const char *why){++checks;if(!ok){std::cerr<<"FAIL "<<checks<<" "<<why<<'\n';std::exit(1);}}
static unsigned char sample(std::uint64_t id,std::uint64_t byte){return static_cast<unsigned char>((byte*17+(byte>>13)*31+id*97)&255);}
int main(){
    check(decodeBudget(0,10*1024*MiB)==PerSourceLimit,"per source cap");
    check(decodeBudget(DiskLimit-100,10*1024*MiB)==100,"total cap");
    check(decodeBudget(DiskLimit-3,10*1024*MiB)==0,"frame alignment");
    check(decodeBudget(0,FreeReserve+StagingMargin+101)==100,"free disk cap");
    check(decodeBudget(0,-1)==0&&decodeBudget(-1,DiskLimit)==0&&decodeBudget(DiskLimit,DiskLimit)==0,"invalid budgets");
    check(decodeBudget(0,FreeReserve+StagingMargin)==0,"reserve");
    check(PerSourceLimit>Time(60)*60*48000*BytesPerFrame,"one hour fits");
    Blocks cache;bool fail=false;
    auto loader=[&](std::uint64_t id,Time first,char *out,std::size_t n){
        if(fail)return false;
        for(std::size_t i=0;i<n;++i)out[i]=char(sample(id,std::uint64_t(first)*BytesPerFrame+i));
        return true;
    };
    const Time length=200*BlockFrames+17;
    auto read=[&](std::uint64_t id,Time start,Time count){
        std::vector<char> result(std::size_t(count*BytesPerFrame));
        check(cache.read(id,length,start,count,result.data(),loader),"read");
        for(std::size_t i=0;i<result.size();++i)if(static_cast<unsigned char>(result[i])!=sample(id,std::uint64_t(start)*BytesPerFrame+i)){check(false,"PCM mismatch");}
        check(cache.stats().residentBytes<=Time(BlockLimit)*BlockBytes&&cache.size()<=BlockLimit,"bounded cache");
    };
    // Alternating positions in the same source: old one-window policy reloads
    // every request, the multi-block cache needs two reads for this workload.
    for(int i=0;i<1000;++i)read(1,(i%2?100:0)*BlockFrames+1000+(i%16)*960,960);
    check(cache.stats().blockMisses==2&&cache.stats().blockHits==998,"same-source alternating reuse");
    check(cache.stats().loadedBytes==2*BlockBytes,"loaded bytes");
    read(1,BlockFrames-100,300);read(1,length-17,17);read(2,length-17,17);
    check(cache.stats().blockMisses==5,"boundary EOF and source identity");
    check(!cache.read(1,length,-1,1,nullptr,loader)&&!cache.read(1,length,length,1,nullptr,loader),"invalid ranges");
    check(cache.read(1,length,length,0,nullptr,loader),"zero at EOF");
    cache.clear();
    for(std::size_t i=0;i<BlockLimit;++i)read(1,Time(i)*BlockFrames,1);
    read(1,0,1);read(1,Time(BlockLimit)*BlockFrames,1);
    check(cache.stats().evictions==1,"eviction");
    read(1,0,1);check(cache.stats().blockMisses==BlockLimit+1,"LRU keeps hot block");
    read(1,BlockFrames,1);check(cache.stats().evictions==2,"LRU evicts cold block");
    fail=true;char data[8]{};
    check(!cache.read(3,length,0,2,data,loader)&&cache.stats().readFailures==1,"failed block rejected");
    check(cache.stats().evictions==2,"failure does not evict");
    fail=false;read(3,0,2);check(cache.stats().readFailures==1,"retry works");
    cache.clear();
    // Cross-block failure: first block succeeds, second fails; retry gives
    // exact bytes, and only the successful block is retained.
    auto partial=[&](std::uint64_t id,Time first,char *out,std::size_t n){return first==0&&loader(id,first,out,n);};
    check(!cache.read(1,length,BlockFrames-1,2,data,partial),"cross-block failure");
    check(cache.size()==1&&cache.stats().requestFailures==1,"partial request not published");
    read(1,BlockFrames-1,2);
    std::mt19937_64 rng(20261204);
    for(int i=0;i<2500;++i){const Time at=Time(rng()%length);read(1+rng()%8,at,std::min<Time>(1+rng()%8192,length-at));}
    check(cache.stats().peakResidentBytes<=Time(BlockLimit)*BlockBytes,"peak bound");
    check(cache.stats().blockMisses==cache.stats().readFailures+cache.stats().evictions+cache.size(),"block accounting");
    cache.clear();check(cache.size()==0&&cache.stats().requests==0&&cache.stats().residentBytes==0,"project reset");
    std::cout<<"PASS "<<checks<<" PCM cache checks\n";
}
