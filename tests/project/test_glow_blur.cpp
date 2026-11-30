#include "../../spectrumglowblur.h"
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <random>
#include <vector>
#include <utility>

using Pixel = std::uint32_t;
static constexpr Pixel guard = 0x12345678u;
static std::size_t checks = 0;
static void check(bool ok) {
    ++checks;
    if (!ok) { std::cerr << "FAIL at check " << checks << '\n'; std::exit(1); }
}

// Independent transcription of the pre-patch algorithm. Deliberately sum
// each sample again and round down after each of the two passes.
static void reference(std::vector<Pixel> &image, int stride, int w, int h, int r) {
    if (r <= 0) return;
    r = std::min(r, 32);
    std::vector<Pixel> tmp(std::size_t(w) * h);
    for (int pass = 0; pass < 2; ++pass) {
        for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
            unsigned a=0, red=0, green=0, b=0, n=0;
            const int pos = pass == 0 ? x : y;
            const int extent = pass == 0 ? w : h;
            for (int k = std::max(0, pos-r); k <= std::min(extent-1, pos+r); ++k) {
                Pixel p = pass == 0 ? image[y*stride+k] : tmp[k*w+x];
                a += p >> 24; red += (p >> 16)&255; green += (p >> 8)&255; b += p&255; ++n;
            }
            const Pixel value = (a/n<<24)|(red/n<<16)|(green/n<<8)|(b/n);
            if (pass == 0) tmp[y*w+x] = value; else image[y*stride+x] = value;
        }
    }
}

int main(int argc, char **) {
    for (int n=1; n<=65; ++n) for (int sum=0; sum<=255*n; ++sum)
        check(WfsGlowBlur::quotient(sum,WfsGlowBlur::multipliers[n])==unsigned(sum/n));
    for (int opacity=0; opacity<=100; ++opacity) for (int intensity=0; intensity<=100; ++intensity) {
        double previous=-1;
        for (int glow=0; glow<=100; ++glow) {
            const double strength=WfsGlowBlur::strength(opacity,glow,intensity);
            check(strength>=previous && strength>=0 && strength<=1);
            check(std::abs(strength-double(opacity*intensity*glow)/1000000.0)<1e-12);
            previous=strength;
        }
    }
    check(WfsGlowBlur::strength(100,3,100)==0.03);
    check(WfsGlowBlur::strength(0,100,100)==0);
    check(WfsGlowBlur::strength(-1,100,100)==0);
    check(WfsGlowBlur::strength(101,101,101)==1);
    std::mt19937 rng(812036u);
    std::vector<WfsGlowBlur::Sum> columns;
    for (int w : {1,2,3,7,15,32,33,65,97}) for (int h : {1,2,3,9,16,32,35,67})
        for (int r : {0,1,2,3,7,12,24,32,40}) for (int pattern=0; pattern<4; ++pattern) {
            const int stride=w+3, tempStride=w+5;
            std::vector<Pixel> image(std::size_t(stride)*h+2,guard);
            std::vector<Pixel> scratch(std::size_t(tempStride)*h+2,guard);
            for (int y=0;y<h;++y) for (int x=0;x<w;++x) {
                const unsigned a = pattern==0 ? 0 : pattern==1 ? 255 : rng()%256;
                const auto c=[&](){return rng()%(a+1);};
                image[1+y*stride+x] = pattern==3 && (x!=w/2 || y!=h/2) ? 0 :
                    Pixel((a<<24)|(c()<<16)|(c()<<8)|c());
            }
            // Reference uses an unpadded starting offset, preserve sentinels.
            std::vector<Pixel> expected(image.begin()+1,image.end()-1);
            reference(expected,stride,w,h,r);
            WfsGlowBlur::blur(image.data()+1,stride,scratch.data()+1,tempStride,w,h,r,columns);
            check(image.front()==guard && image.back()==guard);
            check(scratch.front()==guard && scratch.back()==guard);
            for (std::size_t i=0;i<expected.size();++i) check(image[i+1]==expected[i]);
            for (int y=0;y<h;++y) for (int x=w;x<tempStride;++x) check(scratch[1+y*tempStride+x]==guard);
            for (int y=0;y<h;++y) for (int x=0;x<w;++x) {
                const Pixel p=image[1+y*stride+x]; const unsigned a=p>>24;
                check(((p>>16)&255)<=a && ((p>>8)&255)<=a && (p&255)<=a);
            }
        }
    std::cout << "PASS " << checks << " checks\n";
    if (argc>1) {
        for (const auto &size : {std::pair<int,int>{640,360},{1920,1080}}) {
            const int w=size.first,h=size.second,r=w==640?8:11;
            std::vector<Pixel> original(std::size_t(w)*h), tmp(original.size());
            for(auto &p:original) p=rng()|0xff000000u;
            auto old=original, fast=original;
            const auto start=std::chrono::steady_clock::now();
            reference(old,w,w,h,r);
            const auto middle=std::chrono::steady_clock::now();
            WfsGlowBlur::blur(fast.data(),w,tmp.data(),w,w,h,r,columns);
            const auto end=std::chrono::steady_clock::now();
            check(old==fast);
            std::cout<<w<<'x'<<h<<" radius="<<r<<" old_ms="
                <<std::chrono::duration<double,std::milli>(middle-start).count()<<" new_ms="
                <<std::chrono::duration<double,std::milli>(end-middle).count()<<'\n';
        }
    }
}
