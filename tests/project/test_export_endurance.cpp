#include "timelineexportendurance.h"
#include <cstdlib>
#include <iostream>
#include <thread>
using namespace WfsExportEndurance;
static unsigned checks=0;
static void check(bool ok,const char *why){++checks;if(!ok){std::cerr<<"FAIL "<<checks<<" "<<why<<'\n';std::exit(1);}}
int main(){
    {CancelGate g;check(g.state()==State::Working&&!g.load(),"initial");
        check(g.request()&&g.load(),"early cancellation");
        check(!g.request()&&!g.beginCommit(),"cancel excludes commit");
        check(g.finish()==State::CancelRequested,"cancel final state");
        check(!g.request()&&!g.beginCommit()&&!g.load(),"finished terminal");}
    {CancelGate g;check(g.beginCommit(),"commit permission");
        check(!g.request()&&!g.beginCommit()&&!g.load(),"late cancel rejected");
        check(g.finish()==State::Committing,"commit final state");
        check(!g.request()&&!g.beginCommit(),"finished commit terminal");}
    {CancelGate g;check(g.finish()==State::Working,"failure before commit");
        check(!g.request()&&!g.beginCommit(),"failed terminal");}
    // Exercise cancellation versus publication on competing threads with
    // many fresh gates, without relying on timing or sleeps for correctness.
    constexpr int rounds=20000;
    for(int i=0;i<rounds;++i){
        CancelGate g;std::atomic_bool start{false};bool cancelled=false,committed=false;
        std::thread worker([&]{while(!start.load())std::this_thread::yield();committed=g.beginCommit();});
        start.store(true);
        if(i%2)std::this_thread::yield();
        cancelled=g.request();worker.join();
        check(cancelled!=committed,"exactly one race winner");
        check(g.load()==cancelled,"worker observes accepted cancellation");
        check(g.finish()==(cancelled?State::CancelRequested:State::Committing),"terminal reason");
        check(!g.request()&&!g.beginCommit(),"no post-finish changes");
    }
    std::cout<<"PASS "<<checks<<" export cancellation and commit-gate checks\n";
}
