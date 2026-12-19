// Independent arithmetic model of the candidate, not a Qt binary test.
#include <immintrin.h>
#include <cstdint>
#include <cstdio>
#include <random>
static unsigned round65535(uint64_t x) {return unsigned((x+(x>>16)+32768)>>16);}
static __m256i mul(__m256i x, unsigned w) {
    auto mask=_mm256_set1_epi32(65535), a=_mm256_set1_epi32(w), h=_mm256_set1_epi32(32768);
    auto lo=_mm256_mullo_epi32(_mm256_and_si256(x,mask),a), hi=_mm256_mullo_epi32(_mm256_srli_epi32(x,16),a);
    lo=_mm256_add_epi32(_mm256_add_epi32(lo,_mm256_srli_epi32(lo,16)),h);
    hi=_mm256_add_epi32(_mm256_add_epi32(hi,_mm256_srli_epi32(hi,16)),h);
    return _mm256_or_si256(_mm256_srli_epi32(lo,16),_mm256_andnot_si256(mask,hi));
}
int main() {
    std::mt19937 rng(0x574653);
    uint64_t total=0, oldDiff=0, newDiff=0;
    alignas(32) uint16_t x[16],y[16],z[16];
    for(unsigned a=0;a<=255;++a) {
        unsigned ca=a*257,cb=65535-ca;
        for(int i=0;i<4096;++i) {
            for(int k=0;k<16;++k) {x[k]=uint16_t(rng());y[k]=uint16_t(rng());}
            if(i==0) for(int k=0;k<16;++k) {x[k]=(k&1)?65535:0;y[k]=(k&2)?65535:0;}
            auto s=_mm256_load_si256((const __m256i*)x),d=_mm256_load_si256((const __m256i*)y);
            _mm256_store_si256((__m256i*)z,_mm256_add_epi16(mul(s,ca),mul(d,cb)));
            for(int k=0;k<16;++k) {
                unsigned expected=round65535(uint64_t(x[k])*ca)+round65535(uint64_t(y[k])*cb);
                unsigned old=round65535(uint64_t(x[k])*ca+uint64_t(y[k])*cb);
                ++total; oldDiff+=old!=expected; newDiff+=z[k]!=expected;
            }
        }
    }
    std::printf("WFS-B6 channels=%llu combined-vs-split=%llu patched-avx2-vs-split=%llu\n",
        (unsigned long long)total,(unsigned long long)oldDiff,(unsigned long long)newDiff);
    return (total!=16777216 || !oldDiff || newDiff)?1:0;
}
