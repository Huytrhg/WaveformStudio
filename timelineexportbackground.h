#ifndef WFS_TIMELINE_EXPORT_BACKGROUND_H
#define WFS_TIMELINE_EXPORT_BACKGROUND_H
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace WfsExportBackground {
// FFmpeg already returns aspect-fitted RGBA. Only exact, integer-centered
// 1:1 placements with one dimension matching the canvas qualify. The caller
// must also prove opaque input, identity transform and no geometry effects.
struct Layout {
    int cw=0,ch=0,sw=0,sh=0,left=0,top=0;
    bool valid()const{return cw>0;}
};
inline Layout centered(int cw,int ch,int sw,int sh){
    constexpr int limit=16384;
    if(cw<2||ch<2||cw>limit||ch>limit||sw<2||sh<2||sw>cw||sh>ch||
       (sw==cw&&sh==ch)||(sw!=cw&&sh!=ch)||(cw-sw)%2||(ch-sh)%2)return {};
    return {cw,ch,sw,sh,(cw-sw)/2,(ch-sh)/2};
}
struct Writes {
    std::uint64_t videoBytes=0,blackBytes=0,copyCalls=0;
};
inline void opaqueBlack(unsigned char *dst,std::size_t pixels){
    // RGBA8888 byte order is independent of host endianness. Constant-size
    // memcpy avoids unaligned or type-punned 32-bit writes.
    constexpr unsigned char black[4]={0,0,0,255};
    for(std::size_t i=0;i<pixels;++i)std::memcpy(dst+4*i,black,4);
}
// Disjoint source/destination storage is a caller invariant. Validate all
// dimensions and strides before touching output. Preserve row padding.
inline bool write(const Layout &layout,const unsigned char *src,std::size_t srcBytes,
                  std::size_t srcStride,unsigned char *dst,std::size_t dstBytes,
                  std::size_t dstStride,Writes &writes){
    writes={};
    const auto p=centered(layout.cw,layout.ch,layout.sw,layout.sh);
    if(!p.valid()||p.left!=layout.left||p.top!=layout.top||!src||!dst)return false;
    const auto row=std::size_t(p.sw)*4,canvasRow=std::size_t(p.cw)*4;
    if(srcStride<row||dstStride<canvasRow||
       srcStride>srcBytes/std::size_t(p.sh)||dstStride>dstBytes/std::size_t(p.ch))return false;
    const auto blackRows=[&](int first,int count){
        if(count<=0)return;
        auto *start=dst+std::size_t(first)*dstStride;
        if(dstStride==canvasRow)opaqueBlack(start,std::size_t(count)*p.cw);
        else for(int y=0;y<count;++y)opaqueBlack(start+std::size_t(y)*dstStride,p.cw);
    };
    blackRows(0,p.top);
    if(!p.left&&srcStride==row&&dstStride==canvasRow){
        std::memcpy(dst+std::size_t(p.top)*dstStride,src,row*std::size_t(p.sh));
        writes.copyCalls=1;
    }else{
        for(int y=0;y<p.sh;++y){
            auto *out=dst+std::size_t(p.top+y)*dstStride;
            if(p.left)opaqueBlack(out,p.left);
            std::memcpy(out+std::size_t(p.left)*4,src+std::size_t(y)*srcStride,row);
            if(p.left)opaqueBlack(out+std::size_t(p.left+p.sw)*4,p.left);
        }
        writes.copyCalls=std::uint64_t(p.sh);
    }
    blackRows(p.top+p.sh,p.ch-p.top-p.sh);
    writes.videoBytes=std::uint64_t(p.sw)*p.sh*4;
    writes.blackBytes=std::uint64_t(p.cw)*p.ch*4-writes.videoBytes;
    return true;
}
} // namespace WfsExportBackground
#endif
