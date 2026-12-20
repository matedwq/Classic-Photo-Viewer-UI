#include "deflate.hpp"
#include "jpeg.hpp"
#include "layers.hpp"
#include "png.hpp"
#include <map>

namespace cpv::layers {
namespace {
Image picture(B b, unsigned edge) {
    if (has_png_signature(b)) {
        geometry(dword(b, 16), dword(b, 20));
        if (edge && edge <= 1024 && Size(dword(b, 16)) * dword(b, 20) >= 1024 * 1024 && b.size() > 28 &&
            !b[28] && std::max(dword(b, 16), dword(b, 20)) > 2 * edge)
            return decode_png_reduced(b, edge);
        return decode_png(b);
    }
    return decode_jpeg(b);
}
// CLIP has a read-only SQLite image. Read only ordinary table pages, never
// interpret SQL, extension data or serialized application objects.
struct Catalog {
    B data;
    unsigned size{}, usable{}, pages{}, visited{};
    Size allowance = 64ull << 20;
    explicit Catalog(B file) : data(file) {
        require(match(data, "SQLite format 3") && data.size() >= 100);
        size = word(data, 16);
        if (size == 1)
            size = 65536;
        require(size >= 512 && std::has_single_bit(size) && size > data[20] + 480u &&
                data.size() % size == 0);
        usable = size - data[20];
        pages = unsigned(data.size() / size);
    }
    B page(unsigned id) {
        require(id && id <= pages && ++visited <= pages + 8);
        return part(data, Size(id - 1) * size, usable);
    }
    static Size var(Reader &r) {
        Size n = 0;
        for (unsigned k = 0; k < 8; ++k) {
            auto v = r.byte();
            n = n * 128 + (v & 127);
            if (v < 128)
                return n;
        }
        return n * 256 + r.byte();
    }
    static Size length(Size type) {
        if (type < 12)
            return std::array<unsigned, 12>{0, 1, 2, 3, 4, 6, 8, 8, 0, 0, 0, 0}[type];
        return (type - 12) / 2;
    }
    static unsigned number(Size type, B bytes) {
        if (type == 8 || type == 9)
            return unsigned(type - 8);
        require(type >= 1 && type <= 4);
        unsigned n = 0;
        for (auto v : bytes)
            n = 256 * n + v;
        return n;
    }
    Bytes payload(Reader cell) {
        Size n = var(cell);
        var(cell);
        require(n && n <= allowance);
        allowance -= n;
        auto local = n;
        if (n > usable - 35) {
            unsigned low = (usable - 12) * 32 / 255 - 23;
            local = low + (n - low) % (usable - 4);
            if (local > usable - 35)
                local = low;
        }
        auto body = cell.take(local);
        Bytes out;
        out.reserve(n);
        out.insert(out.end(), body.begin(), body.end());
        if (local != n) {
            auto next = cell.u32();
            while (out.size() != n) {
                Reader overflow{page(next)};
                next = overflow.u32();
                auto part = overflow.take(std::min<Size>(usable - 4, n - out.size()));
                out.insert(out.end(), part.begin(), part.end());
            }
            require(!next);
        }
        return out;
    }
    unsigned root{};
    Bytes image;
    void walk(unsigned id, bool schema, unsigned depth = 0) {
        require(depth < 12);
        auto p = page(id);
        auto start = id == 1 ? 100u : 0u;
        unsigned kind = p[start], n = word(p, start + 3);
        require(kind == 13 || kind == 5);
        for (unsigned i = 0; i < n; ++i) {
            unsigned at = word(p, start + (kind == 5 ? 12 : 8) + i * 2);
            require(at < p.size());
            Reader cell{p.subspan(at)};
            if (kind == 5)
                walk(cell.u32(), schema, depth + 1);
            else {
                auto bytes = payload(cell);
                Reader header{bytes};
                Size len = var(header);
                require(len <= bytes.size() && len >= bytes.size() - header.data.size());
                header.data = header.data.first(len - (bytes.size() - header.data.size()));
                Reader values{B(bytes).subspan(len)};
                std::array<B, 7> cols{};
                std::array<Size, 7> types{};
                for (unsigned c = 0; c < 7 && !header.data.empty(); ++c) {
                    types[c] = var(header);
                    cols[c] = values.take(length(types[c]));
                }
                if (schema && text(cols[0]) == "table" && text(cols[1]) == "CanvasPreview")
                    root = number(types[3], cols[3]);
                if (!schema && has_png_signature(cols[6]) &&
                    number(types[4], cols[4]) == dword(cols[6], 16) &&
                    number(types[5], cols[5]) == dword(cols[6], 20))
                    image.assign(cols[6].begin(), cols[6].end());
            }
            if (schema ? root != 0 : !image.empty())
                return;
        }
        if (kind == 5)
            walk(dword(p, start + 8), schema, depth + 1);
    }
};
Scene clip(B b) {
    require(b.size() >= 64 && match(b.subspan(24), "CHNKHead"));
    Reader r{b.subspan(48)};
    auto pos = r.u64();
    require(pos <= b.size() && match(b.subspan(pos), "CHNKSQLi"));
    Reader db{b.subspan(pos + 8)};
    Catalog catalog(db.take(db.u64()));
    catalog.walk(1, true);
    catalog.walk(catalog.root, false);
    auto &raw = catalog.image;
    unsigned w = dword(raw, 16), h = dword(raw, 20);
    geometry(w, h);
    Scene s{{"CLIP", w, h}};
    s.preview = true;
    s.draw = [data = std::move(raw)](unsigned, unsigned edge) { return picture(data, edge); };
    return s;
}
Scene affinity(B b) {
    auto at = text(b).find(Str("\xff\xff\xff\xffThmb", 8));
    require(at != Str::npos);
    auto n = le(b, at + 24);
    require(n <= 16u << 20 && le(b, at + 12) == n + 13 && le(b, at + 28, 1) == 1);
    auto png = part(b, at + 29, n);
    require(has_png_signature(png));
    unsigned w = dword(png, 16), h = dword(png, 20);
    geometry(w, h);
    Scene s{{"Affinity Photo", w, h}};
    s.preview = true;
    s.draw = [png](unsigned, unsigned edge) { return picture(png, edge); };
    return s;
}
struct Block {
    unsigned id;
    B data;
    explicit Block(Reader &r) {
        require(r.u32(true) == 0x004b427e);
        id = r.u16(true);
        data = r.take(r.u32(true));
    }
};
struct Psp {
    unsigned w{}, h{}, depth{}, compression{};
    B palette, composite, bank, preview, full;
    explicit Psp(B b) {
        Reader r{b};
        r.take(32);
        auto version = r.u16(true);
        r.u16(true);
        require(version >= 4 && version <= 40);
        for (unsigned k = 0; !r.data.empty() && k < 2048; ++k) {
            Block block(r);
            auto v = block.data;
            if (block.id == 0) {
                w = le(v, 4);
                h = le(v, 8);
                geometry(w, h);
                depth = le(v, 23, 2);
                compression = le(v, 21, 2);
            }
            if (block.id == 2)
                palette = part(v, le(v, 0), 4ull * le(v, 4));
            if (block.id == 3)
                bank = v;
            if (block.id == 16) {
                Reader grouped{v};
                grouped.take(le(grouped.data, 0));
                for (unsigned i = 0; !grouped.data.empty() && i < 1024; ++i) {
                    Block item(grouped);
                    if (item.id == 18 && (le(item.data, 12, 2) == 5 || le(item.data, 12, 2) == 8)) {
                        auto photo = part(item.data, le(item.data, 0), le(item.data, 4));
                        if (le(item.data, 12, 2) == 5)
                            preview = photo;
                        else
                            full = photo;
                    }
                    if (item.id == 9)
                        composite = item.data;
                }
            }
        }
        geometry(w, h);
    }
    Image channels(B data, unsigned width, unsigned height) {
        Reader r{data};
        auto header = r.take(le(r.data, 0));
        unsigned count = le(header, 6, 2);
        require(count > 0 && count <= 8);
        Size n = Size(width) * height;
        Image im{width, height, Bytes(n * 4, 255)};
        unsigned colors = 0;
        while (count--) {
            Block block(r);
            require(block.id == 5);
            Reader plane{block.data};
            auto head = plane.take(le(plane.data, 0));
            auto channel = le(head, 14, 2), kind = le(head, 12, 2);
            // PSP stores the combined RGB size even in a single channel record.
            unsigned size = unsigned(n) * (depth == 48 && channel ? 2 : 1);
            require(le(head, 8) == size || le(head, 8) == size * 3);
            auto bytes = plane.take(le(head, 4));
            Bytes decoded;
            if (compression == 2) {
                decoded = deflate::inflate_zlib(bytes, size);
                bytes = decoded;
            }
            if (compression == 1) {
                Reader stream{bytes};
                decoded.reserve(size);
                while (decoded.size() < size) {
                    auto run = stream.byte();
                    unsigned length = run & 127;
                    require(length && length <= size - decoded.size());
                    if (run & 128)
                        decoded.insert(decoded.end(), length, Byte(stream.byte()));
                    else {
                        auto chunk = stream.take(length);
                        decoded.insert(decoded.end(), chunk.begin(), chunk.end());
                    }
                }
                bytes = decoded;
            }
            require(bytes.size() == size && channel <= 3);
            bool mask = kind == 1 || kind == 9;
            if (!mask)
                colors |= channel ? (1u << (channel - 1)) : 7u;
            for (Size i = 0; i < n; ++i) {
                Byte v = size == n ? bytes[i] : Byte((le(bytes, i * 2, 2) + 128) / 257);
                auto p = im.pixels.data() + i * 4;
                if (mask)
                    p[3] = v;
                else if (channel)
                    p[3 - channel] = v;
                else if (!palette.empty()) {
                    auto rgb = part(palette, 4 * v, 4);
                    for (unsigned c = 0; c < 3; ++c)
                        p[c] = rgb[c];
                } else
                    p[0] = p[1] = p[2] = v;
            }
        }
        require(colors == 7);
        return im;
    }
    Image draw(unsigned edge) {
        if (edge && !preview.empty()) {
            try {
                return picture(preview, edge);
            } catch (const std::runtime_error &) {
            }
        }
        if (!composite.empty())
            return channels(composite, w, h);
        Canvas dst(w, h, edge);
        Budget budget;
        Reader r{bank};
        bool any = false;
        for (unsigned k = 0; !r.data.empty() && k < 2048; ++k) {
            Block block(r);
            require(block.id == 4);
            Reader data{block.data};
            auto meta = data.take(le(data.data, 0));
            auto i = 6u + le(meta, 4, 2);
            require(i + 36 <= meta.size());
            if (!(meta[i + 35] & 1) || !meta[i + 33])
                continue;
            require(meta[i] == 1 && meta[i + 34] == 0, "Unsupported PSP layer");
            int x = coord(le(meta, i + 17)), y = coord(le(meta, i + 21));
            int width = coord(le(meta, i + 25)) - x, height = coord(le(meta, i + 29)) - y;
            if (!width || !height)
                continue;
            budget.use(width, height);
            x += coord(le(meta, i + 1));
            y += coord(le(meta, i + 5));
            while (data.data.size() >= 10 && le(data.data, 0) == 0x004b427e) {
                Block extension(data);
                require(extension.id == 33);
            }
            auto image = channels(data.data, width, height);
            dst.place(image, x, y, meta[i + 33]);
            any = true;
        }
        require(any);
        return std::move(dst.image);
    }
};
Scene psp(B b) {
    Psp p(b);
    Scene s{{"PSPIMAGE", p.w, p.h}};
    if (p.composite.empty() && !p.full.empty()) {
        s.preview = true;
        s.draw = [p](unsigned, unsigned edge) { return picture(edge ? p.preview : p.full, edge); };
    } else
        s.draw = [p](unsigned, unsigned edge) mutable { return p.draw(edge); };
    return s;
}
} // namespace
Scene pdn(B);
Scene paint(B b) {
    if (match(b, "CSFCHUNK"))
        return clip(b);
    if (match(b, "PDN3"))
        return pdn(b);
    if (match(b, "Paint Shop Pro Image File"))
        return psp(b);
    return affinity(b);
}
} // namespace cpv::layers
