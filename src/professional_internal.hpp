#pragma once
#include "professional.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <stdexcept>
#include <utility>
namespace cpv::pro {
using B = ProfessionalBytes;
using Byte = std::uint8_t;
using Bytes = std::vector<Byte>;
using Size = std::size_t;
using Str = std::string_view;
[[noreturn]] inline void fail(const char *reason) { throw std::runtime_error(reason); }
inline void require(bool ok, const char *message = "Invalid professional image") {
    if (!ok)
        fail(message);
}
inline B part(B data, Size pos, Size len) {
    require(pos <= data.size() && len <= data.size() - pos, "Truncated professional image");
    return data.subspan(pos, len);
}
inline bool match(B b, Str text) {
    return b.size() >= text.size() &&
           std::equal(text.begin(), text.end(), b.begin(), [](char a, Byte v) { return Byte(a) == v; });
}
inline unsigned word(B b, Size p, bool little = false) {
    auto v = part(b, p, 2);
    return (unsigned(v[little]) << 8) | v[!little];
}
inline unsigned dword(B b, Size p, bool little = false) {
    auto v = part(b, p, 4);
    return (unsigned(v[little ? 3 : 0]) << 24) | (unsigned(v[little ? 2 : 1]) << 16) |
           (unsigned(v[little ? 1 : 2]) << 8) | v[little ? 0 : 3];
}
struct Reader {
    B data;
    B take(Size n) {
        auto r = part(data, 0, n);
        data = data.subspan(n);
        return r;
    }
    unsigned byte() { return take(1)[0]; }
    unsigned u16(bool le = false) { return word(take(2), 0, le); }
    unsigned u32(bool le = false) { return dword(take(4), 0, le); }
    Size u64(bool le = false) {
        auto a = u32(le), b = u32(le);
        return (Size(le ? b : a) << 32) | (le ? a : b);
    }
};
inline void geometry(unsigned w, unsigned h) {
    require(w && h && w <= 300000 && h <= 300000 && Size(w) * h <= 64u * 1024 * 1024,
            "Professional image geometry exceeds budget");
}
inline Byte unit(float v) { return !(v > 0) ? 0 : v >= 1 ? 255 : Byte(v * 255.f + 0.5f); }
Byte srgb(float v);
// Sample at pixel centers into a bounded intermediate. The shared shell
// resampler performs the final area reduction in premultiplied space.
struct Grid {
    Image image;
    unsigned width, height;
    Grid(unsigned w, unsigned h, unsigned edge) : width(w), height(h) {
        geometry(w, h);
        auto m = std::max(w, h);
        auto scaled = [&](unsigned n) {
            return !edge || m <= 2 * edge ? n : std::max(1u, unsigned((Size(n) * 2 * edge + m / 2) / m));
        };
        image.width = scaled(w);
        image.height = scaled(h);
        image.pixels.resize(Size(image.width) * image.height * 4);
    }
    static unsigned map(unsigned i, unsigned src, unsigned dst) {
        return src == dst ? i : unsigned((Size(2 * i + 1) * src) / (2 * dst));
    }
    unsigned x(unsigned i) const { return map(i, width, image.width); }
    unsigned y(unsigned i) const { return map(i, height, image.height); }
    Byte *at(unsigned i, unsigned j) { return image.pixels.data() + 4 * (Size(j) * image.width + i); }
    // For sequential and tiled codecs map stored coordinates to output.
    static std::vector<int> inverse(unsigned src, unsigned dst, bool reverse = false) {
        std::vector<int> indices(src, -1);
        for (unsigned i = 0; i < dst; ++i) {
            unsigned k = map(i, src, dst);
            indices[reverse ? src - 1 - k : k] = int(i);
        }
        return indices;
    }
};
Image photoshop(B, ProfessionalInfo &, bool, unsigned);
struct Display {
    ProfessionalView view;
    Byte *origin;
    Display(Grid &grid, ProfessionalView settings) : Display(grid.image,settings) {}
    Display(Image &image, ProfessionalView settings) : view(settings), origin(image.pixels.data()) {
        require(view.exposure >= 1.f / 256 && view.exposure <= 256);
        if (view.linear) {
            require(image.pixels.size() <= 4ull * 50 * 1024 * 1024, "Linear HDR buffer budget");
            view.linear->resize(image.pixels.size());
        }
    }
    void store(Byte *p, float r, float g, float b, float a = 1.f) const {
        r *= view.exposure;
        g *= view.exposure;
        b *= view.exposure;
        if (view.linear) {
            auto q = view.linear->data() + (p - origin);
            auto finite = [](float f) { return std::isfinite(f) ? std::clamp(f, -.5f, 125.f) : 0.f; };
            q[0] = finite(r);
            q[1] = finite(g);
            q[2] = finite(b);
            q[3] = std::isfinite(a) ? std::clamp(a, 0.f, 1.f) : 0.f;
        }
        if (view.shoulder) {
            // Continuous highlight shoulder. Scale all components equally
            // to preserve chromaticity above the knee.
            float peak = std::max({r, g, b});
            if (peak > .75f) {
                float scale = (1.f - .0625f / (peak - .5f)) / peak;
                r *= scale;
                g *= scale;
                b *= scale;
            }
        }
        p[0] = srgb(b);
        p[1] = srgb(g);
        p[2] = srgb(r);
        p[3] = unit(a);
    }
};
Image exr(B, ProfessionalInfo &, bool, unsigned, ProfessionalView = {});
Image film(B, ProfessionalInfo &, bool, unsigned, ProfessionalView = {});
} // namespace cpv::pro
