// Khronos Data Format Specification, UASTC partition patterns. Two bits per pixel.
constexpr U pat7[] = {0x5500u,     0x10101010u, 0x10505u,   0x50504000u, 0x55005555u, 0x4040404u, 0x55555040u,
                      0x50505054u, 0x5500005u,  0x5454u,    0x15150000u, 0x5000005u,  0x5054u,    0x55554000u,
                      0x14555555u, 0x1050505u,  0x1015555u, 0x1051450u,  0x5455u};
constexpr U pat2[] = {0x50505050u, 0x40404040u, 0x1010101u,  0x54505040u, 0x5151555u,  0x55545450u,
                      0x10515u,    0x1051555u,  0x50400000u, 0x105u,      0x55544000u, 0x1155555u,
                      0x115u,      0x5555u,     0x55555500u, 0x555555u,   0x55551501u, 0x40545555u,
                      0x405054u,   0x4050u,     0x15050100u, 0x50545555u, 0x15050501u, 0x404050u,
                      0x50545455u, 0x14141414u, 0x55000055u, 0x11111111u, 0x550055u,   0x5145041u};
constexpr U pat3[] = {0xa5a50000u, 0xaa005555u, 0xaa000055u, 0xaa55u,     0x25252525u, 0x94949494u,
                      0x58585858u, 0x56560202u, 0x92929292u, 0x55aa0055u, 0xa05050a0u};
void uastc(B block, P *out) {
    struct ModeInfo {
        U code, n, eb, wb, radix;
    };
    static constexpr ModeInfo spec[] = {{1, 4, 6, 4, 3},  {53, 6, 8, 2, 1}, {29, 5, 4, 3, 1}, {3, 5, 2, 2, 3},
                                        {19, 5, 3, 2, 5}, {11, 5, 8, 3, 1}, {27, 5, 5, 2, 5}, {7, 5, 3, 2, 5},
                                        {23, 5, 0, 0, 1}, {15, 5, 4, 2, 1}, {2, 3, 4, 4, 3},  {0, 2, 4, 2, 3},
                                        {6, 3, 6, 3, 3},  {31, 5, 8, 1, 1}, {13, 5, 8, 2, 1}, {5, 7, 8, 4, 1},
                                        {21, 6, 8, 2, 1}, {37, 6, 8, 2, 1}, {9, 4, 5, 5, 1}};
    U m = 0;
    while (m < 19 && (block[0] & ((1u << spec[m].n) - 1)) != spec[m].code)
        ++m;
    check(m < 19);
    auto info = spec[m];
    Bits bits{block, info.n};
    if (m == 8) {
        P p{};
        for (U c : {2, 1, 0, 3})
            p[c] = byte(bits.take(8));
        std::fill_n(out, 16, p);
        return;
    }
    bits.pos += (m >= 10 && m <= 12 ? 9 : 15) + (m >= 9 && m <= 17 ? 8 : 0);
    U n = m == 3 ? 3 : m == 2 || m == 4 || m == 7 || m == 9 || m == 16 ? 2 : 1;
    U pattern = 0;
    if (n > 1) {
        U index = bits.take(n == 3 ? 4 : 5);
        check(index < (m == 7 ? 19u : n == 3 ? 11u : 30u));
        pattern = m == 7 ? pat7[index] : n == 3 ? pat3[index] : pat2[index];
    }
    U plane = m == 17 ? 3 : m == 6 || m == 11 || m == 13 ? bits.take(2) : 4;
    U channels = m >= 15 && m <= 17 ? 2 : m >= 9 && m <= 14 ? 4 : 3;
    U total = 2 * channels * n, digits[18]{};
    Quant q{info.eb, info.radix};
    if (q.base > 1) {
        U group = q.base == 3 ? 5 : 3;
        for (U i = 0; i < total; i += group) {
            U count = std::min(total - i, group), v = bits.take(Quant{0, q.base}.length(count));
            for (U j = 0; j < count; j++) {
                digits[i + j] = v % q.base;
                v /= q.base;
            }
        }
    }
    Endpoints e[3];
    for (U i = 0; i < total; i++) {
        auto &pair = e[i / (channels * 2)];
        auto values = i & 1 ? pair.hi : pair.lo;
        U c = (i / 2) % channels;
        int v = q.expand(bits.take(q.bits), digits[i], false);
        if (channels == 2) {
            if (c)
                values[3] = v;
            else
                values[0] = values[1] = values[2] = v;
        } else
            values[c] = v;
    }
    U seen = 0;
    for (U i = 0; i < 16; i++) {
        U subset = pattern >> (2 * i) & 3;
        check(subset < n);
        U width = info.wb - U(!(seen & (1u << subset)));
        seen |= 1u << subset;
        auto weight = [&] { return Quant{info.wb}.expand(bits.take(width), 0, true); };
        int w = weight();
        out[i] = e[subset].mix(w, plane == 4 ? 0 : weight(), plane);
    }
}
// KTX BasisLZ / ETC1S. Reconstruct codebooks once for the selected level.
struct Huff {
    U counts[17]{}, start[17]{}, offset[17]{};
    std::vector<U> values;
    void build(B sizes) {
        for (byte n : sizes) {
            check(n <= 16);
            if (n)
                counts[n]++;
        }
        for (U i = 1; i <= 16; i++) {
            start[i] = 2 * (start[i - 1] + counts[i - 1]);
            check(start[i] + counts[i] <= 1u << i);
            offset[i] = U(values.size());
            for (U j = 0; j < sizes.size(); j++)
                if (sizes[j] == i)
                    values.push_back(j);
        }
    }
    U next(Bits &r) const {
        U code = 0;
        for (U i = 1; i <= 16; i++) {
            code = code * 2 + r.take(1);
            if (code - start[i] < counts[i])
                return values[offset[i] + code - start[i]];
        }
        check(false);
        return 0;
    }
    void read(Bits &r) {
        constexpr byte order[] = {17, 18, 19, 20, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15, 16};
        U n = r.take(14);
        if (!n)
            return;
        U len = r.take(5);
        check(len <= 21);
        byte sizes[21]{};
        for (U i = 0; i < len; i++)
            sizes[order[i]] = byte(r.take(3));
        Huff alphabet;
        alphabet.build(sizes);
        std::vector<byte> lengths;
        lengths.reserve(n);
        while (lengths.size() < n) {
            U v = alphabet.next(r);
            if (v <= 16)
                lengths.push_back(byte(v));
            else {
                check(v < 19 || (!lengths.empty() && lengths.back()));
                U run = v == 17   ? 3 + r.take(3)
                        : v == 18 ? 11 + r.take(7)
                        : v == 19 ? 3 + r.take(2)
                                  : 7 + r.take(7);
                check(run <= n - lengths.size());
                byte value = v < 19 ? 0 : lengths.back();
                lengths.insert(lengths.end(), run, value);
            }
        }
        build(lengths);
    }
};
struct BasisLZ {
    std::vector<std::array<P, 4>> colors;
    std::vector<U> selectors;
    Huff models[4];
    U history{};
    BasisLZ(U ec, U sc, B endpoints, B patterns, B tables) : colors(ec), selectors(sc) {
        check(ec && sc);
        Bits e{endpoints}, s{patterns}, t{tables};
        Huff codes[4];
        for (auto &c : codes)
            c.read(e);
        bool gray = e.take(1);
        U intensity = 0;
        int rgb[] = {16, 16, 16};
        for (auto &pal : colors) {
            intensity = (intensity + codes[3].next(e)) & 7;
            for (int j = 0; j < (gray ? 1 : 3); j++) {
                auto &v = rgb[j];
                v = (v + codes[v < 10 ? 0 : v < 22 ? 1 : 2].next(e)) & 31;
            }
            if (gray)
                rgb[1] = rgb[2] = rgb[0];
            P p = color(expand5(rgb[0]), expand5(rgb[1]), expand5(rgb[2]));
            auto delta = modifiers[intensity];
            pal = {adjust(p, -delta[1]), adjust(p, -delta[0]), adjust(p, delta[0]), adjust(p, delta[1])};
        }
        check(!s.take(2));
        bool plain = s.take(1);
        Huff changes;
        if (!plain)
            changes.read(s);
        U prev = 0;
        for (U i = 0; i < sc; i++) {
            U x = 0;
            for (U j = 0; j < 4; j++) {
                U v = (!i || plain) ? s.take(8) : changes.next(s);
                check(v < 256);
                x |= v << (8 * j);
            }
            selectors[i] = prev = plain ? x : prev ^ x;
        }
        for (auto &c : models)
            c.read(t);
        history = t.take(13);
        check(history <= 64);
    }
    struct Block { U color,index; };
    void layer(Output &o, B data, bool alpha, std::vector<Block>* previous=nullptr, bool key=false) const {
        Bits r{data};
        U w = o.im.width, h = o.im.height, cols = (w + 3) / 4;
        if(previous && key)previous->resize(size_t(cols)*((h+3)/4));
        if(previous)check(previous->size()==size_t(cols)*((h+3)/4));
        std::vector<U> last(cols), pred((cols + 1) / 2), cache(history);
        U rover = history / 2, repeat = 0, prior = 0, run = 0, endpoint = 0;
        auto vlc = [&](U n) {
            U v = 0;
            for (U i = 0; i < 28; i += n) {
                v |= r.take(n) << i;
                if (!r.take(1))
                    return v;
            }
            check(false);
            return 0u;
        };
        for (U y = 0; y < h; y += 4) {
            U diagonal = 0;
            for (U x = 0; x < cols; x++) {
                U &group = pred[x / 2];
                if (!(x & 1) && !(y & 4)) {
                    if (repeat)
                        --repeat;
                    else {
                        U sym = models[0].next(r);
                        check(sym <= 256);
                        if (sym == 256)
                            repeat = 2 + vlc(4);
                        else
                            prior = sym;
                    }
                    group = prior;
                }
                U code = group & 3;
                // Each predictor describes a 2x2 group. At odd widths
                // there is no right block, but its two bits still exist.
                group >>= (x+1==cols && !(x&1)) ? 4 : 2;
                size_t slot=size_t(y/4)*cols+x;
                bool copy=previous && code==2;
                if (code == 3) {
                    U delta = models[1].next(r);
                    check(delta < colors.size());
                    endpoint = (endpoint + delta) % U(colors.size());
                } else if(copy) {
                    check(!key);
                    endpoint=(*previous)[slot].color;
                } else if (code == 2) {
                    check(x && y);
                    endpoint = diagonal;
                } else if (code == 1) {
                    check(y);
                    endpoint = last[x];
                } else
                    check(x);
                diagonal = last[x];
                last[x] = endpoint;
                U count = U(selectors.size()), id = count;
                if(copy)id=(*previous)[slot].index;
                else if (run)
                    --run;
                else {
                    id = models[2].next(r);
                    if (id == count + history) {
                        U length = models[3].next(r);
                        check(length < 64);
                        run = 2 + (length == 63 ? vlc(7) : length);
                        id = count;
                    }
                }
                if (id >= count) {
                    U at = id - count;
                    check(at < history);
                    id = cache[at];
                    std::swap(cache[at], cache[at / 2]);
                } else if (!copy && history) {
                    cache[rover++] = id;
                    if (rover == history)
                        rover = history / 2;
                }
                if(previous)(*previous)[slot]={endpoint,id};
                auto &pal = colors[endpoint];
                U indices = selectors[id];
                for (U j = 0; j < 16; j++) {
                    U px = x * 4 + j % 4, py = y + j / 4;
                    if (px >= w || py >= h)
                        continue;
                    auto p = pal[(indices >> (2 * j)) & 3];
                    auto at = size_t(py) * w + px;
                    if (alpha)
                        o.im.pixels[at * 4 + 3] = p[1];
                    else
                        o.put(at, p);
                }
            }
        }
    }
};
