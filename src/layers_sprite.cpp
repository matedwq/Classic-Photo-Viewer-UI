#include "deflate.hpp"
#include "layers.hpp"
#include <map>
namespace cpv::layers {
namespace {
using Color = std::array<Byte, 4>;
struct Layer {
    bool visible, background;
    unsigned alpha, kind, mode, tileset{};
    std::vector<unsigned> parents;
};
struct Cel {
    unsigned layer, opacity, type, w{}, h{};
    int x, y, z;
    B data;
};
struct Tiles {
    unsigned flags, count, w, h;
    B data;
    Bytes bytes;
};
struct Frame {
    unsigned duration;
    std::vector<Cel> cels;
    std::array<Color, 256> palette{};
};
struct Sprite {
    std::vector<Frame> frames;
    std::vector<Layer> layers;
    std::vector<Tiles> sets;
    unsigned w, h, channels, key;
    Size cache{};
    Sprite(B b) {
        Reader r{b};
        auto header = r.take(128);
        unsigned count = le(header, 6, 2);
        require(count && count <= 16384);
        frames.reserve(count);
        w = le(header, 8, 2);
        h = le(header, 10, 2);
        geometry(w, h);
        auto depth = le(header, 12, 2);
        require(depth == 8 || depth == 16 || depth == 32);
        channels = depth / 8;
        key = header[28];
        bool opacity = (le(header, 14) & 1) != 0;
        bool isolate = (le(header,14)&2)!=0;
        std::vector<unsigned> groups;
        unsigned chunks = 0;
        bool modern = false;
        for (unsigned i = 0; i < count; ++i) {
            auto n = r.u32(true);
            require(n >= 16);
            Reader fr{r.take(n - 4)};
            require(fr.u16(true) == 0xf1fa);
            auto old = fr.u16(true);
            Frame f{fr.u16(true), {}, {}};
            if (!f.duration)
                f.duration = std::max(1u, le(header, 18, 2));
            if (i)
                f.palette = frames.back().palette;
            fr.take(2);
            auto total = fr.u32(true);
            if (!total)
                total = old;
            require(total <= 262144 - chunks);
            chunks += total;
            for (unsigned j = 0; j < total; ++j) {
                auto size = fr.u32(true);
                require(size >= 6);
                Reader c{fr.take(size - 4)};
                auto tag = c.u16(true);
                if (tag == 0x2004) {
                    unsigned flags = c.u16(true), kind = c.u16(true), level = c.u16(true);
                    require(!i && level <= groups.size() && kind <= 2 && layers.size() < 4096);
                    groups.resize(level);
                    c.take(4);
                    auto mode = c.u16(true);
                    auto alpha = c.byte();
                    c.take(3);
                    c.take(c.u16(true));
                    auto enabled = (flags & 1) && (groups.empty() || layers[groups.back()].visible);
                    if (!opacity)
                        alpha = 255;
                    if (!isolate && !groups.empty())
                        alpha = mul(alpha, layers[groups.back()].alpha);
                    require(!isolate||groups.size()<24);
                    layers.push_back({enabled, bool(flags & 8), alpha, kind, mode,
                                      kind == 2 ? c.u32(true) : 0, isolate?groups:std::vector<unsigned>{}});
                    if(kind==1)groups.push_back(unsigned(layers.size()-1));
                } else if (tag == 0x2005) {
                    auto id = c.u16(true);
                    require(id < layers.size());
                    int x = std::int16_t(c.u16(true)), y = std::int16_t(c.u16(true));
                    auto a = c.byte(), type = c.u16(true);
                    int z = std::int16_t(c.u16(true));
                    c.take(5);
                    Cel cel{id, a, type, 0, 0, x, y, z, {}};
                    if (type == 1) {
                        auto link = c.u16(true);
                        require(link < i);
                        auto &src = frames[link].cels;
                        auto it =
                            std::find_if(src.begin(), src.end(), [&](auto &v) { return v.layer == id; });
                        require(it != src.end());
                        cel.type = it->type;
                        cel.w = it->w;
                        cel.h = it->h;
                        cel.data = it->data;
                    } else {
                        require(type == 0 || type == 2 || type == 3);
                        cel.w = c.u16(true);
                        cel.h = c.u16(true);
                        geometry(cel.w, cel.h);
                        cel.data = c.data;
                    }
                    f.cels.push_back(cel);
                } else if (tag == 0x2019) {
                    modern = true;
                    c.u32(true);
                    auto from = c.u32(true), to = c.u32(true);
                    require(from <= to && to < 65536);
                    c.take(8);
                    for (unsigned k = from; k <= to; ++k) {
                        auto flags = c.u16(true);
                        auto v = c.take(4);
                        if (k < 256)
                            f.palette[k] = {v[2], v[1], v[0], v[3]};
                        if (flags & 1)
                            c.take(c.u16(true));
                    }
                } else if ((tag == 4 || tag == 11) && !modern) {
                    auto packets = c.u16(true);
                    unsigned k = 0;
                    while (packets--) {
                        k += c.byte();
                        auto num = c.byte();
                        if (!num)
                            num = 256;
                        require(k + num <= 256);
                        while (num--) {
                            auto v = c.take(3);
                            auto col = [&](unsigned m) { return tag == 4 ? v[m] : Byte(v[m] * 255 / 63); };
                            f.palette[k++] = {col(2), col(1), col(0), 255};
                        }
                    }
                } else if (tag == 0x2023) {
                    c.u32(true);
                    Tiles tiles{c.u32(true), c.u32(true), c.u16(true), c.u16(true), {}, {}};
                    c.take(16);
                    c.take(c.u16(true));
                    if (tiles.flags & 1)
                        c.take(8);
                    if (tiles.flags & 2)
                        tiles.data = c.take(c.u32(true));
                    sets.push_back(std::move(tiles));
                }
            }
            std::stable_sort(f.cels.begin(), f.cels.end(), [](auto &a, auto &b) {
                auto x = int(a.layer) + a.z, y = int(b.layer) + b.z;
                return x == y ? a.z < b.z : x < y;
            });
            frames.push_back(std::move(f));
        }
        require(!layers.empty());
    }
    Image draw(unsigned index, unsigned edge) {
        auto &frame = frames.at(index);
        std::vector<Canvas> targets;
        targets.emplace_back(w,h,edge);
        std::vector<unsigned> path;
        Budget budget;
        // In files with group blending, apply group opacity exactly once
        // to the isolated result, even when sibling cels overlap.
        auto unwind=[&](Size keep){
            while(path.size()>keep){
                const auto& group=layers[path.back()];
                auto& dst=targets[targets.size()-2].image.pixels;
                auto& src=targets.back().image.pixels;
                require(group.mode<=18);
                for(Size i=0;i<dst.size();i+=4)
                    pixel(dst.data()+i,src.data()+i,group.alpha,Blend(group.mode));
                targets.pop_back();
                path.pop_back();
            }
        };
        for (auto &cel : frame.cels) {
            const auto& l = layers[cel.layer];
            if (!l.visible || !l.alpha || !cel.opacity)
                continue;
            require(l.mode <= 18 && l.kind != 1);
            Size common=0;
            while(common<path.size() && common<l.parents.size() && path[common]==l.parents[common])++common;
            unwind(common);
            for(;common<l.parents.size();++common){
                require(Size(w)*h*(targets.size()+1)<=(80ull<<20));
                budget.use(w,h);
                targets.emplace_back(w,h,edge);
                path.push_back(l.parents[common]);
            }
            auto& canvas=targets.back();
            auto alpha = mul(l.alpha, cel.opacity);
            auto put = [&](Byte *dst, const Byte *p) {
                Color v;
                if (channels == 4)
                    v = {p[2], p[1], p[0], p[3]};
                else if (channels == 2)
                    v = {p[0], p[0], p[0], p[1]};
                else {
                    if (!l.background && *p == key)
                        return;
                    v = frame.palette[*p];
                }
                pixel(dst, v.data(), alpha, Blend(l.mode));
            };
            if (cel.type == 3) {
                require(l.tileset < sets.size());
                auto &t = sets[l.tileset];
                require(!t.data.empty() && t.count && t.w && t.h && le(cel.data, 0, 2) == 32);
                require(t.count <= (64u << 20) / channels / t.w / t.h);
                Size n = Size(t.w) * t.h * t.count * channels;
                require(n <= 64u << 20);
                if (t.bytes.empty()) {
                    require(cache + n <= 64u << 20);
                    t.bytes = deflate::inflate_zlib(t.data, n);
                    cache += n;
                }
                auto id = le(cel.data, 2), fx = le(cel.data, 6), fy = le(cel.data, 10),
                     diag = le(cel.data, 14);
                require(cel.data.size() >= 28);
                auto ids = deflate::inflate_zlib(cel.data.subspan(28), Size(cel.w) * cel.h * 4);
                unsigned width = cel.w * t.w, height = cel.h * t.h;
                budget.use(width, height);
                canvas.visit(cel.x, cel.y, width, height, [&](Byte *dst, unsigned x, unsigned y) {
                    unsigned bits = le(ids, 4 * (x / t.w + y / t.h * cel.w)), k = bits & id;
                    if (t.flags & 4 ? !k : bits == 0xffffffff)
                        return;
                    require(k < t.count);
                    x %= t.w;
                    y %= t.h;
                    if (bits & diag) {
                        require(t.w == t.h);
                        std::swap(x, y);
                    }
                    if (bits & fx)
                        x = t.w - 1 - x;
                    if (bits & fy)
                        y = t.h - 1 - y;
                    put(dst, &t.bytes[((k * t.h + y) * t.w + x) * channels]);
                });
            } else {
                budget.use(cel.w, cel.h);
                Size n = Size(cel.w) * cel.h * channels;
                Bytes bytes;
                B data = cel.data;
                if (cel.type == 2) {
                    bytes = deflate::inflate_zlib(data, n);
                    data = bytes;
                }
                require(data.size() == n);
                canvas.visit(cel.x, cel.y, cel.w, cel.h, [&](Byte *dst, unsigned x, unsigned y) {
                    put(dst, data.data() + (y * cel.w + x) * channels);
                });
            }
        }
        unwind(0);
        return std::move(targets.front().image);
    }
};
} // namespace
Scene sprite(B b) {
    auto model = std::make_shared<Sprite>(b);
    Scene s{{"Aseprite", model->w, model->h}, unsigned(model->frames.size())};
    s.draw = [model](unsigned i, unsigned edge) { return model->draw(i, edge); };
    s.delay = [model](unsigned i) { return model->frames.at(i).duration; };
    return s;
}
} // namespace cpv::layers
