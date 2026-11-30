#include "../../timelineproxypolicy.h"
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>
#include <random>

using namespace WfsProxy;
static std::size_t checks=0;
static void expect(bool ok,const char *message){
    ++checks;if(!ok){std::cerr<<"FAIL "<<message<<'\n';std::exit(1);}
}
int main(int argc,char **argv){
    Stamp s;Packet p;
    const std::string line="[Parsed_showinfo_3 @ 0x123] n:   0 pts: 0 pts_time:0 duration: 33367 duration_time:0.033367 fmt:yuvj420p sar:1/1 s:640x360 i:P iskey:1";
    expect(stamp(line,0,s)&&s.start==0&&s.duration==33367,"showinfo exact");
    expect(!stamp(line,1,s),"filter reset/sequence");
    expect(!stamp("[Parsed_showinfo_3] n:0 pts:0 sar:1/1 i:P ",0,s),"unknown duration");
    expect(!stamp("[Parsed_showinfo_3] n:0 pts:-1 duration:1 sar:1/1 i:P ",0,s),"negative PTS");
    expect(!stamp("[Parsed_showinfo_3] n:0 pts:0 duration:1 sar:1/1 i:T ",0,s),"interlaced");
    expect(!stamp("[Parsed_showinfo_3] n:0 pts:0 duration:1 sar:2/1 i:P ",0,s),"non-square");
    expect(packet("14161,0\r",p)&&p.bytes==14161&&p.offset==0,"packet CSV");
    expect(!packet("0,0",p)&&!packet("12,-1",p)&&!packet("12,1,2",p),"bad packets");
    expect(!packet("99999999999999999999999999,0",p),"overflow packet");
    std::vector<Entry> index;
    const std::vector<Stamp> stamps={{0,33333},{33333,33334},{70000,20000}};
    const std::vector<Packet> packets={{0,10},{10,20},{30,30}};
    expect(buildIndex(stamps,packets,60,90000,index),"VFR with actual gap");
    expect(at(index,0)&&at(index,33)->offset==0,"first exact interval");
    expect(at(index,34)->offset==10&&at(index,66)->offset==10,"second interval");
    expect(!at(index,67)&&!at(index,69),"do not invent frames for gap");
    expect(at(index,70)->offset==30&&!at(index,90),"third interval and end");
    expect(!at(index,-1)&&!at(index,std::numeric_limits<std::int64_t>::max()),"target bounds");
    expect(!buildIndex(stamps,packets,59,90000,index)&&index.empty(),"truncated pack");
    expect(!buildIndex(stamps,packets,60,130000,index),"truncated encode");
    expect(!buildIndex(stamps,{{0,10},{11,20},{31,30}},61,90000,index),"packet discontinuity");
    expect(!buildIndex({{0,10},{0,10}},{{0,10},{10,10}},20,10,index),"duplicate pts");
    expect(!buildIndex({{1000,1000}},{{0,10}},10,2000,index),"nonzero first PTS");
    expect(buildIndex({{0,33334},{33333,33334}},{{0,10},{10,10}},20,66667,index),"rounding overlap clipped");
    expect(index[0].end==33333,"half-open rounding");
    expect(!validIndex({{0,33333,0,10},{32000,60000,10,10}},20),"overlap in saved index");
    std::mt19937 rng(20261130u);
    for(int trial=0;trial<500;++trial){
        std::vector<Stamp> ss;std::vector<Packet> pp;std::int64_t t=0,b=0;
        for(int i=0;i<100;++i){
            const auto d=std::int64_t(10000+rng()%80000),n=std::int64_t(4+rng()%5000);
            ss.push_back({t,d});pp.push_back({b,n});t+=d+(i<99?rng()%3000:0);b+=n;
        }
        expect(buildIndex(ss,pp,b,t,index),"random index build");
        for(int i=0;i<1000;++i){
            const auto target=std::int64_t(rng()%(t/1000+2));const Entry *hit=at(index,target);
            const Entry *reference=nullptr;for(const auto &e:index)if(e.start<=target*1000&&target*1000<e.end)reference=&e;
            expect(hit==reference,"binary lookup vs linear");
        }
    }
    if(argc==5){
        std::ifstream log(argv[1]),csv(argv[2]),raw(argv[3],std::ios::binary|std::ios::ate);
        expect(log.good()&&csv.good()&&raw.good(),"real fixture files");
        std::vector<Stamp> ss;std::vector<Packet> pp;std::string l;
        while(std::getline(log,l))if(l.find("Parsed_showinfo_")!=std::string::npos&&l.find(" n:")!=std::string::npos){expect(stamp(l,ss.size(),s),"real showinfo");ss.push_back(s);}
        while(std::getline(csv,l))if(!l.empty()){expect(packet(l,p),"real packet");pp.push_back(p);}
        const auto size=std::int64_t(raw.tellg());
        expect(buildIndex(ss,pp,size,std::stoll(argv[4]),index),"real index");
        for(const auto &e:index){unsigned char a[2],z[2];raw.seekg(e.offset);raw.read(reinterpret_cast<char*>(a),2);raw.seekg(e.offset+e.bytes-2);raw.read(reinterpret_cast<char*>(z),2);expect(raw.good()&&a[0]==0xff&&a[1]==0xd8&&z[0]==0xff&&z[1]==0xd9,"real JPEG packet");}
        std::cout<<"fixture frames="<<index.size()<<" bytes="<<size<<'\n';
    }
    std::cout<<"PASS "<<checks<<" proxy index checks\n";
}
