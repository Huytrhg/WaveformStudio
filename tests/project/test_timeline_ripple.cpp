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

    // Multi-selection: same-track nonadjacent removal, source gaps survive,
    // linked selections are deduplicated, unrelated tracks are unchanged.
    {
        std::vector<Track> model={{false,{{1,2,0,4},{3,4,6,8},{5,6,10,13},{7,8,15,17}}},
            {false,{{8,7,15,17},{6,5,10,13},{4,3,6,8},{2,1,0,4}}},
            {true,{{9,0,0,30}}}};
        auto normal=planSelection(model,{1,2,5},false);
        expect(bool(normal)&&normal.changes.size()==4,"normal multi-delete only removes");
        for(Id id:{1,2,5,6})expect(change(normal,id)&&change(normal,id)->remove,"normal linked removal once");
        auto ripple=planSelection(model,{1,2,5,6,1},true);
        expect(bool(ripple)&&ripple.changes.size()==8,"multi-ripple all changes");
        expect(change(ripple,3)->start==2&&change(ripple,4)->start==2,"first suffix shifts once");
        expect(change(ripple,7)->start==8&&change(ripple,8)->start==8,"later suffix sums distinct cuts");
        expect(!change(ripple,9),"unrelated locked track unchanged");
        model[1].locked=true;
        for(bool mode:{false,true}){
            auto blocked=planSelection(model,{1,5},mode);
            expect(blocked.error==Error::LinkedLocked&&blocked.changes.empty(),"locked linked removal atomic");
        }
    }
    // Different removal spans on two selected tracks: their union for a
    // later linked pair is [0,9), not 6+6. Nonlinked suffix uses local delta.
    {
        std::vector<Track> model={{false,{{1,0,0,6},{3,4,12,14},{5,0,20,22}}},
            {false,{{2,0,3,9},{4,3,12,14},{6,0,20,22}}}};
        auto x=planSelection(model,{1,2},true);
        expect(bool(x)&&change(x,3)->start==3&&change(x,4)->start==3,"overlapping intervals union for linked pair");
        expect(change(x,5)->start==14&&change(x,6)->start==14,"unlinked suffix local ripple");
        auto y=planSelection(model,{2,1},true);
        expect(bool(y)&&y.changes.size()==x.changes.size(),"selection order independent");
        for(const auto &c:x.changes)expect(change(y,c.id)&&change(y,c.id)->start==c.start&&change(y,c.id)->remove==c.remove,"order invariant");
    }
    {
        std::vector<Track> model={{false,{{1,0,0,4},{2,0,4,6},{3,4,8,10}}},
            {false,{{5,0,0,6},{4,3,8,10}}}};
        auto x=planSelection(model,{1,2},true);
        expect(x.error==Error::Overlap&&x.changes.empty(),"linked destination collision atomic");
        expect(bool(planSelection(model,{1,2},false)),"normal delete does not move suffix");
        model[1].clips.erase(model[1].clips.begin());model[1].locked=true;
        x=planSelection(model,{1,2},true);
        expect(x.error==Error::LinkedLocked&&x.changes.empty(),"locked surviving linked partner");
        expect(bool(planSelection(model,{1,2},false)),"normal delete leaves locked survivor alone");
        expect(planSelection(model,{99},true).error==Error::InvalidTarget,"missing selected id");
        expect(planSelection(model,{},false).error==Error::InvalidTarget,"empty selection");
        model[1].clips[0].linked=99;
        expect(planSelection(model,{1,2},false).error==Error::InvalidTimeline,"invalid link atomic");
    }
    {
        // A linked pair must not leap over a stationary earlier clip even
        // when the final intervals would be disjoint.
        std::vector<Track> model={{false,{{1,0,0,4},{2,0,4,8},{3,4,10,11}}},
            {false,{{5,0,6,7},{4,3,10,11}}}};
        auto x=planSelection(model,{1,2},true);
        expect(x.error==Error::Overlap&&x.changes.empty(),"linked survivor cannot reorder track");
    }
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

    for(int n=0;n<5000;++n){
        std::vector<Track> model(3);
        std::vector<Id> selected;
        Time at=0,removedLength=0;
        struct Expected {Id a,b;Time start;bool remove;};
        std::vector<Expected> expected;
        for(int i=0;i<20;++i){
            const Time length=1+rng()%5000;
            const Id a=Id(i*2+1),b=a+1;
            const bool remove=rng()%3==0 || i==19;
            model[0].clips.push_back({a,b,at,at+length});
            model[1].clips.push_back({b,a,at,at+length});
            expected.push_back({a,b,at-removedLength,remove});
            if(remove){selected.push_back(a);if(rng()%2)selected.push_back(b);removedLength+=length;}
            at+=length+Time(rng()%1000);
        }
        model[2].locked=true;model[2].clips.push_back({1000,0,0,at});
        std::shuffle(model[0].clips.begin(),model[0].clips.end(),rng);
        std::shuffle(selected.begin(),selected.end(),rng);
        auto x=planSelection(model,selected,true);
        expect(bool(x)&&!change(x,1000),"random linked multi-ripple");
        auto y=planSelection(model,selected,false);
        expect(bool(y)&&!change(y,1000),"random normal multi-delete");
        for(const auto &e:expected)for(Id id:{e.a,e.b}){
            const auto *c=change(x,id),*d=change(y,id);
            const auto ref=std::find_if(model[0].clips.begin(),model[0].clips.end(),[&](const Clip &k){return k.id==e.a;});
            if(e.remove)expect(c&&c->remove&&d&&d->remove,"random remove closure");
            else{
                expect(!d,"normal never shifts survivors");
                expect(c?(!c->remove&&c->start==e.start):ref->start==e.start,"random cumulative shift");
            }
        }
    }
    std::cout<<"PASS "<<checks<<" ripple checks\n";
}
