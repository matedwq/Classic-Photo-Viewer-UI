#include "color_precision.hpp"
#include "deflate.hpp"
#include "heif_parallel.hpp"
#include "professional_internal.hpp"
#include <limits>
#include <string_view>

namespace cpv::pro {
namespace {
Str name(Reader &r) {
    auto n = std::min<Size>(r.data.size(), 256);
    auto z = std::find(r.data.begin(), r.data.begin() + n, 0);
    require(z != r.data.begin() + n, "OpenEXR attribute name");
    auto field = r.take(Size(z - r.data.begin()) + 1);
    return {reinterpret_cast<const char *>(field.data()), field.size() - 1};
}
struct Channel {
    Str name;
    unsigned type, bytes;
    Size offset;
    bool linear, sub;
};
struct Selection {
    int r, g, b, a;
    Str label;
};
// Derive RGB -> XYZ once per part, then adapt its white to D65. Keep
// imaginary primaries (negative y is valid in some scene-linear spaces).
using Colour = std::array<double,3>;
using Matrix3 = std::array<Colour,3>;
Colour transform(const Matrix3& m,Colour v){
    Colour out{};
    for(unsigned i=0;i<3;++i)out[i]=m[i][0]*v[0]+m[i][1]*v[1]+m[i][2]*v[2];
    return out;
}
bool deriveGamut(B data,Matrix3& result){
    auto xy=[&](unsigned i){return double(std::bit_cast<float>(dword(data,4*i,true)));};
    Matrix3 rgb{};
    for(unsigned i=0;i<3;++i){
        double x=xy(i*2),y=xy(i*2+1);
        rgb[i]={x,y,1-x-y};
    }
    const double x=xy(6),y=xy(7);
    if(!(x>0&&y>1e-6&&x+y<1))return false;
    const Colour white{x/y,1,(1-x-y)/y};
    auto det=[](Colour a,Colour b,Colour c){
        return a[0]*(b[1]*c[2]-b[2]*c[1])+a[1]*(b[2]*c[0]-b[0]*c[2])+a[2]*(b[0]*c[1]-b[1]*c[0]);
    };
    const double volume=det(rgb[0],rgb[1],rgb[2]);
    if(!(std::abs(volume)>1e-8))return false;
    constexpr Matrix3 bradford{{{.8951,.2664,-.1614},{-.7502,1.7135,.0367},{.0389,-.0685,1.0296}}};
    constexpr Matrix3 inverse{{{.9869929,-.1470543,.1599627},{.4323053,.5183603,.0492912},{-.0085287,.0400428,.9684867}}};
    constexpr Matrix3 toRGB{{{3.24096994,-1.53738318,-.49861076},{-.96924364,1.8759675,.04155506},{.05563008,-.20397696,1.05697151}}};
    const auto from=transform(bradford,white),to=transform(bradford,{.3127/.329,1,.3583/.329});
    for(double value:from)if(!(value>1e-6))return false;
    for(unsigned c=0;c<3;++c){
        double scale=det(white,rgb[(c+1)%3],rgb[(c+2)%3])/volume;
        auto cone=transform(bradford,rgb[c]);
        for(unsigned j=0;j<3;++j)cone[j]*=scale*to[j]/from[j];
        auto column=transform(toRGB,transform(inverse,cone));
        for(unsigned j=0;j<3;++j){
            if(!(std::abs(column[j])<32))return false;
            result[j][c]=column[j];
        }
    }
    return true;
}
struct Header {
    unsigned w{}, h{}, tw{}, th{}, levelMode{}, codec = 255, stride{}, rows{}, depth{}, chunks{}, index{};
    int ymin{}, z = -1;
    int red = -1, green = -1, blue = -1, alpha = -1, ry = -1, by = -1;
    std::vector<Channel> channels;
    std::vector<Selection> selections;
    B offsets;
    Str partName;
    bool gray = false, multi = false, deep = false, subsampled = false;
    unsigned gamut = 0;
    Matrix3 custom{};
    bool acesContainer=false;
    void layout(B data) {
        Reader list{data};
        require(channels.empty());
        while (true) {
            auto key = name(list);
            if (key.empty())
                break;
            require(channels.size() < 512, "OpenEXR channel budget");
            for (auto &c : channels)
                require(c.name != key, "Duplicate OpenEXR channel");
            unsigned type = list.u32(true);
            bool linear = list.byte() != 0;
            list.take(3);
            auto sx = list.u32(true), sy = list.u32(true);
            bool sub = sx == 2 && sy == 2;
            require(type <= 2 && ((sx == 1 && sy == 1) || sub), "OpenEXR sampling");
            unsigned size = type == 1 ? 2 : 4;
            channels.push_back({key, type, size, stride, linear, sub});
            stride += size;
            subsampled |= sub;
            if (key == "Z")
                z = int(channels.size() - 1);
        }
        require(list.data.empty() && !channels.empty());
        auto find = [&](Str prefix, Str suffix) {
            for (unsigned i = 0; i < channels.size(); ++i) {
                auto key = channels[i].name;
                if (key.size() == prefix.size() + suffix.size() && key.starts_with(prefix) &&
                    key.ends_with(suffix))
                    return int(i);
            }
            return -1;
        };
        auto select = [&](Str prefix) {
            auto pick = [&](Str a, Str b, Str c) {
                int id = find(prefix, a);
                if (id < 0)
                    id = find(prefix, b);
                if (id < 0)
                    id = find(prefix, c);
                return id;
            };
            int r = pick("R", "Red", "red"), g = pick("G", "Green", "green"), b = pick("B", "Blue", "blue"),
                a = pick("A", "Alpha", "alpha");
            int y = find(prefix, "Y");
            auto label = prefix.empty() ? Str{} : prefix.substr(0, prefix.size() - 1);
            if (r >= 0 && g >= 0 && b >= 0)
                selections.push_back({r, g, b, a, label});
            else if (y >= 0)
                selections.push_back({y, y, y, a, label});
        };
        select("");
        for (auto &c : channels) {
            auto pos = c.name.rfind('.');
            if (pos == Str::npos)
                continue;
            auto last = c.name.substr(pos + 1);
            if (last == "R" || last == "Red" || last == "red" || last == "Y") {
                auto prefix = c.name.substr(0, pos + 1);
                if (std::none_of(selections.begin(), selections.end(),
                                 [&](auto &s) { return s.label == prefix.substr(0, pos); }))
                    select(prefix);
            }
        }
        if (selections.empty()) {
            for (unsigned i = 0; i < channels.size(); ++i)
                if (!channels[i].sub)
                    selections.push_back({int(i), int(i), int(i),
                                          channels.size() == 1 && channels[i].name == "A" ? 0 : -1,
                                          channels[i].name});
        }
        require(!selections.empty());
        if (subsampled) {
            ry = find("", "RY");
            by = find("", "BY");
            require(ry >= 0 && by >= 0 && find("", "Y") >= 0 && channels[ry].sub && channels[by].sub &&
                    std::count_if(channels.begin(), channels.end(), [](auto &c) { return c.sub; }) == 2);
        }
    }
    void choose(unsigned n) {
        auto s = selections.at(n);
        red = s.r;
        green = s.g;
        blue = s.b;
        alpha = s.a;
        gray = red == blue;
        depth = 8 * std::max({channels[red].bytes, channels[green].bytes, channels[blue].bytes});
    }
    Header(Reader &r, unsigned version, unsigned number) : index(number), multi((version & 4096) != 0) {
        bool tiled = (version & 512) != 0;
        Str kind;
        for (unsigned i = 0;; ++i) {
            require(i < 2048, "OpenEXR attribute budget");
            auto key = name(r);
            if (key.empty())
                break;
            auto type = name(r);
            auto data = r.take(r.u32(true));
            if (key == "name" || key == "type") {
                require(type == "string" && data.size() <= 255);
                (key == "name" ? partName : kind) =
                    Str(reinterpret_cast<const char *>(data.data()), data.size());
            } else if (key == "chunkCount") {
                require(type == "int" && data.size() == 4);
                chunks = dword(data, 0, true);
            } else if (key == "chromaticities" && data.size() == 32) {
                auto close = [&](unsigned n, float v) {
                    return std::abs(std::bit_cast<float>(dword(data, n * 4, true)) - v) < .0005f;
                };
                // ACES primaries with a custom white require their own
                // adaptation. Fixed AP0/AP1 coefficients assume ACES D60.
                const bool acesWhite=close(6,.32168f)&&close(7,.33767f);
                if (acesWhite && close(0, .7347f) && close(1, .2653f) && close(2, 0) && close(3, 1) && close(4, .0001f) &&
                    close(5, -.077f))
                    gamut = 1;
                if (acesWhite && close(0, .713f) && close(1, .293f) && close(2, .165f) && close(3, .83f) &&
                    close(4, .128f) && close(5, .044f))
                    gamut = 2;
                if (close(6,.3127f) && close(7,.329f)) {
                    if (close(0,.680f)&&close(1,.320f)&&close(2,.265f)&&close(3,.690f)&&close(4,.15f)&&close(5,.06f))
                        gamut=3;
                    if (close(0,.708f)&&close(1,.292f)&&close(2,.170f)&&close(3,.797f)&&close(4,.131f)&&close(5,.046f))
                        gamut=4;
                    if(close(0,.64f)&&close(1,.33f)&&close(2,.21f)&&close(3,.71f)&&close(4,.15f)&&close(5,.06f))
                        gamut=5; // linear Adobe RGB (1998) primaries
                }
                if(close(6,.3457f)&&close(7,.3585f)&&close(0,.7347f)&&close(1,.2653f)&&
                   close(2,.1596f)&&close(3,.8404f)&&close(4,.0366f)&&close(5,.0001f)){
                    gamut=6; // linear ProPhoto primaries with D50 white
                }
                const bool srgb=close(0,.64f)&&close(1,.33f)&&close(2,.30f)&&close(3,.60f)&&
                    close(4,.15f)&&close(5,.06f)&&close(6,.3127f)&&close(7,.329f);
                if(!gamut&&!srgb&&type=="chromaticities"&&deriveGamut(data,custom))gamut=7;
            } else if (key == "acesImageContainerFlag" && data.size() == 4 && dword(data, 0, true) == 1)
                acesContainer=true;
            else if (key == "dataWindow") {
                require(!w && type == "box2i" && data.size() == 16);
                auto numberAt = [&](unsigned pos) { return std::bit_cast<int>(dword(data, pos, true)); };
                ymin = numberAt(4);
                auto width = std::int64_t(numberAt(8)) - numberAt(0) + 1,
                     height = std::int64_t(numberAt(12)) - ymin + 1;
                require(width > 0 && height > 0 && width <= 300000 && height <= 300000);
                w = unsigned(width);
                h = unsigned(height);
                geometry(w, h);
            } else if (key == "compression") {
                require(type == "compression" && data.size() == 1 && codec == 255);
                codec = data[0];
            } else if (key == "channels") {
                require(type == "chlist");
                layout(data);
            } else if (key == "tiles") {
                require(!tw && data.size() == 9 && type == "tiledesc");
                tw = dword(data, 0, true);
                th = dword(data, 4, true);
                levelMode = data[8];
                require(tw && th && tw <= 300000 && th <= 300000 && (levelMode & ~19u) == 0 &&
                        (levelMode & 3) != 3);
            }
        }
        if(!gamut && acesContainer)gamut=1;
        deep = kind == "deepscanline" || kind == "deeptile";
        if (multi || deep)
            tiled = kind == "tiledimage" || kind == "deeptile";
        require((!multi || (!kind.empty() && chunks)) &&
                    (kind.empty() || kind == (deep ? (tiled ? "deeptile" : "deepscanline")
                                                   : (tiled ? "tiledimage" : "scanlineimage"))),
                "OpenEXR part type");
        require((!deep || ((version & 2048) && codec <= 2)) && (multi || deep == bool(version & 2048)),
                "OpenEXR part flags");
        require(w && h && stride && tiled == bool(tw) && codec <= 9,
                "Unsupported OpenEXR compression or incomplete header");
        require(Size(w) * h * stride <= 512ull * 1024 * 1024, "OpenEXR sample budget");
        rows = std::array<unsigned, 10>{1, 1, 1, 16, 32, 16, 32, 32, 32, 256}[codec];
        require(!subsampled || (!tw && !deep && rows > 1 && !(w & 1) && !(h & 1) && !(ymin & 1) &&
                                (codec == 3 || codec == 4 || codec == 6 || codec == 7)),
                "OpenEXR chroma layout");
        Size base = tw ? Size((w + tw - 1) / tw) * ((h + th - 1) / th) : (h + rows - 1) / rows;
        require(base <= 1048576 && chunks <= 1048576 &&
                    (!chunks || ((levelMode & 3) ? chunks >= base : chunks == base)),
                "OpenEXR chunk count");
        if (!chunks)
            chunks = unsigned(base);
    }
    void store(const Display &display, Byte *p, float r, float g, float b, float a) const {
        // AP0 / AP1 through D60 to D65 adaptation into linear sRGB.
        if (gamut == 1)
            display.store(p, 2.521686f * r - 1.134131f * g - .387555f * b,
                          -.27648f * r + 1.372719f * g - .096239f * b,
                          -.015378f * r - .152975f * g + 1.168353f * b, a);
        else if (gamut == 2)
            display.store(p, 1.705051f * r - .621792f * g - .083259f * b,
                          -.130257f * r + 1.140805f * g - .010548f * b,
                          -.024003f * r - .128969f * g + 1.152972f * b, a);
        else if(gamut==3)
            display.store(p,1.224940f*r-.224940f*g,-.042057f*r+1.042057f*g,
                          -.019638f*r-.078636f*g+1.098274f*b,a);
        else if(gamut==4)
            display.store(p,1.660491f*r-.587641f*g-.072850f*b,-.124550f*r+1.132900f*g-.008350f*b,
                          -.018151f*r-.100579f*g+1.118730f*b,a);
        else if(gamut==5)
            display.store(p,1.398355f*r-.398355f*g,g,1.042929f*b-.042929f*g,a);
        else if(gamut==6)
            display.store(p,2.03408f*r-.72733f*g-.30675f*b,
                          -.22881f*r+1.23173f*g-.00292f*b,
                          -.00857f*r-.15329f*g+1.16186f*b,a);
        else if(gamut==7){
            const auto rgb=transform(custom,{r,g,b});
            display.store(p,float(rgb[0]),float(rgb[1]),float(rgb[2]),a);
        }else
            display.store(p, r, g, b, a);
    }
};
struct File {
    std::vector<Header> parts;
    Size minimum{};
    explicit File(B b) {
        Reader r{b};
        require(r.u32(true) == 20000630);
        auto version = r.u32(true);
        require((version & ~0x1e00u) == 2, "OpenEXR version");
        unsigned total = 0;
        do {
            require(parts.size() < 128);
            auto &part = parts.emplace_back(r, version, unsigned(parts.size()));
            total += unsigned(part.channels.size());
            require(total <= 4096);
            if (!(version & 4096))
                break;
            require(!r.data.empty());
            if (!r.data.front()) {
                r.byte();
                break;
            }
        } while (true);
        for (auto &part : parts) {
            part.offsets = r.data;
            r.take(8ull * part.chunks);
        }
        minimum = b.size() - r.data.size();
        // Prefer a colour part to auxiliary depth/ID passes, retaining
        // the file's part numbers and table slices for random access.
        auto first = std::find_if(parts.begin(), parts.end(), [](const Header &h) {
            return h.selections.front().r != h.selections.front().b || h.subsampled;
        });
        if (first != parts.end())
            std::rotate(parts.begin(), first, first + 1);
    }
    Header &select(unsigned n) {
        for (auto &h : parts) {
            if (n < h.selections.size()) {
                h.choose(n);
                return h;
            }
            n -= unsigned(h.selections.size());
        }
        fail("OpenEXR layer index");
    }
};
float value(B data, Size p, unsigned type) {
    if (type == 2)
        return std::bit_cast<float>(dword(data, p, true));
    if (!type)
        return float(dword(data, p, true)) / 4294967295.f;
    auto v = word(data, p, true), exponent = (v >> 10) & 31;
    if (!exponent)
        return float(v & 1023) * (v & 32768 ? -0x1p-24f : 0x1p-24f);
    if (exponent == 31)
        return v == 0x7c00 ? std::bit_cast<float>(0x7f800000u) : 0;
    return std::bit_cast<float>(((v & 32768) << 16) | ((exponent + 112) << 23) | ((v & 1023) << 13));
}
// PIZ uses MSB-first canonical codes numbered from longest to shortest.
// The highest symbol repeats the previous 16-bit word.
using Words = std::vector<std::uint16_t>;
struct Bits {
    B data;
    Size end, position = 0;
    unsigned get(unsigned n) {
        require(n <= end - position, "OpenEXR Huffman bit count");
        unsigned v = 0;
        for (unsigned i = 0; i < n; ++i, ++position)
            v = (v << 1) | ((data[position / 8] >> (7 - position % 8)) & 1);
        return v;
    }
};
Words huffman(B data, Size count) {
    Reader r{data};
    auto first = r.u32(true), last = r.u32(true), tableSize = r.u32(true), bits = r.u32(true);
    r.take(4);
    require(first < last && last <= 65536 && tableSize <= 65537 && bits <= Size(58) * count,
            "OpenEXR Huffman dimensions");
    Bits table{r.take(tableSize), Size(tableSize) * 8};
    require(r.data.size() == (Size(bits) + 7) / 8);
    Bits codes{r.data, bits};
    std::array<unsigned, 59> sizes{}, offset{};
    std::array<Size, 59> base{};
    Bytes lengths(last - first + 1);
    for (unsigned i = 0; i < lengths.size();) {
        unsigned n = table.get(6);
        if (n <= 58) {
            lengths[i++] = Byte(n);
            if (n)
                ++sizes[n];
        } else {
            unsigned run = n == 63 ? table.get(8) + 6 : n - 57;
            require(run <= lengths.size() - i);
            i += run;
        }
    }
    require(table.end - table.position < 8);
    Size prefix = 0;
    unsigned index = 0;
    for (unsigned len = 58; len; --len) {
        base[len] = prefix;
        require(prefix + sizes[len] <= (Size(1) << len) && ((prefix + sizes[len]) & 1) == 0,
                "OpenEXR invalid prefix tree");
        prefix = (prefix + sizes[len]) / 2;
        offset[len] = index;
        index += sizes[len];
    }
    require(prefix == 1);
    auto next = offset;
    std::vector<unsigned> symbols(index);
    for (unsigned i = 0; i < lengths.size(); ++i)
        if (auto n = lengths[i])
            symbols[next[n]++] = first + i;
    // Most PIZ coefficients use fewer than eleven bits.
    std::array<unsigned, 1024> lookup{};
    for (unsigned len = 1; len <= 10; ++len)
        for (unsigned j = 0; j < sizes[len]; ++j) {
            unsigned start = unsigned(base[len] + j) << (10 - len);
            std::fill_n(lookup.data() + start, 1u << (10 - len), (symbols[offset[len] + j] << 4) | len);
        }
    Words result;
    result.reserve(count);
    while (codes.position < bits) {
        unsigned entry = 0;
        const auto pos = codes.position / 8;
        if (bits - codes.position >= 10 && pos + 2 < codes.data.size()) {
            unsigned word24 = (unsigned(codes.data[pos]) << 16) | (unsigned(codes.data[pos + 1]) << 8) |
                              codes.data[pos + 2];
            entry = lookup[(word24 >> (14 - codes.position % 8)) & 1023];
        }
        unsigned symbol;
        if (entry) {
            codes.position += entry & 15;
            symbol = entry >> 4;
        } else {
            Size code = 0;
            unsigned len = 0;
            do {
                require(++len <= 58);
                code = (code << 1) | codes.get(1);
            } while (code < base[len] || code - base[len] >= sizes[len]);
            symbol = symbols[offset[len] + code - base[len]];
        }
        if (symbol == last) {
            auto repeats = codes.get(8);
            require(!result.empty() && repeats <= count - result.size());
            auto prev = result.back();
            result.insert(result.end(), repeats, prev);
        } else {
            require(result.size() < count);
            result.push_back(std::uint16_t(symbol));
        }
    }
    require(result.size() == count, "OpenEXR incomplete PIZ block");
    return result;
}
void inverse_wavelet(std::uint16_t *data, unsigned width, unsigned height, unsigned step, bool narrow) {
    auto pair = [&](std::uint16_t &l, std::uint16_t &h) {
        if (narrow) {
            int difference = std::bit_cast<std::int16_t>(h);
            int a = std::bit_cast<std::int16_t>(l) + ((difference + 1) >> 1);
            l = std::uint16_t(a);
            h = std::uint16_t(a - difference);
        } else {
            int a = l + (h & 1) + (h >> 1);
            l = std::uint16_t(a - 32768);
            h = std::uint16_t(a - h);
        }
    };
    auto at = [&](unsigned x, unsigned y) -> std::uint16_t & { return data[(Size(y) * width + x) * step]; };
    for (unsigned d = std::bit_floor(std::min(width, height)) / 2; d; d /= 2) {
        for (unsigned y = 0; y < height; y += 2 * d) {
            if (y + 2 * d > height && !(height & d))
                break;
            for (unsigned x = 0; x < width; x += 2 * d) {
                if (x + 2 * d > width && !(width & d))
                    break;
                if (y + 2 * d <= height) {
                    pair(at(x, y), at(x, y + d));
                    if (x + 2 * d <= width)
                        pair(at(x + d, y), at(x + d, y + d));
                }
                if (x + 2 * d <= width) {
                    pair(at(x, y), at(x + d, y));
                    if (y + 2 * d <= height)
                        pair(at(x, y + d), at(x + d, y + d));
                }
            }
        }
    }
}
Size decodedSize(const Header &hdr, unsigned w, unsigned h) {
    Size n = Size(w) * h * hdr.stride;
    if (hdr.subsampled)
        n -= Size(w) * h / 4 * 3 * (hdr.channels[hdr.ry].bytes + hdr.channels[hdr.by].bytes);
    return n;
}
struct Plane {
    unsigned w, h;
    Size start, step;
    Plane(const Header &hdr, const Channel &c, unsigned width, unsigned height) {
        w = width >> (c.sub ? 1 : 0);
        h = height >> (c.sub ? 1 : 0);
        if (!hdr.subsampled) {
            start = c.offset * width;
            step = Size(width) * hdr.stride;
        } else {
            start = 0;
            step = 0;
            for (auto &prev : hdr.channels) {
                Size bytes = Size(width >> (prev.sub ? 1 : 0)) * (height >> (prev.sub ? 1 : 0)) * prev.bytes;
                if (&prev == &c)
                    break;
                start += bytes;
            }
            step = Size(w) * c.bytes;
        }
    }
};
using color::halfValue;
using color::toHalf;
Bytes b44(B input, const Header &hdr, unsigned w, unsigned h) {
    Reader r{input};
    Bytes out(decodedSize(hdr, w, h));
    for (auto &c : hdr.channels) {
        Plane p(hdr, c, w, h);
        if (c.type != 1) {
            for (unsigned y = 0; y < p.h; ++y) {
                auto row = r.take(4 * p.w);
                std::copy(row.begin(), row.end(), out.data() + p.start + y * p.step);
            }
            continue;
        }
        for (unsigned y = 0; y < p.h; y += 4)
            for (unsigned x = 0; x < p.w; x += 4) {
                unsigned v[16];
                v[0] = r.u16();
                unsigned lead = r.byte();
                if (lead == 252)
                    std::fill(v + 1, v + 16, v[0]);
                else {
                    unsigned shift = lead >> 2;
                    require(shift <= 15, "OpenEXR B44 shift");
                    auto rest = r.take(11);
                    unsigned buf = lead & 3, avail = 2, pos = 0;
                    // Three initial vertical deltas then horizontal neighbours
                    // in column order, each biased by 32.
                    for (unsigned i = 1; i < 16; ++i) {
                        if (avail < 6) {
                            buf = (buf << 8) | rest[pos++];
                            avail += 8;
                        }
                        avail -= 6;
                        v[i] = (v[i - (i < 4 ? 1 : 4)] + ((((buf >> avail) & 63) - 32u) << shift)) & 65535;
                    }
                }
                for (unsigned j = 0; j < 4 && y + j < p.h; ++j) {
                    auto dst = out.data() + p.start + (y + j) * p.step + 2 * x;
                    for (unsigned i = 0; i < 4 && x + i < p.w; ++i) {
                        unsigned code = v[4 * i + j];
                        unsigned half = code & 32768 ? code & 32767 : 65535 - code;
                        if (c.linear) {
                            float val = halfValue(half);
                            half = val > 0 ? toHalf(8.f * std::log(val)) : 0;
                        }
                        dst[2 * i] = Byte(half);
                        dst[2 * i + 1] = Byte(half >> 8);
                    }
                }
            }
    }
    require(r.data.empty(), "OpenEXR B44 trailing data");
    return out;
}
Bytes predict(Bytes bytes) {
    Bytes out(bytes.size());
    unsigned sum = 128;
    for (Size i = 0, half = (bytes.size() + 1) / 2; i < bytes.size(); ++i) {
        sum += bytes[i] - 128u;
        out[i < half ? 2 * i : 2 * (i - half) + 1] = Byte(sum);
    }
    return out;
}
Bytes expand(B encoded, Size length, unsigned codec) {
    require(length <= 64u << 20 && encoded.size() <= length);
    if (encoded.size() == length)
        return Bytes(encoded.begin(), encoded.end());
    require(codec >= 1 && codec <= 3);
    if (codec != 1)
        return predict(deflate::inflate_zlib(encoded, length));
    Reader r{encoded};
    Bytes bytes;
    bytes.reserve(length);
    while (!r.data.empty()) {
        unsigned code = r.byte(), n = code >= 128 ? 256 - code : code + 1;
        require(n <= length - bytes.size(), "OpenEXR run overflow");
        if (code < 128)
            bytes.insert(bytes.end(), n, Byte(r.byte()));
        else {
            auto chunk = r.take(n);
            bytes.insert(bytes.end(), chunk.begin(), chunk.end());
        }
    }
    require(bytes.size() == length);
    return predict(std::move(bytes));
}
Bytes deinterleave(B data, const Header &hdr, unsigned w, unsigned h) {
    Reader r{data};
    Bytes out(data.size());
    for (unsigned y = 0; y < h; ++y)
        for (auto &c : hdr.channels) {
            if (c.sub && (y & 1))
                continue;
            Plane p(hdr, c, w, h);
            auto row = r.take(p.w * c.bytes);
            std::copy(row.begin(), row.end(), out.data() + p.start + p.step * (y >> (c.sub ? 1 : 0)));
        }
    require(r.data.empty());
    return out;
}
#include "exr_dwa.inc"
Bytes piz(B encoded, const Header &hdr, unsigned w, unsigned h) {
    Reader r{encoded};
    unsigned low = r.u16(true), high = r.u16(true);
    require(high < 8192 && low <= 8191);
    Words lut{0};
    for (unsigned k = low; k <= high; ++k) {
        unsigned bits = r.byte();
        for (unsigned bit = 0; bit < 8; ++bit)
            if ((bits & (1u << bit)) && (k || bit))
                lut.push_back(std::uint16_t(8 * k + bit));
    }
    unsigned n = r.u32(true);
    require(n == r.data.size());
    auto data = huffman(r.data, decodedSize(hdr, w, h) / 2);
    Bytes out(2 * data.size());
    Size base = 0;
    for (auto &c : hdr.channels) {
        Plane plane(hdr, c, w, h);
        unsigned step = c.bytes / 2;
        for (unsigned i = 0; i < step; ++i)
            inverse_wavelet(data.data() + base + i, plane.w, plane.h, step, lut.size() <= 16384);
        for (unsigned y = 0; y < plane.h; ++y) {
            auto row = plane.start + y * plane.step;
            for (unsigned i = 0; i < step * plane.w; ++i) {
                auto idx = data[base++];
                require(idx < lut.size(), "OpenEXR PIZ value");
                out[row + 2 * i] = Byte(lut[idx]);
                out[row + 2 * i + 1] = Byte(lut[idx] >> 8);
            }
        }
    }
    return out;
}
Bytes unpack(B encoded, const Header &hdr, unsigned w, unsigned h, std::span<const int> xs,
             std::span<const int> ys) {
    Size length = decodedSize(hdr, w, h);
    require(length <= 64u * 1024 * 1024 && encoded.size() < length && hdr.codec, "OpenEXR block length");
    if (hdr.codec == 6 || hdr.codec == 7)
        return b44(encoded, hdr, w, h);
    if (hdr.codec == 8 || hdr.codec == 9)
        return dwa(encoded, hdr, w, h, xs, ys);
    if (hdr.codec == 4)
        return piz(encoded, hdr, w, h);
    if (hdr.codec == 5) {
        Size size = 0;
        for (auto &ch : hdr.channels)
            size += Size(w) * h * (ch.type == 2 ? 3 : ch.bytes);
        auto planar = deflate::inflate_zlib(encoded, size);
        Bytes out(length);
        Size src = 0, dst = 0;
        for (unsigned y = 0; y < h; ++y)
            for (auto &ch : hdr.channels) {
                auto count = ch.type == 2 ? 3 : ch.bytes;
                unsigned previous = 0;
                for (unsigned i = 0; i < w; ++i) {
                    unsigned delta = 0;
                    for (unsigned k = 0; k < count; ++k)
                        delta = (delta << 8) | planar[src + k * w + i];
                    previous += ch.type == 2 ? delta << 8 : delta;
                    for (unsigned k = 0; k < ch.bytes; ++k)
                        out[dst++] = Byte(previous >> (8 * k));
                }
                src += count * w;
            }
        return out;
    }
    auto raw = expand(encoded, length, hdr.codec);
    if (hdr.subsampled)
        return deinterleave(raw, hdr, w, h);
    return raw;
}
void deepBlock(Reader &block, const Header &hdr, unsigned w, unsigned h, unsigned left, unsigned top,
               Grid &grid, const std::vector<int> &xs, const std::vector<int> &ys, const Display &output,
               Size &budget) {
    auto mapSize = block.u64(true), size = block.u64(true), raw = block.u64(true);
    require(raw <= budget && raw <= 64u << 20 && raw % hdr.stride == 0 && size <= raw);
    budget -= raw;
    auto encoded = block.take(mapSize);
    auto counts = expand(encoded, 4ull * w * h, hdr.codec);
    auto payload = block.take(size);
    Bytes decoded;
    if (size != raw) {
        decoded = expand(payload, raw, hdr.codec);
        payload = decoded;
    }
    Reader data{payload};
    std::vector<unsigned> order;
    for (unsigned y = 0; y < h; ++y) {
        auto count = [&](unsigned x) { return dword(counts, (Size(y) * w + x) * 4, true); };
        auto n = count(w - 1);
        auto row = data.take(Size(n) * hdr.stride);
        auto get = [&](int channel, unsigned sample) {
            const auto &c = hdr.channels[channel];
            return value(row, c.offset * n + Size(sample) * c.bytes, c.type);
        };
        unsigned begin = 0;
        for (unsigned x = 0; x < w; ++x) {
            auto end = count(x);
            require(end >= begin && end <= n && end - begin <= 65536, "OpenEXR deep sample count");
            if (xs[left + x] >= 0 && ys[top + y] >= 0 && end != begin) {
                // Deep scanlines are often already front-to-back. Avoid
                // materialising a permutation until an inversion is found.
                auto depth = [&](unsigned k) {
                    float z=get(hdr.z,k);
                    return std::isnan(z)?std::numeric_limits<float>::infinity():z;
                };
                bool sorted=true;
                if(hdr.z>=0 && end-begin>1){
                    float prev=depth(begin);
                    for(unsigned k=begin+1;k<end;++k){
                        const float next=depth(k);
                        if(next<prev){sorted=false;break;}
                        prev=next;
                    }
                    if(!sorted){
                        order.clear();
                        for(unsigned k=begin;k<end;++k)order.push_back(k);
                        std::stable_sort(order.begin(),order.end(),
                                         [&](unsigned a,unsigned b){return depth(a)<depth(b);});
                    }
                }
                float r = 0, g = 0, b = 0, trans = 1;
                for(unsigned i=begin;i<end;++i){
                    const auto k=sorted?i:order[i-begin];
                    r += trans * get(hdr.red, k);
                    g += trans * get(hdr.green, k);
                    b += trans * get(hdr.blue, k);
                    trans *= hdr.alpha < 0 ? 0.f : 1 - std::clamp(get(hdr.alpha, k), 0.f, 1.f);
                    if (trans <= 0)
                        break;
                }
                float a = 1 - trans, inv = a > 0 ? 1 / a : 0;
                hdr.store(output, grid.at(xs[left + x], ys[top + y]), r * inv, g * inv, b * inv, a);
            }
            begin = end;
        }
    }
    require(data.data.empty(), "OpenEXR deep data size");
}
} // namespace
std::vector<std::string> layerNames(B b) {
    File file(b);
    std::vector<std::string> names;
    for (auto &part : file.parts)
        for (auto &selection : part.selections) {
            std::string name(part.partName);
            if (name.empty() && file.parts.size() > 1)
                name = "Part " + std::to_string(part.index + 1);
            if (!selection.label.empty()) {
                if (!name.empty())
                    name += " / ";
                name += selection.label;
            }
            names.push_back(name.empty() ? (selection.r == selection.b ? "Y" : "RGB") : std::move(name));
        }
    return names;
}
Image exr(B b, ProfessionalInfo &info, bool render, unsigned edge, ProfessionalView view) {
    File file(b);
    auto &hdr = file.select(view.layer);
    info = {"EXR",
            std::array<Str, 10>{"Uncompressed", "RLE", "ZIPS", "ZIP", "PIZ", "PXR24", "B44", "B44A", "DWAA",
                                "DWAB"}[hdr.codec],
            hdr.deep         ? "Deep samples"
            : hdr.gamut == 1 ? "ACES AP0"
            : hdr.gamut == 2 ? "ACEScg"
            : hdr.gamut == 3 ? "Linear P3"
            : hdr.gamut == 4 ? "Linear BT.2020"
            : hdr.gamut == 5 ? "Linear Adobe RGB"
            : hdr.gamut == 6 ? "Linear ProPhoto"
            : hdr.gamut == 7 ? "Custom linear RGB"
            : hdr.subsampled ? "Y RY BY"
            : hdr.gray       ? "Single channel"
                             : "Linear RGB",
            hdr.w,
            hdr.h,
            hdr.depth,
            unsigned(hdr.channels.size())};
    if (!render)
        return {};
    unsigned width = hdr.w, height = hdr.h, level = 0;
    Reader offsets{hdr.offsets};
    // Multiresolution offset tables start with level zero. A mipmap can
    // service the shell directly without decoding any larger levels.
    auto count = [](unsigned n, unsigned d) { return (n + d - 1) / d; };
    auto next = [&](unsigned n) { return std::max(1u, (n + ((hdr.levelMode >> 4) & 1)) / 2); };
    if (edge && (hdr.levelMode & 15) == 1) {
        while (std::max(width, height) > 1 && std::max(next(width), next(height)) >= edge) {
            offsets.take(8 * Size(count(width, hdr.tw)) * count(height, hdr.th));
            width = next(width);
            height = next(height);
            ++level;
        }
    }
    unsigned tw = hdr.tw ? hdr.tw : width, th = hdr.tw ? hdr.th : hdr.rows;
    unsigned nx = count(width, tw), ny = count(height, th);
    Size chunks = Size(nx) * ny;
    require(chunks <= 1024 * 1024 && chunks * 8 <= offsets.data.size(), "OpenEXR chunk table");
    require((hdr.codec != 4 && hdr.codec < 8) || chunks <= 8192, "OpenEXR entropy table budget");
    Size minOffset = std::max(file.minimum, b.size() - offsets.data.size() + chunks * 8);
    Size budget = 512ull << 20;
    Grid g(width, height, edge);
    Display display(g, view);
    auto xs = Grid::inverse(width, g.image.width), ys = Grid::inverse(height, g.image.height);
    // For sparse thumbnail requests compute the sampled column range
    // once per tile column. Do not rescan full widths for each scanline.
    std::vector<std::pair<unsigned,unsigned>> ranges;
    if (edge && !hdr.deep) {
        unsigned out=0;
        ranges.reserve(nx);
        for (unsigned tx=0;tx<nx;++tx) {
            unsigned first=out;
            while(out<g.image.width && g.x(out)<(tx+1)*tw) ++out;
            ranges.emplace_back(first,out);
        }
    }
    // Independent strips share immutable header and input spans only.
    // Leave deep sample accounting serial and cap temporary storage per worker.
    const bool parallel = !hdr.deep && ny >= 4 && Size(tw) * th * hdr.stride <= 4u * 1024 * 1024 &&
                          Size(width) * height * hdr.stride >= 2u * 1024 * 1024;
    heif_parallel_for(0, ny, parallel ? (edge ? 2u : 4u) : 1u, [&](Size rowIndex) {
        auto ty = unsigned(rowIndex);
        Reader entries{offsets.data.subspan(8ull * ty * nx, 8ull * nx)};
        for (unsigned tx = 0; tx < nx; ++tx) {
            auto offset = entries.u64(true);
            require(offset >= minOffset && offset < b.size(), "OpenEXR chunk offset");
            Reader block{b.subspan(offset)};
            if (hdr.multi)
                require(block.u32(true) == hdr.index, "OpenEXR part number");
            unsigned left = tx * tw, top = ty * th;
            unsigned w = std::min(tw, width - left), h = std::min(th, height - top);
            if (hdr.tw) {
                require(block.u32(true) == tx && block.u32(true) == ty && block.u32(true) == level &&
                            block.u32(true) == level,
                        "OpenEXR tile coordinates");
            } else
                require(block.u32(true) == unsigned(hdr.ymin) + top, "OpenEXR scanline coordinates");
            if (hdr.deep) {
                deepBlock(block, hdr, w, h, left, top, g, xs, ys, display, budget);
                continue;
            }
            B data = block.take(block.u32(true));
            Size length = decodedSize(hdr, w, h);
            require(!data.empty() && data.size() <= length);
            if (edge &&
                (std::none_of(ys.begin() + top, ys.begin() + top + h, [](int n) { return n >= 0; }) ||
                 ranges[tx].first == ranges[tx].second))
                continue;
            Bytes pixels;
            if (data.size() != length) {
                pixels =
                    unpack(data, hdr, w, h, std::span(xs).subspan(left, w), std::span(ys).subspan(top, h));
                data = pixels;
            } else if (hdr.subsampled) {
                pixels = deinterleave(data, hdr, w, h);
                data = pixels;
            }
            if (hdr.subsampled) {
                auto at = [&](int channel, unsigned x, unsigned y) {
                    auto &c = hdr.channels[channel];
                    Plane p(hdr, c, w, h);
                    return value(data, p.start + p.step * y + x * c.bytes, c.type);
                };
                for (unsigned y = 0; y < h; ++y)
                    if (ys[top + y] >= 0)
                        for (unsigned x = 0; x < w; ++x)
                            if (xs[left + x] >= 0) {
                                auto chroma = [&](int channel) {
                                    auto line = [&](unsigned j) {
                                        auto a = at(channel, x / 2, j);
                                        if (!(x & 1))
                                            return a;
                                        return .5f * (a + at(channel, std::min(x / 2 + 1, w / 2 - 1), j));
                                    };
                                    auto lo = line(y / 2);
                                    return y & 1 ? .5f * (lo + line(std::min(y / 2 + 1, h / 2 - 1))) : lo;
                                };
                                auto l = at(hdr.red, x, y), r = l * (1 + chroma(hdr.ry)),
                                     blue = l * (1 + chroma(hdr.by));
                                auto green = (l - .212639f * r - .072192f * blue) / .715169f;
                                auto a = hdr.alpha < 0 ? 1.f : at(hdr.alpha, x, y),
                                     inv = a > 0 ? 1.f / a : 0.f;
                                hdr.store(display, g.at(xs[left + x], ys[top + y]), r * inv, green * inv,
                                          blue * inv, a);
                            }
                continue;
            }
            auto &rc = hdr.channels[hdr.red];
            auto &gc = hdr.channels[hdr.green];
            auto &bc = hdr.channels[hdr.blue];
            for (unsigned y = 0; y < h; ++y)
                if (ys[top + y] >= 0) {
                    auto row = Size(y) * w * hdr.stride;
                    if (rc.type == 1 && gc.type == 1 && bc.type == 1 && hdr.alpha < 0 && !view.shoulder &&
                        !view.linear && view.exposure == 1 && !hdr.gamut) {
                        static const auto table = [] {
                            std::array<Byte, 65536> lut{};
                            for (unsigned i = 0; i < 32768; ++i)
                                lut[i] = i == 31744 ? 255 : srgb(halfValue(i));
                            return lut;
                        }();
                        auto base = data.data() + row;
                        auto get = [&](const Byte *q) { return table[q[0] | (unsigned(q[1]) << 8)]; };
                        for (unsigned x = 0; x < w; ++x)
                            if (xs[left + x] >= 0) {
                                auto p = g.at(xs[left + x], ys[top + y]);
                                auto q = base + 2 * x;
                                p[0] = get(q + bc.offset * w);
                                p[1] = get(q + gc.offset * w);
                                p[2] = get(q + rc.offset * w);
                                p[3] = 255;
                            }
                        continue;
                    }
                    for (unsigned x = 0; x < w; ++x)
                        if (xs[left + x] >= 0) {
                            auto sample = [&](const Channel &ch) {
                                return value(data, row + ch.offset * w + x * ch.bytes, ch.type);
                            };
                            float a = hdr.alpha < 0 ? 1.f : sample(hdr.channels[hdr.alpha]),
                                  factor = a > 0 ? 1.f / a : 0;
                            hdr.store(display, g.at(xs[left + x], ys[top + y]), sample(rc) * factor,
                                      sample(gc) * factor, sample(bc) * factor, a);
                        }
                }
        }
    });
    return std::move(g.image);
}
} // namespace cpv::pro
namespace cpv {
std::vector<std::string> exr_layers(ProfessionalBytes b) { return pro::layerNames(b); }
} // namespace cpv
