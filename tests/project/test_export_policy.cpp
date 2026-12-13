#include "timelineexportpolicy.h"
#include <cstdlib>
#include <cstring>
#include <iostream>
using namespace WfsExportPolicy;
static unsigned checks=0;
static void check(bool ok,const char *message){
    ++checks;if(!ok){std::cerr<<"FAIL: "<<message<<'\n';std::exit(1);}
}
int main(){
    check(!DefaultGpuProbe,"GPU probe default");
    check(!DefaultOptimizedBars,"Reference Bars default");
    check(DefaultFittedBackground,"Fitted background default");
    check(!DefaultDisposableFrame,"Reference transport default");
    for(int mask=0;mask<32;++mask){
        const bool requested=mask&1,analysis=mask&2,bars=mask&4,contiguous=mask&8,pass=mask&16;
        const auto g=gate(requested,analysis,bars,contiguous);
        const auto want=!requested?Gate::NotRequested:analysis?Gate::CanvasAnalysis:
            bars?Gate::OptimizedBars:!contiguous?Gate::RowCopyOverride:Gate::Ready;
        check(g==want,"gate priority");
        check(enabled(g,pass)==(requested&&!analysis&&!bars&&contiguous&&pass),"effective route");
        check(!enabled(g,false),"failed preflight never enables route");
    }
    check(std::strcmp(status(Gate::NotRequested),"not-run")==0,"not requested status");
    check(std::strcmp(status(Gate::CanvasAnalysis),"reference-canvas-analysis-enabled")==0,"analysis status");
    check(std::strcmp(status(Gate::OptimizedBars),"reference-optimized-bars-enabled")==0,"Bars status");
    check(std::strcmp(status(Gate::RowCopyOverride),"reference-row-copy-override")==0,"row override status");
    check(std::strcmp(status(Gate::Ready),"ready")==0,"ready status");
    std::cout<<"PASS "<<checks<<" export policy checks\n";
}
