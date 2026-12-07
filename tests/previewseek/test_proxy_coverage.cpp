#include "timelineproxycoveragepolicy.h"
#include <cstdlib>
#include <iostream>
#include <random>
#include <array>
#include <deque>
#include <algorithm>
using namespace WfsProxyCoverage;
static unsigned checks=0;
static void check(bool ok,const char *why){++checks;if(!ok){std::cerr<<"FAIL "<<checks<<" "<<why<<'\n';std::exit(1);}}
using S=Selection;
struct Entry {std::int64_t start=0,end=0,offset=0,bytes=0;};
using Cache=IndexCache<int,Entry>;
static Cache::Ptr index(int id,std::size_t n){return std::make_shared<const std::vector<Entry>>(n,Entry{id,id+1,0,4});}
int main(){
    check(select({}).state==S::Missing,"no video");
    check(select({{2,1}}).state==S::AttachedOnly,"cover only");
    for(const auto &v:std::vector<std::vector<VideoStream>>{{{0,0},{2,1}},{{2,1},{0,0}},{{7,1},{5,0},{9,1}},{{5,0}}}){
        const auto s=select(v);check(s.state==S::Selected&&v[s.ordinal].index==s.index&&v[s.ordinal].attached==0,"absolute index");
    }
    check(select({{3,0},{7,0},{9,1}}).state==S::Ambiguous,"alternate motion tracks");
    check(select({{2,0},{2,1}}).state==S::Invalid,"duplicate index");
    check(select({{-1,0}}).state==S::Invalid,"missing index");
    check(select({{1,0},{2,-1}}).state==S::Invalid,"unknown disposition");
    Cache project;std::set<int> catalog;
    for(int i=0;i<100;++i){catalog.insert(i);check(project.insert(i,index(i,240)),"short source admission");}
    check(project.size()==100&&project.bytes()==100*240*sizeof(Entry),"100 sources without fixed cap");
    for(int i=99;i>=0;--i){auto p=project.find(i);check(p&&p->front().start==i,"reverse scrub all sources");}
    check(project.evictions()==0,"no churn below budget");
    for(int i=100;i<140;++i){catalog.insert(i);check(project.insert(i,index(i,120000)),"long source admission");check(project.bytes()<=project.budget(),"real budget");}
    check(catalog.size()==140&&project.size()<catalog.size()&&project.evictions()>0,"index eviction leaves catalog intact");
    auto p=project.find(0);check(!p,"old index evicted");
    check(project.insert(0,index(0,240))&&project.find(0)->front().start==0,"reload exact index");
    project.clear();catalog.clear();check(!project.size()&&!project.bytes()&&!project.evictions()&&catalog.empty(),"reset");
    // Compare to simple reference LRU across random insert/find/erase/reset.
    Cache c(64*sizeof(Entry));std::deque<int> order;std::map<int,std::size_t> sizes;std::size_t used=0;std::uint64_t evictions=0;
    auto erase=[&](int id){auto it=sizes.find(id);if(it==sizes.end())return;used-=it->second;sizes.erase(it);order.erase(std::find(order.begin(),order.end(),id));};
    std::mt19937 rng(20261207);
    for(int i=0;i<30000;++i){const int id=int(rng()%80),op=int(rng()%100);
        if(op<55){const std::size_t n=1+rng()%80;const bool ok=c.insert(id,index(id,n));check(ok==(n<=64),"admission");
            if(n<=64){erase(id);while(used>64-n){erase(order.back());++evictions;}sizes[id]=n;used+=n;order.push_front(id);}
        }else if(op<90){const auto actual=c.find(id);const auto it=sizes.find(id);check(bool(actual)==(it!=sizes.end()),"hit parity");
            if(actual){check(actual->size()==it->second&&actual->front().start==id,"exact payload");order.erase(std::find(order.begin(),order.end(),id));order.push_front(id);}
        }else if(op<99){c.erase(id);erase(id);}else{c.clear();order.clear();sizes.clear();used=0;evictions=0;}
        check(c.size()==sizes.size()&&c.bytes()==used*sizeof(Entry)&&c.evictions()==evictions&&c.bytes()<=c.budget(),"reference accounting");
    }
    std::cout<<"PASS "<<checks<<" stream selection and proxy coverage checks\n";
}
