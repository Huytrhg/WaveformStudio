#include "../../timelineripple.h"
#include <cstdlib>
#include <iostream>
#include <random>
using namespace WfsRipple;
static unsigned checks=0;
static void expect(bool ok,const char *what){++checks;if(!ok){std::cerr<<"FAIL: "<<what<<'\n';std::exit(1);}}
static const Change *change(const Plan &p,Id id){for(const auto &c:p.changes)if(c.id==id)return &c;return nullptr;}
static std::vector<Track> fixture(){return {{false,{{3,4,7000,9000},{1,2,0,4000},{5,0,11000,13000}}},{false,{{2,1,0,4000},{4,3,7000,9000}}},{false,{{6,0,0,15000}}}};}
int main(){
    auto tracks=fixture();
    auto p=plan(tracks,0,0,5000);
    expect(bool(p)&&p.interval.start==4000&&p.interval.end==7000,"bounded unsorted gap");
    expect(p.changes.size()==3&&change(p,3)->start==4000&&change(p,4)->start==4000&&change(p,5)->start==8000,"same-track suffix and linked partner");
    expect(!change(p,1)&&!change(p,2)&&!change(p,6),"leave earlier and unrelated clips unchanged");
    expect(bool(plan(tracks,0,0,4000)),"gap start inclusive");
    for(Time at:{-1,0,3999,7000,8999,13000,20000})expect(plan(tracks,0,0,at).error==Error::NoGap,"outside bounded gap");
    expect(plan(tracks,0,0,10000).interval.start==9000,"select second gap");
    expect(plan(tracks,99,0,5000).error==Error::InvalidTarget,"invalid track");
    expect(plan(tracks,0,4,0).error==Error::InvalidTarget,"wrong selected clip track");
    expect(plan({{false,{}}},0,0,10).error==Error::NoGap,"empty track");
    expect(plan({{false,{{1,0,100,200}}}},0,0,0).error==Error::NoGap,"leading gap excluded");
    tracks[0].locked=true;expect(plan(tracks,0,0,5000).error==Error::Locked,"locked target");
    tracks=fixture();tracks[1].locked=true;p=plan(tracks,0,0,5000);expect(p.error==Error::LinkedLocked&&p.changes.empty(),"locked partner atomic rejection");
    tracks=fixture();tracks[1].clips.push_back({7,0,4000,6000});p=plan(tracks,0,0,5000);expect(p.error==Error::Overlap&&p.changes.empty(),"partner destination collision atomic rejection");
    tracks=fixture();tracks[2].locked=true;expect(bool(plan(tracks,0,0,5000)),"unrelated locked track unchanged");
    p=plan(tracks,0,3,0);expect(bool(p)&&p.changes.size()==3&&change(p,3)->remove&&change(p,4)->remove&&change(p,5)->start==9000,"linked clip deletion and suffix shift");
    p=plan(tracks,1,2,0);expect(bool(p)&&p.changes.size()==4&&change(p,1)->remove&&change(p,2)->remove&&change(p,3)->start==3000&&change(p,4)->start==3000,"ripple from audio track");
    tracks=fixture();tracks[0].clips[0].linked=99;expect(plan(tracks,0,0,5000).error==Error::InvalidTimeline,"missing partner");
    tracks=fixture();tracks[1].clips[1].start++;expect(plan(tracks,0,0,5000).error==Error::InvalidTimeline,"mismatched pair");
    tracks=fixture();tracks[2].clips[0].id=1;expect(plan(tracks,0,0,5000).error==Error::InvalidTimeline,"duplicate id");
    tracks=fixture();tracks[2].clips.push_back({7,0,100,200});expect(plan(tracks,0,0,5000).error==Error::InvalidTimeline,"invalid initial overlap");
    std::mt19937 rng(20261202);
    for(int n=0;n<5000;++n){
        Time len=1+rng()%5000,gap=1+rng()%5000,next=1+rng()%5000,later=1+rng()%5000;
        Time right=len+gap,end=right+next;
        std::vector<Track> model={{false,{{11,12,0,len},{21,22,right,end},{31,32,end,end+later}}},{false,{{32,31,end,end+later},{22,21,right,end},{12,11,0,len}}},{bool(rng()%2),{{40,0,0,end+later}}}};
        if(rng()%2)std::reverse(model[0].clips.begin(),model[0].clips.end());
        auto g=plan(model,0,0,len+rng()%gap);
        expect(bool(g)&&g.changes.size()==4,"random gap plan");
        expect(change(g,21)->start==len&&change(g,22)->start==len,"random pair closes gap");
        expect(change(g,31)->start==len+next&&change(g,32)->start==len+next&&!change(g,40),"random suffix remains contiguous");
        auto d=plan(model,0,21,0);
        expect(bool(d)&&d.changes.size()==4&&change(d,21)->remove&&change(d,22)->remove,"random linked deletion");
        expect(change(d,31)->start==right&&change(d,32)->start==right,"random deletion shifts exact duration");
        model[1].locked=true;expect(plan(model,0,0,len).error==Error::LinkedLocked,"random locked partner");
        model[1].locked=false;model[1].clips.push_back({50,0,len,right});g=plan(model,0,0,len);
        expect(g.error==Error::Overlap&&g.changes.empty(),"random collision no partial edit");
    }
    std::cout<<"PASS "<<checks<<" ripple checks\n";
}
