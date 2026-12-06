#include "timelineaudiopumppolicy.h"
#include <cstdlib>
#include <iostream>
#include <random>
using namespace WfsAudioPump;
static int checks=0;
static void check(bool b,const char *why){++checks;if(!b){std::cerr<<"FAIL "<<checks<<" "<<why<<'\n';std::exit(1);}}
int main(){
    check(BufferBytes==57600&&TargetBytes==46080&&ChunkBytes==3840,"buffer constants");
    auto p=plan(BufferBytes,BufferBytes,0);check(p.generate==ChunkBytes&&p.write==ChunkBytes,"empty");
    check(plan(BufferBytes,BufferBytes-TargetBytes,0).write==0,"target reached");
    check(plan(960,960,0).generate==480&&plan(960,480,0).generate==480,"small sink capacity refill");
    check(plan(4,4,0).generate==4,"one frame sink");
    check(plan(3,3,0).write==0,"less than one frame");
    check(plan(100,101,0).write==0&&plan(100,-1,0).write==0&&plan(0,0,0).write==0,"bad capacity");
    check(plan(BufferBytes,BufferBytes,ChunkBytes+1).write==0,"invalid pending");
    check(plan(BufferBytes,BufferBytes-TargetBytes+7,31).write==7,"tail limited by room");
    Ledger l;check(l.add(ChunkBytes)&&l.accept(ChunkBytes,17)&&l.pending()==ChunkBytes-17,"short write");
    check(!l.add(ChunkBytes)&&!l.accept(l.pending(),l.pending()+1)&&l.pending()==ChunkBytes-17,"reject invalid ledger");
    check(l.accept(l.pending(),0)&&l.accept(l.pending(),l.pending())&&l.pending()==0,"zero then complete");
    Intervals meter;meter.observe(0);meter.observe(10000);meter.observe(60000);meter.observe(310000);
    check(meter.calls==4&&meter.gaps==3&&meter.totalUs==310000&&meter.maxUs==250000,"intervals");
    check(meter.over40ms==2&&meter.over100ms==1&&meter.over200ms==1,"gap buckets");
    meter.newEpoch();meter.observe(0);check(meter.gaps==3,"no inter-epoch gap");
    IdleMonitor idle;idle.observe(State::Idle,0);idle.observe(State::Active,5000);
    check(idle.entries==0&&idle.totalUs==0,"startup idle excluded");
    idle.observe(State::Idle,10000);idle.observe(State::Idle,11000);
    check(idle.entries==1&&idle.duration(15000)==5000,"no double count");
    idle.observe(State::Active,18000);idle.observe(State::Idle,20000);idle.endEpoch(26000);
    check(idle.entries==2&&idle.totalUs==14000&&idle.maxUs==8000,"idle close");
    idle.observe(State::Idle,0);idle.observe(State::Active,10000);check(idle.entries==2,"new epoch startup");
    std::mt19937_64 rng(20261206);
    // Simulated sink: random actual capacities, free space, drains, partial
    // writes and zero writes. Verify exact application-byte ledger and bound.
    for(int run=0;run<300;++run){
        const Count capacity=align(4+rng()%120000);Count queued=0;Ledger ledger;
        for(int tick=0;tick<500;++tick){
            queued=std::max<Count>(0,queued-Count(rng()%12000));
            for(int attempt=0;attempt<MaxWrites;++attempt){
                const auto oldPending=ledger.pending();const auto b=plan(capacity,capacity-queued,oldPending);
                check(b.target<=capacity&&b.target<=TargetBytes&&b.write<=capacity-queued&&b.write>=0,"budget");
                if(!b.write)break;
                if(b.generate)check(ledger.add(b.generate)&&oldPending==0,"generation");
                check(b.write<=ledger.pending()&&queued+b.write<=b.target,"offered bytes");
                const Count n=(rng()%5==0)?Count(rng()%(b.write+1)):b.write;
                check(ledger.accept(b.write,n),"write accounting");queued+=n;
                check(ledger.pending()>=0&&ledger.pending()<=ChunkBytes&&queued<=b.target,"bounded occupancy");
                if(n<b.write)break;
            }
        }
        check(ledger.generated-ledger.accepted==ledger.pending(),"ledger identity");
    }
    // Compare a nominal one-hour producer/consumer run at 10 ms cadence.
    // Inject 180 ms service gaps after warm-up, within the new queue target.
    Ledger stream;Count queued=0,missing=0,consumed=0;const Count step=10*FramesPerMs*BytesPerFrame;
    for(int tick=0;tick<360000;++tick){
        if(tick){const auto take=std::min(step,queued);queued-=take;consumed+=take;missing+=step-take;}
        if(tick>100&&tick%10000<18)continue;
        for(int attempt=0;attempt<MaxWrites;++attempt){
            const auto b=plan(BufferBytes,BufferBytes-queued,stream.pending());if(!b.write)break;
            if(b.generate)check(stream.add(b.generate),"long generation");
            check(stream.accept(b.write,b.write),"long write");queued+=b.write;
        }
    }
    check(missing==0&&stream.accepted-consumed==queued&&queued<=TargetBytes,"nominal one-hour simulation");
    std::cout<<"PASS "<<checks<<" audio pump checks\n";
}
