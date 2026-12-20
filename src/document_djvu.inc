// DjVu format version 3. Independent binary arithmetic and JB2 implementation.
namespace dj {
struct Probability {
    uint16_t delta, threshold;
    uint8_t yes, no;
};
static constexpr Probability probability[] = {
#include "document_zp.inc"
};
static_assert(std::size(probability) == 251);
struct ZP {
    B input;
    size_t bit = 0;
    U a = 0, c = 0;
    explicit ZP(B b) : input(b) {
        check(!b.empty());
        for (int i = 0; i < 16; i++)
            c = c * 2 + next();
    }
    U next() {
        auto p = bit++;
        if (p < input.size() * 8)
            return (input[p / 8] >> (7 - p % 8)) & 1;
        check(p < input.size() * 8 + 192);
        return 1;
    }
    void shift() {
        while (a >= 32768) {
            a = (a * 2) & 65535;
            c = ((c * 2) & 65535) | next();
        }
    }
    bool read(uint8_t &state) {
        auto &t = probability[state];
        bool mps = state & 1;
        U z = a + t.delta;
        if (z <= c && z < 32768) {
            a = z;
            return mps;
        }
        z = std::min(z, 24576 + ((a + z) >> 2));
        if (c < z) {
            a += 65536 - z;
            c += 65536 - z;
            state = t.no;
            shift();
            return !mps;
        }
        if (a >= t.threshold)
            state = t.yes;
        a = z;
        shift();
        return mps;
    }
    bool raw() {
        U z = 32768 + ((a * 3) >> 3);
        bool v = c < z;
        if (v) {
            a += 65536 - z;
            c += 65536 - z;
        } else
            a = z;
        shift();
        return v;
    }
};
struct Symbol {
    int w = 0, h = 0;
    Bytes mask;
    U pixel(int x, int y) const { return U(x) < U(w) && U(y) < U(h) ? mask[size_t(y) * w + x] : 0; }
};
struct JB2 {
    ZP code;
    struct Node {
        U links[2]{};
        uint8_t ctx = 0;
    };
    std::vector<Node> nodes;
    uint8_t direct[1024]{}, refine[2048]{}, newline = 0, future = 0;
    static constexpr int max = 262142;
    int firstX = -1, firstY = 0, right = 0, bases[3]{}, nbase = 0;
    explicit JB2(B b) : code(b), nodes(16) {}
    int number(U root, int lo = 0, int hi = max) {
        check(lo <= hi);
        auto decision = [&](int split) {
            bool yes = lo >= split || (hi >= split && code.read(nodes[root].ctx));
            U child = nodes[root].links[yes];
            if (!child) {
                check(nodes.size() < 1000000);
                child = U(nodes.size());
                nodes[root].links[yes] = child;
                nodes.emplace_back();
            }
            root = child;
            return yes;
        };
        bool positive = decision(0);
        if (!positive) {
            int l = lo;
            lo = -hi - 1;
            hi = -l - 1;
        }
        int bound = 1;
        while (decision(bound)) {
            check(bound <= max);
            bound = bound * 2 + 1;
        }
        int low = bound / 2;
        for (int half = (bound + 1) / 4; half; half /= 2)
            if (decision(low + half))
                low += half;
        return positive ? low : -low - 1;
    }
    int delta(U root) { return number(root, -max - 1, max); }
    Symbol shape(const Symbol *old, size_t &work) {
        Symbol s;
        s.w = old ? old->w + delta(4) : number(2);
        s.h = old ? old->h + delta(5) : number(3);
        check(U(s.w) <= 65535 && U(s.h) <= 65535);
        charge(work, size_t(s.w + 1) * (s.h + 1));
        s.mask.resize(size_t(s.w) * s.h);
        for (int y = s.h - 1; y >= 0; --y)
            for (int x = 0; x < s.w; x++) {
                U k = 0;
                auto bits = [&](const Symbol &src, int a, int b, int n) {
                    while (n--)
                        k = (k << 1) | src.pixel(a++, b);
                };
                if (old) {
                    bits(s, x - 1, y + 1, 3);
                    bits(s, x - 1, y, 1);
                    int u = x + (old->w - 1) / 2 - (s.w - 1) / 2, v = y + (old->h - 1) / 2 - (s.h - 1) / 2;
                    bits(*old, u, v + 1, 1);
                    bits(*old, u - 1, v, 3);
                    bits(*old, u - 1, v - 1, 3);
                } else {
                    bits(s, x - 1, y + 2, 3);
                    bits(s, x - 2, y + 1, 5);
                    bits(s, x - 2, y, 2);
                }
                s.mask[size_t(y) * s.w + x] = code.read(old ? refine[k] : direct[k]);
            }
        return s;
    }
    void place(Symbol &target, const Symbol &s, bool absolute, size_t &work) {
        charge(work, size_t(s.w + 1) * (s.h + 1));
        int x = 0, y = 0;
        if (absolute) {
            x = number(11, 1, target.w) - 1;
            y = number(12, 1, target.h) - s.h;
        } else {
            if (code.read(newline)) {
                x = firstX + delta(7);
                y = firstY + delta(8) - s.h + 1;
                firstX = x;
                firstY = y;
                std::fill_n(bases, 3, y);
                nbase = 0;
            } else {
                x = right + delta(9);
                int mid = bases[0] + bases[1] + bases[2] - std::min({bases[0], bases[1], bases[2]}) -
                          std::max({bases[0], bases[1], bases[2]});
                y = mid + delta(10);
                bases[nbase++ % 3] = y;
            }
            check(std::abs(x) < 1000000 && std::abs(y) < 1000000);
            right = x + s.w - 1;
        }
        for (int j = std::max(0, -y); j < std::min(s.h, target.h - y); ++j)
            for (int i = std::max(0, -x); i < std::min(s.w, target.w - x); ++i)
                target.mask[size_t(j + y) * target.w + (x + i)] |= s.mask[size_t(j) * s.w + i];
    }
    void decode(Symbol &out, std::vector<Symbol> &lib, size_t &work) {
        int kind = number(0, 0, 11);
        if (kind == 9) {
            check(number(13) == int(lib.size()));
            kind = number(0, 0, 11);
        }
        check(kind == 0 && number(1) == out.w && number(1) == out.h);
        firstY = out.h - 1;
        right = -1;
        code.read(future);
        for (U i = 0; i < 200000; ++i) {
            kind = number(0, 0, 11);
            if (kind == 11) {
                check(code.bit + 32 >= code.input.size() * 8);
                return;
            }
            if (kind == 9) {
                charge(work, nodes.size());
                nodes.assign(16, {});
                continue;
            }
            if (kind == 10) {
                auto n = number(14);
                charge(work, n * 16);
                while (n--)
                    number(15, 0, 255);
                continue;
            }
            check(kind >= 1 && kind <= 8);
            const Symbol *old = nullptr;
            if (kind >= 4 && kind <= 7) {
                check(!lib.empty());
                old = &lib.at(number(6, 0, int(lib.size()) - 1));
            }
            if (kind == 7) {
                place(out, *old, false, work);
                continue;
            }
            auto s = shape(old, work);
            if (kind != 2 && kind != 5)
                place(out, s, kind == 8, work);
            if (kind == 1 || kind == 2 || kind == 4 || kind == 5) {
                check(lib.size() < 65536);
                lib.push_back(std::move(s));
            }
        }
        check(false);
    }
};
struct Layer {
    B mask, dict, jpeg, fax, front;
    std::vector<B> color, ink;
    U w = 0, h = 0;
};
template <class F> static void chunks(B b, F f) {
    for (U i = 0; !b.empty(); ++i) {
        check(i < 32768);
        U n = be(b, 4);
        auto payload = slice(b, 8, n);
        f(view(b.first(4)), payload);
        b = b.subspan(8 + n);
        if ((n & 1) && !b.empty())
            b = b.subspan(1);
    }
}
static Image background(const Layer &l, U edge);
static Image render(const Layer &l, U edge) {
    if (l.mask.empty() && l.fax.empty())
        return background(l, edge);
    size_t work = 96u << 20;
    Symbol target{int(l.w), int(l.h), Bytes(size_t(l.w) * l.h)};
    std::vector<Symbol> lib;
    if (!l.dict.empty()) {
        Symbol empty;
        JB2(l.dict).decode(empty, lib, work);
    }
    if (!l.fax.empty()) {
        auto b = l.fax;
        check(view(b).starts_with("MMR") && be(b, 4, 2) == l.w && be(b, 6, 2) == l.h && b[3] <= 1);
        auto bits = decode_tiff_fax(b.subspan(8), l.w, l.h, 4, 0, 1);
        for (U j = 0; j < l.h; j++)
            for (U x = 0; x < l.w; x++)
                target.mask[size_t(l.h - 1 - j) * l.w + x] =
                    uint8_t(((bits[size_t(j) * ((l.w + 7) / 8) + x / 8] >> (7 - x % 8)) & 1) ^ b[3]);
    } else
        JB2(l.mask).decode(target, lib, work);
    Image paper, ink;
    if (!l.color.empty() || !l.jpeg.empty())
        paper = background(l, edge);
    if (!l.ink.empty() || !l.front.empty()) {
        Layer top;
        top.jpeg = l.front;
        top.color = l.ink;
        ink = background(top, edge);
    }
    U scale = edge ? std::max(1u, std::max(l.w, l.h) / edge) : 1;
    U w = (l.w + scale - 1) / scale, h = (l.h + scale - 1) / scale;
    Image im{w, h, Bytes(size_t(w) * h * 4, 255)};
    for (U y = 0; y < h; y++)
        for (U x = 0; x < w; x++) {
            U black = 0, area = 0;
            for (U j = y * scale; j < std::min(l.h, (y + 1) * scale); ++j) {
                auto row = target.mask.data() + size_t(l.h - j - 1) * l.w;
                U end = std::min(l.w, (x + 1) * scale);
                black += std::accumulate(row + x * scale, row + end, 0u);
                area += end - x * scale;
            }
            auto sample = [&](const Image &src, U c, U empty) -> uint64_t {
                if (!src.width)
                    return empty;
                return src
                    .pixels[(size_t(uint64_t(y) * src.height / h) * src.width + uint64_t(x) * src.width / w) * 4 + c];
            };
            for (U c = 0; c < 3; ++c)
                im.pixels[(size_t(y) * w + x) * 4 + c] =
                    uint8_t((sample(ink, c, 0) * black + sample(paper, c, 255) * (area - black) + area / 2) / area);
        }
    return im;
}
#include "document_wavelet.inc"
} // namespace dj
static Scene djvu(B b) {
    using namespace dj;
    auto data = slice(b, 12, be(b, 8));
    auto form = view(slice(data, 0, 4));
    std::vector<Layer> list;
    B dict;
    auto add = [&](B page) {
        Layer l;
        check(list.size() < 4096);
        chunks(page.subspan(4), [&](S tag, B p) {
            if (tag == "INFO") {
                l.w = be(p, 0, 2);
                l.h = be(p, 2, 2);
            }
            if (tag == "Sjbz")
                l.mask = p;
            if (tag == "INCL")
                l.dict = dict;
            if (tag == "BGjp")
                l.jpeg = p;
            if (tag == "FGjp")
                l.front = p;
            if (tag == "Smmr")
                l.fax = p;
            if (tag == "FG44")
                l.ink.push_back(p);
            if (tag == "BG44" || tag == "PM44" || tag == "BM44") {
                if (!l.w) {
                    l.w = be(p, 4, 2);
                    l.h = be(p, 6, 2);
                }
                l.color.push_back(p);
            }
        });
        dimensions(l.w, l.h);
        list.push_back(std::move(l));
    };
    if (form == "DJVM")
        chunks(data.subspan(4), [&](S name, B p) {
            if (name != "FORM")
                return;
            auto id = view(slice(p, 0, 4));
            if (id == "DJVI")
                chunks(p.subspan(4), [&](S t, B d) {
                    if (t == "Djbz")
                        dict = d;
                });
            if (id == "DJVU")
                add(p);
        });
    else if (form == "DJVU" || form == "PM44" || form == "BM44")
        add(data);
    check(!list.empty());
    Scene s{{"DjVu", list.front().w, list.front().h}};
    s.pages = U(list.size());
    s.preview = true;
    s.draw = [list = std::move(list)](U i, U edge) { return render(list.at(i), edge); };
    return s;
}
