#include "read_number.hpp"
// Read-only display of scalar planes. All source samples stay in their native
// representation until a selected plane is mapped to the viewer's BGRA surface.
#include "scientific.hpp"
#include "lz4_block.hpp"
#include "deflate.hpp"
#include "jpeg.hpp"
#include "raw_jpeg.hpp"
#include "heif_parallel.hpp"
#include "decode_policy.hpp"
#include "pixel_ops.hpp"
#include "tiff_fax.hpp"
#include "jxr.hpp"
#include "jxl.hpp"
#include "j2k.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <cmath>
#include <cstring>
#include <limits>
#include <map>
#include <stdexcept>
#include <string>
#include <utility>

namespace cpv::science {
namespace {
using B = SceneBytes;
using V = scene::V;
using S = std::string_view;
using U = unsigned;
using Size = std::uint64_t;
constexpr double nanValue = std::numeric_limits<double>::quiet_NaN();
void check(bool ok) {
    if (!ok)
        throw std::runtime_error("Invalid or unsupported scientific image");
}
S text(B b) { return {reinterpret_cast<const char *>(b.data()), b.size()}; }
S trim(S s) {
    auto begin = s.find_first_not_of(" \r\n\t");
    if (begin == S::npos)
        return {};
    return s.substr(begin, s.find_last_not_of(" \r\n\t") - begin + 1);
}
S next(S &s, S sep = " \t") {
    s = trim(s);
    auto end = s.find_first_of(sep);
    auto v = s.substr(0, end);
    s = end == S::npos ? S{} : s.substr(end + 1);
    return v;
}
template <class T> T number(S s) {
    s = trim(s);
    if (s.starts_with('+'))
        s.remove_prefix(1);
    check(!s.empty());
    T v{};
    auto r = ::cpv::read_number(s.data(), s.data() + s.size(), v);
    check(r.ec == std::errc{} && r.ptr == s.data() + s.size() && std::isfinite(double(v)));
    return v;
}
Size mul(Size a, Size b) {
    check(!a || b <= std::numeric_limits<Size>::max() / a);
    return a * b;
}
Size bits(B b, size_t pos, U n, bool big = false) {
    check(n <= 8 && pos <= b.size() && n <= b.size() - pos);
    Size x = 0;
    for (U i = 0; i < n; ++i)
        x = (x << 8) | b[pos + (big ? i : n - 1 - i)];
    return x;
}
struct Header {
    B b;
    bool big = false;
    U u16(size_t p) const { return U(bits(b, p, 2, big)); }
    U u32(size_t p) const { return U(bits(b, p, 4, big)); }
    float real(size_t p) const { return std::bit_cast<float>(u32(p)); }
    double wide(size_t p) const { return std::bit_cast<double>(bits(b, p, 8, big)); }
};
B fetch(TiffInput input, Size offset, Size n, V &storage) {
    check(offset <= input.length && n <= input.length - offset && n <= 256u << 20);
    if (!input.read) {
        check(input.length == input.memory.size());
        return input.memory.subspan(size_t(offset), size_t(n));
    }
    storage.resize(size_t(n));
    if (n)
        input.read(input.context, offset, storage);
    return storage;
}
enum class Kind { uint, sint, floating, half };
using Pixel = std::array<uint8_t, 4>;
struct Plane {
    std::shared_ptr<std::vector<Pixel>> palette;
    int firstIndex{};
    U w{}, h{}, count = 1, bytes = 1, channels = 1, precision = 0, shift = 0;
    Size offset = 0;
    Kind kind = Kind::uint;
    bool bgr = false, big = false, flip = false, mirror = false, planar = false, invert = false, ybr = false,
         complex = false;
    bool sigmoid=false, astroPlane=false, partialYbr=false;
    double gain = 1, bias = 0, lo = nanValue, hi = nanValue, blank = nanValue;
    size_t bytesPerPlane() const { return size_t(w) * h * channels * bytes; }
    void validate() const {
        check(w && h && w <= 65536 && h <= 65536 && Size(w) * h <= (astroPlane?64u:32u) * 1024 * 1024 && count && count <= 65536);
        check((bytes == 1 || bytes == 2 || bytes == 4 || bytes == 8) && precision + shift <= bytes * 8 &&
              channels >= 1 && (channels <= 4 || (complex && channels==6)));
        check(std::isfinite(gain) && gain && std::isfinite(bias) && bytesPerPlane() <= (astroPlane&&channels==3&&bytes==4?384u:256u) << 20);
    }
    double value(const uint8_t *src) const {
        Size u = 0;
        if (bytes == 1)
            u = *src;
        else if (bytes == 2)
            u = big ? U(src[0]) * 256 + src[1] : U(src[1]) * 256 + src[0];
        else if (bytes == 4) {
            uint32_t x;
            std::memcpy(&x, src, 4);
            u = big ? std::byteswap(x) : x;
        } else {
            std::memcpy(&u, src, 8);
            if (big)
                u = std::byteswap(u);
        }
        double v;
        if (kind == Kind::floating)
            v = bytes == 4 ? double(std::bit_cast<float>(U(u))) : std::bit_cast<double>(u);
        else if (kind == Kind::half) {
            int exp = (u >> 10) & 31;
            if (exp == 31)
                return nanValue;
            v = std::ldexp(double((u & 1023) + (exp ? 1024 : 0)), (exp ? exp : 1) - 25);
            if (u & 32768)
                v = -v;
        } else {
            U n = precision ? precision : 8 * bytes;
            u >>= shift;
            if (n < 64)
                u &= (Size(1) << n) - 1;
            v = kind == Kind::sint ? double(int64_t(u << (64 - n)) >> (64 - n)) : double(u);
        }
        return v == blank ? nanValue : v * gain + bias;
    }
};
uint8_t byte(double v) { return std::isnan(v) ? 0 : uint8_t(std::clamp(v + .5, 0., 255.)); }
Image render(const Plane &p, B data, U edge) {
    p.validate();
    check(data.size() == p.bytesPerPlane());
    const size_t pixels = size_t(p.w) * p.h;
    auto sample = [&](size_t i, U c) {
        auto at = data.data() + p.bytes * (p.planar ? (pixels*c+i)*(p.complex?2u:1u) : i*p.channels+(p.complex?2*c:c));
        auto v = p.value(at);
        if (p.complex)
            v = std::hypot(v, p.value(at + p.bytes));
        return v;
    };
    double min = p.lo, max = p.hi;
    bool color = p.channels >= 3;
    // Find extrema in the integer domain before applying the linear
    // calibration. No per-sample doubles, identical window endpoints.
    if ((!std::isfinite(min) || !std::isfinite(max)) && !color && !p.complex &&
        (!p.precision || p.precision==8*p.bytes) && !p.shift && (p.kind==Kind::uint || p.kind==Kind::sint) &&
        p.bytes<=2 && std::isnan(p.blank)) {
        // Flipping the sign bit orders two's complement samples as
        // unsigned integers. Remove the bias before rescaling.
        const U sign=p.kind==Kind::sint ? 1u<<(8*p.bytes-1) : 0u;
        U low=65535, high=0;
        if (p.bytes==1) {
            for (auto sampleByte:data) {
                U x=sampleByte^sign;
                low=std::min(low,x);high=std::max(high,x);
            }
        } else {
            for (size_t i=0;i<data.size();i+=2) {
                U x=(p.big?256u*data[i]+data[i+1]:256u*data[i+1]+data[i])^sign;
                low=std::min(low,x);high=std::max(high,x);
            }
        }
        min=(int(low)-int(sign))*p.gain+p.bias;
        max=(int(high)-int(sign))*p.gain+p.bias;
        if (min>max) std::swap(min,max);
    }
    if (!std::isfinite(min) || !std::isfinite(max)) {
        min = std::numeric_limits<double>::infinity();
        max = -min;
        for (size_t i = 0; i < pixels; ++i)
            for (U c = 0; c < (color ? 3u : 1u); ++c) {
                double v = sample(i, c);
                if (std::isfinite(v)) {
                    min = std::min(min, v);
                    max = std::max(max, v);
                }
            }
    }
    check(std::isfinite(max - min) && max >= min);
    auto level = [&](double v) {
        double t = max == min ? double(max > 0) : (v - min) / (max - min);
        if(p.sigmoid)t=1./(1.+std::exp(4.*(.5-t)));
        return byte(255 * (p.invert ? 1 - t : t));
    };
    // A small lookup table eliminates rescale, window and signed conversion
    // in the per-pixel loop for typical 8/12/16-bit scans.
    V lut;
    if (!p.palette && p.channels==1 && !p.complex && p.bytes <= 2 && p.kind != Kind::half && std::isnan(p.blank) &&
        pixels >= size_t(1) << (p.bytes * 8)) {
        lut.resize(size_t(1) << (p.bytes * 8));
        // For right-aligned sensor codes the unused high bits do not
        // change the display transfer. Evaluate only distinct codes, then
        // tile the table so the pixel loop can still use the raw word.
        auto period=lut.size();
        if(!decode_policy.scalar && !p.big && p.precision && p.precision+p.shift<p.bytes*8)
            period=size_t(1)<<(p.precision+p.shift);
        for (U j = 0; j < period; ++j) {
            uint8_t raw[] = {uint8_t(j), uint8_t(j >> 8)};
            lut[j] = level(p.value(raw));
        }
        for(;period<lut.size();period*=2)std::memcpy(lut.data()+period,lut.data(),period);
    }
    const bool rgb8 = !decode_policy.scalar && color && p.channels==3 && !p.ybr && !p.complex &&
        !p.palette && p.bytes==1 && p.kind==Kind::uint && (!p.precision||p.precision==8) &&
        !p.shift && std::isnan(p.blank) && p.gain==1 && !p.bias && !p.invert && !p.sigmoid &&
        min==0 && max==255;
    // Fold the signed first entry, precision and clamping into one small
    // display palette. Only opaque entries use the RGB area integrator.
    std::array<Pixel,256> display;
    bool indexed=!decode_policy.scalar && p.palette && !p.palette->empty() && p.bytes==1 &&
        p.channels==1 && !p.complex && (p.kind==Kind::uint || p.kind==Kind::sint) &&
        std::isnan(p.blank) && p.gain==1 && !p.bias;
    if(indexed){
        for(unsigned i=0;i<display.size();++i){
            const uint8_t raw=uint8_t(i);
            auto v=std::clamp(p.value(&raw)-p.firstIndex,0.,double(p.palette->size()-1));
            display[i]=(*p.palette)[size_t(v)];
            if(display[i][3]!=255){indexed=false;break;}
        }
    }
    auto pixel = [&](size_t i) -> Pixel {
        if (!lut.empty()) {
            auto v = lut[p.bytes == 1 ? data[i] : U(data[2 * i]) + 256u * data[2 * i + 1]];
            return {v, v, v, 255};
        }
        if (rgb8) {
            auto* q=data.data()+(p.planar?i:3*i);
            const auto stride=p.planar?pixels:1;
            return {q[p.bgr?0:2*stride],q[stride],q[p.bgr?2*stride:0],255};
        }
        double first = sample(i, 0);
        if (!std::isfinite(first))
            return {};
        if (p.palette)
            return (*p.palette)[size_t(std::clamp(first - p.firstIndex, 0., double(p.palette->size()-1)))];
        if (!color) {
            auto g = level(first);
            return {g, g, g, p.channels==2&&!p.complex?level(sample(i,1)):uint8_t(255)};
        }
        double g = sample(i, 1), b = sample(i, 2);
        if (!std::isfinite(g) || !std::isfinite(b))
            return {};
        if (p.ybr) {
            auto u = g - 128, v = b - 128;
            if(p.partialYbr){
                first=(first-16)*(255./219);
                u*=255./224;v*=255./224;
            }
            return {byte(first + 1.772 * u), byte(first - .344136 * u - .714136 * v), byte(first + 1.402 * v), 255};
        }
        uint8_t alpha = 255;
        if (p.channels == 4) {
            auto a = sample(i, 3);
            if (p.kind==Kind::uint && p.bytes>1) a*=255./(std::ldexp(1.,int(p.bytes*8))-1.);
            if (p.kind==Kind::floating) a*=255.;
            alpha = std::isfinite(a) ? byte(a) : 0;
        }
        if (p.bgr)
            std::swap(first, b);
        return {level(b), level(g), level(first), alpha};
    };
    // Integrate source pixels over the exact output grid in one pass.
    // Rounding an intermediate raster can shift narrow structures by a pixel.
    const U longest = std::max(p.w, p.h);
    if (!edge || edge >= longest || edge > 1024) {
        Image im{p.w, p.h, V(pixels * 4)};
        // The extrema and transfer table are fixed before any row runs.
        // Workers have disjoint destinations even with axis reversal.
        heif_parallel_for(0,p.h,pixels>=262144?4:1,[&](size_t rowIndex){
            const U y=U(rowIndex);
            auto row = im.pixels.data() + size_t(p.flip ? p.h - y - 1 : y) * p.w * 4;
            const auto offset=size_t(y)*p.w;
            if(indexed && !p.mirror){
                for(U x=0;x<p.w;++x)std::memcpy(row+4*x,display[data[offset+x]].data(),4);
                return;
            }
            if(rgb8 && !p.mirror && !p.planar){
                pixel_ops::expand24(data.data()+3*offset,row,p.w,!p.bgr);
                return;
            }
            if(!lut.empty() && !p.mirror && !decode_policy.scalar){
                // All VOI, signed and endian transforms are already in lut.
                // Store one opaque word per sample, including the alpha byte.
                auto* src=data.data()+p.bytes*offset;
                auto write=[&](U x,U index){
                    const U v=0xff000000u|0x010101u*lut[index];
                    std::memcpy(row+4*x,&v,4);
                };
                if(p.bytes==1)for(U x=0;x<p.w;++x)write(x,src[x]);
                else for(U x=0;x<p.w;++x)write(x,src[2*x]+256u*src[2*x+1]);
                return;
            }
            for (U x = 0; x < p.w; ++x) {
                auto v = pixel(size_t(y) * p.w + x);
                std::memcpy(row + size_t(p.mirror ? p.w - x - 1 : x) * 4, v.data(), 4);
            }
        });
        return im;
    }
    U w = std::max(1u, (p.w * edge + longest / 2) / longest), h = std::max(1u, (p.h * edge + longest / 2) / longest);
    struct Range {
        U first, last, left, right;
    };
    auto span = [](U x, U n, U m) {
        U start = x * n, end = start + n, a = start / m, b = (end - 1) / m;
        return Range{a, b, (a + 1) * m - start, end - b * m};
    };
    std::vector<Range> cols(w);
    for (U x = 0; x < w; ++x)
        cols[x] = span(x, p.w, w);
    Image im{w, h, V(size_t(w) * h * 4)};
    heif_parallel_for(0,h,pixels>=524288?2:1,[&](size_t rowIndex){
        const U y=U(rowIndex);
        auto row = im.pixels.data() + size_t(p.flip ? h - y - 1 : y) * w * 4;
        auto r = span(y, p.h, h);
        for (U x = 0; x < w; ++x) {
            auto col = cols[x];
            auto dst = row + size_t(p.mirror ? w - x - 1 : x) * 4;
            if (!lut.empty()) {
                Size sum = 0;
                for (U j = r.first; j <= r.last; ++j) {
                    U wy = j == r.first ? r.left : j == r.last ? r.right : h;
                    auto at = [&](U k) {
                        size_t i = size_t(j) * p.w + k;
                        return lut[p.bytes == 1 ? data[i] : U(data[i * 2]) + 256u * data[i * 2 + 1]];
                    };
                    U inside = 0;
                    for (U k = col.first + 1; k < col.last; ++k)
                        inside += at(k);
                    U line = inside * w + at(col.first) * col.left;
                    if (col.last != col.first)
                        line += at(col.last) * col.right;
                    sum += Size(line) * wy;
                }
                dst[0] = dst[1] = dst[2] = uint8_t((sum + pixels / 2) / pixels);
                dst[3] = 255;
                continue;
            }
            if(rgb8||indexed){
                Size rgb[3]{};
                for(U j=r.first;j<=r.last;++j){
                    const auto wy=j==r.first?r.left:j==r.last?r.right:h;
                    U line[3]{};
                    for(U k=col.first;k<=col.last;++k){
                        const U wx=k==col.first?col.left:k==col.last?col.right:w;
                        const auto index=size_t(j)*p.w+k;
                        auto a=indexed?display[data[index]]:pixel(index);
                        for(unsigned c=0;c<3;++c)line[c]+=a[c]*wx;
                    }
                    for(unsigned c=0;c<3;++c)rgb[c]+=Size(line[c])*wy;
                }
                for(unsigned c=0;c<3;++c)dst[c]=uint8_t((rgb[c]+pixels/2)/pixels);
                dst[3]=255;
                continue;
            }
            Size sums[4]{};
            for (U j = r.first; j <= r.last; ++j) {
                U wy = j == r.first ? r.left : j == r.last ? r.right : h;
                for (U k = col.first; k <= col.last; ++k) {
                    U wx = k == col.first ? col.left : k == col.last ? col.right : w;
                    auto a = pixel(size_t(j) * p.w + k);
                    Size weight = Size(wx) * wy * a[3];
                    sums[3] += weight;
                    for (U c = 0; c < 3; ++c)
                        sums[c] += weight * a[c];
                }
            }
            // finish_thumbnail consumes straight alpha. Choose the byte
            // that maps back to the exact rounded premultiplied result.
            U alpha = U((sums[3] + pixels / 2) / pixels);
            dst[3] = uint8_t(alpha);
            for (U c = 0; c < 3 && alpha; ++c) {
                Size den = pixels * 255;
                U premul = U((sums[c] + den / 2) / den);
                dst[c] = uint8_t((premul * 255 + alpha / 2) / alpha);
            }
        }
    });
    return im;
}
Scene volume(S format, TiffInput input, std::vector<Plane> planes, std::shared_ptr<V> storage = {}) {
    check(!planes.empty());
    auto &p = planes.front();
    Scene s{{format, p.w, p.h}};
    s.pages = 0;
    for (auto &q : planes) {
        q.validate();
        check(q.count <= 65536 - s.pages);
        s.pages += q.count;
        check(q.offset <= input.length && mul(q.count, q.bytesPerPlane()) <= input.length - q.offset);
    }
    s.draw = [planes = std::move(planes), input, storage = std::move(storage)](U page, U edge) {
        for (auto &q : planes) {
            if (page < q.count) {
                V tmp;
                auto n = q.bytesPerPlane();
                return render(q, fetch(input, q.offset + page * n, n, tmp), edge);
            }
            page -= q.count;
        }
        throw std::runtime_error("Scientific image plane");
    };
    return s;
}
#include "scientific_volume.inc"
#include "scientific_dicom.inc"
#include "scientific_microscopy.inc"
#include "scientific_xisf.inc"
#include "scientific_nd2.inc"
#include "scientific_stacks.inc"
#include "scientific_nitf.inc"
#include "scientific_wsq.inc"
#include "scientific_pgf.inc"
} // namespace

bool paired(B b) noexcept {
    if (b.size() < 348)
        return false;
    if (nifti(b))
        return bits(b, 0, 4) == 348 || bits(b, 0, 4) == 0x5c010000 ? b[345] == 'i' : b[5] == 'i';
    Header h{b};
    h.big = h.u32(0) != 348;
    return h.u32(0) == 348 && h.u16(40) >= 2 && h.u16(40) <= 7 && h.u16(42) && h.u16(44) && h.u16(70) && h.u16(72);
}
V join(V header, V pixels) {
    check(paired(header));
    Header h{header};
    h.big = h.u32(0) > 540;
    bool v2 = h.u32(0) == 540;
    U start = v2 ? 544 : 352;
    Size skip = 0;
    if (v2)
        skip = bits(header, 168, 8, h.big);
    else {
        double value = h.real(108);
        check(value >= 0 && value <= pixels.size() && std::trunc(value) == value);
        skip = Size(value);
    }
    check(skip < pixels.size() && pixels.size() - skip <= (256u << 20) - start);
    if (!nifti(header))
        std::memcpy(header.data() + 344, "ana", 4);
    else
        header[v2 ? 5 : 345] = '+';
    header.resize(v2 ? 540 : 348);
    header.resize(start);
    Size offset = v2 ? start : std::bit_cast<U>(float(start));
    U bytes = v2 ? 8 : 4;
    for (U i = 0; i < bytes; i++)
        header[(v2 ? 168 : 108) + (h.big ? bytes - 1 - i : i)] = uint8_t(offset >> (8 * i));
    header.insert(header.end(), pixels.begin() + size_t(skip), pixels.end());
    return header;
}
bool signature(B b) noexcept {
    if (b.size() < 8)
        return false;
    auto s = text(b);
    if (pgf::matches(s)||wsq::matches(b)||nitf::matches(s)||stacks::lif(s)||stacks::ics(s))return true;
    if (nd_stack(b) || nikon::matches(s) || s.starts_with("XISF0100") || s.starts_with("SIMPLE  =") || s.starts_with("NRRD000") || s.starts_with("ZISRAWFILE") ||
        s.starts_with("PDS_VERSION_ID"))
        return true;
    // ACR-NEMA and preamble-free data sets. Require a second group 8
    // tag immediately after the group length, in the same byte order.
    if (s.size() >= 16 &&
        (((s.starts_with(S("\x08\0\0\0\4\0\0\0",8)) || s.starts_with(S("\x08\0\0\0UL\4\0",8))) &&
          s.substr(12,2)==S("\x08\0",2)) ||
         (s.starts_with(S("\0\x08\0\0\0\0\0\4",8)) && s.substr(12,2)==S("\0\x08",2)) ||
         s.starts_with(S("\x08\0\5\0\n\0\0\0ISO ",12)) ||
         s.starts_with(S("\x08\0\x08\0\26\0\0\0DERIVED",15))))
        return true;
    if (s.size() >= 132 && s.substr(128, 4) == "DICM")
        return true;
    if (s.size() >= 212 && s.substr(208, 4) == "MAP " && (s[0] || s[1] || s[2] || s[3]))
        return true;
    if (s.starts_with(S("\0\x08\0\x05"
                        "CS",
                        6)))
        return true;
    if (s.starts_with(S("\x08\0\x05\0CS", 6)) || s.starts_with(S("\x08\0\x16\0UI", 6)) ||
        s.starts_with(S("\x02\0\x10\0UI", 6)) || s.starts_with(S("\x02\0\0\0UL", 6)))
        return true;
    return nifti(b) || (s.size() > 348 && s.substr(344, 4) == S("ana\0", 4) && paired(b));
}
Scene parse(TiffInput input,bool* flat16) {
    if(flat16)*flat16=false;
    check(input.length && input.length <= Size(1) << 42);
    V tmp;
    auto head = fetch(input, 0, std::min<Size>(input.length, 4096), tmp);
    auto s = text(head);
    if (pgf::matches(s))return pgf::open(input);
    if (wsq::matches(head))return wsq::open(input);
    if (nitf::matches(s))return nitf::open(input);
    if (stacks::lif(s))return stacks::leica(input);
    if (stacks::ics(s))return stacks::cytometry(input);
    if (nd_legacy_head(head))return nikon::legacy(input,input.read!=nullptr);
    if (nikon::matches(s))return nikon::open(input);
    if (s.starts_with("XISF0100"))
        return xisf(input,flat16);
    if (s.starts_with("SIMPLE  ="))
        return fits(input);
    if (s.starts_with("ZISRAWFILE"))
        return czi(input);
    if (s.starts_with("NRRD000"))
        return nrrd(input, fetch(input, 0, std::min<Size>(input.length, 65536), tmp));
    if (s.starts_with("PDS_VERSION_ID"))
        return planetary(input, fetch(input, 0, std::min<Size>(input.length, 65536), tmp));
    if (nifti(head) || paired(head))
        return mri(input, head);
    if (head.size() >= 212 && s.substr(208, 4) == "MAP ")
        return mrc(input, head);
    auto limit=std::min<Size>(input.length,8u<<20);
    if (input.read && limit>65536) {
        try {
            return dicom(input,fetch(input,0,65536,tmp));
        } catch (const NoDicomPixels&) { throw; }
        catch (const std::runtime_error&) {
            // Large sequences may precede Pixel Data. Retry the bounded
            // metadata region, never the entire file for a single frame.
        }
    }
    return dicom(input,fetch(input,0,limit,tmp));
}
} // namespace cpv::science

namespace cpv {
std::unique_ptr<ScenePlayback> ScenePlayback::microscopy(TiffInput input,std::shared_ptr<void> owner){
    if(!owner || !input.read || input.length<88 || input.length>(std::uint64_t(1)<<42))return {};
    std::array<std::uint8_t,48> head;
    input.read(input.context,0,head);
    const bool legacy=science::nd_legacy_head(head);
    if(legacy){
        std::array<std::uint8_t,40> footer;
        input.read(input.context,input.length-40,footer);
        if(!science::nd_footer(footer,true))return {};
    }else if(!science::stacks::lif(science::text(head))&&!science::nikon::matches(science::text(head)))return {};
    auto book=std::unique_ptr<ScenePlayback>(new ScenePlayback);
    auto& scene=book->scene_;
    scene=legacy?science::nikon::legacy(input,false):science::parse(input);
    scene.draw=[draw=std::move(scene.draw),file=std::move(owner)](unsigned page,unsigned edge){
        (void)file;
        return draw(page,edge);
    };
    book->open_first_page();
    return book;
}
} // namespace cpv
