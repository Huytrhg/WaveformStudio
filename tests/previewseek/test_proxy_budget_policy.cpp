#include "../../timelineproxybudgetpolicy.h"
#include <cstdlib>
#include <iostream>
#include <limits>
#include <random>
using namespace WfsProxyBudget;
static unsigned checks=0;
static void expect(bool ok,const char *why){
    ++checks;if(!ok){std::cerr<<"FAIL: "<<why<<'\n';std::exit(1);}
}
int main(){
    expect(classify(false,true,false,false,false,true,false)==Stop::Complete,"normal completion");
    expect(classify(false,true,false,false,false,true,true)==Stop::SizeLimit,"clean exit over cap");
    expect(classify(false,true,false,false,true,false,true)==Stop::SizeLimit,"killed solely for measured cap");
    expect(classify(false,true,false,false,true,false,false)==Stop::ProcessFailed,"no measured overshoot");
    expect(classify(false,true,false,false,false,false,true)==Stop::ProcessFailed,"nonzero exit alone cannot justify retry");
    expect(classify(false,true,true,false,true,false,true)==Stop::OutputRejected,"bad evidence wins over budget");
    expect(classify(false,true,false,true,true,false,true)==Stop::Timeout,"timeout wins over budget");
    expect(classify(true,true,true,true,true,false,true)==Stop::Cancelled,"cancellation wins");
    expect(classify(false,false,false,false,false,false,false)==Stop::StartFailed,"launch failed");
    expect(remaining(0)==600000 && remaining(599999)==1,"shared encode deadline");
    expect(!remaining(-1)&&!remaining(600000)&&!remaining(std::numeric_limits<Time>::max()),"no extension or overflow");
    expect(nextQuality(5,Stop::SizeLimit,23766,true,false)==9,"first adaptive step");
    expect(nextQuality(9,Stop::SizeLimit,40000,true,false)==15,"second adaptive step");
    expect(!nextQuality(15,Stop::SizeLimit,40000,true,false),"maximum three attempts");
    expect(!nextQuality(6,Stop::SizeLimit,100,true,false),"invalid quality");
    expect(!nextQuality(5,Stop::SizeLimit,600000,true,false),"no budget remaining");
    expect(!nextQuality(5,Stop::SizeLimit,100,false,false),"source replaced");
    expect(!nextQuality(5,Stop::SizeLimit,100,true,true),"cancel during retry");
    for(auto stop:{Stop::Complete,Stop::Cancelled,Stop::StartFailed,Stop::Timeout,Stop::OutputRejected,Stop::ProcessFailed})
        expect(!nextQuality(5,stop,100,true,false),"non-budget failures never retry");
    for(unsigned mask=0;mask<128;++mask){
        const bool c=mask&1,s=mask&2,r=mask&4,t=mask&8,k=mask&16,p=mask&32,b=mask&64;
        const auto actual=classify(c,s,r,t,k,p,b);
        const auto expected=c?Stop::Cancelled:!s?Stop::StartFailed:r?Stop::OutputRejected:t?Stop::Timeout:b&&(k||p)?Stop::SizeLimit:p?Stop::Complete:Stop::ProcessFailed;
        expect(actual==expected,"stop precedence matrix");
    }
    std::mt19937 rng(20261202u);
    for(int i=0;i<50000;++i){
        const Time age=Time(rng()%700001)-100;
        const int q=1+int(rng()%31);
        const auto stop=static_cast<Stop>(rng()%7);
        const bool same=rng()%2,cancel=rng()%2;
        const int next=nextQuality(q,stop,age,same,cancel);
        expect(next==0 || (stop==Stop::SizeLimit && same && !cancel && age>=0 && age<600000 && ((q==5&&next==9)||(q==9&&next==15))),"bounded retry matrix");
        expect(remaining(age)==(age>=0&&age<600000?600000-age:0),"shared deadline matrix");
    }
    std::cout<<"PASS "<<checks<<" proxy budget policy checks\n";
}
