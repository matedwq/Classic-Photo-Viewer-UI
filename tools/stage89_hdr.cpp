// Independent direct evaluation of the SDR mapping for HDR input grids.
// Compile in the development tree against cpv_codec, with the same C++23 flags.
#include "hevc_color.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <vector>

namespace {
using Real = long double;
using Colour = std::array<Real, 3>;

Real inverse(Real input, bool pq) {
    if (pq) {
        const Real p = std::pow(input, 1.L / 78.84375L);
        const Real fraction = std::max(0.L, p - .8359375L) / (18.8515625L - 18.6875L * p);
        return std::pow(fraction, 1.L / .1593017578125L) * 10000 / 203;
    }
    constexpr Real a = .17883277L;
    constexpr Real b = 1 - 4*a;
    const Real c = .5L - a*std::log(4*a);
    return input <= .5L ? input*input/3 : (std::exp((input-c)/a)+b)/12;
}

std::array<int, 3> reference(Colour rgb, bool pq, bool bt2020) {
    for (Real& signal : rgb) signal = inverse(signal, pq);
    const auto [r,g,b] = rgb;
    // D65 display primaries, with higher precision than the decoder coefficients.
    if (bt2020) {
        rgb = {1.6604910021L*r-.5876411388L*g-.0728498633L*b,
              -.1245504745L*r+1.1328998971L*g-.0083494226L*b,
              -.0181507634L*r-.1005788980L*g+1.1187296614L*b};
    } else {
        rgb = {1.2249401763L*r-.2249401763L*g,
              -.0420569547L*r+1.0420569547L*g,
              -.0196375546L*r-.0786360456L*g+1.0982736002L*b};
    }
    const Real y = std::clamp(rgb[0]*.2126L + rgb[1]*.7152L + rgb[2]*.0722L, 0.L, 1.L);
    Real scale = pq ? 1 : std::pow(y, .2L)*1000/203;
    const Real peak = *std::max_element(rgb.begin(), rgb.end())*scale;
    if (peak > .75L) scale *= (1 - 1/(16*peak - 8))/peak;
    std::array<int,3> codes{};
    for (int i=0; i<3; ++i) {
        Real x = std::clamp(rgb[i]*scale, 0.L, 1.L);
        codes[i] = int(std::round(255*(x <= .0031308L ? x*12.92L : 1.055L*std::pow(x,5.L/12)-.055L)));
    }
    return codes;
}
}

int main() {
    constexpr unsigned n=33;
    std::puts("depth,primaries,transfer,pixels,different_channels,max_delta,total_absolute_error");
    bool good = true;
    for (unsigned depth : {10u,12u}) {
        cpv::HevcVisiblePicture p{};
        p.bit_depth=depth;
        p.chroma=3;
        const unsigned max=(1u<<depth)-1;
        for (auto& plane : p.planes) {
            plane.width=n*n;
            plane.height=n;
            plane.samples.reserve(n*n*n);
        }
        for (unsigned i=0; i<n*n*n; ++i) {
            const unsigned indices[3]{(i/n)%n,i%n,i/(n*n)};
            for (int j=0; j<3; ++j)
                p.planes[j].samples.push_back(static_cast<unsigned short>((indices[j]*max+n/2)/(n-1)));
        }
        for (unsigned primaries : {9u,12u}) for (unsigned transfer : {16u,18u}) {
            const auto im=cpv::hevc_to_bgra(p, {0,0,primaries,transfer,true,true});
            if (im.pixels.size()!=4*n*n*n) return 2;
            int different=0, peak=0, total=0;
            for (unsigned i=0; i<n*n*n; ++i) {
                if (im.pixels[4*i+3]!=255) return 3;
                auto v=[&](unsigned j){return Real(p.planes[j].samples[i])/max;};
                const auto expected=reference({v(2),v(0),v(1)},transfer==16,primaries==9);
                for (int k=0; k<3; ++k) {
                    const int error=std::abs(expected[k]-im.pixels[4*i+2-k]);
                    different+=(error>0);
                    total+=error;
                    peak=std::max(peak,error);
                }
            }
            std::printf("%u,%u,%u,%u,%d,%d,%d\n",depth,primaries,transfer,n*n*n,different,peak,total);
            good = good && peak<=1;
        }
    }
    return good ? 0 : 1;
}
