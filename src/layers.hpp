#pragma once
#include "professional_internal.hpp"
#include "scene.hpp"
#include "tiff.hpp"
#include <optional>

namespace cpv::layers {
using namespace pro;
using scene::le;
inline Str text(B b) { return {reinterpret_cast<const char *>(b.data()), b.size()}; }
inline int coord(unsigned v) {
    auto i = std::bit_cast<std::int32_t>(v);
    require(i >= -1000000 && i <= 1000000);
    return i;
}
inline unsigned mul(unsigned x, unsigned y) { return (x * y + 127) / 255; }
inline void photoshop_lab(Byte *p) {
    // Photoshop Lab uses a D50 white point. Convert through D50 XYZ to sRGB.
    float y = (p[2] * 100.f / 255 + 16) / 116;
    auto inverse = [](float f) { return f > 6.f / 29 ? f * f * f : (f - 4.f / 29) * 108.f / 841; };
    float x = .96422f * inverse(y + (int(p[1]) - 128) / 500.f),
          z = .82521f * inverse(y - (int(p[0]) - 128) / 200.f);
    y = inverse(y);
    p[2] = srgb(3.133856f * x - 1.616867f * y - .490615f * z);
    p[1] = srgb(-.978769f * x + 1.916142f * y + .033454f * z);
    p[0] = srgb(.071945f * x - .228991f * y + 1.405243f * z);
}
enum class Blend {
    normal,
    multiply,
    screen,
    overlay,
    darken,
    lighten,
    dodge,
    burn,
    hard,
    soft,
    difference,
    exclusion,
    hue,
    saturation,
    color,
    luminosity,
    add,
    subtract,
    divide,
    reflect,
    glow,
    negation,
    bitxor_,
    erase,
    split,
    colorErase,
    lchHue,
    dissolve,
    linearBurn, linearLight, pinLight, vividLight, hardMix, darkerColor, lighterColor, grainExtract, grainMerge
};
Blend blend(Str);
void pixel(Byte *dst, const Byte *src, unsigned opacity, Blend mode);
struct Canvas : Grid {
    using Grid::Grid;
    // Eight fractional bits per displayed channel. Allocate only on the
    // first fractional blend, never for a copied opaque background.
    std::vector<std::int8_t> fraction;
    void paint(Byte*, const Byte*, unsigned, Blend, const double* source=nullptr);
    void reset_pixel(Byte*);
    void merge(Byte*, const Canvas&, Size, unsigned, Blend);
    void read(Size, double*) const;
    template <class F> void visit(int left, int top, unsigned w, unsigned h, F sample) {
        auto begin = [](int x, unsigned size, unsigned n) {
            if (x <= 0)
                return 0u;
            if (unsigned(x) >= size)
                return n;
            return unsigned((Size(2) * unsigned(x) * n + size - 1) / (2 * size));
        };
        auto x0 = begin(left, width, image.width), x1 = begin(left + int(w), width, image.width);
        auto y0 = begin(top, height, image.height), y1 = begin(top + int(h), height, image.height);
        for (unsigned j = y0; j < y1; ++j) {
            unsigned v = y(j) - top;
            for (unsigned i = x0; i < x1; ++i)
                sample(at(i, j), x(i) - left, v);
        }
    }
    void place(const Image &, int left, int top, unsigned opacity = 255, Blend mode = Blend::normal);
};
// A clipping stack paints into the base colour with coverage held fixed.
// Only allocate this intermediate surface if a clipped sibling follows.
struct ClipRun {
    Canvas& output;
    std::optional<Canvas> base;
    unsigned strength{};
    Blend mode=Blend::normal;
    explicit ClipRun(Canvas& target):output(target){}
    void finish(){
        if(!base)return;
        auto& p=output.image.pixels;
        for(Size i=0;i<p.size();i+=4)if(base->image.pixels[i+3])
            output.merge(&p[i],*base,i,strength,mode);
        base.reset();
    }
    void begin(bool clipped,bool followed,unsigned opacity,Blend blendMode){
        if(clipped){require(base.has_value());return;}
        finish();
        if(!followed)return;
        require(output.image.pixels.size()<=(128u<<20));
        base.emplace(output.image.width,output.image.height,0);
        strength=opacity;
        mode=blendMode;
    }
    void paint(Byte* dst,const Byte* src,unsigned opacity,Blend blendMode,bool clipped){
        if(!base){output.paint(dst,src,opacity,blendMode);return;}
        const Size pos=Size(dst-output.image.pixels.data());
        auto* local=base->image.pixels.data()+pos;
        if(!clipped){base->paint(local,src,255,Blend::normal);return;}
        Byte alpha=local[3];
        if(!alpha)return;
        std::int8_t fine=0;
        if(!base->fraction.empty()){
            fine=base->fraction[pos+3];
            base->fraction[pos+3]=0;
        }
        local[3]=255;
        base->paint(local,src,opacity,blendMode);
        local[3]=alpha;
        if(fine)base->fraction[pos+3]=fine;
    }
};
struct Budget {
    Size remaining = 256ull << 20;
    void use(unsigned w, unsigned h) {
        geometry(w, h);
        Size n = Size(w) * h;
        require(n <= remaining, "Layer work limit");
        remaining -= n;
    }
};
bool signature(B) noexcept;
Scene parse(B);
Scene archive(B,unsigned edge=0);
struct Archive;
Scene pixelmator_pro(Archive&);
Scene pixelmator_canvas(std::shared_ptr<Archive>);
Scene clip_poster(B);
Scene medibang(B);
Scene xcf(B);
Scene sprite(B);
Scene paint(B);
Image photoshop_layers(B, unsigned, unsigned, unsigned, unsigned, bool, unsigned);
struct Quick {
    Image image;
    Str format;
    unsigned width, height;
};
Quick mdi_thumbnail(B);
Quick pdn_thumbnail(B);
std::optional<Quick> archive_thumbnail(TiffInput, unsigned);
} // namespace cpv::layers
