#include "../../spectrumlinespolicy.h"
#include <cstdlib>
#include <iostream>
#include <limits>
#include <random>
#include <vector>
using namespace WfsLines;
static unsigned checks=0;
static void expect(bool ok,const char *why){++checks;if(!ok){std::cerr<<"FAIL: "<<why<<'\n';std::exit(1);}}
static bool near(double a,double b,double eps=1e-12){return std::abs(a-b)<=eps;}
int main(){
    expect(activityFromRms(0)==0&&activityFromRms(.001)==0,"silence and near silence");
    expect(activityFromRms(std::pow(10.,activityFullDb/20))==1,"full activity");
    expect(near(activityFromRms(std::pow(10.,-31./20)),.5),"smooth dB midpoint");
    expect(activityGain(0)==0&&near(activityGain(1),1.45),"zero-floor gain");
    expect(activityGain(std::numeric_limits<double>::quiet_NaN())==0,"invalid gain");
    expect(activityFrames(48000)==960&&activityFrames(44100)==882,"20ms windows");
    std::vector<unsigned char> pcm(960*4);
    const auto fill=[&](int l,int r){for(int i=0;i<960;++i){pcm[i*4]=l&255;pcm[i*4+1]=(l>>8)&255;pcm[i*4+2]=r&255;pcm[i*4+3]=(r>>8)&255;}};
    fill(0,0);expect(activityFromStereo16(pcm.data(),pcm.size(),960)==0,"PCM silence");
    fill(16,-16);expect(activityFromStereo16(pcm.data(),pcm.size(),960)==0,"PCM quiet noise");
    fill(8192,-8192);const auto antiphase=activityFromStereo16(pcm.data(),pcm.size(),960);
    fill(8192,8192);expect(antiphase==activityFromStereo16(pcm.data(),pcm.size(),960)&&antiphase>.99,"stereo power no cancellation");
    expect(near(activityFromStereo16(pcm.data(),pcm.size()/2,960),activityFromRms(.25/std::sqrt(2.))),"zero pad partial end");
    expect(activityFromStereo16(nullptr,0,960)==0,"empty PCM");
    double prior=0;for(int i=0;i<=10000;++i){const auto v=activityFromRms(i/10000.);expect(v>=prior&&v<=1,"monotonic response");prior=v;}
    ActivityBank bank;int calls=0;
    const auto burst=[&](ActivityTime t)->std::optional<double>{++calls;return t>=100&&t<120?1.:0.;};
    expect(bank.levelAt(0,99,burst)==0,"no early attack");
    expect(near(bank.levelAt(0,110,burst),.5),"interpolated attack");
    expect(bank.levelAt(0,120,burst)==1,"attack endpoint");
    expect(near(bank.levelAt(0,140,burst),.65),"release");
    expect(bank.levelAt(0,220,burst)==0,"fully flat after finite release");
    bank.reset();calls=0;expect(bank.levelAt(0,10000,burst)==0&&calls==6,"bounded cold seek");
    const int cold=calls;bank.levelAt(0,10001,burst);expect(calls==cold,"same tick cache hit");
    expect(bank.profile().lastReads==0&&bank.profile().calls==2,"profile counters");
    bank.reset();expect(bank.levelAt(0,100,[](ActivityTime)->std::optional<double>{return std::nullopt;})==0,"missing PCM flat");
    bank.reset();expect(bank.levelAt(17,17,[](ActivityTime t)->std::optional<double>{return t==17?.7:0.;})==.7,"clip start anchor");
    bank.reset();expect(bank.profile().calls==0&&bank.profile().reads==0,"reset invalidates profile");
    const auto sample=[](ActivityTime t)->std::optional<double>{return t%191==0?std::nullopt:std::optional<double>{double((t*31)%997)/996};};
    std::mt19937 rng(20261202);
    for(int i=0;i<20000;++i){
        const ActivityTime start=rng()%2000,pos=start+rng()%1000000;
        const auto actual=bank.levelAt(start,pos,sample);ActivityBank fresh;
        expect(actual==fresh.levelAt(start,pos,sample),"random seek deterministic");
        expect(bank.profile().lastReads<=6&&actual>=0&&actual<=1,"bounded reads and level");
    }
    for(int fps:{24,30,60}){bank.reset();for(int i=0;i<fps*8;++i)bank.levelAt(17,17+ActivityTime(i)*1000/fps,sample);ActivityBank fresh;expect(bank.levelAt(17,8017,sample)==fresh.levelAt(17,8017,sample),"independent of output cadence");}
    expect(near(bumpHeight(.5,.1,.5),.383977,1e-6)&&near(bumpEnergy(.1,.5),.614357,1e-6),"reference formula retained");
    for(int i=0;i<500;++i){
        Parameters p;p.points=16+int(rng()%145);p.bumps=1+int(rng()%2);p.glow=(rng()%101)/10.;
        const double t=(rng()%1000000)/1000.;
        const auto silent=geometry(0,0,1920,1080,50,85,70,t,0,p,1920,true);
        const auto low=geometry(0,0,1920,1080,50,85,70,t,.1,p,1920,true);
        const auto loud=geometry(0,0,1920,1080,50,85,70,t,1,p,1920,true);
        const auto legacy=geometry(0,0,1920,1080,50,85,70,t,1,p,1920);
        expect(silent.glowBoost==1&&loud.glowBoost==legacy.glowBoost,"silence glow and full gain");
        for(int j=0;j<p.points;++j)for(int k=0;k<4;++k){
            expect(silent.lines[k][j].y==918,"exact flat silence");
            expect(std::abs(low.lines[k][j].y-918)<=std::abs(loud.lines[k][j].y-918),"loudness scales bump");
            expect(loud.lines[k][j].y==legacy.lines[k][j].y&&loud.lines[k][j].x==legacy.lines[k][j].x,"unchanged full-level geometry");
        }
    }
    std::cout<<"PASS "<<checks<<" activity checks\n";
}
