#include "projectrules.h"
#include <cstdlib>
#include <iostream>
#include <limits>
using namespace WfsProject;
int checks=0;
void check(bool value, const char *message) {
    ++checks; if (!value) { std::cerr << "FAIL: " << message << '\n'; std::exit(1); }
}
Document sample() {
    auto d=emptyDocument();
    Clip c; c.id=1; c.name="source.mp4"; c.path="/media/source.mp4"; c.color="#ff123456";
    c.timing={5000,20000,5000,30000}; d.timeline.tracks[0].clips.push_back(c); d.timeline.selectedId=1;
    d.media.push_back({"source.mp4","/media/source.mp4","Video",30000});
    d.previewPath=c.path; d.previewPosition=6000; return d;
}
int main() {
    check(validate(emptyDocument()),"blank project"); auto d=sample();
    check(validate(d),"valid project");
    const auto rejects=[&](const Document &bad,const char *why){std::string e;check(!validate(bad,&e)&&!e.empty(),why);};
    auto b=d;b.timeline.tracks.clear();rejects(b,"zero tracks");
    b=d;b.timeline.duration=-1;rejects(b,"negative timeline");
    b=d;b.timeline.duration=24000;rejects(b,"clip beyond timeline");
    b=d;b.timeline.playhead=60001;rejects(b,"invalid playhead");
    b=d;b.timeline.zoom=std::numeric_limits<double>::quiet_NaN();rejects(b,"NaN zoom");
    b=d;b.timeline.zoom=11;check(validate(b),"legacy sub-12 overview zoom");
    b=d;b.timeline.zoom=0.5;check(validate(b),"long project overview zoom");
    b=d;b.timeline.zoom=WfsTimelineView::minZoom;check(validate(b),"minimum overview zoom");
    b=d;b.timeline.zoom=0;rejects(b,"zero zoom");
    b=d;b.timeline.zoom=WfsTimelineView::minZoom/2;rejects(b,"too low zoom");
    b=d;b.timeline.zoom=241;rejects(b,"high zoom");
    b=d;b.timeline.selectedId=2;rejects(b,"dangling selection");
    b=d;b.timeline.scrollX=-1;rejects(b,"negative scroll");
    b=d;b.timeline.tracks[0].color="red";rejects(b,"noncanonical color");
    b=d;b.timeline.tracks[0].clips[0].color="#ffxyffff";rejects(b,"bad color hex");
    b=d;b.timeline.tracks[0].clips[0].id=0;rejects(b,"zero ID");
    b=d;b.timeline.tracks[0].clips[0].id=(std::numeric_limits<std::uint64_t>::max)();rejects(b,"ID exhaustion");
    b=d;b.timeline.tracks[1].clips=b.timeline.tracks[0].clips;rejects(b,"global duplicate IDs");
    b=d;b.timeline.tracks[0].clips[0].timing.start=-1;rejects(b,"negative start");
    b=d;b.timeline.tracks[0].clips[0].timing.duration=0;rejects(b,"zero duration");
    b=d;b.timeline.tracks[0].clips[0].timing.sourceIn=11000;rejects(b,"source bound");
    b=d;b.timeline.tracks[0].clips[0].timing.sourceDuration=0;rejects(b,"unknown source with nonzero in");
    b=d;b.timeline.tracks[0].clips[0].path=std::string("x\0y",3);rejects(b,"embedded NUL");
    b=d;b.media.push_back(b.media.front());rejects(b,"duplicate Media");
    b=d;b.media[0].kind="Script";rejects(b,"unknown media type");
    b=d;b.previewPosition=MaxTime+1;rejects(b,"preview bound");
    b=d;b.media[0].path.clear();rejects(b,"missing media path");
    b=d;b.timeline.tracks.resize(MaxTracks+1,b.timeline.tracks[0]);rejects(b,"track count");
    b=d;b.timeline.tracks[0].clips[0].timing.start=(std::numeric_limits<Time>::max)();rejects(b,"time overflow");
    b=d;b.media.clear();check(validate(b),"removed Media does not invalidate clip sources");
    b=d;b.timeline.tracks[0].locked=true;b.timeline.tracks[0].visible=false;check(validate(b),"restore locked hidden content");
    b=d;b.timeline.tracks[0].clips[0].timing={0,1,0,0};check(validate(b),"legacy source and 1 ms clip");
    b=d;b.timeline.duration=MaxTime;b.timeline.tracks[0].clips[0].timing={MaxTime-1,1,0,1};check(validate(b),"12 hour edge");
    for (Time n=1;n<=300;++n) {
        b=emptyDocument(); Clip first;first.id=1;first.name="a";first.color="#abcdef";first.timing={0,n,0,n};
        Clip second=first;second.id=2;second.name="b";second.timing.start=n;
        b.timeline.tracks[0].clips={second,first};
        check(validate(b),"unordered adjacent clips accepted");
        b.timeline.tracks[0].clips[0].timing.start=n-1;check(!validate(b),"1 ms overlap rejected");
        b.timeline.tracks[1].clips={b.timeline.tracks[0].clips[0]}; b.timeline.tracks[0].clips.erase(b.timeline.tracks[0].clips.begin());
        check(validate(b),"different tracks may overlap");
    }
    b=d;b.timeline.tracks[0].kind="Audio";check(validate(b),"explicit track kind");
    b.timeline.tracks[0].kind="Other";rejects(b,"invalid track kind");
    check(inferTrackKind("aUdIo 7")=="Audio","legacy audio type");
    check(inferTrackKind("Music")=="Video","legacy unknown type fallback");
    for (Time n=2;n<=400;++n) {
        TimelineClipRules::Range r{100,n,50,n+50},left,right;
        check(TimelineClipRules::split(r,100+n/2,left,right),"valid split");
        check(left.duration+right.duration==n && right.sourceIn==50+left.duration &&
            left.start+left.duration==right.start,"split preserves source and length");
        check(!TimelineClipRules::split(r,100,left,right),"reject split at start");
        check(!TimelineClipRules::split(r,100+n,left,right),"reject split at end");
    }
    TimelineClipRules::Time free=0;
    check(TimelineClipRules::firstFreeStart(10,10,{{20,10,0,0},{10,10,0,0}},free)&&free==30,"duplicate after occupied ranges");
    check(TimelineClipRules::firstFreeStart(10,10,{{20,10,0,0}},free)&&free==10,"duplicate fits exact gap");
    check(!TimelineClipRules::firstFreeStart(MaxTime-5,10,{},free),"duplicate exceeds limit");
    std::cout << checks << " project rule checks passed\n";
}
