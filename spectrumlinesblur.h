#ifndef WFS_SPECTRUM_LINES_BLUR_H
#define WFS_SPECTRUM_LINES_BLUR_H

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace WfsLinesBlur {
constexpr int MaxWidth=640,MaxHeight=360;
constexpr std::uint32_t One=65536;
using Pixel=std::uint16_t;
struct Plan {
    int radius=0,passes=1,support=0;
    std::uint32_t core=One,edge=0;
    // Small sigma: exact sampled Gaussian weights in Q16. Larger sigma:
    // three fractional boxes with matched discrete variance.
    std::array<std::uint32_t,7> taps{};
};
inline Plan plan(double sigma)
{
    Plan p;p.taps[0]=One;
    if(!std::isfinite(sigma)||sigma<0.05)return p;
    sigma=std::min(sigma,4.0);
    const int r=int(std::ceil(3*sigma));
    std::array<double,13> g{};double sum=1,variance=0;g[0]=1;
    for(int j=1;j<=r;++j){
        g[j]=std::exp(-0.5*(j/sigma)*(j/sigma));
        sum+=2*g[j];variance+=2*j*j*g[j];
    }
    if(sigma<=1.0){
        p.radius=r;p.support=r;std::uint32_t others=0;
        for(int j=1;j<=r;++j){
            p.taps[j]=std::uint32_t(std::floor(One*g[j]/sum));others+=2*p.taps[j];
        }
        p.taps[0]=One-others;
        return p;
    }
    const double v=variance/(3*sum);
    const int b=int(std::floor((std::sqrt(1+12*v)-1)/2));
    const double base=double(b)*(b+1)/3;
    const double weight=std::clamp((v-base)*(2*b+1)/(2*((b+1)*(b+1)-v)),0.0,1.0);
    p.radius=b;p.passes=3;p.support=3*(b+1);
    // Even coefficient guarantees exact DC normalization, including the
    // two fractional edge samples. No division in the rolling pixel loop.
    p.core=2*std::uint32_t(std::floor((One/2.0)/(2*b+1+2*weight)));
    p.edge=(One-(2*b+1)*p.core)/2;
    return p;
}
inline Pixel quantize(std::uint32_t sum){return Pixel((sum+One/2)>>16);}
inline void gaussianPass(const Pixel *src,Pixel *dst,int w,int h,const Plan &p,bool vertical)
{
    // Only used for sigma <= 1: at most three neighbours on each side.
    for(int y=0;y<h;++y)for(int x=0;x<w;++x){
        const auto at=std::size_t(y)*w+x;
        std::uint32_t s=p.taps[0]*src[at];
        for(int j=1;j<=p.radius;++j){
            const int axis=vertical?y:x,limit=vertical?h:w,stride=vertical?w:1;
            if(axis>=j)s+=p.taps[j]*src[at-j*stride];
            if(axis+j<limit)s+=p.taps[j]*src[at+j*stride];
        }
        dst[at]=quantize(s);
    }
}
inline void horizontal(const Pixel *src,Pixel *dst,int w,int h,const Plan &p)
{
    const int r=p.radius;
    for(int y=0;y<h;++y){
        const auto *row=src+std::size_t(y)*w;auto *out=dst+std::size_t(y)*w;
        std::uint32_t sum=0;for(int j=0;j<=r&&j<w;++j)sum+=row[j];
        for(int x=0;x<w;++x){
            const auto left=x>r?row[x-r-1]:0;
            const auto right=x+r+1<w?row[x+r+1]:0;
            out[x]=quantize(sum*p.core+std::uint32_t(left+right)*p.edge);
            if(x>=r)sum-=row[x-r];
            sum+=right;
        }
    }
}
inline void vertical(const Pixel *src,Pixel *dst,int w,int h,const Plan &p,std::vector<std::uint32_t> &sums)
{
    const int r=p.radius;sums.assign(std::size_t(w),0);
    for(int j=0;j<=r&&j<h;++j){
        const auto *row=src+std::size_t(j)*w;for(int x=0;x<w;++x)sums[x]+=row[x];
    }
    for(int y=0;y<h;++y){
        auto *out=dst+std::size_t(y)*w;
        const auto *left=y>r?src+std::size_t(y-r-1)*w:nullptr;
        const auto *right=y+r+1<h?src+std::size_t(y+r+1)*w:nullptr;
        const auto *leaving=y>=r?src+std::size_t(y-r)*w:nullptr;
        for(int x=0;x<w;++x){
            const std::uint32_t a=left?left[x]:0,b=right?right[x]:0;
            out[x]=quantize(sums[x]*p.core+(a+b)*p.edge);
            if(leaving)sums[x]-=leaving[x];
            sums[x]+=b;
        }
    }
}
// Tight alpha16 planes. Transparent zero padding (not edge replication).
// Caller pads the path by support+2 pixels; no content beyond active ROI
// is read. 16-bit intermediates avoid losing thin, low-alpha halos.
inline bool blur(std::vector<Pixel> &image,std::vector<Pixel> &scratch,
                 int w,int h,const Plan &p,std::vector<std::uint32_t> &sums)
{
    if(w<=0||h<=0||w>MaxWidth||h>MaxHeight||&image==&scratch||image.size()<std::size_t(w)*h)return false;
    if(p.support==0)return true;
    scratch.resize(std::size_t(w)*h);
    if(p.passes==1){
        gaussianPass(image.data(),scratch.data(),w,h,p,false);
        gaussianPass(scratch.data(),image.data(),w,h,p,true);
    }else for(int i=0;i<3;++i){
        horizontal(image.data(),scratch.data(),w,h,p);
        vertical(scratch.data(),image.data(),w,h,p,sums);
    }
    return true;
}
} // namespace WfsLinesBlur
#endif
