#include "timelinevideoplan.h"
#include <cstdlib>
#include <iostream>
using namespace WfsProject;
using namespace WfsVideoPlan;
int checks=0;
void check(bool value,const char *message){
    ++checks;if(!value){std::cerr<<"FAIL: "<<message<<"\n";std::exit(1);}
}
Clip clip(std::uint64_t id,Time start,Time duration,Time in,const std::string &path){
    Clip c;c.id=id;c.name=path.empty()?"placeholder":path;c.path=path;c.color="#ffffff";
    c.timing={start,duration,in,in+duration};return c;
}
int main(){
    auto t=emptyDocument().timeline;
    check(build(t).end==0,"empty Video plan");
    t.tracks[0].clips={clip(1,1000,4000,2000,"a.mp4"),clip(2,7000,3000,100,"b.mp4")};
    auto p=build(t);
    check(p.end==10000,"content end rather than canvas length");
    check(p.at(0)&&p.at(0)->clipId==0,"initial gap");
    check(p.at(1000)->clipId==1&&p.at(2500)->sourceAt(2500)==3500,"source in mapping");
    check(p.at(5000)->clipId==0&&p.at(6999)->clipId==0,"half-open middle gap");
    check(p.at(7000)->clipId==2&&p.at(9999)->sourceAt(9999)==3099,"second source");
    check(!p.at(10000)&&!p.at(-1),"out of range");
    Track overlay;overlay.name="Foreground";overlay.kind="Video";overlay.color="#abcdef";
    overlay.clips={clip(3,3000,5000,500,"overlay.mp4")};
    t.tracks.insert(t.tracks.begin(),overlay);
    p=build(t);
    check(p.at(2999)->clipId==1&&p.at(3000)->clipId==3,"foreground takes priority");
    check(p.at(3000)->end==8000,"hidden underlying boundaries merged");
    check(p.at(8000)->clipId==2&&p.at(8000)->sourceAt(8000)==1100,"resume lower layer at correct offset");
    t.tracks[0].visible=false;p=build(t);
    check(p.at(3000)->clipId==1&&p.at(6000)->clipId==0,"visibility");
    t.tracks[0].visible=true;t.tracks[0].locked=true;p=build(t);
    check(p.at(4000)->clipId==3,"lock does not hide playback");
    t.tracks[0].enabled=false;p=build(t);
    check(p.at(4000)->clipId==1,"disabled track");
    t.tracks[0].enabled=true;std::swap(t.tracks[0],t.tracks[1]);p=build(t);
    check(p.at(4000)->clipId==1&&p.at(6000)->clipId==3&&p.at(7500)->clipId==2,"reorder changes winner");
    t.tracks[0].clips.push_back(clip(4,15000,1000,0,""));
    t.tracks[2].clips={clip(5,0,30000,0,"audio.wav")};p=build(t);
    check(p.end==30000&&p.at(15000)->clipId==4&&p.at(15000)->path.empty()&&p.at(29999)->clipId==0,"audio extends black timeline");
    t.tracks[0].visible=false;t.tracks[1].visible=false;p=build(t);
    check(p.end==30000&&p.segments.size()==1&&p.at(29999)->clipId==0,"all hidden still timed black");
    for(Time n=1;n<=400;++n){
        auto x=emptyDocument().timeline;
        x.tracks[0].clips={clip(10,0,n,n,"same.mp4"),clip(11,n,n,3*n,"same.mp4")};
        auto y=build(x);
        check(y.segments.size()==2&&y.at(n-1)->clipId==10&&y.at(n)->clipId==11,"adjacent clips remain distinct");
        check(y.at(n)->sourceAt(n)==3*n&&y.end==2*n,"adjacent source offset");
    }
    std::cout<<checks<<" Video plan checks passed\n";
}
