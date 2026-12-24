#include "deflate.hpp"
#include "layers.hpp"
#include "tiff_packbits.hpp"
namespace cpv::layers {
namespace {
struct Rect {
    int x{}, y{};
    unsigned w{}, h{};
    void read(Reader &r) {
        y = coord(r.u32());
        x = coord(r.u32());
        h = coord(r.u32()) - y;
        w = coord(r.u32()) - x;
        if (w && h)
            geometry(w, h);
    }
};
struct Plane {
    int id;
    Size size;
    B bytes;
};
struct Layer {
    Rect box, mask;
    std::vector<Plane> planes;
    Str mode;
    unsigned opacity{}, kind{}, background = 255, flags{};
    bool visible{}, clip{};
    std::optional<std::array<Byte, 4>> solid;
};
Bytes plane(B b, const Rect &r, unsigned depth, bool large, bool raw=false) {
    Reader input{b};
    auto method = input.u16();
    require(method <= 3);
    Size row = Size(r.w) * (depth / 8), n = row * r.h;
    Bytes data;
    if (method == 1) {
        Reader lengths{input.take((large ? 4 : 2) * r.h)};
        data.reserve(n);
        Bytes line;
        line.reserve(row);
        for (unsigned y = 0; y < r.h; ++y) {
            decode_packbits_into(input.take(large ? lengths.u32() : lengths.u16()), row, 1, line);
            data.insert(data.end(), line.begin(), line.end());
        }
    } else if (method >= 2) {
        data = deflate::inflate_zlib(input.data, n);
        if (method == 3)
            for (Size p = 0; p < n; p += row) {
                if (depth == 8)
                    for (Size i = p + 1; i < p + row; ++i)
                        data[i] += data[i - 1];
                else {
                    unsigned sum = 0;
                    for (Size i = p; i < p + row; i += 2) {
                        sum += word(data, i);
                        data[i] = Byte(sum >> 8);
                        data[i + 1] = Byte(sum);
                    }
                }
            }
    } else {
        auto bytes = input.take(n);
        data.assign(bytes.begin(), bytes.end());
    }
    if (depth == 16 && !raw) {
        for (Size i = 0; i < n / 2; ++i)
            data[i] = Byte((word(data, 2 * i) + 128) / 257);
        data.resize(n / 2);
    }
    return data;
}
Layer record(Reader &r, bool large) {
    Layer l;
    l.box.read(r);
    auto count = r.u16();
    require(count <= 56);
    for (unsigned i = 0; i < count; ++i) {
        int id = std::int16_t(r.u16());
        Size n = large ? r.u64() : r.u32();
        l.planes.push_back({id, n, {}});
    }
    require(match(r.take(4), "8BIM"));
    l.mode = text(r.take(4));
    l.opacity = r.byte();
    l.clip = r.byte() != 0;
    l.visible = !(r.byte() & 2);
    r.byte();
    Reader extra{r.take(r.u32())}, mask{extra.take(extra.u32())};
    if (!mask.data.empty()) {
        l.mask.read(mask);
        l.background = mask.byte();
        l.flags = mask.byte();
        if (l.flags & 1) {
            l.mask.x += l.box.x;
            l.mask.y += l.box.y;
        }
    }
    extra.take(extra.u32());
    extra.take(((extra.byte() + 4u) & ~3u) - 1);
    while (extra.data.size() >= 12) {
        auto magic = text(extra.take(4));
        if (magic != "8BIM" && magic != "8B64")
            break;
        auto key = text(extra.take(4));
        bool wide =
            magic == "8B64" || (large && (key == "LMsk" || key == "Lr16" || key == "Lr32" || key == "Layr" ||
                                          key == "lnk2" || key == "FEid" || key == "FXid" || key == "PxSD"));
        auto block = extra.take(wide ? extra.u64() : extra.u32());
        if (key == "lsct" || key == "lsdk") {
            l.kind = dword(block, 0);
            if (block.size() >= 12)
                l.mode = text(block.subspan(8, 4));
        }
        // A solid fill can have empty planes. Accept the version 16 RGB
        // descriptor only, keeping the layer mask and opacity in the stack.
        if (key == "SoCo" && block.size() == 112 && dword(block, 0) == 16 &&
            text(block.subspan(26, 8)) == "Clr Objc" && text(block.subspan(44, 4)) == "RGBC" &&
            dword(block, 48) == 3) {
            constexpr Str names[]{"Rd  doub", "Grn doub", "Bl  doub"};
            std::array<Byte, 4> fill{0, 0, 0, 255};
            for (unsigned k = 0; k < 3; ++k) {
                Reader entry{block.subspan(52 + 20 * k)};
                require(entry.u32() == 0 && text(entry.take(8)) == names[k]);
                double value = std::bit_cast<double>(entry.u64());
                require(value >= 0 && value <= 255);
                fill[2 - k] = Byte(value + .5);
            }
            l.solid = fill;
        }
        if (key == "iOpa" && !block.empty())
            l.opacity = mul(l.opacity, block[0]);
        if (block.size() % 2 && !extra.data.empty())
            extra.take(1);
    }
    return l;
}
} // namespace
Image photoshop_layers(B b, unsigned w, unsigned h, unsigned depth, unsigned mode, bool large,
                       unsigned edge) {
    require((mode == 1 || mode == 3) && (depth == 8 || depth == 16), "Unsupported Photoshop layer model");
    Reader section{b};
    auto bytes = section.take(large ? section.u64() : section.u32());
    if (bytes.empty() && section.data.size() >= 4) {
        section.take(section.u32());
        while (section.data.size() >= 12) {
            auto tag = text(section.take(4)), key = text(section.take(4));
            bool wide = tag == "8B64" ||
                        (large && (key == "Lr16" || key == "Layr" || key == "Lr32" || key == "LMsk"));
            auto block = section.take(wide ? section.u64() : section.u32());
            if (key == "Lr16" || key == "Layr") {
                bytes = block;
                break;
            }
            section.take((4 - block.size() % 4) % 4);
        }
    }
    Reader r{bytes};
    auto count = std::abs(int(std::int16_t(r.u16())));
    require(count > 0 && count <= 4096, "No Photoshop layer data");
    std::vector<Layer> list;
    for (int i = 0; i < count; ++i)
        list.push_back(record(r, large));
    for (auto &l : list)
        for (auto &p : l.planes)
            p.bytes = r.take(p.size);
    // The first record is the bottom layer. Group dividers precede their
    // children and the folder record carries visibility and opacity.
    Budget budget;
    struct Group {
        Canvas canvas;
        Bytes clip;
    };
    std::vector<Group> stack;
    auto push = [&]() {
        require(stack.size() < 24 && Size(w) * h * (stack.size() + 1) <= 80ull * 1024 * 1024);
        stack.push_back({Canvas(w, h, edge), {}});
    };
    push();
    bool raster = false;
    for (auto &l : list) {
        if (l.kind == 3) {
            push();
            continue;
        }
        if (l.kind == 1 || l.kind == 2) {
            require(stack.size() > 1);
            auto layer = std::move(stack.back().canvas);
            auto &im=layer.image;
            stack.pop_back();
            if (l.visible) {
                budget.use(im.width, im.height);
                auto &dst = stack.back().canvas.image;
                auto m = blend(l.mode);
                Bytes mask;
                if (!(l.flags & 2) && l.mask.w && l.mask.h)
                    for (auto &p : l.planes) if (p.id == -2) {
                        budget.use(l.mask.w, l.mask.h);
                        mask = plane(p.bytes, l.mask, depth, large);
                    }
                auto &parent = stack.back().canvas;
                for (Size i = 0; i < im.pixels.size(); i += 4) {
                    unsigned opacity = l.opacity;
                    if (!mask.empty()) {
                        unsigned u = parent.x(unsigned(i / 4 % im.width)) - l.mask.x;
                        unsigned v = parent.y(unsigned(i / 4 / im.width)) - l.mask.y;
                        unsigned a = u < l.mask.w && v < l.mask.h ? mask[Size(v) * l.mask.w + u] : l.background;
                        opacity = mul(opacity, l.flags & 4 ? 255 - a : a);
                    }
                    parent.merge(&dst.pixels[i],layer,i,opacity,m);
                }
            }
            continue;
        }
        auto &g = stack.back();
        if (!l.clip)
            g.clip.clear();
        auto box = l.box;
        bool fill = l.solid && !box.w && !box.h;
        if (fill)
            box = {0, 0, w, h};
        if (!box.w || !box.h || !l.visible || !l.opacity)
            continue;
        if (l.clip && g.clip.empty())
            continue;
        budget.use(box.w, box.h);
        auto m = blend(l.mode);
        Bytes channels[4], mask;
        for (auto &p : l.planes) {
            if (p.id == -2 && !(l.flags & 2) && l.mask.w && l.mask.h) {
                budget.use(l.mask.w, l.mask.h);
                mask = plane(p.bytes, l.mask, depth, large);
            } else if (!fill && (p.id == -1 || (p.id >= 0 && p.id < (mode == 3 ? 3 : 1)))) {
                auto &c = channels[p.id == -1 ? 3 : p.id];
                require(c.empty());
                c = plane(p.bytes, box, depth, large, true);
            }
        }
        if (!fill)
            require(!channels[0].empty() && (mode == 1 || (!channels[1].empty() && !channels[2].empty())));
        raster = true;
        if (!l.clip && &l != &list.back() && std::next(&l)->clip)
            g.clip.resize(g.canvas.image.pixels.size() / 4);
        g.canvas.visit(box.x, box.y, box.w, box.h, [&](Byte *dst, unsigned x, unsigned y) {
            auto pos = Size(y) * box.w + x;
            std::array<Byte, 4> color =
                fill ? *l.solid
                     : std::array<Byte, 4>{channels[mode == 1 ? 0 : 2][pos], channels[mode == 1 ? 0 : 1][pos],
                                           channels[0][pos],
                                           channels[3].empty() ? Byte(255) : channels[3][pos]};
            auto s = color.data();
            double precise[4]{};
            if(!fill&&depth==16){
                for(unsigned k=0;k<4;++k){
                    auto& line=channels[k==3?3:mode==1?0:2-k];
                    precise[k]=line.empty()?255.:word(line,pos*2)/257.;
                    s[k]=Byte(precise[k]+.5);
                }
            }
            if (!mask.empty()) {
                unsigned u = x + box.x - l.mask.x, v = y + box.y - l.mask.y;
                unsigned a = u < l.mask.w && v < l.mask.h ? mask[Size(v) * l.mask.w + u] : l.background;
                s[3] = Byte(mul(s[3], l.flags & 4 ? 255 - a : a));
            }
            if (!g.clip.empty()) {
                auto &a = g.clip[(dst - g.canvas.image.pixels.data()) / 4];
                if (l.clip)
                    s[3] = Byte(mul(s[3], a));
                else
                    a = Byte(mul(s[3], l.opacity));
            }
            if(!fill&&depth==16){
                if(!mask.empty()||!g.clip.empty())precise[3]=s[3];
                g.canvas.paint(dst,s,l.opacity,m,precise);
            }else g.canvas.paint(dst,s,l.opacity,m);
        });
    }
    require(stack.size() == 1 && raster, "No visible Photoshop raster layers");
    return std::move(stack.back().canvas.image);
}
} // namespace cpv::layers
