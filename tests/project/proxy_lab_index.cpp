#include "timelineproxypolicy.h"
#include "timelineproxysarpolicy.h"
#include <fstream>
#include <iostream>
#include <string>
int main(int argc,char **argv){
    if(argc!=6)return 1;
    std::ifstream log(argv[1]),csv(argv[2]),pack(argv[3],std::ios::binary|std::ios::ate);
    if(!log||!csv||!pack)return 2;
    const auto bytes=static_cast<std::int64_t>(pack.tellg());
    const auto duration=std::stoll(argv[4]);const bool sar=std::string(argv[5])=="1";
    std::size_t sources=0;
    std::vector<WfsProxy::Stamp> stamps;
    std::vector<WfsProxy::Packet> packets;
    std::vector<WfsProxy::Entry> index;
    std::string line;
    while(std::getline(log,line)){
        if(sar&&WfsProxySar::sourceLine(line)){
            if(!WfsProxySar::sourceFrame(line,sources))return 3;
            ++sources;continue;
        }
        if(line.find("Parsed_showinfo_")==std::string::npos||line.find(" n:")==std::string::npos)continue;
        WfsProxy::Stamp stamp;
        if(!WfsProxy::stamp(line,stamps.size(),stamp))return 4;
        stamps.push_back(stamp);
    }
    if(!WfsProxySar::complete(sar,sources,stamps.size()))return 5;
    while(std::getline(csv,line)){
        if(line.empty())continue;
        WfsProxy::Packet p;
        if(!WfsProxy::packet(line,p))return 6;
        packets.push_back(p);
    }
    if(!WfsProxy::buildIndex(stamps,packets,bytes,duration,index))return 7;
    std::size_t seeks=0;
    for(const auto &e:index){
        char a[2],b[2];pack.seekg(e.offset);pack.read(a,2);
        pack.seekg(e.offset+e.bytes-2);pack.read(b,2);
        if(!pack||static_cast<unsigned char>(a[0])!=0xff||static_cast<unsigned char>(a[1])!=0xd8||
           static_cast<unsigned char>(b[0])!=0xff||static_cast<unsigned char>(b[1])!=0xd9)return 8;
        const auto ms=(e.start+999)/1000;
        if(ms*1000<e.end){if(WfsProxy::at(index,ms)!=&e)return 9;++seeks;}
    }
    std::cout<<"index PASS frames="<<index.size()<<" seeks="<<seeks<<" sourceSarFrames="<<sources<<" bytes="<<bytes<<'\n';
}
