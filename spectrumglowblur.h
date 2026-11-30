#ifndef SPECTRUMGLOWBLUR_H
#define SPECTRUMGLOWBLUR_H

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

namespace WfsGlowBlur {
// For n <= 65, a channel sum is <= 255*n. A 24-bit ceiling reciprocal
// has error < 16575/2^24 < 1/65, so it gives exactly floor(sum/n).
// The product is <= 255*2^24 + 16575, which fits in uint32_t.
inline constexpr auto multipliers = [] {
    std::array<std::uint32_t, 66> values{};
    for (unsigned n = 1; n < values.size(); ++n)
        values[n] = ((1u << 24) + n - 1) / n;
    return values;
}();
inline unsigned quotient(int sum, std::uint32_t multiplier) {
    return (std::uint32_t(sum) * multiplier) >> 24;
}
inline double strength(int opacity, int glow, int intensity) {
    return std::clamp(opacity, 0, 100) / 100.0 *
           std::clamp(glow, 0, 100) / 100.0 *
           std::clamp(intensity, 0, 100) / 100.0;
}
struct Sum {
    int a = 0, r = 0, g = 0, b = 0;
    void add(std::uint32_t p) {
        a += int(p >> 24); r += int((p >> 16) & 255);
        g += int((p >> 8) & 255); b += int(p & 255);
    }
    void subtract(std::uint32_t p) {
        a -= int(p >> 24); r -= int((p >> 16) & 255);
        g -= int((p >> 8) & 255); b -= int(p & 255);
    }
    std::uint32_t average(int n) const {
        const std::uint32_t m = multipliers[std::size_t(n)];
        return (quotient(a, m) << 24) | (quotient(r, m) << 16) |
               (quotient(g, m) << 8) | quotient(b, m);
    }
};

// Same two integer-rounded box passes as the old renderer: at image edges
// divide only by the number of in-bounds samples. Pixel words are ARGB32,
// including premultiplied channels. Strides are in pixels, not bytes.
// The image and scratch must not overlap; scratch and columns are reusable.
// O(width * height) work, with a row-major vertical pass for locality.
template<class Pixel>
inline void blur(Pixel *image, std::ptrdiff_t imageStride,
                 Pixel *scratch, std::ptrdiff_t scratchStride,
                 int width, int height, int radius, std::vector<Sum> &columns)
{
    static_assert(std::numeric_limits<Pixel>::is_integer &&
                  std::numeric_limits<Pixel>::digits == 32,
                  "ARGB32 pixels must be unsigned 32-bit words");
    if (!image || !scratch || width <= 0 || height <= 0 || radius <= 0 ||
        imageStride < width || scratchStride < width) return;
    radius = std::min(radius, 32);
    for (int y = 0; y < height; ++y) {
        const Pixel *src = image + std::ptrdiff_t(y) * imageStride;
        Pixel *dst = scratch + std::ptrdiff_t(y) * scratchStride;
        Sum sum;
        int n = std::min(width, radius + 1);
        for (int x = 0; x < n; ++x) sum.add(src[x]);
        for (int x = 0; x < width; ++x) {
            dst[x] = Pixel(sum.average(n));
            if (x >= radius) { sum.subtract(src[x - radius]); --n; }
            if (x < width - radius - 1) { sum.add(src[x + radius + 1]); ++n; }
        }
    }
    columns.assign(std::size_t(width), Sum{});
    int n = std::min(height, radius + 1);
    for (int y = 0; y < n; ++y) {
        const Pixel *row = scratch + std::ptrdiff_t(y) * scratchStride;
        for (int x = 0; x < width; ++x) columns[x].add(row[x]);
    }
    for (int y = 0; y < height; ++y) {
        Pixel *dst = image + std::ptrdiff_t(y) * imageStride;
        const Pixel *leaving = y >= radius
            ? scratch + std::ptrdiff_t(y - radius) * scratchStride : nullptr;
        const Pixel *entering = y < height - radius - 1
            ? scratch + std::ptrdiff_t(y + radius + 1) * scratchStride : nullptr;
        // Split the interior from the edges once per row, not per channel.
        if (leaving && entering) {
            for (int x = 0; x < width; ++x) {
                Sum &sum = columns[x];
                dst[x] = Pixel(sum.average(n));
                sum.subtract(leaving[x]); sum.add(entering[x]);
            }
        } else {
            for (int x = 0; x < width; ++x) {
                Sum &sum = columns[x];
                dst[x] = Pixel(sum.average(n));
                if (leaving) sum.subtract(leaving[x]);
                if (entering) sum.add(entering[x]);
            }
        }
        if (leaving) --n;
        if (entering) ++n;
    }
}
} // namespace WfsGlowBlur
#endif // SPECTRUMGLOWBLUR_H
