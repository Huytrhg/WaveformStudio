#include "animationeditorpolicy.h"
#include <cstdlib>
#include <iostream>
#include <random>
using namespace WfsAnimation;
static int checks=0;
static void expect(bool ok,const char *why){
    ++checks;if(!ok){std::cerr<<"FAIL "<<checks<<" "<<why<<'\n';std::exit(1);}
}
static void parity(const Settings &a,const Settings &b,std::int64_t oldMs,std::int64_t oldDuration,
                   std::int64_t newMs,std::int64_t newDuration){
    const auto x=videoAt(a,oldMs,oldDuration),y=videoAt(b,newMs,newDuration);
    expect(std::abs(x.scale-y.scale)<1e-9,"scale");
    expect(std::abs(x.opacity-y.opacity)<1e-9,"opacity");
    expect(std::abs(x.rotation-y.rotation)<1e-9,"rotation");
}
int main(){
    Settings s;s.curves["VideoScale"]={{2000,100,1},{4000,200,0}};
    auto l=s,r=s;
    expect(reframe(l,10000,0)&&reframe(r,10000,5000),"split");
    expect(l.anchored&&r.anchored,"fixed units");
    const auto &lk=l.curves.at("VideoScale"),&rk=r.curves.at("VideoScale");
    expect(lk[0].position==2000*TicksPerMs&&lk[1].position==4000*TicksPerMs,"left positions");
    expect(rk[0].position==-3000*TicksPerMs&&rk[1].position==-1000*TicksPerMs,"right hidden");
    expect(visibleKeyCount(l,lk,5000)==2&&visibleKeyCount(r,rk,5000)==0,"visible split keys");
    expect(videoAt(r,0,5000).scale==200&&videoAt(r,4999,5000).scale==200,"hold final");
    expect(WfsAnimationEditor::neighbor(r,"VideoScale",0,false,domainEnd(r,5000))==-1,"no hidden previous");
    expect(WfsAnimationEditor::neighbor(r,"VideoScale",0,true,domainEnd(r,5000))==-1,"no hidden next");
    expect(WfsAnimationEditor::put(r,"VideoScale",1000*TicksPerMs,180,0,10,300),"new right key");
    expect(WfsAnimationEditor::exact(r,"VideoScale",1000*TicksPerMs)->value==180,"edit key");
    expect(l.curves.at("VideoScale").size()==2,"independent children");
    expect(WfsAnimationEditor::erase(r,"VideoScale",1000*TicksPerMs),"erase visible");
    expect(reframe(r,5000,-5000),"extend head");
    expect(r.curves==l.curves,"hidden keys restored exactly");
    expect(visibleKeyCount(l,lk,3000)==1&&visibleKeyCount(l,lk,6000)==2,"trim end restores");
    expect(WfsAnimationEditor::neighbor(l,"VideoScale",2000*TicksPerMs,true,domainEnd(l,3000))==-1,"hidden tail excluded");
    expect(WfsAnimationEditor::neighbor(l,"VideoScale",0,true,domainEnd(l,5000))==2000*TicksPerMs,"visible navigation");
    expect(WfsAnimationEditor::seekLocal(l,5000*TicksPerMs,5000)==4999,"end key seek");
    expect(WfsAnimationEditor::positionAt(l,4000,5000)==4000*TicksPerMs,"transport time");
    expect(validCurve(r.curves.at("VideoScale"),10,300,true),"anchored validation");
    expect(!validCurve({{-1,100,0}},10,300),"legacy negative invalid");
    expect(validCurve({{-1,100,0},{TimePositionLimit,200,1}},10,300,true),"anchored bounds");
    expect(!validCurve({{TimePositionLimit+1,100,0}},10,300,true),"invalid upper");
    Settings extreme;extreme.anchored=true;extreme.curves["VideoScale"]={{TimePositionLimit,100,0}};
    const auto before=extreme;
    expect(!reframe(extreme,1000,-1)&&extreme==before,"atomic overflow rejection");
    expect(!reframe(extreme,0,0)&&extreme==before,"invalid duration");
    // Even two legacy keys less than a millisecond apart remain distinct.
    Settings tiny;tiny.curves["VideoOpacity"]={{1,0,2},{2,100,1}};
    expect(reframe(tiny,1,0)&&tiny.curves.at("VideoOpacity")[0].position==1&&tiny.curves.at("VideoOpacity")[1].position==2,"sub-ms identity");
    std::mt19937_64 rng(20261204);
    for(int i=0;i<3000;++i){
        const std::int64_t d=2+rng()%43199999,cut=1+rng()%(d-1);
        Settings src;
        src.curves["VideoScale"]={{0,100,1},{3333,250,0},{7001,80,2},{10000,190,0}};
        src.curves["VideoOpacity"]={{101,90,2},{5000,20,1},{10000,99,0}};
        src.curves["VideoRotation"]={{2000,-180,0},{4200,179,1},{8011,0,0}};
        auto left=src,right=src;
        expect(reframe(left,d,0)&&reframe(right,d,cut),"random split");
        expect(validCurve(right.curves.at("VideoScale"),10,300,true),"sorted");
        for(int j=0;j<24;++j){
            const std::int64_t ms=rng()%(d+1);
            if(ms<=cut)parity(src,left,ms,d,ms,cut);
            if(ms>=cut)parity(src,right,ms,d,ms-cut,d-cut);
        }
        parity(src,left,cut,d,cut,cut);parity(src,right,cut,d,0,d-cut);
        const auto leftBefore=left;
        expect(reframe(left,cut,0)&&left==leftBefore,"tail edit no drift");
        expect(reframe(right,d-cut,-cut)&&right.curves==left.curves,"head extension exact");
        for(const auto &curve:left.curves)expect(visibleKeyCount(left,curve.second,d)==curve.second.size(),"visible extension");
        // Check at exact legacy hold boundaries when the rational time is integral.
        if(d%2==0)parity(src,left,d/2,d,d/2,d);
    }
    std::cout<<"PASS "<<checks<<" keyframe timing checks\n";
}
