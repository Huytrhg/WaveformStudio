#include "bounded_send.h"
#include <cstdlib>
#include <iostream>
#include <random>
#include <string>
#include <vector>
using namespace WfsTransportLab;
static unsigned checks=0;
static void require(bool b){++checks;if(!b){std::cerr<<"FAIL "<<checks<<'\n';std::exit(1);}}
struct Port {
    Count q=0,now=0,step=16384,accept=QueueLimit,failAt=-1,cancelAt=-1;
    bool zero=false,oversized=false,stall=false,grow=false,badQueue=false;
    std::vector<char> delivered;
    void check(){if(failAt>=0&&now>=failAt)throw std::runtime_error("child failed");if(cancelAt>=0&&now>=cancelAt)throw std::runtime_error("cancelled");}
    Count queued(){return badQueue?QueueLimit+1:q;}
    Count nowMs(){return now;}
    Count write(const char *data,Count n){
        require(q==0);require(n>0&&n<=QueueLimit);
        if(zero)return 0;
        if(oversized)return n+1;
        const Count actual=std::min(n,accept);
        delivered.insert(delivered.end(),data,data+actual);q=actual;return actual;
    }
    void wait(int ms){require(ms>0&&ms<=50);now+=ms;if(grow){++q;return;}if(!stall)q=std::max<Count>(0,q-step);}
};
template<class F>void reject(F &&f,const char *reason){bool caught=false;try{f();}catch(const std::runtime_error &e){caught=std::string(e.what())==reason;}require(caught);}
int main(){
    std::mt19937 rng(5403);
    std::vector<char> data(2*QueueLimit+137);
    for(auto &c:data)c=static_cast<char>(rng()%256);
    for(int i=0;i<320;++i){
        const Count size=i<8?Count(i+1):Count(1+rng()%data.size());
        Port p;p.step=1+rng()%QueueLimit;p.accept=1+rng()%QueueLimit;Stats s;
        sendBounded(p,data.data(),size,200,s);
        require(p.delivered.size()==std::size_t(size));require(std::equal(p.delivered.begin(),p.delivered.end(),data.begin()));
        require(s.bytes==size&&s.frames==1&&s.peak<=QueueLimit&&p.q==0);
        sendBounded(p,data.data(),17,200,s);require(s.bytes==size+17&&s.frames==2&&p.q==0);
    }
    const auto bad=[&](Port p,const char *why){Stats s;reject([&]{sendBounded(p,data.data(),data.size(),100,s);},why);require(s.frames==0);};
    {Port p;p.zero=true;bad(p,"invalid write progress");}
    {Port p;p.oversized=true;bad(p,"invalid write progress");}
    {Port p;p.stall=true;bad(p,"send idle timeout");}
    {Port p;p.grow=true;p.accept=64;bad(p,"queue grew while draining");}
    {Port p;p.badQueue=true;bad(p,"queue limit");}
    {Port p;p.q=1;bad(p,"unexpected pending bytes");}
    {Port p;p.cancelAt=50;bad(p,"cancelled");}
    {Port p;p.failAt=50;bad(p,"child failed");}
    {Port p;Stats s;reject([&]{sendBounded(p,nullptr,1,100,s);},"invalid send");require(s.frames==0);}
    {Port p;Stats s;reject([&]{sendBounded(p,data.data(),0,100,s);},"invalid send");require(s.frames==0);}
    std::cout<<"PASS "<<checks<<" bounded-send checks, 320 paired complete-frame cases, 10 rejection cases\n";
}
