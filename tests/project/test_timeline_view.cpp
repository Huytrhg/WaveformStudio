#include "../../timelineviewpolicy.h"
#include <cstdlib>
#include <iostream>
#include <limits>
#include <random>

using namespace WfsTimelineView;
static unsigned checks=0;
static void expect(bool ok,const char *why){
    ++checks;if(!ok){std::cerr<<"FAIL "<<why<<'\n';std::exit(1);}
}
int main(){
    expect(validZoom(12)&&validZoom(48)&&validZoom(240),"old zooms");
    expect(validZoom(minZoom)&&validZoom(0.5),"overview persistence");
    expect(!validZoom(0)&&!validZoom(-1)&&!validZoom(minZoom/2)&&!validZoom(241),"bounds");
    expect(!validZoom(std::numeric_limits<double>::quiet_NaN())&&
           !validZoom(std::numeric_limits<double>::infinity()),"nonfinite");
    expect(fitZoom(0,1000,116)==0&&fitZoom(maxTime+1,1000,116)==0,"invalid project span");
    expect(fitZoom(1000,132,116)==0&&fitZoom(1000,0,116)==0,"unusable viewport");
    expect(fitZoom(maxTime,133,116)==minZoom,"one available pixel at twelve hours");
    expect(fitZoom(1,1000,116)==maxZoom,"short clip upper bound");
    const auto longFit=fitZoom(1447174,1000,116);
    expect(longFit<1&&longFit>0.5,"real long-project overview");
    double scale=48;unsigned count=0;
    while(scale>longFit&&count++<100)scale=zoomBy(scale,0.8,longFit);
    expect(scale==longFit&&count<100,"repeated minus reaches exact fit");
    expect(zoomBy(scale,0.8,longFit)==scale,"stop at fit");
    expect(zoomBy(scale,1.25,longFit)>scale,"zoom in again");
    expect(zoomBy(48,0.001,24)==12,"short project legacy minimum");
    expect(zoomBy(0.25,0.8,2)==0.25,"saved overview never zooms in on minus");
    expect(zoomBy(0.25,1.25,2)==0.3125,"saved overview progressive zoom in");
    expect(zoomBy(48,0,1)==48&&zoomBy(48,-1,1)==48,"invalid factor");
    expect(zoomBy(48,1e300,1)==maxZoom,"overflow-safe upper clamp");
    expect(rulerStep(48,80)==2000&&rulerStep(12,80)==10000,"detail ruler");
    expect(rulerStep(longFit,80)>=60000&&rulerStep(longFit,80)<=300000,"minute ruler");
    expect(rulerStep(fitZoom(maxTime,1000,116),80)>=3600000,"hour ruler");
    expect(rulerLabel(5000,5000)=="5s"&&rulerLabel(65000,5000)=="1:05","second labels");
    expect(rulerLabel(600000,120000)=="10m"&&rulerLabel(7200000,3600000)=="2h","minute/hour labels");
    expect(snapThreshold(48)==167&&snapThreshold(12)==667&&snapThreshold(minZoom)==667,"bounded snap");
    expect(followScroll(0,800,0,8000)==0&&followScroll(790,800,0,8000)==0,"inside view no scroll");
    expect(followScroll(792,800,0,8000)==632,"right page step");
    expect(followScroll(160,800,632,8000)==632,"no repeat after page");
    expect(followScroll(-50,800,1000,8000)==790,"recover off-left");
    expect(followScroll(900,800,900,1000)==1000,"right clamp");
    expect(followScroll(-20,800,10,1000)==0,"left clamp");
    expect(followScroll(900,800,0,0)==0,"fit view no scrollbar");
    std::mt19937 rng(20261204u);
    for(int i=0;i<30000;++i){
        const Time end=1+rng()%maxTime;
        const int width=133+rng()%4000;
        const auto fit=fitZoom(end,width,116);
        expect(validZoom(fit),"fit always valid");
        expect(116+std::lround(end/1000.0*fit)<=width-fitMargin,"clip end fits margin");
        const double before=validZoom(fit)?std::max(fit,48.0):48.0;
        const auto after=zoomBy(before,0.8,fit);
        expect(validZoom(after)&&after<=before,"minus monotonic");
        const Time step=rulerStep(fit,80);
        expect(step>0&&step<=maxTime&&(step==maxTime||step*fit/1000.0>=80),"bounded readable ruler");
        const int maximum=int(rng()%10368000),current=maximum?int(rng()%(maximum+1)):0;
        const int relative=int(rng()%40001)-20000;
        const int target=followScroll(relative,width,current,maximum);
        expect(target>=0&&target<=maximum,"follow scrollbar bounds");
        if(relative>=0&&relative<width-8)expect(target==current,"no in-view follow movement");
        else if(target!=0&&target!=maximum&&maximum>0)
            expect(relative+current-target==width/5,"follow anchor");
    }
    std::cout<<"PASS "<<checks<<" timeline view policy checks\n";
}
