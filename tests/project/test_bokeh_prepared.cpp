#include "bokehpreparedmotion.h"
#include <array>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <random>
#include <vector>
using namespace WfsOverlayVisual;
namespace P=WfsBokehPrepared;
static std::uint64_t checks=0;
static void check(bool ok,const char *message){++checks;if(!ok){std::cerr<<"FAIL "<<checks<<" "<<message<<'\n';std::exit(1);}}
static bool exact(double a,double b){return std::memcmp(&a,&b,sizeof(a))==0;}
static bool exact(const BokehParticle &a,const BokehParticle &b){return exact(a.x,b.x)&&exact(a.y,b.y)&&exact(a.diameter,b.diameter)&&exact(a.opacity,b.opacity);}
static void parity(){
    std::mt19937 rng(20261219);
    P::Motion motion;
    std::uint64_t frames=0,particles=0,culled=0;
    auto compare=[&](double w,double h,const BokehMotion &s,double t,double energy){
        std::vector<BokehParticle> ref;forEachBokeh(w,h,s,t,energy,[&](auto p){ref.push_back(p);});
        std::size_t i=0;
        motion.visit(w,h,s,t,energy,[&](auto p){
            check(i<ref.size(),"particle count");check(exact(p,ref[i++]),"bit-exact particle");
            if(P::outside(w,h,p)){
                check(p.x+p.diameter<0||p.y+p.diameter<0||p.x>w||p.y>h,"no intersection");++culled;
            }
            ++particles;
        });check(i==ref.size(),"visitor count");check(motion.stats().consistent(),"accounting");++frames;
    };
    for(int i=0;i<12000;++i){
        BokehMotion s{1+int(rng()%100),int(rng()%101),int(rng()%101),1+int(rng()%100),int(rng()%101),int(rng()%4),i%4==0?0:int(rng()%101)};
        const double w=16+rng()%4096+(i%3)*0.25,h=16+rng()%2160+(i%5)*0.125;
        for(int j=0;j<6;++j)compare(w,h,s,(double(rng()%17280000)/100)-86400,(double(rng()%1500)-250)/1000);
    }
    for(int dir=0;dir<4;++dir)for(int twinkle:{0,100})for(int count:{1,28,100}){
        BokehMotion s{count,100,0,100,100,dir,twinkle};
        for(double t:{0.,-0.,1./30.,60.,86400.,-86400.})compare(1920,1080,s,t,0.5);
    }
    BokehMotion s;compare(640,360,s,0,0);s.count=101;compare(640,360,s,0,0);s.count=0;compare(640,360,s,0,0);s.count=28;s.opacity=0;compare(640,360,s,0,0);s.opacity=55;compare(0,360,s,0,0);compare(640,360,s,90000,0.5);
    check(!P::outside(640,360,{-12,5,10,1}),"left guard at 2");check(P::outside(640,360,{-12.001,5,10,1}),"far left");
    check(!P::outside(640,360,{642,5,10,1}),"right guard at 2");check(P::outside(640,360,{642.001,5,10,1}),"far right");
    check(!P::outside(640,360,{5,-12,10,1}),"top guard at 2");check(P::outside(640,360,{5,-12.001,10,1}),"far top");
    check(!P::outside(640,360,{5,362,10,1}),"bottom guard at 2");check(P::outside(640,360,{5,362.001,10,1}),"far bottom");
    std::cout<<"PASS "<<checks<<" checks; frames="<<frames<<" particles="<<particles<<" conservative outside="<<culled<<" prepared="<<motion.stats().prepared<<" builds="<<motion.stats().builds<<" hits="<<motion.stats().hits<<" reference="<<motion.stats().reference<<'\n';
}
static volatile double sink;
struct Result{double ms,checksum;std::uint64_t outside;};
static Result bench(bool optimized,int count,int twinkle,bool animated,int frames){
    P::Motion cache;
    BokehMotion s{count,35,35,55,45,0,twinkle};
    double sum=0;std::uint64_t outside=0;
    const auto begin=std::chrono::steady_clock::now();
    for(int i=0;i<frames;++i){
        if(animated)s.size=1+i%100;
        const double time=i/30.0,energy=(i%101)/100.0;
        auto consume=[&](const BokehParticle &p){sum+=p.x+p.y+p.diameter+p.opacity;if(P::outside(1920,1080,p))++outside;};
        if(optimized)cache.visit(1920,1080,s,time,energy,consume);else forEachBokeh(1920,1080,s,time,energy,consume);
    }
    const double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();sink=sum;return {ms,sum,outside};
}
static void benchmark(){
    constexpr int frames=30000;
    for(const auto &scenario:std::array<std::array<int,3>,4>{{{{28,22,0}},{{100,22,0}},{{100,0,0}},{{100,22,1}}}}){
        std::array<double,7> a{},b{};std::uint64_t outside=0;
        (void)bench(false,scenario[0],scenario[1],scenario[2],1000);(void)bench(true,scenario[0],scenario[1],scenario[2],1000);
        for(int i=0;i<7;++i){
            Result r{},o{};
            if(i%2==0){r=bench(false,scenario[0],scenario[1],scenario[2],frames);o=bench(true,scenario[0],scenario[1],scenario[2],frames);}
            else{o=bench(true,scenario[0],scenario[1],scenario[2],frames);r=bench(false,scenario[0],scenario[1],scenario[2],frames);}
            check(exact(r.checksum,o.checksum)&&r.outside==o.outside,"benchmark parity");a[i]=r.ms;b[i]=o.ms;outside=o.outside;
        }
        std::sort(a.begin(),a.end());std::sort(b.begin(),b.end());
        std::cout<<std::fixed<<std::setprecision(3)<<"BENCH count="<<scenario[0]<<" twinkle="<<scenario[1]<<" animated="<<scenario[2]<<" frames="<<frames<<" ref_ms="<<a[3]<<" prepared_ms="<<b[3]<<" change_pct="<<100*(b[3]/a[3]-1)<<" outside_pct="<<100.*outside/(frames*scenario[0])<<" ref_range="<<a[0]<<":"<<a[6]<<" opt_range="<<b[0]<<":"<<b[6]<<'\n';
    }
}
int main(int argc,char **argv){parity();if(argc==2&&std::string_view(argv[1])=="--benchmark")benchmark();}
