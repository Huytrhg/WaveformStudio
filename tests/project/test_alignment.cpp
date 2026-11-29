#include "timelinealignment.h"
#include <cstdlib>
#include <iostream>
using namespace WfsAlignment;
int checks=0;
void check(bool ok,const char *why){++checks;if(!ok){std::cerr<<why<<"\n";std::exit(1);}}
int main(){
    const std::vector<Edge> edges={{0,1,100,300},{1,2,100,300},{2,3,0,100},{3,4,300,500},{4,5,300,400}};
    check(matches(100,300,0,1,2,edges)==std::vector<Time>({100,300}),"two edges on other tracks");
    check(matches(101,300,0,1,2,edges)==std::vector<Time>({300}),"exact end only");
    check(matches(100,299,0,1,2,edges)==std::vector<Time>({100}),"exact start only");
    check(matches(101,299,0,1,2,edges).empty(),"not nearly equal");
    check(matches(100,300,0,1,2,{{0,3,100,300},{1,2,100,300}}).empty(),"same track and moving partner ignored");
    check(matches(100,300,2,1,2,{{0,1,100,300},{1,2,100,300}}).empty(),"moving source excluded across tracks");
    check(matches(100,300,0,1,2,{{2,3,100,200},{3,4,100,400},{4,5,250,300}})==std::vector<Time>({100,300}),"duplicates still find second edge");
    for(Time i=1;i<=1000;++i){
        check(matches(i,i+100,0,1,0,{{1,2,i,i+100}})==std::vector<Time>({i,i+100}),"exact both");
        check(matches(i,i+100,0,1,0,{{1,2,i+1,i+101}}).empty(),"one ms apart");
    }
    for(double scale:{12.0,38.4,48.0,60.0,75.0,96.0,240.0}){
        for(Time start=1000;start<2000;++start){
            const Time end=start+1234;
            check(pixel(start,scale,116)+clipWidth(start,end,scale,116)==pixel(end,scale,116),"painted endpoint at zoom");
            const auto exact=guides(start,end,0,1,0,{{1,2,start,end}},scale,116);
            check(exact.size()==2 && exact[0].exact && exact[1].exact,"both exact guides");
            const auto visual=guides(start,end,0,1,0,{{1,2,start+1,end-1}},scale,116);
            const auto expected=int(pixel(start,scale,116)==pixel(start+1,scale,116))+
                int(pixel(end,scale,116)==pixel(end-1,scale,116));
            check(int(visual.size())==expected,"visual coincidence at zoom");
            for(const auto &g:visual)check(!g.exact,"visual is not exact");
        }
    }
    const auto laterExact=guides(1000,2000,0,1,2,{{1,2,1000,2000},{2,3,1001,1999},{3,4,1000,2000}},48,116);
    check(laterExact.size()==2 && laterExact[0].exact && laterExact[1].exact,"exact overrides visual");
    std::cout<<checks<<" alignment checks passed\n";
}
