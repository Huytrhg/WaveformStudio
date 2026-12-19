#include "timelineproxyorientationpolicy.h"
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <iterator>
#include <limits>
#include <random>
#include <string>
using namespace WfsProxyOrientation;
static unsigned long long checks=0;
static void check(bool ok){++checks;if(!ok){std::cerr<<"FAIL "<<checks<<'\n';std::exit(1);}}
int main(int argc,char **argv){
    // Optional FFmpeg fixture adapter: read the exact probe matrix on stdin.
    if(argc==4){
        const std::string text((std::istreambuf_iterator<char>(std::cin)),{});
        Matrix m{};
        if(!parse(text,m))return 2;
        const int rotation=verifiedRotation(m,std::stoi(argv[1]),std::stoi(argv[2]),std::stod(argv[3]));
        if(!rotation)return 3;
        std::cout<<filterForRotation(rotation)<<'\n';return 0;
    }
    constexpr Matrix clockwise={0,65536,0,-65536,0,0,0,0,1073741824};
    constexpr Matrix counter={0,-65536,0,65536,0,0,0,0,1073741824};
    constexpr Matrix inverted={-65536,0,0,0,-65536,0,0,0,1073741824};
    Matrix parsed{};
    check(parse("\n00000000: 0 65536 0\n00000001: -65536 0 0\n00000002: 0 0 1073741824\n",parsed));
    check(parsed==clockwise);
    check(!parse("00000000: 0 65536 0\n00000001: -65536 0 0\n00000002: 0 0",parsed));
    check(!parse("00000000: 0 65536 0\n00000001: -65536 0 0\n00000002: 0 0 2147483648",parsed));
    check(!parse("00000000: 0 65536 0\n00000001: -65536 0 0\n00000002: 0 0 1073741824 extra",parsed));
    check(parsed==clockwise);
    check(std::strcmp(filterForRotation(-90),"transpose=clock")==0);
    check(std::strcmp(filterForRotation(90),"transpose=cclock")==0);
    check(std::strcmp(filterForRotation(180),"hflip,vflip")==0);
    check(*filterForRotation(0)==0);check(*filterForRotation(45)==0);
    check(verifiedRotation(clockwise,1280,720,-90)==-90);
    check(verifiedRotation(clockwise,1280,720,90)==0);
    check(verifiedRotation(clockwise,1280,720,-89.999)==0);
    check(verifiedRotation(clockwise,1280,720,std::numeric_limits<double>::quiet_NaN())==0);
    check(verifiedRotation(clockwise,1280,720,std::numeric_limits<double>::infinity())==0);
    check(verifiedRotation(counter,1280,720,90)==90);
    check(verifiedRotation(inverted,1280,720,-180)==180);
    check(verifiedRotation(inverted,1280,720,180)==180);
    check(verifiedRotation(inverted,1280,720,90)==0);
    check(quarterTurn(clockwise,1,720)==0);check(quarterTurn(counter,1280,0)==0);
    std::mt19937 rng(20261219);
    for(int i=0;i<10000;++i){
        const int w=2+int(rng()%16383),h=2+int(rng()%16383);
        for(int angle:{-90,90}){
            const Matrix m=angle==-90?clockwise:counter;
            auto translated=m;
            translated[angle==-90?6:7]=(angle==-90?h:w)*65536;
            check(quarterTurn(m,w,h)==angle);
            check(verifiedRotation(translated,w,h,angle)==angle);
            check(verifiedRotation(translated,w,h,-angle)==0);
            for(int n=0;n<9;++n){auto bad=translated;bad[n]+=1;check(verifiedRotation(bad,w,h,angle)==0);}
            auto flip=m;flip[1]=-flip[1];check(quarterTurn(flip,w,h)==0);
            auto scale=m;scale[3]/=2;check(quarterTurn(scale,w,h)==0);
        }
        auto old=inverted;old[6]=w*65536;old[7]=h*65536;
        check(pure180(old,w,h));check(verifiedRotation(old,w,h,180)==180);
        check(quarterTurn(old,w,h)==0);
    }
    auto extreme=clockwise;extreme[6]=std::numeric_limits<std::int32_t>::max();
    check(quarterTurn(extreme,std::numeric_limits<int>::max(),std::numeric_limits<int>::max())==0);
    std::cout<<"PASS "<<checks<<" proxy orientation checks\n";
}
