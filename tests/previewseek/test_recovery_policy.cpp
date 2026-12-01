#include "../../timelinerecoverypolicy.h"
#include <cstdlib>
#include <iostream>
#include <limits>
#include <random>
using namespace WfsRecovery;
static unsigned checks=0;
static void expect(bool ok,const char *message){
    ++checks;if(!ok){std::cerr<<"FAIL: "<<message<<'\n';std::exit(1);}
}
int main(){
    // Actual trace: first correction expired at 1452ms. Waiting for
    // the second correction at 2153ms leaves too little time to reopen.
    const Time early=freshBudget(true,true,false,1452,1548);
    expect(early==1324,"early retry reserves a fresh decoder budget");
    expect(!exhausted(614,early),"observed fresh decoder readiness fits estimated budget");
    expect(freshBudget(true,true,false,2153,847)==0,"late retry skipped");
    expect(freshBudget(true,true,true,1452,1548)==0,"one restart only");
    expect(freshBudget(true,false,false,1452,1548)==0,"already fresh");
    expect(freshBudget(false,true,false,1452,1548)==0,"scrub unchanged");
    expect(freshBudget(true,true,false,0,3000)==2600,"maximum fresh budget");
    expect(freshBudget(true,true,false,1750,1313)==1100,"minimum fresh budget");
    expect(freshBudget(true,true,false,1751,1313)==0,"total budget bound");
    expect(freshBudget(true,true,false,0,1312)==0,"cut guard bound");
    expect(freshBudget(true,true,false,-1,3000)==0,"invalid age");
    expect(freshBudget(true,true,false,3000,3000)==0,"expired request");
    expect(freshBudget(true,true,false,0,0)==0,"never reopen at cut");
    expect(freshBudget(true,true,false,0,-1)==0,"paused or invalid clock");
    expect(freshBudget(true,true,false,0,std::numeric_limits<Time>::max())==2600,"bounded input arithmetic");
    expect(freshBudget(true,true,false,std::numeric_limits<Time>::max(),3000)==0,"expired extreme age");
    expect(!exhausted(0,1100)&&!exhausted(1099,1100),"budget still available");
    expect(exhausted(1100,1100)&&exhausted(-1,1100)&&exhausted(0,0),"fail closed at budget");
    std::mt19937 rng(20261201u);
    for(int i=0;i<50000;++i){
        const Time age=Time(rng()%4002)-1,remaining=Time(rng()%4002)-1;
        const bool boundary=rng()%2,reused=rng()%2,attempted=rng()%2;
        const Time budget=freshBudget(boundary,reused,attempted,age,remaining);
        const Time possible=std::min({Time(2600),2850-age,std::min(remaining,Time(3000))*100/105-150});
        expect(budget==((boundary&&reused&&!attempted&&age>=0&&remaining>0&&possible>=1100)?possible:0),"reference budget matrix");
        expect(budget==0 || (budget>=1100&&budget<=2600&&age+budget<=2850),"total time bound");
        expect(budget==0 || budget+150<=std::min(remaining,Time(3000))*100/105,"wall estimate bound");
        expect(freshBudget(boundary,reused,true,age,remaining)==0,"no repeated recovery");
    }
    std::cout<<"PASS "<<checks<<" standby recovery policy checks\n";
}
