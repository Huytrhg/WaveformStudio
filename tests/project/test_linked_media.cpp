#include "timelineaudiorules.h"
#include <cstdlib>
#include <iostream>
using namespace WfsProject;
int checks=0;
void check(bool ok,const char *why){++checks;if(!ok){std::cerr<<why<<"\n";std::exit(1);}}
Document pair(){
    auto d=emptyDocument();
    Clip video;video.id=1;video.linkedId=2;video.name="Video";video.path="video.mp4";video.color="#ffffff";
    video.timing={500,4000,1000,6000};video.audioDetached=true;
    Clip audio=video;audio.id=2;audio.linkedId=1;audio.name="Audio";audio.audioDetached=false;
    d.timeline.tracks[0].clips={video};d.timeline.tracks[1].clips={audio};
    d.media.push_back({"Video",video.path,"Video",6000,1});
    return d;
}
int main(){
    auto doc=pair();
    check(validate(doc),"valid reciprocal pair");
    const auto mix=WfsAudioRules::build(doc.timeline,WfsVideoPlan::build(doc.timeline));
    check(mix.size()==1 && mix[0].sourceIn==1000 && mix[0].start==500,"embedded audio is not mixed twice");
    auto bad=doc;bad.timeline.tracks[0].clips[0].linkedId=1;check(!validate(bad),"self link");
    bad=doc;bad.timeline.tracks[1].clips.clear();check(!validate(bad),"missing partner");
    bad=doc;bad.timeline.tracks[1].clips[0].linkedId=0;check(!validate(bad),"nonreciprocal");
    bad=doc;bad.timeline.tracks[1].clips[0].timing.start++;check(!validate(bad),"different start");
    bad=doc;bad.timeline.tracks[1].clips[0].timing.duration--;check(!validate(bad),"different duration");
    bad=doc;bad.timeline.tracks[1].clips[0].timing.sourceIn++;check(!validate(bad),"different source offset");
    bad=doc;bad.timeline.tracks[1].clips[0].timing.sourceDuration++;check(!validate(bad),"different source length");
    bad=doc;bad.timeline.tracks[1].clips[0].path="other.mp4";check(!validate(bad),"different source");
    bad=doc;bad.timeline.tracks[0].clips[0].audioDetached=false;check(!validate(bad),"double audio forbidden");
    bad=doc;bad.timeline.tracks[1].kind="Video";check(!validate(bad),"same type pair");
    bad=doc;bad.media[0].hasAudio=2;check(!validate(bad),"invalid media metadata");
    auto &a=doc.timeline.tracks[0].clips[0];auto &b=doc.timeline.tracks[1].clips[0];
    a.linkedId=b.linkedId=0;b.timing.start+=500;
    check(validate(doc),"independent timing after unlink");
    check(WfsAudioRules::build(doc.timeline,WfsVideoPlan::build(doc.timeline)).size()==1,"unlink does not reenable embedded sound");
    for(Time i=0;i<1000;++i){
        auto d=pair();d.timeline.tracks[0].clips[0].timing.start+=i;
        check(!i?validate(d):!validate(d),"reject out-of-sync edit");
        d.timeline.tracks[1].clips[0].timing.start+=i;
        check(validate(d),"atomic same-time edit");
    }
    std::cout<<checks<<" linked media checks passed\n";
}
