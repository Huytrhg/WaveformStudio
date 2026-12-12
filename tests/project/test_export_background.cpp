#include "timelineexportbackground.h"
#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <random>
#include <vector>
using namespace WfsExportBackground;
static unsigned long long checks=0;
static void check(bool ok){++checks;if(!ok){std::cerr<<"FAIL "<<checks<<'\n';std::exit(1);}}
int main(){
    check(!centered(1920,1080,1920,1080).valid());
    check(!centered(1920,1080,1919,1080).valid());
    check(!centered(1920,1080,960,540).valid());
    check(!centered(1920,1080,1920,1082).valid());
    check(!centered(0,1080,0,540).valid());
    check(!centered(2147483647,1080,2,1080).valid());
    std::mt19937 rng(20261212);
    for(int n=0;n<8000;++n){
        const int cw=4+2*int(rng()%48),ch=4+2*int(rng()%32);
        const bool side=n%2;
        const int sw=side?cw-2*(1+int(rng()%(cw/2-1))):cw;
        const int sh=side?ch:ch-2*(1+int(rng()%(ch/2-1)));
        const auto p=centered(cw,ch,sw,sh);
        check(p.valid());check(p.left*2+sw==cw&&p.top*2+sh==ch);
        const std::size_t ss=std::size_t(sw)*4+(n%3?0:7),ds=std::size_t(cw)*4+(n%5?0:13);
        std::vector<unsigned char> src(ss*sh),dst(ds*ch+32,0x5a),expected=dst;
        for(auto &b:src)b=static_cast<unsigned char>(rng());
        const auto saved=src;
        for(int y=0;y<ch;++y)for(int x=0;x<cw;++x){
            auto *d=expected.data()+std::size_t(y)*ds+std::size_t(x)*4;
            if(x>=p.left&&x<p.left+sw&&y>=p.top&&y<p.top+sh)
                std::copy_n(src.data()+std::size_t(y-p.top)*ss+std::size_t(x-p.left)*4,4,d);
            else {d[0]=d[1]=d[2]=0;d[3]=255;}
        }
        Writes w;
        check(write(p,src.data(),src.size(),ss,dst.data(),dst.size()-32,ds,w));
        check(dst==expected);check(src==saved);
        check(w.videoBytes==std::uint64_t(sw)*sh*4);
        check(w.blackBytes+w.videoBytes==std::uint64_t(cw)*ch*4);
        check(w.copyCalls==std::uint64_t(!p.left&&ss==std::size_t(sw)*4&&ds==std::size_t(cw)*4?1:sh));
        const auto before=dst;
        check(!write(p,src.data(),src.size()-1,ss,dst.data(),dst.size()-32,ds,w));check(dst==before);
        check(!write(p,src.data(),src.size(),ss,dst.data(),dst.size()-33,ds,w));check(dst==before);
        check(!write(p,src.data(),src.size(),std::size_t(sw)*4-1,dst.data(),dst.size()-32,ds,w));
        auto bad=p;++bad.left;
        check(!write(bad,src.data(),src.size(),ss,dst.data(),dst.size()-32,ds,w));check(dst==before);
    }
    std::cout<<"PASS "<<checks<<" centered RGBA layout/write checks\n";
}
