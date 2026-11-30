#ifndef WFS_TIMELINE_PROXY_POLICY_H
#define WFS_TIMELINE_PROXY_POLICY_H

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <limits>
#include <iterator>
#include <utility>
#include <system_error>
#include <string_view>
#include <vector>

namespace WfsProxy {
inline constexpr int width=640,height=360;
inline constexpr int scrubIdleMs=180,decoderIdleMs=15000;
inline constexpr std::int64_t sourceBytes=512LL*1024*1024;
inline constexpr std::int64_t diskBytes=2LL*1024*1024*1024;
inline constexpr std::int64_t maxFrameBytes=2LL*1024*1024;
inline constexpr std::size_t maxFrames=120000,maxResidentSources=16;
inline constexpr std::int64_t maxDurationUs=3600LL*1000000;
struct Stamp {std::int64_t start=0,duration=0;};
struct Packet {std::int64_t offset=0,bytes=0;};
struct Entry {std::int64_t start=0,end=0,offset=0,bytes=0;};

inline bool number(std::string_view s,std::int64_t &out) {
    while(!s.empty() && (s.front()==' ' || s.front()=='\t'))s.remove_prefix(1);
    while(!s.empty() && (s.back()==' ' || s.back()=='\r' || s.back()=='\t'))s.remove_suffix(1);
    if(s.empty())return false;
    const auto r=std::from_chars(s.data(),s.data()+s.size(),out);
    return r.ec==std::errc{} && r.ptr==s.data()+s.size();
}
inline bool field(std::string_view line,std::string_view key,std::int64_t &out) {
    const auto pos=line.find(key);
    if(pos==std::string_view::npos)return false;
    auto tail=line.substr(pos+key.size());
    const auto first=tail.find_first_not_of(" \t");
    if(first==std::string_view::npos)return false;
    tail.remove_prefix(first);
    return number(tail.substr(0,tail.find_first_of(" \t\r")),out);
}
// Parsed from the SAME FFmpeg invocation that encodes the JPEG stream,
// after settb=1/1000000. Require explicit duration, progressive square pixels,
// and sequential filter frame numbers. Missing/ambiguous PTS => no proxy.
inline bool stamp(std::string_view line,std::size_t expected,Stamp &out) {
    std::int64_t n=-1,start=-1,duration=-1;
    if(line.find("Parsed_showinfo_")==std::string_view::npos ||
       line.find(" sar:1/1 ")==std::string_view::npos ||
       line.find(" i:P ")==std::string_view::npos ||
       !field(line," n:",n) || n<0 || std::uint64_t(n)!=expected ||
       !field(line," pts:",start) || !field(line," duration:",duration) ||
       start<0 || start>=maxDurationUs || duration<=0 || duration>maxDurationUs-start)return false;
    out={start,duration};return true;
}
// ffprobe CSV packet=size,pos (field order verified on actual raw MJPEG).
inline bool packet(std::string_view line,Packet &out) {
    const auto comma=line.find(',');
    std::int64_t size=0,pos=0;
    if(comma==std::string_view::npos || !number(line.substr(0,comma),size) ||
       !number(line.substr(comma+1),pos) || size<4 || size>maxFrameBytes || pos<0)return false;
    out={pos,size};return true;
}
inline bool validIndex(const std::vector<Entry> &index,std::int64_t packBytes) {
    if(index.empty() || index.size()>maxFrames || packBytes<4 || packBytes>sourceBytes || index.front().start!=0)return false;
    std::int64_t offset=0,priorEnd=0;
    for(const auto &e:index){
        if(e.start<priorEnd || e.start<0 || e.end<=e.start || e.end>maxDurationUs ||
           e.offset!=offset || e.bytes<4 || e.bytes>maxFrameBytes || e.bytes>packBytes-offset)return false;
        priorEnd=e.end;offset+=e.bytes;
    }
    return offset==packBytes;
}
inline bool buildIndex(const std::vector<Stamp> &stamps,const std::vector<Packet> &packets,
                       std::int64_t packBytes,std::int64_t sourceDurationUs,std::vector<Entry> &out) {
    out.clear();
    if(stamps.empty() || stamps.size()!=packets.size() || stamps.size()>maxFrames ||
       sourceDurationUs<=0 || sourceDurationUs>maxDurationUs)return false;
    std::vector<Entry> next;next.reserve(stamps.size());
    for(std::size_t i=0;i<stamps.size();++i){
        const auto &s=stamps[i];const auto &p=packets[i];
        if(s.start<0 || s.start>=maxDurationUs || s.duration<=0 || s.duration>maxDurationUs-s.start ||
           (i && stamps[i-1].start>=s.start))return false;
        auto end=s.start+s.duration;
        if(i+1<stamps.size())end=std::min(end,stamps[i+1].start);
        next.push_back({s.start,end,p.offset,p.bytes});
    }
    // Reject truncated output and stream-duration mismatch. A 2ms allowance
    // accounts only for timebase rounding, not missing frames.
    const auto delta=next.back().end-sourceDurationUs;
    if(delta < -2000 || delta > 2000 || !validIndex(next,packBytes))return false;
    out=std::move(next);return true;
}
inline const Entry *at(const std::vector<Entry> &index,std::int64_t targetMs) {
    if(targetMs<0 || targetMs>std::numeric_limits<std::int64_t>::max()/1000)return nullptr;
    const auto target=targetMs*1000;
    const auto it=std::upper_bound(index.begin(),index.end(),target,
        [](std::int64_t t,const Entry &e){return t<e.start;});
    if(it==index.begin())return nullptr;
    const auto &e=*std::prev(it);return target<e.end?&e:nullptr;
}
} // namespace WfsProxy
#endif
