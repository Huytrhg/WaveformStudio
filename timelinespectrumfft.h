#ifndef WFS_TIMELINE_SPECTRUM_FFT_H
#define WFS_TIMELINE_SPECTRUM_FFT_H
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>
namespace WfsTimelineFft {
constexpr int FftSize=2048,SampleRate=48000,BandCount=64;
constexpr float Pi=3.14159265358979323846f;
using Bands=std::array<float,BandCount>;
struct Tables {
    float window[FftSize]{};
    int reverse[FftSize]{};
    std::complex<float> weights[FftSize]{};
    int lo[BandCount]{},hi[BandCount]{};
    float lift[BandCount]{};
    float divisor=std::log1p(120.0f);
    Tables(){
        for(int i=0;i<FftSize;++i){
            window[i]=0.5f-0.5f*std::cos(2*Pi*i/(FftSize-1));
            int rev=0;for(int bits=i,k=FftSize;k>1;k>>=1,bits>>=1)rev=(rev<<1)|(bits&1);
            reverse[i]=rev;
        }
        for(int n=2;n<=FftSize;n*=2){
            const auto step=std::polar(1.0f,-2*Pi/n);
            std::complex<float> w(1,0);
            for(int j=0;j<n/2;++j){weights[n/2+j]=w;w*=step;}
        }
        for(int i=0;i<BandCount;++i){
            lo[i]=std::max(1,int(30*std::pow(600.0f,float(i)/64)*FftSize/SampleRate));
            hi[i]=std::min(FftSize/2,std::max(lo[i]+1,int(30*std::pow(600.0f,float(i+1)/64)*FftSize/SampleRate)));
            lift[i]=1+3*std::pow((i+0.5f)/64,1.35f);
        }
    }
};
// Fuse bit-reversal with the first radix-2 stage (twiddle 1, real input).
// All later butterflies, band magnitude and normalization retain the
// reference operation order. No new transform, scaling or time grid.
inline Bands bands(const unsigned char *pcm,std::size_t bytes,bool *zeroMono=nullptr){
    Bands result{};
    if(zeroMono)*zeroMono=false;
    if(!pcm || bytes!=FftSize*4)return result;
    static const Tables tables;
    std::complex<float> v[FftSize];
    const auto sample=[](const unsigned char *p){
        const int value=int(p[0])+(int(p[1])<<8);return value>=32768?value-65536:value;
    };
    const auto mono=[&](int i){return sample(pcm+i*4)+sample(pcm+i*4+2);};
    int nonzero=0;
    for(int i=0;i<FftSize/2;++i){
        const int j=i+FftSize/2,lo=mono(i),hi=mono(j);
        nonzero|=lo|hi;
        const float a=(float(lo)/65536.0f)*tables.window[i];
        const float b=(float(hi)/65536.0f)*tables.window[j];
        const int r=tables.reverse[i];
        v[r]={a+b,0.0f};v[r+1]={a-b,0.0f};
    }
    // Exactly zero mono includes antiphase stereo. Lines continues to use
    // independent stereo power; this fast path does not affect its level.
    if(!nonzero){if(zeroMono)*zeroMono=true;return result;}
    for(int n=4;n<=FftSize;n*=2)for(int i=0;i<FftSize;i+=n)for(int j=0;j<n/2;++j){
        const auto a=v[i+j],b=v[i+j+n/2]*tables.weights[n/2+j];
        v[i+j]=a+b;v[i+j+n/2]=a-b;
    }
    for(int i=0;i<BandCount;++i){
        float sum=0;for(int j=tables.lo[i];j<tables.hi[i];++j)sum+=std::abs(v[j])/FftSize;
        result[i]=std::clamp(float(std::log1p(sum/std::max(1,tables.hi[i]-tables.lo[i])*tables.lift[i]*120)/tables.divisor),0.0f,1.0f);
    }
    return result;
}
}
#endif
