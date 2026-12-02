#include "../../mediaimportbatch.h"
#include <cstdlib>
#include <iostream>
#include <random>
#include <string>
using WfsImport::Batch;
static unsigned checks=0;
static void expect(bool ok,const char *what){++checks;if(!ok){std::cerr<<"FAIL: "<<what<<'\n';std::exit(1);}}
int main(){
    Batch<std::string> b;
    expect(!b.begin({})&&!b.active(),"empty selection");
    expect(b.begin({"one.mp4","two.wav","three.mkv"}),"start batch");
    const auto first=b.generation();
    expect(!b.begin({"other"})&&b.total()==3,"reject nested batch");
    expect(b.take()=="one.mp4"&&!b.take(),"one in-flight");
    expect(!b.complete("stale",true)&&b.current()=="one.mp4","wrong completion ignored");
    expect(b.complete("one.mp4",true)&&b.active()&&!b.drained(),"busy between jobs");
    expect(b.take()=="two.wav"&&b.complete("two.wav",false),"failure advances queue");
    expect(b.take()=="three.mkv"&&b.complete("three.mkv",true),"continue after failure");
    expect(b.drained()&&b.active()&&b.succeeded()==2&&b.failed()==1,"report before stop");
    b.stop();expect(!b.active()&&b.generation()!=first&&!b.take(),"stop invalidates pump");
    std::mt19937 rng(20261202);
    for(int i=0;i<5000;++i){
        const int n=1+rng()%20,stopAt=rng()%(n+1);
        std::vector<std::string> paths;
        for(int j=0;j<n;++j)paths.push_back(std::to_string(j));
        expect(b.begin(paths),"begin randomized");
        const auto token=b.generation();std::size_t ok=0,failed=0;
        for(int j=0;j<stopAt;++j){
            const auto path=b.take();expect(path&&*path==paths[j]&&!b.take(),"ordered serial dispatch");
            const bool success=rng()%2;expect(b.complete(*path,success),"completion");
            success?++ok:++failed;
            expect(b.active()&&b.succeeded()==ok&&b.failed()==failed,"counters and busy");
        }
        expect(b.drained()==(stopAt==n),"drained state");
        if(stopAt<n)expect(bool(b.take()),"cancel in flight");
        b.stop();expect(!b.active()&&b.generation()!=token&&!b.current(),"cancel clears active");
        expect(!b.complete(paths[0],true),"late completion ignored");
    }
    std::cout<<"PASS "<<checks<<" media batch checks\n";
}
