#include "layers.hpp"
#include <cstring>
#include <bit>
namespace cpv::layers {
Blend blend(Str s) {
    constexpr Str names[]{"norm", "mul ", "scrn", "over", "dark", "lite", "div ", "idiv", "hLit", "sLit",
                          "diff", "smud", "hue ", "sat ", "colr", "lum ", "lddg", "fsub", "fdiv"};
    constexpr Str xml[]{"src-over",   "multiply",    "screen",     "overlay",    "darken",
                        "lighten",    "color-dodge", "color-burn", "hard-light", "soft-light",
                        "difference", "exclusion",   "hue",        "saturation", "color",
                        "luminosity", "plus",        "minus",      "divide"};
    if (s.starts_with("svg:"))
        s.remove_prefix(4);
    if (s == "dkCl" || s == "darker_color") return Blend::darkerColor;
    if (s == "lgCl" || s == "lighter_color") return Blend::lighterColor;
    if (s == "grain_extract" || s == "grain-extract") return Blend::grainExtract;
    if (s == "grain_merge" || s == "grain-merge") return Blend::grainMerge;
    if (s == "negation") return Blend::negation;
    if (s == "reflect") return Blend::reflect;
    if (s == "glow") return Blend::glow;
    if (s == "subtract") return Blend::subtract;
    if (s == "xor") return Blend::bitxor_;
    if (s == "lbrn" || s == "linear-burn" || s == "linear_burn") return Blend::linearBurn;
    if (s == "lLit" || s == "linear-light" || s == "linear_light") return Blend::linearLight;
    if (s == "pLit" || s == "pin-light" || s == "pin_light") return Blend::pinLight;
    if (s == "vLit" || s == "vivid-light" || s == "vivid_light") return Blend::vividLight;
    if (s == "hMix" || s == "hard-mix" || s == "hard_mix") return Blend::hardMix;
    if (s == "linear_dodge" || s == "addition") return Blend::add;
    if (s == "color_dodge" || s == "dodge") return Blend::dodge;
    if (s == "color_burn" || s == "burn") return Blend::burn;
    if (s == "hard_light") return Blend::hard;
    if (s == "soft_light_svg") return Blend::soft;
    if (s == "pass" || s == "normal")
        return Blend::normal;
    for (unsigned i = 0; i < std::size(names); ++i)
        if (names[i] == s || xml[i] == s)
            return Blend(i);
    fail("Unsupported layer blend");
}
static int channel(int a, int b, Blend m) {
    switch (m) {
    case Blend::multiply:
        return mul(a, b);
    case Blend::screen:
        return a + b - int(mul(a, b));
    case Blend::overlay:
        std::swap(a, b);
        [[fallthrough]];
    case Blend::hard:
        return b < 128 ? int(mul(2 * b, a)) : 255 - int(mul(2 * (255 - b), 255 - a));
    case Blend::darken:
        return std::min(a, b);
    case Blend::lighten:
        return std::max(a, b);
    case Blend::dodge:
        return !a ? 0 : b == 255 ? 255 : std::min(255, 255 * a / (255 - b));
    case Blend::burn:
        return a == 255 ? 255 : !b ? 0 : 255 - std::min(255, (255 - a) * 255 / b);
    case Blend::grainExtract:
        return std::clamp(a-b+128,0,255);
    case Blend::grainMerge:
        return std::clamp(a+b-128,0,255);
    case Blend::linearBurn:
        return std::max(0,a+b-255);
    case Blend::linearLight:
        return std::clamp(a+2*b-255,0,255);
    case Blend::pinLight:
        return b<128?std::min(a,2*b):std::max(a,2*b-255);
    case Blend::vividLight:
        return b<128?channel(a,2*b,Blend::burn):channel(a,2*b-255,Blend::dodge);
    case Blend::hardMix:
        return channel(a,b,Blend::vividLight)>=128?255:0;
    case Blend::soft: {
        double x = a / 255., z = b / 255.;
        double f = x < .25 ? ((16 * x - 12) * x + 4) * x : std::sqrt(x);
        return int(255 * (z < .5 ? x - (1 - 2 * z) * x * (1 - x) : x + (2 * z - 1) * (f - x)) + .5);
    }
    case Blend::difference:
        return std::abs(a - b);
    case Blend::exclusion:
        return a + b - int(mul(a * 2, b));
    case Blend::add:
        return std::min(255, a + b);
    case Blend::subtract:
        return std::max(0, a - b);
    case Blend::divide:
        return b ? std::min(255, 255 * a / b) : 255;
    case Blend::glow:
        std::swap(a, b);
        [[fallthrough]];
    case Blend::reflect:
        return b == 255 ? 255 : std::min(255, a * a / (255 - b));
    case Blend::negation:
        return 255 - std::abs(255 - a - b);
    case Blend::bitxor_:
        return a ^ b;
    default:
        return b;
    }
}
// Nonseparable modes use the luminosity and saturation of straight RGB.
static void hue_mix(const Byte *d, const Byte *s, Blend m, int *out) {
    auto lum = [](const auto *v) { return .3 * v[2] + .59 * v[1] + .11 * v[0]; };
    auto sat = [](const auto *v) { return std::max({v[0], v[1], v[2]}) - std::min({v[0], v[1], v[2]}); };
    auto base = m == Blend::luminosity || m == Blend::saturation ? d : s;
    double v[]{double(base[0]), double(base[1]), double(base[2])};
    if (m == Blend::hue || m == Blend::saturation) {
        auto low = std::min({v[0], v[1], v[2]}), range = sat(v);
        for (auto &x : v)
            x = range ? (x - low) * sat(m == Blend::hue ? d : s) / range : 0.;
    }
    double l = lum(m == Blend::luminosity ? s : d), delta = l - lum(v);
    double low = std::min({v[0], v[1], v[2]}) + delta, high = std::max({v[0], v[1], v[2]}) + delta;
    for (unsigned k = 0; k < 3; ++k) {
        double x = v[k] + delta;
        if (low < 0)
            x = l + (x - l) * l / (l - low);
        if (high > 255)
            x = l + (x - l) * (255 - l) / (high - l);
        out[k] = int(std::clamp(x, 0., 255.) + .5);
    }
}
void pixel(Byte *d, const Byte *s, unsigned opacity, Blend mode) {
    unsigned a = mul(s[3], opacity), b = d[3];
    if (!a)
        return;
    if (!b || (a == 255 && mode == Blend::normal)) {
        std::memcpy(d, s, 3);
        d[3] = Byte(a);
        return;
    }
    unsigned back = b * (255 - a), den = back + a * 255;
    int rgb[3];
    bool grouped = mode >= Blend::hue && mode <= Blend::luminosity;
    if (grouped)
        hue_mix(d, s, mode, rgb);
    if(mode==Blend::darkerColor || mode==Blend::lighterColor){
        const int delta=(s[0]+s[1]+s[2])-(d[0]+d[1]+d[2]);
        const bool replace=mode==Blend::darkerColor?delta<0:delta>0;
        std::copy_n(replace?s:d,3,rgb);
        grouped=true;
    }
    for (unsigned k = 0; k < 3; ++k) {
        unsigned value = mode == Blend::normal
                             ? s[k] * 255u
                             : s[k] * (255 - b) + b * (grouped ? rgb[k] : channel(d[k], s[k], mode));
        d[k] = Byte((d[k] * back + value * a + den / 2) / den);
    }
    d[3] = Byte((den + 127) / 255);
}
void Canvas::read(Size pos,double *out) const {
    for(unsigned k=0;k<4;++k)
        out[k]=image.pixels[pos+k]+(fraction.empty()?0.:fraction[pos+k]/256.);
}
void Canvas::reset_pixel(Byte* dst) {
    if(!fraction.empty())std::fill_n(fraction.data()+(dst-image.pixels.data()),4,0);
}
void Canvas::merge(Byte* dst,const Canvas& layer,Size pos,unsigned opacity,Blend mode) {
    double color[4];
    layer.read(pos,color);
    paint(dst,layer.image.pixels.data()+pos,opacity,mode,layer.fraction.empty()?nullptr:color);
}
void Canvas::paint(Byte *dst,const Byte *src,unsigned opacity,Blend mode,const double* source) {
    if(!opacity||!(source?source[3]:src[3]))return;
    if(mode==Blend::erase){
        auto a=mul(src[3],opacity);
        dst[3]=Byte(mul(dst[3],255-a));
        if(!dst[3])std::fill_n(dst,3,Byte{});
        reset_pixel(dst);
        return;
    }
    if(!source && opacity==255 && mode==Blend::normal && src[3]==255){
        std::copy_n(src,4,dst);
        reset_pixel(dst);
        return;
    }
    if(mode!=Blend::normal && mode!=Blend::multiply && mode!=Blend::screen &&
       mode!=Blend::overlay && mode!=Blend::darken && mode!=Blend::lighten &&
       mode!=Blend::difference && mode!=Blend::add && mode!=Blend::subtract){
        pixel(dst,src,opacity,mode);
        reset_pixel(dst);
        return;
    }
    if(!source && fraction.empty() && !dst[3] && opacity==255){
        std::copy_n(src,4,dst);
        return;
    }
    const auto pos=Size(dst-image.pixels.data());
    double d[4];
    read(pos,d);
    if(fraction.empty())fraction.resize(image.pixels.size());
    auto store=[&](unsigned k,double value){
        int fixed=int(std::clamp(value,0.,255.)*256.+.5);
        dst[k]=Byte((fixed+128)>>8);
        fraction[pos+k]=std::int8_t(fixed-int(dst[k])*256);
    };
    const double a=(source?source[3]:src[3])*opacity/(255.*255.);
    const double b=d[3]/255.,back=b*(1-a),den=a+back;
    for(unsigned k=0;k<3;++k){
        const double s=source?source[k]:src[k],v=d[k];
        double mix=s;
        switch(mode){
        case Blend::multiply: mix=v*s/255.;break;
        case Blend::screen: mix=v+s-v*s/255.;break;
        case Blend::overlay: mix=v<127.5?2*v*s/255.:255.-2*(255.-v)*(255.-s)/255.;break;
        case Blend::darken: mix=std::min(v,s);break;
        case Blend::lighten: mix=std::max(v,s);break;
        case Blend::difference: mix=std::abs(v-s);break;
        case Blend::add: mix=std::min(255.,v+s);break;
        case Blend::subtract: mix=std::max(0.,v-s);break;
        default: break;
        }
        store(k,(v*back+a*(s+b*(mix-s)))/den);
    }
    store(3,den*255.);
}
void Canvas::place(const Image &src, int left, int top, unsigned opacity, Blend mode) {
    require(src.pixels.size() == Size(src.width) * src.height * 4 && opacity <= 255);
    if (!opacity)
        return;
    if (mode == Blend::normal && opacity == 255 && !left && !top && src.width == width &&
        src.height == height && width == image.width && height == image.height && !has_transparency(src)) {
        image.pixels = src.pixels;
        fraction.clear();
        return;
    }
    visit(left, top, src.width, src.height, [&](Byte *d, unsigned i, unsigned j) {
        paint(d, &src.pixels[4 * (Size(j) * src.width + i)], opacity, mode);
    });
}
#include "xwd.inc"
#include "xcf_bzip.inc"
bool signature(B b) noexcept {
    if (b.size() < 8)
        return false;
    return window_dump(b)||(match(b,"BZh") && b[3]>='1' && b[3]<='9' && match(b.subspan(4),"1AY&"))||match(b,"PXM2")||match(b,"PXMDMETA")||match(b,Str("mdipack\0",8)) || match(b,"SAI-CANVAS-TYPE0") || match(b,"CPT9FILE") || (b.size()>=12 && match(b,"RIFF") && match(b.subspan(8),"CDR")) ||
           (match(b, Str("\0\xffKA", 4)) && b.size() >= 16 && match(b.subspan(8), "nsrP#Inf")) ||
           match(b, "gimp xcf ") || match(b, "PDN3") || match(b, "CSFCHUNK") ||
           match(b, "Paint Shop Pro Image File") ||
           (b.size() >= 128 && b[4] == 224 && b[5] == 165 && le(b, 0) == b.size());
}
Scene parse(B b) {
    if(window_dump(b))return xwd(b);
    if(match(b,"BZh")){
        auto data=std::make_shared<Bytes>(bzip_xcf(b));
        auto result=xcf(*data);
        result.draw=[data,render=std::move(result.draw)](unsigned i,unsigned edge){return render(i,edge);};
        return result;
    }
    if(match(b,"PXM2")){
        require(word(b,4)==200 && dword(b,6)==4096 && dword(b,10)>0);
        auto tiff=b.subspan(14);
        auto pages=tiff_pages(TiffInput(tiff),true);
        require(!pages.empty());
        auto level=pages.front().full;
        if(level.orientation>=5)std::swap(level.width,level.height);
        Scene s{{"PXM",level.width,level.height}};
        s.preview=true;
        s.draw=[tiff](unsigned,unsigned){return decode_tiff(tiff);};
        return s;
    }
    if(match(b,"PXMDMETA"))return archive(b);
    if(match(b,Str("mdipack\0",8)))return medibang(b);
    if (match(b, "gimp xcf "))
        return xcf(b);
    if (match(b, "PK\3\4"))
        return archive(b);
    if (b[4] == 224 && b[5] == 165)
        return sprite(b);
    return paint(b);
}
} // namespace cpv::layers
