#include "deflate.hpp"
#include "layers.hpp"
#include "png.hpp"
#include <charconv>
#include <map>
#include <string>
namespace cpv::layers {
namespace {
// Use the same directory parser for a memory view and a seekable shell input.
// Only the selected PNGs are read. Entry names are never file-system paths.
struct Archive {
    TiffInput input;
    struct Item {
        unsigned flags, method, crc, size, packed, offset;
    };
    std::map<std::string, Item, std::less<>> entries;
    Size start{}, left = 128ull << 20;
    Bytes read(Size offset, Size n) const {
        require(offset <= input.length && n <= input.length - offset);
        Bytes out(n);
        if (input.read)
            input.read(input.context, offset, out);
        else
            std::copy_n(input.memory.data() + offset, n, out.data());
        return out;
    }
    explicit Archive(TiffInput source) : input(source) {
        require(input.length >= 22);
        auto tail = read(input.length - 22, 22);
        if (le(tail, 0) != 0x06054b50 || le(tail, 20, 2)) {
            auto n = std::min<Size>(input.length, 65557);
            tail = read(input.length - n, n);
        }
        auto end = text(tail).rfind("PK\5\6");
        require(end != Str::npos && end + 22 + le(tail, end + 20, 2) == tail.size() && !le(tail, end + 4));
        unsigned count = le(tail, end + 10, 2), n = le(tail, end + 12);
        start = le(tail, end + 16);
        require(count && count <= 8192 && count == le(tail, end + 8, 2) && n <= 4 * 1024 * 1024 &&
                start + n == input.length - tail.size() + end);
        auto directory = read(start, n);
        Reader reader{directory};
        while (count--) {
            auto rec = reader.take(46);
            require(le(rec, 0) == 0x02014b50);
            auto len = le(rec, 28, 2);
            require(len && len <= 4096);
            auto name = text(reader.take(len));
            Item item{le(rec, 8, 2), le(rec, 10, 2), le(rec, 16), le(rec, 24), le(rec, 20), le(rec, 42)};
            require(entries.emplace(name, item).second);
            reader.take(le(rec, 30, 2) + le(rec, 32, 2));
        }
        require(reader.data.empty());
    }
    Bytes get(Str name, Size limit) {
        auto it = entries.find(name);
        require(it != entries.end());
        auto e = it->second;
        require(!(e.flags & 1) && (!e.method || e.method == 8) && e.size && e.size <= limit &&
                e.size <= left && e.packed <= limit + 65536);
        left -= e.size;
        auto local = read(e.offset, 30);
        require(le(local, 0) == 0x04034b50 && le(local, 8, 2) == e.method && le(local, 26, 2) == name.size());
        require(text(read(Size(e.offset) + 30, name.size())) == name);
        auto p = Size(e.offset) + 30 + name.size() + le(local, 28, 2);
        require(p + e.packed <= start);
        auto data = read(p, e.packed);
        if (e.method)
            data = deflate::inflate_raw(data, e.size);
        require(data.size() == e.size && scene::crc(data) == e.crc);
        return data;
    }
    Str format() {
        if (entries.contains("mimetype") && entries.at("mimetype").size) {
            auto mime = get("mimetype", 128);
            if (text(mime) == "image/openraster")
                return "ORA";
            if (text(mime) == "application/x-krita")
                return "KRA";
        }
        if (entries.contains("maindoc.xml"))
            return "KRA";
        if (entries.contains("stack.xml"))
            return "ORA";
        return {};
    }
};
Str attr(Str tag, Str key, Str def = {}) {
    Size p = 0;
    while ((p = tag.find(key, p)) != Str::npos) {
        auto begin = p;
        p += key.size();
        if (begin && tag[begin - 1] > ' ')
            continue;
        auto j = tag.find_first_not_of(" \t\r\n", p);
        if (j == Str::npos || tag[j] != '=')
            continue;
        j = tag.find_first_not_of(" \t\r\n", j + 1);
        require(j != Str::npos && (tag[j] == '"' || tag[j] == '\''));
        auto end = tag.find(tag[j], j + 1);
        require(end != Str::npos);
        return tag.substr(j + 1, end - j - 1);
    }
    return def;
}
template <class T> T number(Str s) {
    require(!s.empty());
    T v{};
    auto end = s.data() + s.size();
    auto result = std::from_chars(s.data(), end, v);
    require(result.ec == std::errc{} && result.ptr == end && v >= -1000000 && v <= 1000000);
    return v;
}
struct Doc {
    Str format;
    unsigned w, h;
    Bytes xml;
};
Doc document(Archive &a, Str format) {
    bool ora = format == "ORA";
    auto data = a.get(ora ? "stack.xml" : "maindoc.xml", 4 << 20);
    auto s = text(data);
    auto i = s.find(ora ? "<image" : "<IMAGE");
    require(i != Str::npos);
    s.remove_prefix(i);
    s = s.substr(0, s.find('>'));
    int w = number<int>(attr(s, ora ? "w" : "width", "0")),
        h = number<int>(attr(s, ora ? "h" : "height", "0"));
    geometry(w, h);
    return {format, unsigned(w), unsigned(h), std::move(data)};
}
Image png(B b, unsigned edge) {
    require(has_png_signature(b));
    auto w = dword(b, 16), h = dword(b, 20);
    geometry(w, h);
    if (edge && edge <= 1024 && std::max(w, h) > edge * 2 && b.size() > 28 && !b[28] &&
        Size(w) * h >= 1024 * 1024)
        return decode_png_reduced(b, edge);
    if (Size(w) * h >= 16ull << 20) {
        auto result = decode_png_for_display(b);
        require(!result.partial && !result.embedded);
        return std::move(result.image);
    }
    return decode_png(b);
}
// Krita 2 tiles use LZF on channel planes. Literal (flag zero) tiles
// and pre-versioned streams store interleaved pixels.
Bytes tile(B bytes, Size size) {
    Reader r{bytes};
    auto flag = r.byte();
    if (!flag) {
        require(r.data.size() == size);
        return Bytes(r.data.begin(), r.data.end());
    }
    require(flag == 1);
    Bytes out;
    out.reserve(size);
    while (!r.data.empty()) {
        auto code = r.byte();
        if (code < 32) {
            require(code + 1 <= size - out.size());
            auto literal = r.take(code + 1);
            out.insert(out.end(), literal.begin(), literal.end());
        } else {
            unsigned count = code >> 5;
            if (count == 7)
                count += r.byte();
            count += 2;
            unsigned distance = ((code & 31) << 8) + r.byte() + 1;
            require(distance <= out.size() && count <= size - out.size());
            while (count--)
                out.push_back(out[out.size() - distance]);
        }
    }
    require(out.size() == size);
    Bytes pixels(size);
    for (Size i = 0; i < size; ++i)
        pixels[i] = out[(i % (size / 4096)) * 4096 + i / (size / 4096)];
    return pixels;
}
Image krita(Archive &a, const Doc &d, unsigned edge) {
    Canvas canvas(d.w, d.h, edge);
    std::vector<Str> layers;
    auto xml = text(d.xml);
    while (true) {
        auto i = xml.find("<layer ");
        if (i == Str::npos)
            break;
        xml.remove_prefix(i);
        auto end = xml.find('>');
        require(end != Str::npos && end < 65536 && layers.size() < 512);
        layers.push_back(xml.substr(0, end));
        xml.remove_prefix(end + 1);
    }
    require(!layers.empty() && layers.size() * a.entries.size() <= 1000000);
    Budget budget;
    for (auto it = layers.rbegin(); it != layers.rend(); ++it) {
        auto tag = *it;
        require(attr(tag, "nodetype", attr(tag, "layertype")) == "paintlayer" &&
                attr(tag, "hasmask", "0") == "0" && tag.ends_with("/"));
        if (attr(tag, "visible") == "0")
            continue;
        auto color = attr(tag, "colorspacename", "RGBA");
        require(color == "RGBA" || color == "GRAYAF32");
        unsigned step = color == "RGBA" ? 4 : 8;
        auto opacity = number<int>(attr(tag, "opacity", "255"));
        require(opacity >= 0 && opacity <= 255);
        auto mode = blend(attr(tag, "compositeop", "normal"));
        int x = number<int>(attr(tag, "x", "0")), y = number<int>(attr(tag, "y", "0"));
        std::string suffix = "/layers/" + std::string(attr(tag, "filename"));
        auto file = std::find_if(a.entries.begin(), a.entries.end(),
                                 [&](const auto &p) { return p.first.ends_with(suffix); });
        require(file != a.entries.end());
        auto data = a.get(file->first, 64 << 20);
        Reader r{data};
        auto field = [&](char ch) {
            auto t = text(r.data.first(std::min<Size>(r.data.size(), 96)));
            auto pos = t.find(ch);
            require(pos != Str::npos);
            r.take(pos + 1);
            return t.substr(0, pos);
        };
        auto first = field('\n');
        bool modern = first == "VERSION 2";
        Bytes bg(step);
        if (modern) {
            require(field('\n') == "TILEWIDTH 64" && field('\n') == "TILEHEIGHT 64");
            require(field('\n') == (step == 4 ? "PIXELSIZE 4" : "PIXELSIZE 8"));
            first = field('\n');
            require(first.starts_with("DATA "));
            first.remove_prefix(5);
            if (a.entries.contains(file->first + ".defaultpixel"))
                bg = a.get(file->first + ".defaultpixel", step);
        }
        require(bg.size() == step);
        int n = number<int>(first);
        require(n >= 0 && n <= 16384);
        auto put = [&](Byte *dst, B src) {
            if (step == 4)
                std::copy_n(src.data(), 4, dst);
            else {
                dst[0] = dst[1] = dst[2] = srgb(std::bit_cast<float>(le(src, 0)));
                dst[3] = unit(std::bit_cast<float>(le(src, 4)));
            }
        };
        Byte fill[4];
        put(fill, bg);
        if (!n && !fill[3])
            continue;
        budget.use(d.w, d.h);
        if (!n && opacity == 255 && mode == Blend::normal && fill[3] == 255) {
            auto &dst = canvas.image.pixels;
            if (fill[0] == 255 && fill[1] == 255 && fill[2] == 255)
                std::fill(dst.begin(), dst.end(), 255);
            else
                for (Size j = 0; j < dst.size(); j += 4)
                    std::copy_n(fill, 4, &dst[j]);
            continue;
        }
        Canvas layer(d.w, d.h, edge);
        auto &src = layer.image.pixels;
        if (fill[3])
            for (Size j = 0; j < src.size(); j += 4)
                std::copy_n(fill, 4, &src[j]);
        while (n--) {
            budget.use(64, 64);
            int left = x + number<int>(field(',')), top = y + number<int>(field(','));
            Bytes decoded;
            B pixels;
            if (modern) {
                require(field(',') == "LZF");
                auto len = number<int>(field('\n'));
                require(len > 0 && len <= 65536);
                decoded = tile(r.take(len), step * 4096);
                pixels = decoded;
            } else {
                require(field('\n') == "64,64");
                pixels = r.take(step * 4096);
            }
            layer.visit(left, top, 64, 64, [&](Byte *p, unsigned u, unsigned v) {
                put(p, pixels.subspan(step * (v * 64 + u), step));
            });
        }
        for (Size j = 0; j < src.size(); j += 4)
            pixel(&canvas.image.pixels[j], &src[j], opacity, mode);
    }
    return std::move(canvas.image);
}
Image stack(Archive &a, const Doc &doc, unsigned edge) {
    auto xml = text(doc.xml);
    std::vector<Str> tags;
    while (!xml.empty()) {
        auto begin = xml.find('<');
        if (begin == Str::npos)
            break;
        xml.remove_prefix(begin + 1);
        if (xml.starts_with("!--")) {
            auto end = xml.find("-->");
            require(end != Str::npos);
            xml.remove_prefix(end + 3);
            continue;
        }
        auto end = xml.find('>');
        require(end != Str::npos && end < 65536);
        auto tag = xml.substr(0, end);
        xml.remove_prefix(end + 1);
        if (tag.starts_with("layer ") || tag.starts_with("stack") || tag.starts_with("/stack")) {
            require(tags.size() < 4096);
            tags.push_back(tag);
        }
    }
    struct State {
        int x, y;
        unsigned alpha;
    };
    std::vector<State> states{{0, 0, 255}};
    struct Layer {
        Str src;
        State state;
        Blend mode;
    };
    std::vector<Layer> list;
    for (auto tag : tags) {
        if (tag.starts_with("/stack")) {
            require(states.size() > 1);
            states.pop_back();
            continue;
        }
        auto s = states.back();
        s.x += number<int>(attr(tag, "x", "0"));
        s.y += number<int>(attr(tag, "y", "0"));
        auto opacity = number<double>(attr(tag, "opacity", "1"));
        require(opacity >= 0 && opacity <= 1);
        s.alpha = attr(tag, "visibility") == "hidden" ? 0 : mul(s.alpha, unsigned(opacity * 255 + .5));
        if (tag.starts_with("stack")) {
            require(states.size() < 32);
            if (!tag.ends_with("/"))
                states.push_back(s);
        } else if (s.alpha)
            list.push_back({attr(tag, "src"), s, blend(attr(tag, "composite-op", "svg:src-over"))});
    }
    require(states.size() == 1 && !list.empty());
    Canvas canvas(doc.w, doc.h, edge);
    Budget budget;
    for (auto i = list.rbegin(); i != list.rend(); ++i) {
        auto data = a.get(i->src, 64 << 20);
        budget.use(dword(data, 16), dword(data, 20));
        auto im = png(data, 0);
        canvas.place(im, i->state.x, i->state.y, i->state.alpha, i->mode);
    }
    return std::move(canvas.image);
}
std::optional<Image> preview(Archive &a, Str format, unsigned w, unsigned h, unsigned edge) {
    if (!edge)
        return {};
    auto name = format == "ORA" ? "Thumbnails/thumbnail.png" : "preview.png";
    if (!a.entries.contains(name))
        return {};
    try {
        auto data = a.get(name, 4 << 20);
        auto x = dword(data, 16), y = dword(data, 20);
        if (std::max(x, y) < std::min({edge, 128u, std::max(w, h)}) || Size(x) * y > 4 * 1024 * 1024 ||
            std::abs(double(x) * h - double(y) * w) > 2 * std::max(w, h) + .03 * x * h)
            return {};
        return png(data, edge);
    } catch (const std::runtime_error &) {
        return {};
    }
}
} // namespace
std::optional<Quick> archive_thumbnail(TiffInput input, unsigned edge) {
    Archive a(input);
    auto format = a.format();
    if (format.empty())
        return {};
    auto d = document(a, format);
    if (auto im = preview(a, format, d.w, d.h, edge))
        return Quick{std::move(*im), format, d.w, d.h};
    return {};
}
Scene archive(B b) {
    auto a = std::make_shared<Archive>(TiffInput(b));
    auto format = a->format();
    if (format.empty())
        return scene::lottie(b, "dotLottie");
    auto d = document(*a, format);
    Scene s{{format, d.w, d.h}};
    s.preview = format == "KRA" && !a->entries.contains("mergedimage.png") &&
                (text(d.xml).find("hasmask=\"1\"") != Str::npos ||
                 text(d.xml).find("nodetype=\"grouplayer\"") != Str::npos);
    // Some MyPaint archives have a tiny, differently sized placeholder
    // for mergedimage.png. Never substitute that for the document.
    if (format == "ORA" && a->entries.contains("Thumbnails/thumbnail.png") &&
        text(d.xml).find("mypaint:spectral-wgm") != Str::npos) {
        auto merged = a->entries.find("mergedimage.png");
        if (merged == a->entries.end()) s.preview = true;
        else if (merged->second.size <= 65536) {
            auto data = a->get("mergedimage.png", 65536);
            s.preview = dword(data,16)!=d.w || dword(data,20)!=d.h;
        }
    }
    bool usePreview = s.preview;
    s.draw = [a, usePreview, d = std::move(d)](unsigned, unsigned edge) {
        a->left = 128ull << 20;
        if (auto im = preview(*a, d.format, d.w, d.h, edge))
            return std::move(*im);
        if (a->entries.contains("mergedimage.png")) {
            try {
                auto data = a->get("mergedimage.png", 64 << 20);
                require(dword(data, 16) == d.w && dword(data, 20) == d.h);
                return png(data, edge);
            } catch (const std::runtime_error &) {
            }
        }
        if (d.format == "KRA" && !usePreview)
            return krita(*a, d, edge);
        if (usePreview)
            return png(a->get(d.format == "ORA" ? "Thumbnails/thumbnail.png" : "preview.png", 4 << 20), edge);
        return stack(*a, d, edge);
    };
    return s;
}
} // namespace cpv::layers
