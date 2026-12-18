#include "deflate.hpp"
#include "professional_internal.hpp"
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
};
struct Header {
    unsigned w{}, h{}, tw{}, th{}, levelMode{}, codec = 255, stride{}, rows{}, depth{};
    int ymin{};
    int red = -1, green = -1, blue = -1, alpha = -1;
    std::vector<Channel> channels;
    B offsets;
    bool gray = false;
    void layout(B data) {
        Reader list{data};
        require(channels.empty());
        while (true) {
            auto key = name(list);
            if (key.empty())
                break;
            require(channels.size() < 64, "OpenEXR channel budget");
            for (auto &c : channels)
                require(c.name != key, "Duplicate OpenEXR channel");
            unsigned type = list.u32(true);
            list.take(4);
            require(type <= 2 && list.u32(true) == 1 && list.u32(true) == 1,
                    "OpenEXR subsampled or unsupported channel");
            unsigned size = type == 1 ? 2 : 4;
            channels.push_back({key, type, size, stride});
            stride += size;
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
            red = find(prefix, "R");
            green = find(prefix, "G");
            blue = find(prefix, "B");
            alpha = find(prefix, "A");
            if (red >= 0 && green >= 0 && blue >= 0)
                return true;
            int y = find(prefix, "Y");
            if (y < 0 && channels.size() == 1)
                y = 0;
            if (y < 0)
                return false;
            gray = true;
            red = green = blue = y;
            return true;
        };
        if (!select("")) {
            for (auto &c : channels)
                if (c.name.ends_with(".R") && select(c.name.substr(0, c.name.size() - 1)))
                    break;
        }
        require(red >= 0 && green >= 0 && blue >= 0, "OpenEXR needs RGB or luminance");
        depth = 8 * std::max({channels[red].bytes, channels[green].bytes, channels[blue].bytes});
    }
    explicit Header(B b) {
        Reader r{b};
        r.take(4);
        auto version = r.u32(true);
        require((version & ~0x600u) == 2, "OpenEXR deep, multipart or unknown version");
        bool tiled = version & 512;
        for (unsigned i = 0;; ++i) {
            require(i < 2048, "OpenEXR attribute budget");
            auto key = name(r);
            if (key.empty())
                break;
            auto type = name(r);
            auto data = r.take(r.u32(true));
            if (key == "dataWindow") {
                require(!w && type == "box2i" && data.size() == 16);
                auto number = [&](unsigned pos) { return std::bit_cast<int>(dword(data, pos, true)); };
                ymin = number(4);
                auto width = std::int64_t(number(8)) - number(0) + 1,
                     height = std::int64_t(number(12)) - ymin + 1;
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
                require(tiled && !tw && data.size() == 9 && type == "tiledesc");
                tw = dword(data, 0, true);
                th = dword(data, 4, true);
                levelMode = data[8];
                require(tw && th && tw <= 300000 && th <= 300000 && (levelMode & ~19u) == 0 &&
                        (levelMode & 3) != 3);
            } else if (key == "type")
                require(match(data, tiled ? "tiledimage" : "scanlineimage"), "OpenEXR part type");
        }
        require(w && h && stride && tiled == bool(tw) && codec <= 5,
                "Unsupported OpenEXR compression or incomplete header");
        require(Size(w) * h * stride <= 512ull * 1024 * 1024, "OpenEXR sample budget");
        rows = std::array<unsigned, 6>{1, 1, 1, 16, 32, 16}[codec];
        offsets = r.data;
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
    auto data = huffman(r.data, Size(w) * h * hdr.stride / 2);
    Bytes out(2 * data.size());
    Size base = 0;
    for (auto &c : hdr.channels) {
        unsigned step = c.bytes / 2;
        for (unsigned i = 0; i < step; ++i)
            inverse_wavelet(data.data() + base + i, w, h, step, lut.size() <= 16384);
        for (unsigned y = 0; y < h; ++y) {
            auto row = Size(w) * (y * hdr.stride + c.offset);
            for (unsigned i = 0; i < step * w; ++i) {
                auto idx = data[base++];
                require(idx < lut.size(), "OpenEXR PIZ value");
                out[row + 2 * i] = Byte(lut[idx]);
                out[row + 2 * i + 1] = Byte(lut[idx] >> 8);
            }
        }
    }
    return out;
}
Bytes unpack(B encoded, const Header &hdr, unsigned w, unsigned h) {
    Size length = Size(w) * h * hdr.stride;
    require(length <= 64u * 1024 * 1024 && encoded.size() < length && hdr.codec, "OpenEXR block length");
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
    Bytes bytes;
    if (hdr.codec == 1) {
        Reader r{encoded};
        bytes.reserve(length);
        while (!r.data.empty()) {
            auto code = r.byte(), n = code >= 128 ? 256 - code : code + 1;
            require(n <= length - bytes.size(), "OpenEXR run overflow");
            if (code < 128)
                bytes.insert(bytes.end(), n, Byte(r.byte()));
            else {
                auto chunk = r.take(n);
                bytes.insert(bytes.end(), chunk.begin(), chunk.end());
            }
        }
        require(bytes.size() == length);
    } else
        bytes = deflate::inflate_zlib(encoded, length);
    Bytes out(length);
    unsigned sum = 128;
    for (Size i = 0; i < length; ++i) {
        sum += bytes[i] - 128u;
        Size half = (length + 1) / 2;
        out[i < half ? 2 * i : 2 * (i - half) + 1] = Byte(sum);
    }
    return out;
}
} // namespace
Image exr(B b, ProfessionalInfo &info, bool render, unsigned edge) {
    Header hdr(b);
    info = {"EXR",
            std::array<Str, 6>{"Uncompressed", "RLE", "ZIPS", "ZIP", "PIZ", "PXR24"}[hdr.codec],
            hdr.gray ? "Linear luminance" : "Linear RGB",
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
    require(hdr.codec != 4 || chunks <= 8192, "OpenEXR PIZ table budget");
    Size minOffset = b.size() - offsets.data.size() + chunks * 8;
    Grid g(width, height, edge);
    auto xs = Grid::inverse(width, g.image.width), ys = Grid::inverse(height, g.image.height);
    for (unsigned ty = 0; ty < ny; ++ty)
        for (unsigned tx = 0; tx < nx; ++tx) {
            auto offset = offsets.u64(true);
            require(offset >= minOffset && offset < b.size(), "OpenEXR chunk offset");
            Reader block{b.subspan(offset)};
            unsigned left = tx * tw, top = ty * th;
            unsigned w = std::min(tw, width - left), h = std::min(th, height - top);
            if (hdr.tw) {
                require(block.u32(true) == tx && block.u32(true) == ty && block.u32(true) == level &&
                            block.u32(true) == level,
                        "OpenEXR tile coordinates");
            } else
                require(block.u32(true) == unsigned(hdr.ymin) + top, "OpenEXR scanline coordinates");
            B data = block.take(block.u32(true));
            Size length = Size(w) * h * hdr.stride;
            require(!data.empty() && data.size() <= length);
            if (edge &&
                (std::none_of(ys.begin() + top, ys.begin() + top + h, [](int n) { return n >= 0; }) ||
                 std::none_of(xs.begin() + left, xs.begin() + left + w, [](int n) { return n >= 0; })))
                continue;
            Bytes pixels;
            if (data.size() != length) {
                pixels = unpack(data, hdr, w, h);
                data = pixels;
            }
            for (unsigned y = 0; y < h; ++y)
                if (ys[top + y] >= 0) {
                    auto row = Size(y) * w * hdr.stride;
                    for (unsigned x = 0; x < w; ++x)
                        if (xs[left + x] >= 0) {
                            auto sample = [&](int index) {
                                auto &ch = hdr.channels[index];
                                return value(data, row + ch.offset * w + x * ch.bytes, ch.type);
                            };
                            float a = hdr.alpha < 0 ? 1.f : sample(hdr.alpha), factor = a > 0 ? 1.f / a : 0;
                            auto p = g.at(xs[left + x], ys[top + y]);
                            p[0] = srgb(sample(hdr.blue) * factor);
                            p[1] = srgb(sample(hdr.green) * factor);
                            p[2] = srgb(sample(hdr.red) * factor);
                            p[3] = unit(a);
                        }
                }
        }
    return std::move(g.image);
}
} // namespace cpv::pro
