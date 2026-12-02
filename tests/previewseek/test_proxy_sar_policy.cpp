#include "../../timelineproxysarpolicy.h"
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <random>
#include <string>
using namespace WfsProxySar;
static unsigned checks=0;
static void expect(bool ok,const char *why){
    ++checks;if(!ok){std::cerr<<"FAIL: "<<why<<'\n';std::exit(1);}
}
static std::string line(const std::string &n,const std::string &sar,const std::string &i="P"){
    return "[showinfo@wfs_source @ 0x123] n:   "+n+" pts: 0 duration: 512 fmt:yuv420p sar:"+sar+" s:1264x720 i:"+i+" iskey:1";
}
int main(int argc,char **argv){
    expect(metadata("1:1")==Metadata::Square,"explicit square unchanged");
    expect(metadata("")==Metadata::Unspecified,"absent SAR");
    expect(metadata("N/A")==Metadata::Unspecified,"unknown SAR");
    expect(metadata("0:1")==Metadata::Unspecified,"unspecified ratio");
    for(auto s:{"4:3","16:15","1:0","0:0","2:2","1/1","1:1x","-1:1"," 1:1"})
        expect(metadata(s)==Metadata::Unsupported,"do not widen declared non-square/malformed metadata");
    expect(sourceFrame(line("0","0/1"),0),"actual missing-SAR decoded frame");
    expect(sourceFrame(line("0","1/1"),0),"square decoded frame");
    expect(!sourceFrame(line("0","4/3"),0),"reject non-square BEFORE setsar");
    expect(!sourceFrame(line("0","16/15"),0),"reject anamorphic");
    expect(!sourceFrame(line("0","0/0"),0),"invalid denominator");
    expect(!sourceFrame(line("0","N/A"),0),"missing raw frame ratio");
    expect(!sourceFrame(line("0","0/1","T"),0),"reject interlaced raw frame");
    expect(!sourceFrame(line("0","1/1","B"),0),"reject bottom-field frame");
    expect(!sourceFrame(line("1","0/1"),0),"sequence mismatch");
    expect(!sourceFrame(line("0","0/1"),1),"reset mismatch");
    expect(!sourceFrame(line("-1","0/1"),0),"negative sequence");
    expect(!sourceFrame(line("0x0","0/1"),0),"malformed sequence");
    expect(!sourceFrame(line("18446744073709551616","0/1"),0),"overflow");
    expect(!sourceLine("[Parsed_showinfo_4 @ 0x123] n:0 sar:1/1 i:P "),"output cannot substitute raw evidence");
    expect(!sourceLine("[showinfo@wfs_source @ 0x123] config in time_base:1/12288"),"ignore configuration");
    expect(complete(true,313,313)&&complete(true,16038,16038)&&complete(true,192,192),"reported source frame counts");
    expect(!complete(true,0,24)&&!complete(true,23,24)&&!complete(true,25,24),"require source/output correspondence");
    expect(!complete(true,0,0)&&!complete(false,0,0)&&complete(false,0,24),"empty output fails; old path unchanged");
    std::mt19937 rng(20261202u);
    for(int j=0;j<50000;++j){
        const std::size_t n=rng()%120000,expected=rng()%2?n:n+1;
        const auto k=rng()%4;const bool progressive=rng()%2;
        const char *ratios[]={"0/1","1/1","4/3","0/0"};
        expect(sourceFrame(line(std::to_string(n),ratios[k],progressive?"P":"T"),expected)==(expected==n&&k<2&&progressive),"raw frame matrix");
        const bool check=rng()%2;const std::size_t a=rng()%120001,b=rng()%120001;
        expect(complete(check,a,b)==(b>0&&(!check||a==b)),"completion matrix");
    }
    if(argc==4){
        std::ifstream log(argv[1]);expect(log.good(),"real log opened");
        std::string s;std::size_t source=0,output=0;bool bad=false;
        while(std::getline(log,s)){
            if(sourceLine(s)){if(!sourceFrame(s,source))bad=true;++source;}
            else if(s.find("Parsed_showinfo_")!=std::string::npos&&s.find(" n:")!=std::string::npos)++output;
        }
        const bool accepted=!bad&&complete(true,source,output);
        expect(source==std::stoull(argv[2]),"fixture raw frame count");
        expect(accepted==(std::string(argv[3])=="accept"),"real source/output SAR decision");
        std::cout<<"fixture source="<<source<<" output="<<output<<" accepted="<<accepted<<'\n';
    }
    std::cout<<"PASS "<<checks<<" proxy SAR policy checks\n";
}
