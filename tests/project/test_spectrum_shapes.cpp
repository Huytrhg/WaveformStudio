// Qt defines emit as an empty macro. Exercise the production include context.
#ifndef emit
#define emit
#define WFS_TEST_DEFINED_EMIT
#endif
#include "spectrumshapegeometry.h"
#ifdef WFS_TEST_DEFINED_EMIT
#undef WFS_TEST_DEFINED_EMIT
#undef emit
#endif
#include <cstdlib>
#include <iostream>
#include <vector>
#include <random>
using namespace WfsSpectrumShapes;
int checks=0;
void check(bool ok){++checks;if(!ok){std::cerr<<"FAIL "<<checks<<'\n';std::exit(1);}}
bool near(double a,double b){return std::abs(a-b)<1e-9;}
using BandArray=std::array<float,64>;
std::vector<Shape> scene(Stage stage,Settings s,const BandArray &bands,const BandArray &peaks){
    std::vector<Shape> out;forEach(stage,s,bands.data(),int(bands.size()),peaks.data(),int(peaks.size()),[&](Shape shape){out.push_back(shape);});return out;
}
int main(){
    BandArray bands{},peaks{};
    for(int i=0;i<64;++i){bands[i]=float((i*37)%101)/100;peaks[i]=std::min(1.0f,bands[i]+0.1f);}
    const Stage hd{0,0,1920,1080};
    for(int count=8;count<=128;++count){
        auto order=particleOrder(count);std::sort(order.begin(),order.begin()+count);
        for(int i=0;i<count;++i)check(order[i]==i);
        const auto again=particleOrder(count);for(int i=1;i<count;++i)check(particleHash(std::uint32_t(again[i-1])+0x9e3779b9U)<particleHash(std::uint32_t(again[i])+0x9e3779b9U));
        for(int mode:{0,4})for(int glow:{0,75})for(bool peak:{false,true}){
            Settings s;s.mode=mode;s.columns=count;s.glow=glow;s.peakHold=peak;s.referenceWidth=1920;
            auto a=scene(hd,s,bands,peaks);
            const int per=mode==4?(glow?3:2):1+(glow?4:0)+(peak?1:0);
            check(a.size()==std::size_t(count*per));check(a.size()<=std::size_t(MaxColumns*MaxShapesPerColumn));
            for(double factor:{1.0/3,2.0/3,2.0}){
                const Stage st{13,29,hd.width*factor,hd.height*factor};auto b=scene(st,s,bands,peaks);check(a.size()==b.size());
                for(std::size_t i=0;i<a.size();++i){const auto &x=a[i],&y=b[i];
                    check(x.role==y.role && x.band==y.band && x.level==y.level && x.alphaOverride==y.alphaOverride);
                    check(near(y.x,13+x.x*factor)&&near(y.y,29+x.y*factor));
                    check(near(y.width,x.width*factor)&&near(y.height,x.height*factor)&&near(y.radius,x.radius*factor));
                    check(y.width>0&&y.height>0&&y.radius>=0&&y.radius<=std::min(y.width,y.height)/2);
                }
            }
            Settings legacy=s;legacy.referenceWidth=0;auto b=scene(hd,legacy,bands,peaks);
            for(std::size_t i=0;i<a.size();++i)check(near(a[i].x,b[i].x)&&near(a[i].y,b[i].y)&&near(a[i].radius,b[i].radius)&&near(a[i].width,b[i].width)&&near(a[i].height,b[i].height));
        }
    }
    // Verify 1080p reference equations against the former CPU renderer.
    for(int size:{1,35,100})for(int thick:{10,75,100})for(int glow:{0,100}){
        Settings s;s.mode=4;s.columns=64;s.particleSize=size;s.thickness=thick;s.glow=glow;s.referenceWidth=1920;
        auto shapes=scene(hd,s,bands,peaks);const int per=glow?3:2;
        const double stem=std::max(0.75,std::min(3.0,1920*0.0011*thick/75.0));
        const double minDot=std::max(1.8,std::min(5.0,stem*1.55));
        std::array<double,64> sorted{};for(int i=0;i<64;++i)sorted[i]=bands[i];std::sort(sorted.begin(),sorted.end(),std::greater<double>());
        const auto &order=particleOrder(64);
        for(int rank=0;rank<64;++rank){const int band=order[rank];const auto &dot=shapes[band*per+per-1],&line=shapes[band*per+per-2];
            const double v=sorted[rank],r=minDot*(0.35+1.65*size/100.0)*(1+0.85*v);
            check(dot.role==Role::Dot&&line.role==Role::Stem&&near(dot.radius,r));
            check(near(dot.width,2*r)&&near(dot.height,2*r));check(near(line.width,stem)&&near(line.radius,stem/2));
            check(near(line.height,std::max(1.0,v*1080*0.42)+stem));
            check(near(dot.x+dot.width/2,1920*0.5-1920*0.72/2+(band+0.5)*1920*0.72/64));
            check(near(dot.y+dot.height/2,1080*0.78-std::max(1.0,v*1080*0.42)));
            if(glow){const auto &halo=shapes[band*per];check(halo.role==Role::ParticleHalo&&near(halo.radius,r+(1+8*0.5)*0.65));check(near(halo.alphaOverride,0.1+0.1*v));}
        }
    }
    Settings s;s.mode=0;s.columns=64;s.glow=100;s.peakHold=true;s.referenceWidth=1920;
    auto bars=scene(hd,s,bands,peaks);for(int i=0;i<64;++i){const auto &bar=bars[i*6+4],&peak=bars[i*6+5];check(bar.role==Role::Bar&&peak.role==Role::Peak);check(near(bar.height,std::max(1.0,double(bands[i])*1080*0.42)));check(near(peak.y,1080*0.78-std::max(1.0,double(peaks[i])*1080*0.42)-3));check(near(peak.height,1.6));}
    int calls=0;forEach(hd,s,nullptr,0,nullptr,0,[&](Shape){++calls;});check(calls==0);
    s.mode=1;check(scene(hd,s,bands,peaks).empty());

    // Exact double/role/order parity for cached Bars, including warm hits,
    // changes in geometry and independent peak counts.
    {
        std::mt19937 rng(20261212);
        CachedBarsLayout cache;
        std::array<float,128> bands{},peaks{};
        Stage stage{};Settings style;int bn=0,pn=0;
        for(int n=0;n<12000;++n){
            if(n%3==0){
                stage={double(int(rng()%201)-100),double(int(rng()%201)-100),
                    double(2+rng()%3839),double(2+rng()%2159)};
                style.mode=0;style.positionX=int(rng()%101);style.positionY=int(rng()%101);
                style.columns=8+int(rng()%121);style.scale=1+int(rng()%100);
                style.height=1+int(rng()%100);style.thickness=1+int(rng()%100);
                style.glow=int(rng()%101);style.glowRadius=int(rng()%101);style.glowIntensity=int(rng()%101);
                style.peakHold=rng()%2!=0;style.referenceWidth=rng()%2?1920:0;
                bn=1+int(rng()%128);pn=int(rng()%129);
            }
            for(auto &v:bands)v=float(rng()%1001)/1000;
            for(auto &v:peaks)v=float(rng()%1001)/1000;
            const bool hit=cache.prepare(stage,style,bn,pn);
            if(n%3!=0)check(hit);
            std::vector<Shape> ref,actual;
            forEach(stage,style,bands.data(),bn,peaks.data(),pn,[&](Shape s){ref.push_back(s);});
            cache.forEachBar(bands.data(),peaks.data(),[&](Shape s){actual.push_back(s);});
            check(ref.size()==actual.size());
            for(std::size_t i=0;i<ref.size();++i){
                const auto &a=ref[i],&b=actual[i];
                check(a.x==b.x && a.y==b.y && a.width==b.width && a.height==b.height &&
                    a.radius==b.radius && a.band==b.band && a.role==b.role &&
                    a.level==b.level && a.alphaOverride==b.alphaOverride);
            }
        }
    }
    std::cout<<"PASS "<<checks<<" Spectrum geometry checks\n";
}
