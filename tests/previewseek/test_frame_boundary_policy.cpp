#include "../../timelineframeboundarypolicy.h"
#include <cstdlib>
#include <iostream>
#include <random>
using namespace WfsFrameBoundary;
static unsigned checks=0;
static void expect(bool ok,const char *message){
    ++checks;if(!ok){std::cerr<<"FAIL: "<<message<<'\n';std::exit(1);}
}
int main(){
    // Run 2: target 15600ms, exact image [15600000,15633333)us;
    // both reused and fresh decoders subsequently show the next frame.
    const auto n=neighbor(true,false,15600,28467,15600,15600000,15633333,15633333,15666666);
    expect(n==15515,"reported next-frame mismatch gets distinct neighbor");
    const auto p=neighbor(true,false,15600,28467,15600,15600000,15633333,15566667,15600000);
    expect(p==15481,"previous-frame mismatch gets distinct neighbor");
    expect(!neighbor(true,true,15600,28467,15600,15600000,15633333,15633333,15666666),"one detour per decoder");
    expect(!neighbor(false,false,15600,28467,15600,15600000,15633333,15633333,15666666),"requires matching paused seekable player");
    expect(!neighbor(true,false,15600,28467,15601,15600000,15633333,15633333,15666666),"moving clock follows original correction");
    expect(!neighbor(true,false,15600,28467,15600,15600000,15633333,15600000,15633333),"already exact");
    expect(!neighbor(true,false,15600,28467,15600,15566667,15600000,15600000,15633333),"candidate excludes target at end");
    expect(!neighbor(true,false,15600,28467,15600,15600000,15633333,15700000,15733333),"nonadjacent mismatch unchanged");
    expect(!neighbor(true,false,15600,28467,15600,15600000,15633333,-1,-1),"unknown timestamp");
    expect(!neighbor(true,false,15600,28467,15600,15600000,15710000,15710000,15743333),"long ambiguous frame");
    expect(neighbor(true,false,0,1000,0,0,33333,33333,66666)==152,"near source start choose forward");
    expect(!neighbor(true,false,0,100,0,0,33333,33333,66666),"no safe neighbor in short source");
    expect(!neighbor(true,false,maxTimestampMs,maxTimestampMs,maxTimestampMs,0,33333,33333,66666),"out of source");
    expect(!covers(15600,15566667,15600000),"previous frame excludes exclusive endpoint");
    expect(covers(15600,15600000,15633333),"original target exact");
    expect(!covers(maxTimestampMs+1,0,33333),"conversion overflow rejected");
    expect(budget(625,2600,2355,3000,150)==1120,"reused failure leaves room for detour");
    expect(budget(641,1424,980,3000,150)==783,"fresh attempt respects original recovery deadline");
    expect(budget(100,2600,0,3000,150)==0,"never start at cut");
    expect(budget(2101,2600,1000,3000,150)==0,"too late for detour");
    expect(budget(2100,2600,1000,3000,150)==500,"minimum budget accepted");
    expect(budget(-1,2600,3000,3000,150)==0,"invalid attempt clock");
    expect(budget(0,2600,3000,3001,150)==0,"invalid lookahead");
    expect(budget(0,2600,3000,3000,3000)==0,"invalid guard");
    const auto a=*n;
    const auto action=[&](bool valid,Time age,Time total,Time rem,Time pos,Time s,Time e){
        return outward(valid,age,total,rem,150,15600,a,pos,s,e);
    };
    expect(action(true,20,1120,2200,a,15633333,15666666)==Outward::Wait,"old sink not enough");
    expect(action(true,20,1120,2200,15600,15500000,15533333)==Outward::Wait,"frame without clock not enough");
    expect(action(false,20,1120,2200,a,15500000,15533333)==Outward::Wait,"wrong source or not paused");
    expect(action(true,100,1120,2200,a,15500000,15533333)==Outward::Return,"verified outward frame");
    expect(action(true,100,1120,2200,a,15500000,15633333)==Outward::Wait,"ambiguous frame covering both targets");
    expect(action(true,350,1120,2200,a,15500000,15533333)==Outward::Abort,"outward time bound");
    expect(action(true,100,1120,150,a,15500000,15533333)==Outward::Abort,"no return during cut guard");
    expect(action(true,100,499,2200,a,15500000,15533333)==Outward::Abort,"invalid budget");
    expect(expired(1120,1120)&&!expired(1119,1120),"whole detour bounded");
    expect(outward(true,100,1120,2200,150,15600,15600,15600,15600000,15633333)==Outward::Abort,"must actually depart target");
    std::mt19937 rng(20261201u);
    for(int i=0;i<50000;++i){
        const Time first=rng()%100000000,width=1000+rng()%99001;
        const Time start=first*1000,end=start+width;
        const Time duration=first+1000,target=first;
        const bool valid=rng()%2,used=rng()%2,next=rng()%2;
        const Time ss=next?end:std::max<Time>(0,start-width),se=next?end+width:start;
        const auto n2=neighbor(valid,used,target,duration,target,start,end,ss,se);
        expect(!n2 || (valid&&!used&&*n2>=0&&*n2<duration&&*n2!=target&&!covers(*n2,start,end)&&!covers(*n2,ss,se)),"neighbor never overlaps known frames");
        const Time age=Time(rng()%3002)-1,deadline=Time(rng()%3002)-1,remaining=Time(rng()%4002)-1;
        const auto b=budget(age,deadline,remaining,3000,150);
        expect(b==0 || (age>=0&&b>=500&&b<=1120&&age+b<=deadline&&b+150<=std::min(remaining,Time(3000))*100/105),"preserve attempt and cut budgets");
        const Time pos=rng()%2?target:target+200,away=target+200;
        const bool good=rng()%2;
        const Time s=good?away*1000:start,e=good?away*1000+33333:end;
        const auto act=outward(valid,age,1120,remaining,150,target,away,pos,s,e);
        expect(act!=Outward::Return || (valid&&age>=0&&age<350&&remaining>150&&pos==away&&covers(away,s,e)&&!covers(target,s,e)),"return needs exact independent evidence");
        expect(!(age<0||age>=350||remaining<=150)||act==Outward::Abort,"outward deadline fail closed");
    }
    std::cout<<"PASS "<<checks<<" frame boundary policy checks\n";
}
