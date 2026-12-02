#include "../../spectrumlinesblur.h"
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <random>
#include <string>
using namespace WfsLinesBlur;
static unsigned checks=0;
static void expect(bool ok,const char *why){++checks;if(!ok){std::cerr<<"FAIL: "<<why<<'\n';std::exit(1);}}
static std::vector<Pixel> naive(const std::vector<Pixel> &in,int w,int h,const Plan &p)
{
    auto a=in,b=in;const int r=p.radius+(p.passes==3?1:0);
    for(int pass=0;pass<p.passes;++pass)for(bool vertical:{false,true}){
        for(int y=0;y<h;++y)for(int x=0;x<w;++x){
            std::uint64_t sum=0;
            for(int j=-r;j<=r;++j){
                const int u=x+(vertical?0:j),v=y+(vertical?j:0);
                if(u<0||v<0||u>=w||v>=h)continue;
                const auto weight=p.passes==1?p.taps[std::abs(j)]:(std::abs(j)>p.radius?p.edge:p.core);
                sum+=std::uint64_t(weight)*a[std::size_t(v)*w+u];
            }
            b[std::size_t(y)*w+x]=Pixel((sum+One/2)>>16);
        }
        a.swap(b);
    }
    return a;
}
static std::vector<double> weights(double sigma)
{
    const int r=int(std::ceil(3*sigma));std::vector<double> g(2*r+1);double sum=0;
    for(int j=-r;j<=r;++j){g[j+r]=std::exp(-0.5*(j/sigma)*(j/sigma));sum+=g[j+r];}
    for(auto &v:g)v/=sum;
    return g;
}
static void reference(const std::vector<Pixel> &in,int w,int h,double sigma,std::vector<Pixel> &out,std::vector<float> &temp)
{
    const auto g=weights(sigma);const int r=int(g.size()/2);temp.resize(in.size());out.resize(in.size());
    for(int y=0;y<h;++y)for(int x=0;x<w;++x){
        double sum=0;for(int j=std::max(-r,-x);j<=std::min(r,w-1-x);++j)sum+=g[j+r]*in[std::size_t(y)*w+x+j];
        temp[std::size_t(y)*w+x]=float(sum);
    }
    for(int y=0;y<h;++y)for(int x=0;x<w;++x){
        double sum=0;for(int j=std::max(-r,-y);j<=std::min(r,h-1-y);++j)sum+=g[j+r]*temp[std::size_t(y+j)*w+x];
        out[std::size_t(y)*w+x]=Pixel(std::lround(sum));
    }
}
int main(int argc,char **argv){
    std::mt19937 rng(20261202);std::vector<Pixel> scratch;std::vector<std::uint32_t> sums;
    double worstTv=0,worstPeak=0;
    for(int k=5;k<=400;++k){
        const double sigma=k/100.;const auto p=plan(sigma);
        expect(p.support<=12,"bounded support");
        if(p.passes==3)expect((2*p.radius+1)*p.core+2*p.edge==One,"normalized box");
        else {std::uint32_t s=p.taps[0];for(int j=1;j<=p.radius;++j)s+=2*p.taps[j];expect(s==One,"normalized Gaussian");}
        // Long 1D impulse embedded in a tall constant column, avoiding
        // the vertical border. Compare with sampled Gaussian in 1D.
        constexpr int w=41,h=29,cx=w/2,cy=h/2;
        std::vector<Pixel> a(w*h);for(int y=0;y<h;++y)a[y*w+cx]=65535;
        expect(blur(a,scratch,w,h,p,sums),"impulse blur");
        const auto g=weights(sigma);const int r=int(g.size()/2);double tv=0,mass=0,peak=0;
        for(int x=0;x<w;++x){const int j=x-cx;const double wanted=std::abs(j)<=r?g[j+r]:0;
            const double actual=a[cy*w+x]/65535.;mass+=actual;tv+=std::abs(actual-wanted);peak=std::max(peak,std::abs(actual-wanted));
            expect(a[cy*w+x]==a[cy*w+w-1-x],"symmetric impulse");}
        worstTv=std::max(worstTv,tv/2);worstPeak=std::max(worstPeak,peak);
        expect(std::abs(mass-1)<0.0005,"impulse mass");expect(tv/2<0.04,"bounded Gaussian approximation");
    }
    for(int i=0;i<1600;++i){
        const int w=1+rng()%29,h=1+rng()%23;const auto p=plan((rng()%401)/100.);
        std::vector<Pixel> a(std::size_t(w)*h);for(auto &v:a)v=Pixel(rng());
        if(i%5==0)std::fill(a.begin(),a.end(),65535);
        if(i%5==1)std::fill(a.begin(),a.end(),0);
        const auto expected=naive(a,w,h,p);auto mirrored=a;
        for(int y=0;y<h/2;++y)for(int x=0;x<w;++x)std::swap(mirrored[y*w+x],mirrored[(h-1-y)*w+x]);
        expect(blur(a,scratch,w,h,p,sums)&&a==expected,"rolling equals naive fixed-point");
        expect(blur(mirrored,scratch,w,h,p,sums),"mirror blur");
        for(int y=0;y<h;++y)for(int x=0;x<w;++x)expect(a[y*w+x]==mirrored[(h-1-y)*w+x],"vertical mirror exact");
    }
    std::vector<Pixel> a(4),b;expect(!blur(a,b,641,1,plan(3),sums),"width cap");expect(!blur(a,b,2,361,plan(3),sums),"height cap");expect(!blur(a,a,2,2,plan(3),sums),"alias rejected");
    std::cout<<"PASS "<<checks<<" checks; max impulse TV="<<worstTv<<", peak delta="<<worstPeak<<'\n';
    if(argc>1&&std::string(argv[1])=="--bench")for(const auto dims:{std::array<int,2>{320,48},{640,96},{640,240}})for(double sigma:{0.8,2.0,4.0}){
        const int w=dims[0],h=dims[1],reps=80;std::vector<Pixel> input(std::size_t(w)*h),out;std::vector<float> tmp;
        for(int x=0;x<w;++x){const int y=h/2+int(h*.25*std::sin(x*.02));input[y*w+x]=65535;}
        const auto p=plan(sigma);using Clock=std::chrono::steady_clock;std::uint64_t checksum=0;
        auto start=Clock::now();for(int i=0;i<reps;++i){reference(input,w,h,sigma,out,tmp);checksum+=out[(i*397)%out.size()];}
        const auto old=std::chrono::duration<double,std::milli>(Clock::now()-start).count()/reps;
        start=Clock::now();for(int i=0;i<reps;++i){a=input;blur(a,scratch,w,h,p,sums);checksum+=a[(i*397)%a.size()];}
        const auto now=std::chrono::duration<double,std::milli>(Clock::now()-start).count()/reps;
        std::cout<<w<<'x'<<h<<" sigma="<<sigma<<" old="<<old<<" ms new="<<now<<" ms checksum="<<checksum<<'\n';
    }
}
