#include "timelineeffectplan.h"
#include "timelinevideoplan.h"
#include <cstdlib>
#include <iostream>
using namespace WfsProject;
int checks=0;
void check(bool ok,const char *why){++checks;if(!ok){std::cerr<<why<<"\n";std::exit(1);}}
Clip effect(std::uint64_t id,const std::string &type,Time start,Time length){
    Clip c;c.id=id;c.name=type;c.color="#ff123456";c.timing={start,length,0,0};
    c.effectType=type;c.effectJson="{}";return c;
}
int main(){
    auto doc=emptyDocument();auto &t=doc.timeline;
    check(WfsEffectPlan::build(t).scheduled && WfsEffectPlan::build(t).at(0).empty(),"empty timeline has no effects");
    t.tracks[2].clips={effect(1,"Spectrum",1000,4000)};
    t.tracks[3].clips={effect(2,"Bokeh",2000,5000)};
    auto second=t.tracks[2];second.clips={effect(3,"Spectrum",3000,4000)};
    t.tracks.push_back(second);
    auto overlay=t.tracks[3];overlay.clips={effect(4,"Bokeh",3000,5000)};
    t.tracks.push_back(overlay);
    auto glow=t.tracks[3];glow.clips={effect(5,"Glow",3000,2000)};
    t.tracks.push_back(glow);
    check(validate(doc),"typed effects structurally valid");
    auto p=WfsEffectPlan::build(t);
    check(p.scheduled && p.at(0).empty(),"scheduled silence before clips");
    check(p.at(1000).size()==1 && p.at(1000)[0]->id==1,"half open start");
    check(p.at(3000).size()==4,"two spectra and distinct overlays");
    check(p.at(3000)[1]->id==2,"top overlay wins");
    check(p.at(5000).size()==2 && p.at(5000)[0]->id==2,"exclusive end");
    check(p.at(7000).size()==1 && p.at(7000)[0]->id==4,"lower overlay resumes");
    check(p.at(8000).empty(),"no effects after end");
    check(WfsVideoPlan::build(t).end==8000,"effect only extends transport");
    t.tracks[3].visible=false;p=WfsEffectPlan::build(t);
    check(p.at(3000).size()==4 && p.at(3000)[2]->id==4,"hide top overlay");
    t.tracks[5].enabled=false;p=WfsEffectPlan::build(t);
    check(p.at(3000).size()==3,"disabled overlay");
    t.tracks[2].locked=true;p=WfsEffectPlan::build(t);
    check(p.at(3000)[0]->id==1,"lock editing only");
    auto bad=doc;bad.timeline.tracks[2].clips[0].effectType="Unknown";
    check(!validate(bad),"reject unknown type");
    bad=doc;bad.timeline.tracks[2].clips[0].path="a.mp4";
    check(!validate(bad),"reject media reference on effect");
    bad=doc;bad.timeline.tracks[2].clips[0].effectType="Glow";
    check(!validate(bad),"reject mismatched track");
    bad=doc;bad.timeline.tracks[2].clips[0].effectJson.clear();
    check(!validate(bad),"reject missing snapshot");
    for(Time i=0;i<1000;++i){
        auto x=emptyDocument();x.timeline.tracks[2].clips={effect(1,"Spectrum",i,1000)};
        auto q=WfsEffectPlan::build(x.timeline);
        check(q.at(i-1).empty() && q.at(i).size()==1 && q.at(i+999).size()==1 && q.at(i+1000).empty(),"boundary");
    }
    std::cout<<checks<<" effect plan checks passed\n";
}
