#include "deflate.hpp"
#include "layers.hpp"
#include "png.hpp"
#include <charconv>
#include <map>
namespace cpv::layers {
namespace {
// A bounded reader for the inert numeric and string fields used in PDN3.
// No runtime type loading, object activation or callback interpretation.
struct Property {
    unsigned opacity = 255, ref{}, mode{};
    bool visible = true;
};
struct Records {
    Reader r;
    struct Type {
        Str name;
        std::vector<Str> fields;
        std::vector<unsigned> kinds;
    };
    std::map<unsigned, Type> types;
    std::map<unsigned, unsigned> modes;
    std::vector<Property> props;
    unsigned items{};
    unsigned u() { return r.u32(true); }
    Str str() {
        unsigned n = 0;
        for (unsigned shift = 0; shift < 28; shift += 7) {
            auto a = r.byte();
            n |= (a & 127) << shift;
            if (!(a & 128))
                return text(r.take(n));
        }
        fail("PDN string");
    }
    unsigned prim(unsigned k) {
        constexpr unsigned width[]{0, 1, 1, 0, 0, 0, 8, 2, 4, 8, 1, 4, 8, 8, 2, 4, 8};
        require(k < std::size(width) && width[k]);
        auto b = r.take(width[k]);
        return le(b, 0, std::min(4u, width[k]));
    }
    void extra(unsigned kind, unsigned &subtype) {
        require(kind <= 7);
        if (kind == 0 || kind == 7)
            subtype = r.byte();
        if (kind == 3 || kind == 4)
            str();
        if (kind == 4)
            u();
    }
    unsigned record(unsigned depth, unsigned &repeat) {
        require(depth < 32 && ++items <= 200000);
        auto tag = r.byte();
        while (tag == 12) {
            u();
            str();
            tag = r.byte();
        }
        if (tag == 10)
            return 0;
        if (tag == 13 || tag == 14) {
            repeat = tag == 13 ? r.byte() : u();
            require(repeat > 0);
            return 0;
        }
        if (tag == 8)
            return prim(r.byte());
        if (tag == 9)
            return u();
        auto id = u();
        if (tag == 6) {
            str();
            return id;
        }
        if (tag == 7 || (tag >= 15 && tag <= 17)) {
            unsigned n = 1, kind = tag == 15 ? 0 : 2, sub = 0;
            if (tag == 7) {
                require(r.byte() <= 2);
                auto rank = u();
                require(rank && rank <= 8);
                for (unsigned i = 0; i < rank; ++i) {
                    auto v = u();
                    require(v <= 16777216 && Size(n) * v <= 16777216);
                    n *= v;
                }
                kind = r.byte();
                extra(kind, sub);
            } else {
                n = u();
                if (!kind)
                    sub = r.byte();
            }
            if (!kind && sub == 2)
                r.take(n);
            else {
                require(n <= 200000);
                while (n) {
                    unsigned count = 1;
                    if (kind)
                        record(depth + 1, count);
                    else
                        prim(sub);
                    require(count <= n);
                    n -= count;
                }
            }
            return id;
        }
        require(tag == 1 || tag == 4 || tag == 5, "PDN record type");
        auto ref = id;
        if (tag == 1)
            ref = u();
        else {
            require(types.size() < 8192);
            Type t;
            t.name = str();
            auto n = u();
            require(n <= 256);
            for (unsigned i = 0; i < n; ++i)
                t.fields.push_back(str());
            auto entries = r.take(n);
            for (auto k : entries) {
                unsigned extraType = 0;
                extra(k, extraType);
                t.kinds.push_back(k ? 0 : extraType);
            }
            if (tag == 5)
                u();
            require(types.emplace(id, std::move(t)).second);
        }
        auto entry = types.find(ref);
        require(entry != types.end());
        auto &type = entry->second;
        Property p;
        for (unsigned i = 0; i < type.fields.size(); ++i) {
            unsigned count = 1;
            auto value = type.kinds[i] ? prim(type.kinds[i]) : record(depth + 1, count);
            require(count == 1);
            auto field = type.fields[i];
            if (field == "opacity")
                p.opacity = value;
            if (field == "visible")
                p.visible = value != 0;
            if (field == "blendMode")
                p.ref = value;
            if (field == "value__" && type.name == "PaintDotNet.LayerBlendMode")
                modes[id] = value;
        }
        if (type.name == "PaintDotNet.Layer+LayerProperties")
            props.push_back(p);
        return id;
    }
    explicit Records(B b) : r{b} {
        require(r.u16(true) == 256 && r.byte() == 0);
        r.take(16);
        while (!r.data.empty() && r.data.front() != 11) {
            unsigned n = 1;
            record(0, n);
        }
        require(r.byte() == 11);
        for (auto &p : props) {
            require(p.opacity <= 255);
            if (p.ref) {
                auto i = modes.find(p.ref);
                require(i != modes.end());
                p.mode = i->second;
            }
        }
    }
};
Str attribute(Str xml, Str key) {
    auto i = xml.find(key);
    require(i != Str::npos);
    xml.remove_prefix(i + key.size());
    auto n = xml.find('"');
    require(n != Str::npos);
    return xml.substr(0, n);
}
unsigned integer(Str xml, Str key) {
    auto value = attribute(xml, key);
    unsigned n = 0;
    auto result = std::from_chars(value.data(), value.data() + value.size(), n);
    require(result.ec == std::errc{} && result.ptr == value.data() + value.size());
    return n;
}
Bytes thumb(Str xml) {
    auto data = attribute(xml, "<thumb png=\"");
    require(data.size() <= 4 * 1024 * 1024);
    constexpr Str codes = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    Bytes out;
    out.reserve(data.size() * 3 / 4);
    unsigned bits = 0, value = 0;
    for (auto c : data) {
        if (c == '=')
            break;
        auto i = codes.find(c);
        require(i != Str::npos);
        bits += 6;
        value = value * 64 + unsigned(i);
        if (bits >= 8) {
            bits -= 8;
            out.push_back(Byte(value >> bits));
        }
    }
    require(has_png_signature(out) && Size(dword(out, 16)) * dword(out, 20) <= 4 * 1024 * 1024);
    return out;
}
struct Document {
    Str xml;
    unsigned w, h, count;
    Records records;
    explicit Document(B b)
        : xml(text(part(b, 7, le(b, 4, 3)))), w(integer(xml, "width=\"")), h(integer(xml, "height=\"")),
          count(integer(xml, "layers=\"")), records(b.subspan(7 + xml.size())) {
        geometry(w, h);
        require(xml.starts_with("<pdnImage ") && count && count <= 2048 && records.props.size() == count);
        require(Size(w) * h * count <= 256ull << 20);
    }
    Image draw(unsigned edge) const {
        if (edge) {
            try {
                auto png = thumb(xml);
                if (std::max(dword(png, 16), dword(png, 20)) >= std::min(128u, edge))
                    return decode_png(png);
            } catch (const std::runtime_error &) {
            }
        }
        constexpr Blend map[]{Blend::normal,     Blend::multiply, Blend::add,     Blend::burn,
                              Blend::dodge,      Blend::reflect,  Blend::glow,    Blend::overlay,
                              Blend::difference, Blend::negation, Blend::lighten, Blend::darken,
                              Blend::screen,     Blend::bitxor_};
        Reader r = records.r;
        Canvas dst(w, h, edge);
        Size total = Size(w) * h * 4;
        for (auto &p : records.props) {
            auto type = r.byte(), width = r.u32();
            require(type < 2 && width && width <= 64u << 20);
            Size n = (total + width - 1) / width;
            require(n <= 65536);
            std::vector<Byte> seen(n);
            bool visible = p.visible && p.opacity;
            Image im{w, h, Bytes(visible ? total : 0)};
            for (unsigned j = 0; j < n; ++j) {
                auto i = r.u32();
                auto src = r.take(r.u32());
                require(i < n && !seen[i]);
                seen[i] = 1;
                if (!visible)
                    continue;
                Size pos = Size(i) * width, len = std::min<Size>(width, total - pos);
                Bytes data;
                if (type == 0) {
                    data = deflate::inflate_gzip(src, len);
                    src = data;
                }
                require(src.size() == len);
                std::copy(src.begin(), src.end(), im.pixels.begin() + pos);
            }
            if (visible) {
                require(p.mode < std::size(map));
                dst.place(im, 0, 0, p.opacity, map[p.mode]);
            }
        }
        return std::move(dst.image);
    }
};
} // namespace
Quick pdn_thumbnail(B prefix){
    auto xml=text(part(prefix,7,le(prefix,4,3)));
    require(xml.starts_with("<pdnImage "));
    auto width=integer(xml,"width=\""),height=integer(xml,"height=\"");
    geometry(width,height);
    return {decode_png(thumb(xml)),"PDN",width,height};
}
Scene pdn(B b) {
    try {
        auto doc = std::make_shared<Document>(b);
        Scene s{{"PDN", doc->w, doc->h}};
        s.projection=std::make_shared<Scene::Projection>(Scene::Projection::layers);
        s.draw = [doc,source=s.projection](unsigned, unsigned edge) {
            try{return doc->draw(edge);}
            catch(const std::runtime_error&){
                auto image=decode_png(thumb(doc->xml));
                if(!edge)*source=Scene::Projection::thumbnail;
                return image;
            }
        };
        return s;
    } catch (const std::runtime_error &) {
        auto xml = text(part(b, 7, le(b, 4, 3)));
        require(xml.starts_with("<pdnImage "));
        auto png = thumb(xml);
        Scene s{{"PDN", dword(png, 16), dword(png, 20)}};
        s.preview = true;
        s.draw = [data = std::move(png)](unsigned, unsigned) { return decode_png(data); };
        return s;
    }
}
} // namespace cpv::layers
