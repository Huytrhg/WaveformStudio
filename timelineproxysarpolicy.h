#ifndef WFS_TIMELINE_PROXY_SAR_POLICY_H
#define WFS_TIMELINE_PROXY_SAR_POLICY_H

#include <charconv>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <system_error>

namespace WfsProxySar {
enum class Metadata { Square, Unspecified, Unsupported };
inline Metadata metadata(std::string_view sar)
{
    if(sar=="1:1")return Metadata::Square;
    if(sar.empty() || sar=="N/A" || sar=="0:1")return Metadata::Unspecified;
    return Metadata::Unsupported;
}
// Use only the named pre-scale showinfo instance. The existing unnamed
// output showinfo is still responsible for exact microsecond PTS/indexing.
inline bool sourceLine(std::string_view line)
{
    return line.find("[showinfo@wfs_source @ ")!=std::string_view::npos &&
           line.find(" n:")!=std::string_view::npos;
}
inline bool sourceFrame(std::string_view line,std::size_t expected)
{
    if(!sourceLine(line) || line.find(" i:P ")==std::string_view::npos ||
       (line.find(" sar:0/1 ")==std::string_view::npos &&
        line.find(" sar:1/1 ")==std::string_view::npos))return false;
    auto n=line.substr(line.find(" n:")+3);
    const auto first=n.find_first_not_of(" \t");
    if(first==std::string_view::npos)return false;
    n.remove_prefix(first);
    n=n.substr(0,n.find_first_of(" \t\r"));
    std::uint64_t value=0;
    const auto r=std::from_chars(n.data(),n.data()+n.size(),value);
    return r.ec==std::errc{} && r.ptr==n.data()+n.size() && value==expected;
}
inline bool complete(bool checkSource,std::size_t sourceFrames,std::size_t outputFrames)
{
    return outputFrames>0 && (!checkSource || sourceFrames==outputFrames);
}
} // namespace WfsProxySar
#endif
