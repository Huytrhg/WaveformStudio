#include "animationeditorpolicy.h"
#include <cstdlib>
#include <iostream>
#include <random>
using namespace WfsAnimationEditor;
static int checks=0;
static void expect(bool ok){++checks;if(!ok){std::cerr<<"FAIL at "<<checks<<"\n";std::exit(1);}}
int main(){
    WfsAnimation::Settings s;
    expect(!put(s,"VideoX",-1,0,0,-100,100));expect(s.empty());
    expect(!put(s,"VideoX",100,101,0,-100,100));expect(s.empty());
    expect(!put(s,"VideoX",100,0,3,-100,100));expect(s.empty());
    expect(put(s,"VideoX",5000,30,1,-100,100));
    expect(put(s,"VideoX",0,0,0,-100,100));
    expect(put(s,"VideoX",10000,100,2,-100,100));
    expect(put(s,"VideoX",5000,40,1,-100,100));
    expect(s.curves.at("VideoX").size()==3);
    expect(exact(s,"VideoX",5000)->value==40);
    expect(neighbor(s,"VideoX",5000,false)==0);
    expect(neighbor(s,"VideoX",5000,true)==10000);
    expect(neighbor(s,"VideoX",0,false)==-1);
    expect(neighbor(s,"VideoX",10000,true)==-1);
    expect(!erase(s,"VideoX",1));expect(erase(s,"VideoX",5000));
    expect(erase(s,"VideoX",0));expect(erase(s,"VideoX",10000));expect(s.empty());
    for(int i=0;i<256;++i)expect(put(s,"VideoScale",i,100,0,10,300));
    expect(!put(s,"VideoScale",5000,200,0,10,300));
    expect(put(s,"VideoScale",255,200,2,10,300));
    expect(exact(s,"VideoScale",255)->easing==2);
    expect(WfsAnimation::validCurve(s.curves.at("VideoScale"),10,300));
    expect(seekLocal(10000,1)==0);expect(seekLocal(10000,5000)==4999);
    expect(positionAt(-100,1000)==0);expect(positionAt(2000,1000)==10000);
    std::mt19937_64 rng(20261204);
    for(int i=0;i<50000;++i){
        const Time duration=1+rng()%43200000;
        const int p=rng()%10001;
        const auto ms=seekLocal(p,duration);
        expect(ms>=0&&ms<duration);
        expect(positionAt(ms,duration)>=0&&positionAt(ms,duration)<=10000);
        expect(std::abs(double(ms)-double(duration)*p/10000)<=1.0);
        if(duration>=10000&&p<10000)expect(positionAt(ms,duration)==p);
    }
    std::cout<<"PASS "<<checks<<" checks\n";
}
