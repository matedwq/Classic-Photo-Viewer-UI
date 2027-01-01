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
    explicit ZP(B b,bool allowEmptyRefinement=false) : input(b) {
        check(!b.empty()||allowEmptyRefinement);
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
    bool raw(bool uniform = false) {
        U z = 32768 + (uniform ? (a >> 1) : ((a * 3) >> 3));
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
// BZZ for the foreground palette. The expected number of bytes comes
// from the number of placements, never from an unbounded block length.
static Bytes indices(B packed, size_t expected, bool directory=false) {
    ZP code(packed);
    uint8_t ctx[262]{};
    Bytes output;
    while (output.size() < expected) {
        U n = 0;
        for (int i = 0; i < 24; i++)
            n = n * 2 + code.raw(true);
        if (!n && directory) break;
        check(n > 1 && n - 1 <= expected - output.size());
        U shift = code.raw(true) ? (code.raw(true) ? 2 : 1) : 0;
        U last = 3, add = 4, freq[4]{}, count[256]{}, marker = n;
        uint8_t order[256];
        std::iota(order, order + 256, 0);
        std::vector<U> row(n);
        for (U i = 0; i < n; i++) {
            U c = std::min(2u, last);
            if (code.read(ctx[c]))
                last = 0;
            else if (code.read(ctx[c + 3]))
                last = 1;
            else {
                last = 256;
                for (U base = 2; base < 256; base *= 2)
                    if (code.read(ctx[4 + base])) {
                        U node = 1;
                        while (node < base)
                            node = node * 2 + code.read(ctx[4 + base + node]);
                        last = node;
                        break;
                    }
            }
            if (last == 256) {
                check(marker == n);
                marker = i;
                continue;
            }
            uint8_t ch = order[last];
            row[i] = (U(ch) << 24) | count[ch]++;
            add += add >> shift;
            if (add > 0x10000000) {
                add >>= 24;
                for (auto &f : freq)
                    f >>= 24;
            }
            U rank = add + (last < 4 ? freq[last] : 0), at = std::min(3u, last);
            while (at && rank >= freq[at - 1]) {
                freq[at] = freq[at - 1];
                --at;
            }
            freq[at] = rank;
            std::memmove(order + at + 1, order + at, last - at);
            order[at] = ch;
        }
        check(marker < n);
        U start = 1;
        for (auto &total : count) {
            U next = start + total;
            total = start;
            start = next;
        }
        size_t end = output.size() + n - 1;
        output.resize(end);
        U at = 0;
        for (U i = 1; i < n; i++) {
            check(at < n && at != marker);
            U r = row[at], ch = r >> 24;
            output[end - i] = uint8_t(ch);
            at = count[ch] + (r & 0xffffff);
        }
        check(at == marker);
    }
    return output;
}
struct Palette {
    B colors;
    Bytes paint;
    size_t blit = 0;
    void load(B b) {
        if (b.size() < 3 || b[0] != 128)
            return;
        U count = be(b, 1, 2);
        if (!count || count > 255)
            return;
        colors = slice(b, 3, 3 * count);
        auto p = 3 + colors.size();
        U n = be(b, p, 3);
        check(n && n <= 200000);
        auto data = indices(b.subspan(p + 3), 2 * n);
        paint.reserve(n);
        for (U j = 0; j < n; j++) {
            U value = be(data, j * 2, 2);
            check(value < count);
            paint.push_back(uint8_t(value + 1));
        }
    }
};
struct Symbol {
    int w = 0, h = 0;
    Bytes mask;
    U pixel(int x, int y) const { return U(x) < U(w) && U(y) < U(h) ? mask[size_t(y) * w + x] : 0; }
};
struct JB2 {
    ZP code;
    Palette palette;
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
        uint8_t paint = 1;
        if (!palette.paint.empty()) {
            check(palette.blit < palette.paint.size());
            paint = palette.paint[palette.blit++];
        }
        for (int j = std::max(0, -y); j < std::min(s.h, target.h - y); ++j)
            for (int i = std::max(0, -x); i < std::min(s.w, target.w - x); ++i)
                if (s.mask[size_t(j) * s.w + i])
                    target.mask[size_t(j + y) * target.w + (x + i)] = paint;
    }
    void decode(Symbol &out, std::vector<Symbol> &lib, size_t &work,
                std::span<const Symbol> inherited={}) {
        auto size=[&]{return inherited.size()+lib.size();};
        int kind = number(0, 0, 11);
        if (kind == 9) {
            check(number(13) == int(size()));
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
                check(size()>0);
                auto i=size_t(number(6,0,int(size())-1));
                old=i<inherited.size()?&inherited[i]:&lib.at(i-inherited.size());
            }
            if (kind == 7) {
                place(out, *old, false, work);
                continue;
            }
            auto s = shape(old, work);
            if (kind != 2 && kind != 5)
                place(out, s, kind == 8, work);
            if (kind == 1 || kind == 2 || kind == 4 || kind == 5) {
                check(size() < 65536);
                int x0 = s.w, x1 = -1, y0 = s.h, y1 = -1;
                for (int y = 0; y < s.h; ++y)
                    for (int x = 0; x < s.w; ++x)
                        if (s.pixel(x, y)) {
                            x0 = std::min(x0, x);
                            x1 = std::max(x1, x);
                            y0 = std::min(y0, y);
                            y1 = std::max(y1, y);
                        }
                if (x0 > 0 || x1 != s.w - 1 || y0 > 0 || y1 != s.h - 1) {
                    int w = std::max(0, x1 - x0 + 1), h = std::max(0, y1 - y0 + 1);
                    for (int y = 0; y < h; ++y)
                        std::memmove(s.mask.data() + y * w, s.mask.data() + (y0 + y) * s.w + x0, w);
                    s.mask.resize(w * h);
                    s.w = w;
                    s.h = h;
                }
                lib.push_back(std::move(s));
            }
        }
        check(false);
    }
};
struct Layer {
    B mask, dict, jpeg, fax, front, palette;
    uint8_t turns = 0;
    bool blank = false;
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
// Center the foreground and background samples on the output pixel grid.
// Precompute horizontal weights once per page instead of dividing per channel.
struct Plane {
    struct Weight {
        U a, b, t;
    };
    const Image &im;
    std::vector<Weight> cols, rows;
    static std::vector<Weight> weights(U src, U dst) {
        std::vector<Weight> result;
        if (!src)
            return result;
        result.reserve(dst);
        for (U i = 0; i < dst; i++) {
            auto v = std::max(uint64_t(128), uint64_t(2 * i + 1) * src * 128 / dst) - 128;
            U a = U(v >> 8);
            result.push_back({a, std::min(a + 1, src - 1), U(v & 255)});
        }
        return result;
    }
    Plane(const Image &image, U w, U h) : im(image), cols(weights(im.width, w)), rows(weights(im.height, h)) {}
    U at(U x, U y, U c) const {
        auto u = cols[x], v = rows[y];
        auto line = [&](U j) {
            auto p = im.pixels.data() + size_t(j) * im.width * 4 + c;
            return p[u.a * 4] * (256 - u.t) + p[u.b * 4] * u.t;
        };
        return ((256 - v.t) * line(v.a) + v.t * line(v.b) + 32768) >> 16;
    }
};
// Book-local immutable libraries. Page-local symbols remain separate,
// so adjacent pages never copy or mutate a previously decoded dictionary.
struct Dictionary {
    struct Data {
        B bytes;
        std::vector<Symbol> symbols;
        size_t cost{};
    };
    std::mutex lock;
    struct Entry {std::shared_ptr<const Data> data;size_t bytes;};
    std::vector<Entry> recent;
    size_t retained=0;
    std::shared_ptr<const Data> find(B bytes){
        for(auto it=recent.begin();it!=recent.end();++it){
            const auto src=it->data->bytes;
            if(src.data()!=bytes.data()||src.size()!=bytes.size())continue;
            std::rotate(it,it+1,recent.end());
            return recent.back().data;
        }
        return {};
    }
    std::shared_ptr<const Data> get(B bytes,size_t& work){
        {
            std::lock_guard guard(lock);
            if(auto hit=find(bytes)){
                charge(work,hit->cost);
                return hit;
            }
        }
        auto data=std::make_shared<Data>();
        data->bytes=bytes;
        auto before=work;
        Symbol empty;
        JB2(bytes).decode(empty,data->symbols,work);
        data->cost=before-work;
        size_t memory=data->symbols.capacity()*sizeof(Symbol);
        for(auto& symbol:data->symbols)memory+=symbol.mask.capacity();
        if(memory<=(8u<<20)){
            std::lock_guard guard(lock);
            if(auto existing=find(bytes))return existing;
            while(!recent.empty()&&(recent.size()>=4||retained+memory>(8u<<20))){
                retained-=recent.front().bytes;
                recent.erase(recent.begin());
            }
            recent.push_back({data,memory});
            retained+=memory;
        }
        return data;
    }
};
static Image render(const Layer &l, U edge,Dictionary& dictionary) {
    if(l.blank){
        U scale=edge?std::max(1u,std::max(l.w,l.h)/edge):1;
        U w=(l.w+scale-1)/scale,h=(l.h+scale-1)/scale;
        return {w,h,Bytes(size_t(w)*h*4,255)};
    }
    if (l.mask.empty() && l.fax.empty()) {
        auto paper = background(l, edge);
        if ((paper.width == l.w && paper.height == l.h) || (edge && std::max(paper.width, paper.height) >= edge))
            return paper;
        U scale = edge ? std::max(1u, std::max(l.w, l.h) / edge) : 1;
        U w = (l.w + scale - 1) / scale, h = (l.h + scale - 1) / scale;
        Plane src(paper, w, h);
        Image im{w, h, Bytes(size_t(w) * h * 4, 255)};
        raw::rows(h,w,[&](U first,U end){
            for(U y=first;y<end;++y)
                for (U x = 0; x < w; x++)
                    for (U c = 0; c < 3; c++)
                        im.pixels[(size_t(y) * w + x) * 4 + c] = uint8_t(src.at(x, y, c));
        });
        return im;
    }
    size_t work = 96u << 20;
    Symbol target{int(l.w), int(l.h), {}};
    std::vector<Symbol> lib;
    Palette palette;
    std::shared_ptr<const Dictionary::Data> inherited;
    if (!l.dict.empty() && !l.mask.empty() && JB2(l.mask).number(0, 0, 11) == 9)
        inherited=dictionary.get(l.dict,work);
    if (!l.fax.empty()) {
        auto b = l.fax;
        check(view(b).starts_with("MMR") && be(b, 4, 2) == l.w && be(b, 6, 2) == l.h && b[3] <= 1);
        auto bits = decode_tiff_fax(b.subspan(8), l.w, l.h, 4, 0, 1);
        if(l.color.empty() && l.jpeg.empty() && l.ink.empty() && l.front.empty()){
            // Render bilevel scans directly from packed bits. One byte per
            // source pixel for an intermediate JB2 mask is unnecessary.
            const U stride=(l.w+7)/8;
            const U scale=edge?std::max(1u,std::max(l.w,l.h)/edge):1;
            const U w=(l.w+scale-1)/scale,h=(l.h+scale-1)/scale;
            Image im{w,h,Bytes(size_t(w)*h*4,255)};
            raw::rows(h,w,[&](U first,U end){
                for(U y=first;y<end;++y){
                    auto dst=im.pixels.data()+size_t(y)*w*4;
                    for(U x=0;x<w;++x,dst+=4){
                        U left=x*scale,right=std::min(l.w,left+scale),bottom=std::min(l.h,(y+1)*scale);
                        U sum=0,area=(bottom-y*scale)*(right-left);
                        for(U j=y*scale;j<bottom;++j){
                            auto row=bits.data()+size_t(j)*stride;
                            U i=left;
                            while(i<right&&(i&7)){sum+=(row[i/8]>>(7-i%8))&1;++i;}
                            for(;i+8<=right;i+=8)sum+=std::popcount(unsigned(row[i/8]));
                            for(;i<right;++i)sum+=(row[i/8]>>(7-i%8))&1;
                        }
                        auto white=b[3]?sum:area-sum;
                        dst[0]=dst[1]=dst[2]=uint8_t((uint64_t(white)*255+area/2)/area);
                    }
                }
            });
            return im;
        }
        target.mask.resize(size_t(l.w)*l.h);
        for (U j = 0; j < l.h; j++)
            for (U x = 0; x < l.w; x++)
                target.mask[size_t(l.h - 1 - j) * l.w + x] =
                    uint8_t(((bits[size_t(j) * ((l.w + 7) / 8) + x / 8] >> (7 - x % 8)) & 1) ^ b[3]);
    } else {
        target.mask.resize(size_t(l.w)*l.h);
        JB2 decoder(l.mask);
        decoder.palette.load(l.palette);
        decoder.decode(target,lib,work,inherited?std::span<const Symbol>(inherited->symbols):std::span<const Symbol>{});
        palette = std::move(decoder.palette);
        check(palette.blit == palette.paint.size());
        lib.clear();
    }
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
    if (palette.colors.empty() && !paper.width && !ink.width && scale == 1) {
        raw::rows(h,w,[&](U first,U end){
        for (U y = first; y < end; y++) {
            auto row = target.mask.data() + size_t(h - 1 - y) * w;
            auto dst = im.pixels.data() + size_t(y) * w * 4;
            for (U x = 0; x < w; ++x)
                dst[4 * x] = dst[4 * x + 1] = dst[4 * x + 2] = uint8_t(row[x] - 1);
        }
        });
        return im;
    }
    // Sum a monochrome text mask in scan order. Only one row of
    // coverage counts is needed. Include the short right and bottom cells.
    if (palette.colors.empty() && !paper.width && !ink.width) {
        raw::rows(h,w,[&](U first,U end){
        std::vector<U> counts(w);
        for (U y=first; y<end; ++y) {
            auto endY = std::min(l.h,(y+1)*scale);
            std::fill(counts.begin(),counts.end(),0u);
            for (U j=y*scale; j<endY; ++j) {
                auto row = target.mask.data() + size_t(l.h-j-1)*l.w;
                for (U x=0; x<w; ++x)
                    counts[x] += std::accumulate(row+x*scale,row+std::min(l.w,(x+1)*scale),0u);
            }
            for (U x=0; x<w; ++x) {
                U n = (endY-y*scale)*std::min(scale,l.w-x*scale);
                auto v = uint8_t((uint64_t(n-counts[x])*255+n/2)/n);
                auto dst = im.pixels.data() + (size_t(y)*w+x)*4;
                dst[0] = dst[1] = dst[2] = v;
            }
        }
        });
        return im;
    }
    Plane bg(paper, w, h), fg(ink, w, h);
    raw::rows(h,w,[&](U first,U end){
    for (U y = first; y < end; y++)
        for (U x = 0; x < w; x++) {
            U black = 0, area = 0, pigment[3]{};
            for (U j = y * scale; j < std::min(l.h, (y + 1) * scale); ++j) {
                auto row = target.mask.data() + size_t(l.h - j - 1) * l.w;
                U end = std::min(l.w, (x + 1) * scale);
                if (palette.colors.empty())
                    black += std::accumulate(row + x * scale, row + end, 0u);
                else
                    for (U k = x * scale; k < end; ++k)
                        if (row[k]) {
                            ++black;
                            for (U c = 0; c < 3; ++c)
                                pigment[c] += palette.colors[(row[k] - 1) * 3 + c];
                        }
                area += end - x * scale;
            }
            for (U c = 0; c < 3; ++c)
                im.pixels[(size_t(y) * w + x) * 4 + c] = uint8_t(
                    (pigment[c] + (black && ink.width ? uint64_t(fg.at(x, y, c)) * black : 0) +
                     uint64_t(area - black) * (area != black && paper.width ? bg.at(x, y, c) : 255) + area / 2) /
                    area);
        }
    });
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
    std::map<S,B> dictionaries;
    std::map<S,std::vector<S>> includes;
    std::map<S,S> aliases;
    auto component=[](B payload){
        S id=view(payload);
        while(!id.empty()&&(id.back()==0||id.back()=='\n'||id.back()=='\r'))id.remove_suffix(1);
        return id.size()<=4096?id:S{};
    };
    auto library=[&](S name){
        // Component IDs take precedence over optional DIRM filenames.
        // An INCL chain is confined to this bundle, even if it cycles.
        // A component can include annotations before the actual shared
        // shapes. Try siblings in file order, visiting each ID only once.
        std::array<S,64> queue{name};
        size_t end=1;
        auto enqueue=[&](S id){
            if(id.empty()||end==queue.size())return;
            for(size_t j=0;j<end;++j)if(queue[j]==id)return;
            queue[end++]=id;
        };
        for(size_t i=0;i<end&&!queue[i].empty();++i){
            S id=queue[i];
            if(auto d=dictionaries.find(id);d!=dictionaries.end())return d->second;
            if(auto a=includes.find(id);a!=includes.end()){
                for(S other:a->second)enqueue(other);
            }else if(auto alias=aliases.find(id);alias!=aliases.end())enqueue(alias->second);
        }
        return B{};
    };
    auto add = [&](B page) {
        Layer l;
        check(list.size() < 4096);
        chunks(page.subspan(4), [&](S tag, B p) {
            if (tag == "INFO") {
                // A bound volume may deliberately contain a blank leaf.
                // Only an exact, complete INFO-only page qualifies.
                l.blank=form=="DJVM"&&page.size()==22&&p.size()==10;
                l.w = be(p, 0, 2);
                l.h = be(p, 2, 2);
                U flags = p.size() >= 10 ? p[9] & 7 : 1;
                l.turns = flags == 6 ? 1 : flags == 2 ? 2 : flags == 5 ? 3 : 0;
            }
            if (tag == "Sjbz")
                l.mask = p;
            if (tag == "FGbz")
                l.palette = p;
            if (tag == "Djbz")
                l.dict = p;
            if(tag=="INCL"&&l.dict.empty()){
                l.dict=library(component(p));
                if(l.dict.empty()&&dictionaries.empty())l.dict=dict;
            }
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
        if (l.color.empty() && l.jpeg.empty() && l.front.empty() && l.ink.empty() && !(l.turns & 1))
            check(l.w && l.h && uint64_t(l.w) * l.h <= 40u * 1024 * 1024);
        else
            dimensions(l.w, l.h);
        list.push_back(std::move(l));
    };
    if (form == "DJVM") {
        std::vector<B> forms;
        B directory;
        chunks(data.subspan(4), [&](S name, B p) {
            if (name=="DIRM") directory=p;
            if (name=="FORM") {
                check(forms.size()<16384);
                forms.push_back(p);
            }
        });
        // Bundled DIRM v1 offsets are absolute. Resolve INCL by component
        // name even when several shared dictionaries occur out of order.
        Bytes table;
        std::vector<B> ordered;
        if (directory.size()>=3 && directory[0]==0x81) try {
            U n=be(directory,1,2);
            check(n && n<=16384 && directory.size()>3+4*n);
            table=indices(directory.subspan(3+4*n),4u<<20,true);
            check(table.size()>=4*n);
            S strings=view(table).substr(4*n);
            auto field=[&] {
                auto end=strings.find(char(0));
                check(end!=S::npos && end<=4096);
                auto name=strings.substr(0,end);
                strings.remove_prefix(end+1);
                return name;
            };
            std::map<size_t,B> offsets;
            for (B page:forms) offsets.emplace(size_t(page.data()-b.data())-8,page);
            for (U i=0;i<n;++i) {
                auto flags=table[3*n+i];
                auto name=field();
                auto filename=(flags&128)?field():S{};
                if (flags&64) field();
                auto it=offsets.find(be(directory,3+4*i));
                // Type 1 is a logical page. DIRM order need not match the
                // physical order of FORM chunks. Leave holes numbered.
                if((flags&63)==1){
                    check(ordered.size()<4096);
                    if(it==offsets.end()||it->second.size()<4||view(it->second.first(4))!="DJVU"){
                        ordered.emplace_back();
                    }else{
                        ordered.push_back(it->second);
                        offsets.erase(it);
                    }
                    continue;
                }
                if (it==offsets.end() || it->second.size()<4 || view(it->second.first(4))!="DJVI") continue;
                auto page=it->second.subspan(4);
                offsets.erase(it);
                if(!filename.empty()&&filename!=name)aliases.emplace(filename,name);
                chunks(page,[&](S tag,B payload){
                    if(tag=="Djbz")dictionaries[name]=payload;
                    else if(tag=="INCL"&&includes[name].size()<64)includes[name].push_back(component(payload));
                });
            }
        } catch (const std::runtime_error &) {
            dictionaries.clear();includes.clear();aliases.clear();
            ordered.clear();
        }
        // An incomplete index cannot supersede intact physical pages.
        auto count=std::count_if(forms.begin(),forms.end(),[](B f){return view(f).starts_with("DJVU");});
        if(count && count==std::count_if(ordered.begin(),ordered.end(),[](B f){return !f.empty();})){
            for(auto page:ordered){
                if(page.empty()){list.emplace_back();continue;}
                try{add(page);}
                catch(const std::runtime_error&){list.emplace_back();}
            }
        }
        if(list.empty())for (B page:forms) {
            if (page.size()<4) continue;
            auto id=view(page.first(4));
            if (id=="DJVI") {
                dict={};
                try {
                    chunks(page.subspan(4),[&](S tag,B value){ if (tag=="Djbz") dict=value; });
                } catch (const std::runtime_error &) { dict={}; }
            }
            if (id=="DJVU") {
                check(list.size()<4096);
                try { add(page); }
                catch (const std::runtime_error &) { list.emplace_back(); }
            }
        }
    }
    else if (form == "DJVU" || form == "PM44" || form == "BM44")
        add(data);
    check(!list.empty());
    auto first=std::find_if(list.begin(),list.end(),[](const Layer& l){return l.w && l.h;});
    check(first!=list.end());
    Scene s{{"DjVu", first->w, first->h}};
    if (first->turns & 1)
        std::swap(s.info.width, s.info.height);
    s.pages = U(list.size());
    s.preview = true;
    s.draw = [list=std::move(list),dictionary=std::make_shared<Dictionary>()](U i,U edge) {
        auto &l = list.at(i);
        if (!l.w || !l.h) throw MissingSheet();
        auto im = render(l,edge,*dictionary);
        if (l.turns)
            return heif_rotate(std::move(im), {l.turns});
        return im;
    };
    return s;
}
