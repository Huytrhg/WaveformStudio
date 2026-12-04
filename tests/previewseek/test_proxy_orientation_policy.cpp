#include "../../timelineproxyorientationpolicy.h"
#include <cstdlib>
#include <iostream>
#include <string>
#include <limits>
using namespace WfsProxyOrientation;
static unsigned checks=0;
static void expect(bool ok,const char *why){
    ++checks;if(!ok){std::cerr<<"FAIL: "<<why<<'\n';std::exit(1);}
}
int main(){
    const std::string origin="\n00000000:       -65536           0           0\n"
        "00000001:            0      -65536           0\n"
        "00000002:            0           0  1073741824\n";
    const std::string translated="00000000: -65536 0 0\r\n"
        "00000001: 0 -65536 0\r\n00000002: 125829120 70778880 1073741824\r\n";
    Matrix matrix{};
    expect(parse(origin,matrix)&&pure180(matrix,1920,1080),"ffprobe origin matrix");
    const auto valid=matrix;
    expect(parse(translated,matrix)&&pure180(matrix,1920,1080),"corner translated matrix");
    expect(!pure180(matrix,1080,1920),"wrong translation dimensions");
    expect(!pure180(matrix,0,1080),"invalid dimensions");
    for(std::size_t i=0;i<valid.size();++i){
        auto altered=valid;
        ++altered[i];
        expect(!pure180(altered,1920,1080),"reject perturbed coefficient");
    }
    auto altered=valid;altered[4]=65536;
    expect(!pure180(altered,1920,1080),"reflection");
    altered=valid;altered[6]=125829120;
    expect(!pure180(altered,1920,1080),"partial translation");
    altered=valid;altered[0]=-32768;altered[4]=-32768;
    expect(!pure180(altered,1920,1080),"scaled rotation");
    altered=valid;altered[0]=0;altered[1]=65536;altered[3]=-65536;altered[4]=0;
    expect(!pure180(altered,1920,1080),"90 degree rotation");
    expect(!parse("",matrix),"missing");
    expect(!parse(origin+"extra",matrix),"extra tokens");
    expect(!parse(origin+std::string(512,' '),matrix),"bounded text");
    expect(!parse(origin.substr(0,origin.size()-12),matrix),"truncated matrix");
    auto invalid=origin;invalid.replace(invalid.find("-65536"),6,"-2147483649");
    expect(!parse(invalid,matrix),"int32 overflow");
    invalid=origin;invalid.replace(invalid.find("00000001:"),9,"00000002:");
    expect(!parse(invalid,matrix),"wrong row label");
    invalid=origin;invalid.replace(invalid.find("-65536"),6,"-65536.0");
    expect(!parse(invalid,matrix),"non-integer");
    invalid=origin;invalid.replace(invalid.find("-65536"),6,"-65536x");
    expect(!parse(invalid,matrix),"invalid token suffix");
    expect(parse(origin,matrix)&&matrix==valid,"parse exact coefficients");
    std::cout<<"PASS "<<checks<<" proxy orientation policy checks\n";
}
