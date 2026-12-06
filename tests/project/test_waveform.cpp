#include "timelinewaveform.h"
#include <cstdlib>
#include <iostream>
#include <random>
using namespace WfsWaveform;
static int checks=0;
static void check(bool ok,const char *why){++checks;if(!ok){std::cerr<<"FAIL "<<checks<<" "<<why<<'\n';std::exit(1);}}
static void put(unsigned char *p,int n){const auto v=std::uint16_t(n);p[0]=v&255;p[1]=v>>8;}
int main(){
    constexpr Frame count=BinFrames*4099+17;
    std::vector<unsigned char> pcm(std::size_t(count*BytesPerFrame),0);
    std::vector<Peak> expected(std::size_t((count+BinFrames-1)/BinFrames),0);
    std::mt19937_64 rng(20261206);
    for(Frame i=0;i<count;++i){
        const int l=int(rng()%65536)-32768,r=int(rng()%65536)-32768;
        put(pcm.data()+i*4,l);put(pcm.data()+i*4+2,r);
        auto &p=expected[std::size_t(i/BinFrames)];p=std::max(p,Peak(std::max(std::abs(l),std::abs(r))));
    }
    Builder builder(count);check(!builder.append(pcm.data(),3),"reject unaligned bytes");
    check(!builder.finish(),"reject incomplete scan");
    for(std::size_t i=0;i<pcm.size();){const auto n=std::min<std::size_t>(pcm.size()-i,4*(1+rng()%20000));check(builder.append(pcm.data()+i,n),"stream chunks");i+=n;}
    check(!builder.append(pcm.data(),4),"reject extra frames");
    auto wave=builder.finish();check(wave&&wave->frames()==count&&wave->bins()==expected.size(),"partial final bin");
    check(!builder.finish()&&!builder.append(nullptr,0),"single publication");
    auto brute=[&](Range r){r.begin=std::max<Frame>(0,r.begin);r.end=std::min(count,r.end);if(r.begin>=r.end)return Result{};
        Peak p=0;for(Frame i=r.begin/BinFrames;i<(r.end+BinFrames-1)/BinFrames;++i)p=std::max(p,expected[std::size_t(i)]);return Result{true,p};};
    auto compare=[&](Range r){std::uint64_t nodes=0;const auto a=wave->query(r,&nodes),b=brute(r);
        check(a.valid==b.valid&&a.peak==b.peak,"range max parity");check(nodes<=6*wave->levels(),"bounded hierarchy query");};
    for(Frame i=0;i<Frame(expected.size());++i)compare({i*BinFrames,(i+1)*BinFrames});
    for(int i=0;i<30000;++i){Frame a=Frame(rng()%(count+2000))-1000,b=Frame(rng()%(count+2000))-1000;compare({std::min(a,b),std::max(a,b)});}
    compare({-100,0});compare({count,count+100});compare({count-1,count+500});compare({100,100});
    // Every old 100ms bin is the maximum of the corresponding 20 new bins.
    for(Frame i=0;i<count;i+=4800)compare({i,i+4800});
    // Quiet/impulse/tail, including both signed extrema and one-frame input.
    std::vector<unsigned char> impulse(std::size_t((BinFrames*5+1)*4),0);
    put(impulse.data()+BinFrames*2*4+2,-32768);put(impulse.data()+BinFrames*5*4,32767);
    Builder sparse(BinFrames*5+1);check(sparse.append(impulse.data(),impulse.size()),"impulse append");auto w=sparse.finish();
    check(w->query({0,BinFrames*2}).peak==0&&w->query({BinFrames*2,BinFrames*3}).peak==32768,"silence and negative full scale");
    check(w->query({BinFrames*5,BinFrames*5+1}).peak==32767&&w->query({0,w->frames()}).peak==32768,"tail and fit peak");
    unsigned char one[]={0,128,255,127};Builder single(1);check(single.append(one,4)&&single.finish()->query({0,1}).peak==FullScale,"one frame");
    for(Frame width: {1LL,2LL,43LL,1200LL,10000LL}){
        for(Frame col=0;col<width;++col){auto r=columnRange(1234,6789,width,col);
            check(r.begin>=1234*48&&r.end<=(1234+6789)*48&&r.begin<r.end,"raster range clipped");
            if(col==0)check(r.begin==1234*48,"head");
            if(col==width-1)check(r.end==(1234+6789)*48,"tail");
            if(col)check(r.begin<=columnRange(1234,6789,width,col-1).end,"no gaps");
            compare(r);
        }
    }
    check(columnRange(0,1,0,0).end==0&&columnRange(-1,1,1,0).end==0&&columnRange(0,1,1,1).end==0,"invalid geometry");
    const auto huge=columnRange(MaxMs,MaxMs,std::numeric_limits<int>::max(),std::numeric_limits<int>::max()-1);
    check(huge.end==2*MaxMs*FramesPerMs&&huge.begin<huge.end,"large arithmetic");
    // One source at the 2GiB limit: bound hierarchy payload without PCM allocation.
    std::uint64_t n=(536870912ULL+BinFrames-1)/BinFrames,total=n;while(n>1){n=(n+3)/4;total+=n;}
    check(total*sizeof(Peak)<6000000,"per-source payload bound");
    // Stream 75 minutes without allocating full-source PCM. One isolated
    // impulse must survive Fit even if no pixel starts in its base bin.
    constexpr Frame seconds=75*60, longFrames=seconds*48000;
    Builder longBuilder(longFrames);
    std::vector<unsigned char> second(48000*4,0);
    constexpr Frame hitSecond=2237, hitFrame=hitSecond*48000+12345;
    for(Frame i=0;i<seconds;++i){
        if(i==hitSecond)put(second.data()+12345*4,-32768);
        check(longBuilder.append(second.data(),second.size()),"long streaming");
        if(i==hitSecond)put(second.data()+12345*4,0);
    }
    auto longWave=longBuilder.finish();check(longWave&&longWave->bins()==900000,"long envelope");
    std::uint64_t visits=0;int bright=0;
    for(Frame x=0;x<1600;++x){
        const auto r=columnRange(0,seconds*1000,1600,x);const auto p=longWave->query(r,&visits);
        const auto expectedPeak=r.begin<(hitFrame/BinFrames+1)*BinFrames&&r.end>(hitFrame/BinFrames)*BinFrames?FullScale:Peak(0);
        check(p.valid&&p.peak==expectedPeak,"fit impulse parity");bright+=p.peak>0;
    }
    check(bright>=1&&bright<=2&&visits<1600*6*longWave->levels(),"fit bounded visits");
    check(longWave->query(columnRange(hitSecond*1000,1000,1,0)).peak==FullScale,"trim source offset");
    check(longWave->query(columnRange((hitSecond+1)*1000,1000,1,0)).peak==0,"split right excludes earlier peak");
    std::cout<<"75min: "<<longWave->bins()<<" bins, "<<longWave->payloadBytes()<<" bytes, "<<visits<<" visits for 1600 columns, "<<bright<<" impulse columns\n";
    std::uint64_t nodes=0;wave->query({0,count},&nodes);
    std::cout<<"PASS "<<checks<<" waveform checks; "<<expected.size()<<" bins, full range visits "<<nodes<<", payload "<<wave->payloadBytes()<<" bytes\n";
}
