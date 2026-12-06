#include "timelineaudioservicepolicy.h"
#include "timelinepcmcache.h"
#include "timelineaudiopumppolicy.h"
#include <atomic>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <thread>
using namespace WfsAudioService;
static int checks=0;
static void check(bool ok,const char *why){++checks;if(!ok){std::cerr<<"FAIL "<<why<<'\n';std::exit(1);}}
struct Packet {std::int64_t generation=0,position=0,checksum=0;};
int main(){
    static_assert(PlaybackBlocks+AnalysisBlocks==64);
    check(fresh(0,0)&&fresh(10,100010)&&!fresh(10,100011)&&!fresh(10,9)&&!fresh(-1,0),"freshness");
    Latest<Packet> latest;Packet p;std::uint64_t v=0;
    check(!latest.tryRead(v,p),"empty");
    for(int i=1;i<=100000;++i)latest.publish({i,i*48,i*49});
    check(latest.tryRead(v,p)&&p.generation==100000&&p.position==4800000&&p.checksum==4900000,"coalescing");
    check(!latest.tryRead(v,p),"no replay");
    Latest<std::shared_ptr<const Packet>> plans;
    auto original=std::make_shared<const Packet>(Packet{1,48,49});plans.publish(original);
    auto held=plans.read();plans.publish(std::make_shared<const Packet>(Packet{2,96,98}));
    check(held->generation==1&&plans.read()->generation==2,"immutable lifetime");
    plans.publish({});check(!plans.read()&&held->checksum==49,"reset release after reader");
    Latest<Packet> traffic;std::atomic_bool done{false},bad{false};std::atomic_int seen{0};
    std::thread worker([&]{
        std::uint64_t version=0;Packet sample;std::int64_t previous=0;
        while(!done.load()||previous<200000){
            if(traffic.tryRead(version,sample)){
                if(sample.generation<previous||sample.position!=sample.generation*48||sample.checksum!=sample.generation*49)bad=true;
                previous=sample.generation;++seen;
            }else std::this_thread::yield();
        }
    });
    for(int i=1;i<=200000;++i)traffic.publish({i,i*48LL,i*49LL});
    done=true;worker.join();check(!bad&&seen>0,"concurrent latest snapshots");
    check(traffic.read().generation==200000,"last snapshot");
    Latest<Transport> commands;commands.publish({1200,nowUs(),0.5f});
    const auto command=commands.read();check(command.positionMs==1200&&command.volume==0.5f&&command.stampUs>=0,"transport values");
    commands.publish({});check(commands.read().positionMs==-1,"stop invalidates sample");
    Latest<Packet> diag;check(diag.tryPublish({7,336,343})&&diag.read().generation==7,"nonblocking diagnostics");
    // Two independent owners: exercise their entire capacity and eviction
    // without sharing any cache object or holding a lock around file IO.
    WfsPcmCache::Blocks playback(PlaybackBlocks),analysis(AnalysisBlocks);
    auto load=[](std::uint64_t id,WfsPcmCache::Time first,char *out,std::size_t bytes){
        std::fill_n(out,bytes,char((id+first/WfsPcmCache::BlockFrames)%127));return true;
    };
    std::atomic_bool good{true};
    auto fill=[&](WfsPcmCache::Blocks &blocks,std::uint64_t id){
        using namespace WfsPcmCache;
        char bytes[4]{};
        for(Time i=0;i<80;++i){
            if(!blocks.read(id,80*BlockFrames,i*BlockFrames,1,bytes,load)||bytes[0]!=char((id+i)%127)||
               blocks.size()>blocks.limit()||blocks.stats().residentBytes>Time(blocks.limit())*BlockBytes)good=false;
        }
    };
    std::thread producer([&]{fill(playback,1);});fill(analysis,2);producer.join();
    check(good&&playback.size()==PlaybackBlocks&&analysis.size()==AnalysisBlocks,"partition capacity and PCM parity");
    check(playback.stats().evictions==80-PlaybackBlocks&&analysis.stats().evictions==80-AnalysisBlocks,"partition LRU");
    check(playback.stats().residentBytes+analysis.stats().residentBytes==12288000,"global resident cap");
    playback.clear();analysis.clear();check(playback.size()==0&&analysis.size()==0,"both owners reset");
    // Model independent nominal 10ms service ticks while the GUI publishes
    // no commands for 600ms. This tests policy, not OS scheduling or a sink.
    using namespace WfsAudioPump;
    Latest<Transport> transport;Ledger ledger;Count queued=0,consumed=0,missing=0;
    constexpr Count step=10*FramesPerMs*BytesPerFrame;
    std::uint64_t version=0;Transport sample;
    for(int tick=0;tick<180000;++tick){
        if(tick){const auto take=std::min(step,queued);queued-=take;consumed+=take;missing+=step-take;}
        if(tick%10000<9940&&tick%2==0)transport.publish({tick*10LL,tick*10000LL,1});
        transport.tryRead(version,sample);
        for(int attempt=0;attempt<MaxWrites;++attempt){
            const auto b=plan(BufferBytes,BufferBytes-queued,ledger.pending());
            if(!b.write)break;
            if(b.generate)check(ledger.add(b.generate),"simulated generation");
            check(ledger.accept(b.write,b.write),"simulated accepted bytes");queued+=b.write;
        }
    }
    check(missing==0&&ledger.accepted-consumed==queued&&queued<=TargetBytes,"30min nominal service with GUI stalls");
    std::cout<<"PASS "<<checks<<" checks; 300000 mailbox publications plus concurrent reads\n";
}
