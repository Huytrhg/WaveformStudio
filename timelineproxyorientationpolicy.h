#ifndef WFS_TIMELINE_PROXY_ORIENTATION_POLICY_H
#define WFS_TIMELINE_PROXY_ORIENTATION_POLICY_H

#include <array>
#include <charconv>
#include <cstdint>
#include <string_view>
#include <system_error>

namespace WfsProxyOrientation {
using Matrix=std::array<std::int32_t,9>;
// FFprobe's Display Matrix is three labelled rows of signed decimal
// integers. Do not accept a rotation scalar without all nine coefficients.
inline bool parse(std::string_view text,Matrix &out)
{
    if(text.empty() || text.size()>512)return false;
    Matrix parsed{};
    const auto whitespace=[](char c){return c==' ' || c=='\t' || c=='\r' || c=='\n';};
    const auto skip=[&]{while(!text.empty() && whitespace(text.front()))text.remove_prefix(1);};
    constexpr std::string_view labels[]={"00000000:","00000001:","00000002:"};
    for(std::size_t row=0;row<3;++row){
        skip();
        if(text.substr(0,labels[row].size())!=labels[row])return false;
        text.remove_prefix(labels[row].size());
        for(std::size_t col=0;col<3;++col){
            if(text.empty() || !whitespace(text.front()))return false;
            skip();
            if(text.empty())return false;
            auto &number=parsed[row*3+col];
            const auto p=std::from_chars(text.data(),text.data()+text.size(),number);
            if(p.ec!=std::errc{} || p.ptr==text.data())return false;
            text.remove_prefix(std::size_t(p.ptr-text.data()));
        }
        if(!text.empty() && !whitespace(text.front()))return false;
    }
    skip();
    if(!text.empty())return false;
    out=parsed;return true;
}
// ISO/FFmpeg matrix: a b u / c d v / x y w. a,b,c,d,x,y use
// 16.16; u,v,w use 2.30. Accept only exact unit 180 degree rotation,
// either at the origin or translated to the opposite frame corner.
// No tolerance for shear, scale, perspective, reflection or partial data.
inline bool pure180(const Matrix &m,int width,int height)
{
    if(width<2 || height<2 || m[0]!=-65536 || m[1]!=0 || m[2]!=0 ||
       m[3]!=0 || m[4]!=-65536 || m[5]!=0 || m[8]!=1073741824)return false;
    return (m[6]==0 && m[7]==0) ||
        (std::int64_t(m[6])==std::int64_t(width)*65536 &&
         std::int64_t(m[7])==std::int64_t(height)*65536);
}
} // namespace WfsProxyOrientation
#endif
