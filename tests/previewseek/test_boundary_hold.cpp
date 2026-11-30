#include "../../timelineboundaryhold.h"
#include <cstdlib>
#include <iostream>
#include <limits>

static int checks=0;
static void expect(bool ok) {
    ++checks;
    if(!ok){std::cerr<<"FAIL at "<<checks<<'\n';std::exit(1);}
}
int main() {
    using namespace WfsBoundaryHold;
    for(int mask=0;mask<16;++mask)
        expect(eligible(mask&1,mask&2,mask&4,mask&8)==(mask==15));
    for(int mask=0;mask<4;++mask)
        for(int age=-10;age<=1000;++age)
            expect(visible(mask&1,mask&2,age)==(mask==3 && age>=0 && age<400));
    expect(!visible(true,true,std::numeric_limits<std::int64_t>::max()));
    expect(!visible(true,true,std::numeric_limits<std::int64_t>::min()));
    expect(!visible(false,true,0)); // commit/release cannot display old snapshot
    expect(!visible(true,false,0)); // no valid outgoing image
    std::cout<<"PASS "<<checks<<" boundary hold policy checks\n";
}
