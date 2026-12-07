#ifndef WFS_REFERENCE_SPECTRUM_FFT_H
#define WFS_REFERENCE_SPECTRUM_FFT_H
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>
#include <vector>
namespace WfsReferenceFft {
constexpr int FftSize=2048,SampleRate=48000,BandCount=64;
constexpr float Pi=3.14159265358979323846f;
struct Tables {
    std::array<float,FftSize> window{};
    std::array<int,FftSize> reverse{};
    std::array<std::complex<float>,FftSize> weights{};
    std::array<int,BandCount> lo{},hi{};
    std::array<float,BandCount> lift{};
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
inline std::array<float,BandCount> bands(const unsigned char *pcm,std::size_t bytes){
    std::array<float,BandCount> result{};
    if(!pcm || bytes!=FftSize*4)return result;
    static const Tables tables;
    std::array<std::complex<float>,FftSize> v;
    const auto sample=[](const unsigned char *p){
        const int value=int(p[0])+(int(p[1])<<8);return value>=32768?value-65536:value;
    };
    for(int i=0;i<FftSize;++i){
        const float mono=(float(sample(pcm+i*4))+float(sample(pcm+i*4+2)))/65536.0f;
        v[tables.reverse[i]]=mono*tables.window[i];
    }
    for(int n=2;n<=FftSize;n*=2)for(int i=0;i<FftSize;i+=n)for(int j=0;j<n/2;++j){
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
