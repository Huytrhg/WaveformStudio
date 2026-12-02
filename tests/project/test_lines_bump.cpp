#include "../../spectrumlinespolicy.h"
#include "../../spectrumlinesaudio.h"
#include <cstdlib>
#include <iostream>
#include <limits>
#include <random>
using namespace WfsLines;
static unsigned checks=0;
static void expect(bool ok,const char *why){++checks;if(!ok){std::cerr<<"FAIL: "<<why<<'\n';std::exit(1);}}
static bool near(double a,double b,double eps=1e-6){return std::abs(a-b)<=eps;}
int main(){
    expect(near(prand(0),0.8193039737561776,1e-9),"prand 0");
    expect(near(prand(1),0.10467192550277105,1e-9),"prand 1");
    expect(near(prand(97.13),0.6760770340297313,1e-9),"prand 97.13");
    expect(near(prand(98.13),0.1985683987295488,1e-9),"prand 98.13");
    expect(near(bumpHeight(.5,.1,.5),.383977),"height fixture 1");
    expect(near(bumpHeight(.3,.5,.5),.101446),"height fixture 2");
    expect(near(bumpHeight(.7,2,.2),.024356),"height fixture 3");
    expect(near(bumpHeight(.5,5,.8),.100724),"height fixture 4");
    expect(near(bumpEnergy(.1,.5),.614357),"energy fixture 1");
    expect(near(bumpEnergy(.5,.5),.162238),"energy fixture 2");
    expect(near(bumpEnergy(2,.2),.168414),"energy fixture 3");
    const auto g=geometry(0,0,1920,1080,50,85,70,.1,.5);
    expect(g.count==64&&near(g.lineWidth,3.36)&&near(g.glowBoost,1.982972,2e-6),"reference geometry");
    expect(near(g.lines[0][0].x,288)&&near(g.lines[0][63].x,1632),"width");
    Parameters p;p.lag=0;const auto same=geometry(0,0,1920,1080,50,85,70,.1,.5,p);
    for(int i=0;i<same.count;++i)expect(same.lines[0][i].y==same.lines[1][i].y,"zero lag");
    std::mt19937 rng(20261202);
    for(int i=0;i<1000;++i){
        p.points=16+int(rng()%145);p.bumps=1+int(rng()%2);p.amplitude=10+int(rng()%241);
        p.moveSpeed=(1+rng()%100)/10.;p.shapeSpeed=(1+rng()%100)/10.;p.lag=(rng()%101)/100.;p.glow=(rng()%101)/10.;
        const double t=(rng()%1000000)/1000.,l=(rng()%1001)/1000.;
        const auto a=geometry(0,0,1920,1080,50,85,70,t,l,p,1920),b=geometry(0,0,960,540,50,85,70,t,l,p,1920);
        expect(a.count==p.points&&near(a.glowBoost,b.glowBoost),"frame settings");
        expect(near(a.lineWidth,2*b.lineWidth),"normalized stroke");
        for(int j=0;j<a.count;++j){
            expect(near(a.lines[0][j].y+a.lines[2][j].y,1836),"mirror A");
            expect(near(a.lines[1][j].y+a.lines[3][j].y,1836),"mirror B");
            expect(near(a.lines[0][j].y,2*b.lines[0][j].y)&&near(a.lines[1][j].y,2*b.lines[1][j].y),"normalized curves");
        }
        for(const auto &line:a.lines)expect(line[0].y==918&&line[a.count-1].y==918,"exact endpoints");
    }
    for(int i=0;i<=400;++i){const auto k=gaussian(i/100.);double sum=0;for(int j=0;j<=2*k.radius;++j){sum+=k.weights[j];expect(near(k.weights[j],k.weights[2*k.radius-j],1e-12),"symmetric Gaussian");}expect(k.radius<=12&&near(sum,1,1e-12),"normalized kernel");}
    const auto silent=frequencies([](int){return 0.;});
    for(double x:silent)expect(x==0,"silence bins");
    const auto tone=frequencies([](int i){return 0.5*std::sin(2*pi*64*i/fftSize);});
    expect(tone[64]>250&&tone[64]>tone[0],"FFT bin");
    // Independent direct DFT reference for selected bins (Hann, doc dB).
    for(int k:{0,1,2,63,64,65,128,500,767}){
        std::complex<double> v{};for(int i=0;i<fftSize;++i)v+=0.5*std::sin(2*pi*64*i/fftSize)*(0.5-0.5*std::cos(2*pi*i/(fftSize-1)))*std::polar(1.0,-2*pi*k*i/fftSize);
        const double ref=255*std::clamp((20*std::log10(std::abs(v)/1024*6+1e-8)+100)/70,0.,1.);
        expect(near(tone[k],ref,1e-6),"DFT reference");
    }
    LevelBank bank;const auto constant=[](Time){Frequencies f;f.fill(255);return std::optional<Frequencies>{f};};
    expect(near(bank.levelAt(0,0,64,constant),46/255.),"first smoothing step");
    expect(near(bank.levelAt(0,33,64,constant),84/255.),"second smoothing step");
    expect(bank.levelAt(0,5000,64,constant)==1.,"settled level");
    const auto variable=[](Time t){Frequencies f;for(int i=0;i<usableBins;++i)f[i]=double((t*7+i*31)%256);return std::optional<Frequencies>{f};};
    bank.reset();LevelBank seek;
    for(int fps:{24,30,60}){bank.reset();for(int i=0;i<=fps*10;++i)bank.levelAt(17,17+Time(i)*1000/fps,64,variable);expect(bank.levelAt(17,10017,64,variable)==seek.levelAt(17,10017,64,variable),"fixed time grid independent of output FPS");}
    for(int i=0;i<500;++i){const Time t=17+rng()%20000;const int n=16+rng()%145;const double v=bank.levelAt(17,t,n,variable);LevelBank fresh;expect(v==fresh.levelAt(17,t,n,variable),"random seek determinism");expect(bank.cachedSamples()<=256,"bounded samples");}
    bank.reset();int calls=0;
    const auto counted=[&](Time t){++calls;return variable(t);};
    bank.levelAt(0,50000,64,counted);bank.levelAt(0,60000,64,counted);
    const auto backward=bank.levelAt(0,6000,64,counted);const int afterBackward=calls;
    expect(bank.levelAt(0,6000,64,counted)==backward&&calls==afterBackward,"backward seek history retained");
    bank.reset();expect(bank.levelAt(0,1000,64,[](Time){return std::optional<Frequencies>{};})==noAudioLevel,"no audio fallback");
    bank.reset();expect(bank.levelAt(0,1000,64,[&](Time){return std::optional<Frequencies>{silent};})==0.,"silence distinct from missing audio");
    std::cout<<"PASS "<<checks<<" waveform Lines policy checks\n";
}
