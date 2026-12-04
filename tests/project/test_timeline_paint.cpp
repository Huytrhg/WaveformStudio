#include "timelinepaintpolicy.h"
#include <cstdlib>
#include <iostream>
#include <random>
using namespace WfsTimelinePaint;
static unsigned checks=0;
static void expect(bool ok,const char *why){++checks;if(!ok){std::cerr<<"FAIL "<<why<<'\n';std::exit(1);}}
static std::vector<std::size_t> reference(const std::vector<Span>& clips,const std::vector<Span>& dirty){
    std::vector<std::size_t> out;
    for(std::size_t i=0;i<clips.size();++i)for(const auto&s:dirty)
        if(s.start<s.end&&clips[i].start<s.end&&s.start<clips[i].end){out.push_back(i);break;}
    return out;
}
int main(){
    const auto merged=mergeSpans({{10,20},{-5,0},{0,5},{15,30},{50,50},{40,39}});
    expect(merged.size()==2&&merged[0].start==-5&&merged[0].end==5&&merged[1].start==10&&merged[1].end==30,"merge spans");
    const auto tiny=clipSpan(100,101,0.01,116);
    expect(tiny.start==114&&tiny.end==119,"minimum pixel plus margins");
    ClipIndex idx;idx.rebuild({{100,200},{0,100},{80,120},{100,101}});
    expect(idx.candidates({{99,100},{100,101}})==std::vector<std::size_t>({0,1,2,3}),"order and duplicate removal");
    expect(idx.candidates({{200,201}}).empty(),"exclusive right edge");
    idx.rebuild({});expect(idx.candidates({{0,200}}).empty(),"reset");
    std::mt19937_64 rng(20261204);
    const double scales[]={1000.0/43200000,0.378087,1,12,48,240};
    for(double scale:scales){
        for(int run=0;run<200;++run){
            std::vector<Span> clips;const Position total=43200000;
            for(int i=0;i<300;++i){
                const Position s=rng()%total,e=std::min(total,s+1+Position(rng()%600000));
                const auto clip=clipSpan(s,e,scale,116);
                const Position x=std::llround(116+double(s)/1000*scale);
                const Position w=std::max<Position>(1,std::llround(116+double(e)/1000*scale)-x);
                expect(clip.start==x-2&&clip.end==x+w+2,"raster parity");clips.push_back(clip);
            }
            idx.rebuild(clips);
            const Position right=116+std::llround(total/1000.0*scale);
            for(int query=0;query<60;++query){
                std::vector<Span> dirty;
                for(int n=0;n<1+int(rng()%4);++n){const Position x=Position(rng()%(right+20))-10;dirty.push_back({x,x+1+Position(rng()%1400)});}
                const auto spans=mergeSpans(dirty);
                expect(idx.candidates(spans)==reference(clips,dirty),"indexed parity against scan");
            }
        }
    }
    std::vector<Span> clips;for(int i=0;i<10000;++i)clips.push_back(clipSpan(i*4000,i*4000+4000,240,116));
    idx.rebuild(clips);
    const auto detail=idx.candidates({{4000000,4001392}});
    const auto split=idx.candidates({{1000000,1000019},{9000000,9000019}});
    expect(detail.size()<=3&&!detail.empty(),"detail viewport candidate bound");
    expect(split.size()<=4&&!split.empty(),"distant strips do not scan middle");
    std::cout<<"PASS "<<checks<<" checks; 10000 clips detail candidates="<<detail.size()<<" split-strip candidates="<<split.size()<<'\n';
}
