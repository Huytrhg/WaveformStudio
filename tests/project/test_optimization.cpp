#include "timelineintervalindex.h"
#include "timelinespectrumfft.h"
#include <cstdlib>
#include <iostream>
#include <random>
#include <chrono>
using namespace WfsTimelineFft;
using WfsIntervals::Time;
int checks=0;
void check(bool ok,const char *why){++checks;if(!ok){std::cerr<<why<<"\n";std::exit(1);}}
struct Range {Time start,end;};
std::array<float,BandCount> reference(const std::vector<unsigned char> &pcm){
    std::vector<std::complex<float>> v(FftSize);
    const auto sample=[](const unsigned char *p){
        int x=int(p[0])+(int(p[1])<<8);return x>=32768?x-65536:x;
    };
    for(int i=0;i<FftSize;++i){
        const float mono=(float(sample(pcm.data()+i*4))+float(sample(pcm.data()+i*4+2)))/65536.0f;
        v[i]=mono*(0.5f-0.5f*std::cos(2*Pi*i/(FftSize-1)));
    }
    for(int i=1,j=0;i<FftSize;++i){
        int bit=FftSize>>1;while(j&bit){j^=bit;bit>>=1;}j^=bit;
        if(i<j)std::swap(v[i],v[j]);
    }
    for(int n=2;n<=FftSize;n*=2){
        const auto step=std::polar(1.0f,-2*Pi/n);
        for(int i=0;i<FftSize;i+=n){
            std::complex<float> w(1,0);
            for(int j=0;j<n/2;++j){
                const auto a=v[i+j],b=v[i+j+n/2]*w;
                v[i+j]=a+b;v[i+j+n/2]=a-b;w*=step;
            }
        }
    }
    std::array<float,BandCount> out{};
    for(int i=0;i<BandCount;++i){
        const int lo=std::max(1,int(30*std::pow(600.0f,float(i)/64)*FftSize/SampleRate));
        const int hi=std::min(FftSize/2,std::max(lo+1,int(30*std::pow(600.0f,float(i+1)/64)*FftSize/SampleRate)));
        float sum=0;for(int j=lo;j<hi;++j)sum+=std::abs(v[j])/FftSize;
        const float lift=1+3*std::pow((i+0.5f)/64,1.35f);
        out[i]=std::clamp(float(std::log1p(sum/std::max(1,hi-lo)*lift*120)/std::log1p(120.0f)),0.0f,1.0f);
    }
    return out;
}
int main(){
    std::mt19937 rng(42);std::vector<Range> ranges;
    for(int i=0;i<10000;++i){const Time start=rng()%20000000;ranges.push_back({start,start+1+Time(rng()%10000)});}
    ranges.push_back({0,43200000});
    WfsIntervals::Index index;index.rebuild(ranges,48);
    for(int i=0;i<5000;++i){
        const Time a=Time(rng()%43200000)*48,b=a+1+Time(rng()%48000);
        std::vector<std::size_t> expected;
        for(std::size_t n=0;n<ranges.size();++n)if(ranges[n].start*48<b && ranges[n].end*48>a)expected.push_back(n);
        check(index.overlap(a,b)==expected,"range query preserves original order");
    }
    check(index.overlap(0,0).empty(),"empty query");
    index.rebuild(std::vector<Range>{{0,1},{1,2}});
    check(index.overlap(1,2)==std::vector<std::size_t>{1},"exclusive end");
    index.rebuild(std::vector<Range>{});check(index.overlap(0,100).empty(),"empty index");
    std::vector<unsigned char> pcm(FftSize*4,0);
    check(bands(pcm.data(),pcm.size())==std::array<float,BandCount>{},"silence");
    check(bands(nullptr,0)==std::array<float,BandCount>{},"invalid PCM");
    for(int i=0;i<256;++i){
        for(auto &b:pcm)b=static_cast<unsigned char>(rng());
        const auto actual=bands(pcm.data(),pcm.size()),expected=reference(pcm);
        for(int j=0;j<BandCount;++j)check(std::abs(actual[j]-expected[j])<=1e-6f,"FFT equivalence");
    }
    std::cout<<checks<<" optimization checks passed\n";
}
