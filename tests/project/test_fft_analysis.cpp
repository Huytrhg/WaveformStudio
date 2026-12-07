#include "timelinespectrumfft.h"
#include "referencefft_opt44c.h"
#include "spectrumlinesresponse.h"
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <random>
#include <vector>
using namespace WfsTimelineFft;
using Pcm=std::array<unsigned char,FftSize*4>;
static unsigned checks=0;
static float maxError=0;
static double maxActivityError=0;
static unsigned different=0;
static void check(bool ok,const char *why){++checks;if(!ok){std::cerr<<"FAIL "<<checks<<" "<<why<<'\n';std::exit(1);}}
static void put(unsigned char *p,int n){const auto v=std::uint16_t(n);p[0]=v&255;p[1]=v>>8;}
static double referenceActivity(const unsigned char *pcm,std::size_t bytes,int frames){
    const auto read=[](const unsigned char *p){const int v=int(p[0])+(int(p[1])<<8);return (v>=32768?v-65536:v)/32768.0;};
    return WfsLines::activityFromStereo(frames,[&](int i)->std::pair<double,double>{
        const auto at=std::size_t(i)*4;
        if(!pcm||at+4>bytes)return {0,0};
        return {read(pcm+at),read(pcm+at+2)};
    });
}
static void compare(const Pcm &pcm){
    const auto a=bands(pcm.data(),pcm.size()),b=WfsReferenceFft::bands(pcm.data(),pcm.size());
    for(int i=0;i<BandCount;++i){
        const auto delta=std::abs(a[i]-b[i]);maxError=std::max(maxError,delta);different+=a[i]!=b[i];
        check(std::isfinite(a[i])&&a[i]>=0&&a[i]<=1&&delta<=0.000002f,"FFT reference parity");
    }
}
static void compareActivity(const unsigned char *p,std::size_t bytes,int frames){
    const auto a=WfsLines::activityFromStereo16(p,bytes,frames),b=referenceActivity(p,bytes,frames);
    maxActivityError=std::max(maxActivityError,std::abs(a-b));check(a==b,"exact 20ms activity parity");
}
int main(int argc,char **){
    Pcm pcm{};bool zero=false;
    check(bands(nullptr,0,&zero)==Bands{}&&!zero,"invalid null");
    check(bands(pcm.data(),pcm.size()-1,&zero)==Bands{}&&!zero,"invalid length");
    check(bands(pcm.data(),pcm.size(),&zero)==Bands{}&&zero,"silence fast path");compare(pcm);
    for(int i=0;i<FftSize;++i){put(pcm.data()+i*4,32767);put(pcm.data()+i*4+2,-32767);}
    check(bands(pcm.data(),pcm.size(),&zero)==Bands{}&&zero,"antiphase mono cancellation");compare(pcm);
    check(WfsLines::activityFromStereo16(pcm.data(),pcm.size(),960)==1,"antiphase Lines retained");
    for(int i=0;i<FftSize;++i){put(pcm.data()+i*4,-32768);put(pcm.data()+i*4+2,-32768);}compare(pcm);
    for(int p:{0,1,1024,2046,2047}){pcm={};put(pcm.data()+p*4,-32768);compare(pcm);}
    for(int frequency:{20,30,55,110,440,1000,5000,18000,23000})for(int amplitude:{1,16,128,8192,32767}){
        for(int i=0;i<FftSize;++i){const int v=int(amplitude*std::sin(6.283185307179586*frequency*i/SampleRate));put(pcm.data()+i*4,v);put(pcm.data()+i*4+2,v);}compare(pcm);
    }
    std::mt19937 rng(20261207);std::vector<Pcm> fixtures(128);
    for(int n=0;n<1500;++n){
        const int limit=1+int(rng()%32768);
        for(int i=0;i<FftSize*2;++i)put(pcm.data()+2*i,int(rng()%unsigned(2*limit))-limit);
        compare(pcm);compareActivity(pcm.data(),std::size_t(rng()%3841),960);compareActivity(pcm.data(),3528,882);
        if(n<int(fixtures.size()))fixtures[std::size_t(n)]=pcm;
    }
    compareActivity(nullptr,0,960);compareActivity(pcm.data(),1,960);compareActivity(pcm.data(),pcm.size(),0);
    for(int v:{-32768,-32767,-1,0,1,16,128,8192,32767}){for(int i=0;i<FftSize*2;++i)put(pcm.data()+i*2,v);compareActivity(pcm.data(),3840,960);}
    std::cout<<"PASS "<<checks<<" FFT and Lines checks; differing bands "<<different<<", max FFT error "<<maxError<<", max activity error "<<maxActivityError<<'\n';
    if(argc>1){
        constexpr int runs=4096;volatile float checksum=0;
        auto measure=[&](auto fn){const auto start=std::chrono::steady_clock::now();for(int i=0;i<runs;++i){const auto &p=fixtures[std::size_t(i)%fixtures.size()];checksum+=fn(p)[std::size_t(i)%BandCount];}return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();};
        auto old=[](const Pcm &p){return WfsReferenceFft::bands(p.data(),p.size());};auto next=[](const Pcm &p){return bands(p.data(),p.size());};
        for(int i=0;i<3;++i){const double a=measure(old),b=measure(next);std::cout<<"FFT "<<runs<<" non-silent windows: reference "<<a<<" ms, candidate "<<b<<" ms, ratio "<<a/b<<'\n';}
        std::cout<<"checksum "<<checksum<<'\n';
    }
}
