#include "timelineexportprofile.h"
#include <cstdlib>
#include <iostream>
#include <random>
#include <stdexcept>
using namespace WfsExportProfile;
static Ns now=0,clockCalls=0;
static Ns fakeClock(){++clockCalls;return now;}
static unsigned checks=0;
static void expect(bool ok,const char *why){++checks;if(!ok){std::cerr<<"FAIL: "<<why<<'\n';std::exit(1);}}
int main(){
    Recorder r(fakeClock);
    expect(r.at(Stage::Frame).p95UpperMs()==-1,"no samples");
    {Scope off(nullptr,Stage::Frame);off.finish();}expect(clockCalls==0,"disabled scope no clock");
    {Scope root(&r,Stage::Render);now+=2*NsPerMs;
     {Scope frame(&r,Stage::Frame);now+=NsPerMs;
      {Scope compose(&r,Stage::Compose);now+=3*NsPerMs;
       {Scope pcm(&r,Stage::PcmRead);now+=4*NsPerMs;}now+=2*NsPerMs;}
      now+=NsPerMs;}
     now+=NsPerMs;root.finish();root.finish();}
    expect(r.at(Stage::Render).total==14*NsPerMs&&r.at(Stage::Render).self==3*NsPerMs,"root partition");
    expect(r.at(Stage::Frame).total==11*NsPerMs&&r.at(Stage::Frame).self==2*NsPerMs,"frame partition");
    expect(r.at(Stage::Compose).total==9*NsPerMs&&r.at(Stage::Compose).self==5*NsPerMs,"nested callbacks exclusive");
    expect(r.selfTotal()==r.at(Stage::Render).total,"conservation");
    try{timed(&r,Stage::Verify,[]{now+=5*NsPerMs;throw std::runtime_error("fixture");});}catch(const std::runtime_error&){}
    expect(r.at(Stage::Verify).total==5*NsPerMs&&r.selfTotal()==19*NsPerMs,"exception unwinding");
    expect(timed(&r,Stage::Fft,[]{now+=NsPerMs;return 42;})==42,"timed value");
    Stats s;for(int i=0;i<95;++i)s.add(1900000,0);for(int i=0;i<5;++i)s.add(200*NsPerMs,0);
    expect(s.p95UpperMs()==2&&s.max==200*NsPerMs&&s.calls==100,"p95 nearest rank");
    s.add(200*NsPerMs,0);expect(s.p95UpperMs()==129,"overflow p95");
    expect(spectrumStage(1)==Stage::Lines&&spectrumStage(4)==Stage::Dancing&&spectrumStage(-1)==Stage::OtherSpectrum,"mode routing");
    {
        Recorder a(fakeClock);
        {Scope compose(&a,Stage::Compose);now+=NsPerMs;
         {Scope canvas(&a,Stage::Canvas);
          timed(&a,Stage::CanvasStorage,[]{now+=2*NsPerMs;});
          {Scope copy(&a,Stage::CanvasCopy);
           timed(&a,Stage::CanvasCopyRows,[]{now+=NsPerMs;});
           timed(&a,Stage::CanvasCopyContiguous,[]{now+=2*NsPerMs;});}
          timed(&a,Stage::PainterBegin,[]{now+=4*NsPerMs;});
          now+=NsPerMs;}
         timed(&a,Stage::Bars,[]{now+=5*NsPerMs;});
         timed(&a,Stage::PainterEnd,[]{now+=NsPerMs;});
         timed(&a,Stage::CanvasAnalysis,[]{now+=20*NsPerMs;});}
        expect(a.at(Stage::Canvas).total==10*NsPerMs && a.at(Stage::Canvas).self==NsPerMs,"canvas partition");
        expect(a.at(Stage::CanvasFill).calls==0 && a.at(Stage::CanvasAnalysis).calls==1,"canvas probe separate");
        expect(a.at(Stage::CanvasCopy).total==3*NsPerMs && a.at(Stage::CanvasCopy).self==0,"copy scope partition");
        expect(a.at(Stage::CanvasCopyRows).calls==1 && a.at(Stage::CanvasCopyRows).total==NsPerMs &&
               a.at(Stage::CanvasCopyContiguous).calls==1 && a.at(Stage::CanvasCopyContiguous).total==2*NsPerMs,"copy child accounting");
        expect(a.at(Stage::Compose).total==37*NsPerMs && a.selfTotal()==a.at(Stage::Compose).total,"canvas conservation");
    }
    std::mt19937 rng(20261202);
    for(int i=0;i<10000;++i){
        Recorder a(fakeClock);const Ns x=rng()%10000000,y=rng()%10000000,z=rng()%10000000,w=rng()%10000000;
        {Scope root(&a,Stage::Render);now+=x;
         {Scope frame(&a,Stage::Frame);now+=y;timed(&a,Stage::DecoderRead,[&]{now+=z;});}now+=w;}
        expect(a.at(Stage::Render).total==x+y+z+w,"root elapsed");
        expect(a.at(Stage::Render).self==x+w&&a.at(Stage::Frame).self==y&&a.at(Stage::DecoderRead).self==z,"exclusive children");
        expect(a.selfTotal()==x+y+z+w,"random conservation");
    }
    std::cout<<"PASS "<<checks<<" export profiling checks\n";
}
