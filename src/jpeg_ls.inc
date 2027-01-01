// ISO/IEC 14495-1. Context statistics are shared within a scan. Run
// indices and the virtual samples to the left belong to individual lines.
namespace jls {
bool signature(B b) noexcept {
    if (b.size() < 4 || b[0] != 255 || b[1] != 216)
        return false;
    size_t p = 2;
    for (unsigned i = 0; i < 1024 && p + 4 <= b.size() && b[p++] == 255; ++i) {
        while (p < b.size() && b[p] == 255)
            ++p;
        if (p + 3 > b.size())
            return false;
        U t = b[p++];
        if (t == 247)
            return true;
        if (t < 224 && t != 221)
            return false;
        U n = 256u * b[p] + b[p + 1];
        if (n < 2)
            return false;
        p += n;
    }
    return false;
}
struct Bits {
    B b;
    size_t p;
    unsigned buffer = 0, left = 0;
    bool stuffed = false;
    unsigned get(unsigned n) {
        while (left < n) {
            check(p < b.size());
            U v = b[p++];
            check(!stuffed || v < 128);
            const U count = stuffed ? 7 : 8;
            stuffed = v == 255;
            buffer = (buffer << count) | v;
            left += count;
        }
        left -= n;
        return (buffer >> left) & ((1u << n) - 1);
    }
    void end() {
        check(get(left) == 0);
        if (stuffed) {
            check(p < b.size() && b[p++] == 0);
            stuffed = false;
        }
    }
};
struct Context {
    int a = 0, b = 0, c = 0, n = 1;
};
struct Plane {
    std::vector<int> prev, line;
    int index = 0;
    void reset(U w) {
        prev.assign(w + 2, 0);
        line = prev;
        index = 0;
    }
    void begin() {
        prev[prev.size() - 1] = prev[prev.size() - 2];
        line[0] = prev[1];
    }
    int left(U x) const { return line[x - 1]; }
};
constexpr int runBits[] = {0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2,  2,  3,  3,  3,  3,
                           4, 4, 5, 5, 6, 6, 7, 7, 8, 9, 10, 11, 12, 13, 14, 15};
struct Scan {
    Bits bits;
    int maxv, near, step, range, qbits, limit, t1, t2, t3, reset;
    Context ctx[367]{};
    void clear() {
        for (auto &c : ctx)
            c = {std::max(2, (range + 32) / 64), 0, 0, 1};
    }
    Scan(B b, size_t pos, int precision, int tolerance, const std::array<int, 5> &params) : bits{b, pos} {
        maxv = params[0] ? params[0] : (1 << precision) - 1;
        near = tolerance;
        check(maxv > 0 && maxv < (1 << precision) && near <= std::min(maxv / 2, 255));
        step = 2 * near + 1;
        range = (maxv + 2 * near) / step + 1;
        qbits = int(std::bit_width(U(range - 1)));
        int bpp = std::max(2, int(std::bit_width(U(maxv))));
        limit = 2 * (bpp + std::max(bpp, 8));
        int f = (std::min(maxv, 4095) + 128) / 256, d = 256 / (maxv + 1);
        auto threshold = [&](int def, int lo, int n) {
            return params[n] ? params[n] : def < lo || def > maxv ? lo : def;
        };
        t1 = threshold((f ? f + 2 : std::max(2, 3 / d)) + 3 * near, near + 1, 1);
        t2 = threshold((f ? 4 * f + 3 : std::max(3, 7 / d)) + 5 * near, t1, 2);
        t3 = threshold((f ? 17 * f + 4 : std::max(4, 21 / d)) + 7 * near, t2, 3);
        reset = params[4] ? params[4] : 64;
        check(t1 > near && t1 <= t2 && t2 <= t3 && t3 <= maxv && reset >= 3 && reset <= 65535);
        clear();
    }
    int quant(int x) const {
        int v = std::abs(x);
        int q = (v > near) + (v >= t1) + (v >= t2) + (v >= t3);
        return x < 0 ? -q : q;
    }
    int context(const Plane &p, U x) const {
        return 81 * quant(p.prev[x + 1] - p.prev[x]) + 9 * quant(p.prev[x] - p.prev[x - 1]) +
               quant(p.prev[x - 1] - p.left(x));
    }
    int golomb(int k, int bound) {
        int z = 0;
        while (!bits.get(1))
            check(++z <= bound - 1 - qbits);
        if (z == bound - 1 - qbits)
            return int(bits.get(qbits)) + 1;
        return int((U(z) << k) | bits.get(k));
    }
    int reconstruct(int pred, int e) const {
        int v = pred + e * step;
        if (v < -near)
            v += range * step;
        else if (v > maxv + near)
            v -= range * step;
        return std::clamp(v, 0, maxv);
    }
    static int order(int a, int n) {
        int k = 0;
        while ((int64_t(n) << k) < a)
            ++k;
        check(k <= 16);
        return k;
    }
    void update(Context &c, int a, int b) const {
        check(c.a <= 2147483647 - a);
        c.a += a;
        c.b += b;
        if (c.n == reset) {
            c.a >>= 1;
            c.b >>= 1;
            c.n >>= 1;
        }
        ++c.n;
    }
    void normal(Plane &p, U x, int q) {
        auto &c = ctx[std::abs(q)];
        int sign = q < 0 ? -1 : 1;
        int a = p.left(x), b = p.prev[x], l = p.prev[x - 1];
        int pred = std::clamp(a + b - l, std::min(a, b), std::max(a, b));
        pred = std::clamp(pred + sign * c.c, 0, maxv);
        int k = order(c.a, c.n), v = golomb(k, limit);
        check(v <= range);
        int e = (v & 1) ? -((v + 1) >> 1) : (v >> 1);
        if (!near && !k && 2 * c.b <= -c.n)
            e = -1 - e;
        update(c, std::abs(e), e * step);
        if (c.b <= -c.n) {
            c.b = std::max(1 - c.n, c.b + c.n);
            c.c = std::max(-128, c.c - 1);
        } else if (c.b > 0) {
            c.b = std::min(0, c.b - c.n);
            c.c = std::min(127, c.c + 1);
        }
        p.line[x] = reconstruct(pred, sign * e);
    }
    void interrupt(Plane &p, U x, int j, bool multi) {
        int a = p.left(x), b = p.prev[x], type = !multi && std::abs(a - b) <= near;
        auto &c = ctx[365 + type];
        check(c.a <= 2147483647 - (c.n >> 1));
        int k = order(c.a + type * (c.n >> 1), c.n);
        int v = golomb(k, limit - j - 1);
        check(v <= range);
        int e = (v + type + 1) / 2;
        if (bool((v + type) & 1) != (k == 0 && 2 * c.b < c.n))
            e = -e;
        update(c, (v + 1 - type) / 2, e < 0);
        p.line[x] = reconstruct(type ? a : b, !type && a > b ? -e : e);
    }
    void row(Plane *p, U w, U count) {
        for (U i = 0; i < count; ++i)
            p[i].begin();
        for (U x = 1; x <= w;) {
            int q[4]{};
            bool run = true;
            for (U i = 0; i < count; ++i) {
                q[i] = context(p[i], x);
                run &= q[i] == 0;
            }
            if (!run) {
                for (U i = 0; i < count; ++i)
                    normal(p[i], x, q[i]);
                ++x;
                continue;
            }
            int &j = p->index;
            U n = 0, remain = w + 1 - x;
            while (n < remain && bits.get(1)) {
                U len = 1u << runBits[j];
                if (len > remain - n) {
                    n = remain;
                    break;
                }
                n += len;
                j = std::min(31, j + 1);
            }
            if (n < remain) {
                n += bits.get(runBits[j]);
                check(n < remain);
            }
            for (U i = 0; i < count; ++i)
                std::fill_n(p[i].line.begin() + x, n, p[i].left(x));
            x += n;
            if (x <= w) {
                for (U i = 0; i < count; ++i)
                    interrupt(p[i], x, runBits[j], count > 1);
                j = std::max(0, j - 1);
                ++x;
            }
        }
    }
};
void read(B b, Output &o, std::span<byte> words={}, U precision=0, U width=0) {
    U w = 0, h = 0, depth = 0, count = 0, restart = 0, hp = 0, seen = 0;
    size_t dnl=0;
    std::array<int, 5> params{};
    byte ids[4]{};
    U sx[4]{},sy[4]{},mx=0,my=0;
    bool sampled=false;
    // T.87 mapping specification and continuation segments. A single
    // index component can directly describe grayscale, RGB or RGBA tuples.
    struct Palette{U stride{};std::vector<byte> values;};
    std::array<Palette,256> maps;
    OpaqueRows rows(o);
    size_t pos = 2;
    for (U marker = 0; marker < 4096; ++marker) {
        check(pos < b.size() && b[pos++] == 255);
        while (pos < b.size() && b[pos] == 255)
            ++pos;
        check(pos < b.size());
        byte m = b[pos++];
        if (m == 217) {
            check(!dnl && count && seen == (1u << count) - 1);
            return;
        }
        size_t len = be(b, pos, 2);
        check(len >= 2);
        auto s = slice(b, pos + 2, len - 2);
        pos += len;
        if (m == 247) {
            check(!count && s.size() >= 6);
            depth = s[0];
            h = be(s, 1, 2);
            w = be(s, 3, 2);
            count = s[5];
            check(count>=1 && count<=4 && s.size() == 6 + 3 * count && depth >= 2 && depth <= 16);
            for (U i = 0; i < count; ++i) {
                ids[i] = s[6 + 3 * i];
                auto factors=s[7+3*i];
                sx[i]=factors>>4;sy[i]=factors&15;
                check(sx[i]&&sx[i]<=4&&sy[i]&&sy[i]<=4&&!s[8+3*i]);
                mx=std::max(mx,sx[i]);my=std::max(my,sy[i]);
                sampled|=factors!=17;
            }
            if(!h){
                // T.87 defers NL until the end of the first scan. Walk
                // segment lengths before SOS and respect seven-bit stuffing
                // inside entropy data. Verify this boundary again on decode.
                size_t i=pos;
                for(U j=0;j<4096;++j){
                    check(i<b.size()&&b[i++]==255);
                    while(i<b.size()&&b[i]==255)++i;
                    check(i<b.size());
                    U code=b[i++];
                    auto n=be(b,i,2);
                    check(n>=2&&n<=b.size()-i);
                    i+=n;
                    if(code!=218)continue;
                    while(i<b.size()){
                        if(b[i++]!=255)continue;
                        while(i<b.size()&&b[i]==255)++i;
                        check(i<b.size());
                        auto t=b[i++];
                        if(t<128||(t>=208&&t<=215))continue;
                        check(t==220);
                        dnl=i;
                        break;
                    }
                    break;
                }
                check(dnl&&be(b,dnl,2)==4);
                h=be(b,dnl+2,2);
                check(h!=0);
            }
            if(!words.empty())check(count==1&&depth>=precision&&depth<=width*8&&
                                    (width==1||width==2)&&words.size()==size_t(w)*h*width);
            if (!o.init("JPEG-LS", w, h))
                return;

        } else if (m == 220) {
            check(dnl&&pos==dnl+4&&seen);
            dnl=0;
        } else if (m == 248) {
            if(s.size()>=3&&(s[0]==2||s[0]==3)){
                check(s[1]&&s[2]&&s[2]<=4);
                auto& map=maps[s[1]];
                check(s[0]==2?!map.stride:map.stride==s[2]);
                map.stride=s[2];
                auto data=s.subspan(3);
                check(data.size()<=65536*map.stride-map.values.size());
                map.values.insert(map.values.end(),data.begin(),data.end());
                continue;
            }
            check(s.size() == 11 && s[0] == 1);
            for (U i = 0; i < 5; ++i)
                params[i] = int(be(s, 1 + 2 * i, 2));
        } else if (m == 221) {
            check(s.size() >= 2 && s.size() <= 4);
            restart = be(s, 0, U(s.size()));
        } else if (m == 232 && is(s, "mrfx")) {
            check(s.size() == 5 && s[4] <= 3);
            hp = s[4];
        } else if (m == 218) {
            check(count && !s.empty());
            U nc = s[0];
            check((nc == 1 || nc == count) && s.size() == 4 + 2 * nc);
            U mode = s[2 * nc + 2];
            check(mode <= 2 && (mode == 0) == (nc == 1) && s.back() == 0);
            const auto table=s[2];
            auto& map=maps[table];
            if(table)check(!hp&&count==1&&!sampled&&words.empty()&&map.stride&&
                           !map.values.empty()&&map.values.size()%map.stride==0);
            if (!seen&&words.empty()) rows.start(!sampled&&nc==count&&(count&1)&&map.stride!=4);
            U channel[4]{};
            Plane p[4];
            for (U i = 0; i < nc; ++i) {
                U c = 0;
                while (c < count && ids[c] != s[1 + 2 * i])
                    ++c;
                check(c < count && !(seen & (1u << c)) && (!s[2+2*i]||count==1));
                seen |= 1u << c;
                channel[i] = c;
                p[i].reset(w);
            }
            Scan scan(b, pos, int(depth), s[2 * nc + 1], params);
            // The inverse HP lifting steps use the actual SOF precision.
            // Also accept legacy encoders with a full 10/12-bit modulus.
            check(!hp || (nc == 3 && scan.maxv == (1 << depth) - 1));
            if(sampled){
                // Each component contributes Vi lines per MCU row. Keep
                // separate predictors and run indices, but share contexts.
                check(!hp&&count==3&&mode<=1&&words.empty());
                auto reset=[&]{
                    for(U i=0;i<nc;++i){
                        auto c=channel[i];
                        check(mx%sx[c]==0&&my%sy[c]==0);
                        p[i].reset((w*sx[c]+mx-1)/mx);
                    }
                };
                reset();
                const U group=mode?my:my/sy[channel[0]];
                for(U y=0;y<h;y+=group){
                    const U row=y/group;
                    if(row&&restart&&row%restart==0){
                        scan.bits.end();
                        check(be(b,scan.bits.p,2)==0xffd0+((row/restart-1)&7));
                        scan.bits.p+=2;scan.clear();reset();
                    }
                    for(U i=0;i<nc;++i){
                        auto c=channel[i];
                        const U dx=mx/sx[c],dy=my/sy[c];
                        for(U j=y;j<std::min(h,y+group);j+=dy){
                            scan.row(p+i,(w+dx-1)/dx,1);
                            for(U k=j;k<std::min(h,j+dy);++k){
                                auto dst=rows.line(k);
                                for(U x=0;x<w;++x){
                                    dst[4*x+2-c]=scale(p[i].line[1+x/dx],scan.maxv);
                                    dst[4*x+3]=255;
                                }
                            }
                            p[i].line.swap(p[i].prev);
                        }
                    }
                }
                scan.bits.end();pos=scan.bits.p;
                continue;
            }
            for (U y = 0; y < h; ++y) {
                if (y && restart && y % restart == 0) {
                    scan.bits.end();
                    check(be(b, scan.bits.p, 2) == 0xffd0 + ((y / restart - 1) & 7));
                    scan.bits.p += 2;
                    scan.clear();
                    for (U i = 0; i < nc; ++i)
                        p[i].reset(w);
                }
                if (mode == 2)
                    scan.row(p, w, nc);
                else
                    for (U i = 0; i < nc; ++i)
                        scan.row(p + i, w, 1);
                if(!words.empty()){
                    auto dst=words.data()+size_t(y)*w*width;
                    for(U x=1;x<=w;++x,dst+=width){
                        const U v=U(p[0].line[x]);
                        dst[0]=byte(v);
                        if(width==2)dst[1]=byte(v>>8);
                    }
                    p[0].line.swap(p[0].prev);
                    continue;
                }
                byte *dst = rows.line(y);
                for (U x = 1; x <= w; ++x, dst += 4) {
                    if(table){
                        auto code=U(p[0].line[x]);
                        check(code<map.values.size()/map.stride);
                        auto a=map.values.data()+code*map.stride;
                        if(map.stride<3)dst[0]=dst[1]=dst[2]=map.stride==1?a[0]:
                            byte((U(a[0])*256+a[1]+128)/257);
                        else{dst[2]=a[0];dst[1]=a[1];dst[0]=a[2];}
                        dst[3]=map.stride==4?a[3]:255;
                    }else if (hp) {
                        int a = p[0].line[x], g = p[1].line[x], v = p[2].line[x], half = 1 << (depth - 1),
                            mask = scan.maxv;
                        if (hp == 3) {
                            int dg = g - half, dr = v - half;
                            g = (a - ((dg + dr) >> 2)) & mask;
                            a = (dr + g) & mask;
                            v = (dg + g) & mask;
                        } else {
                            a = (a + g - half) & mask;
                            v = (v + (hp == 1 ? g : (a + g) / 2) - half) & mask;
                        }
                        dst[2] = scale(a, mask);
                        dst[1] = scale(g, mask);
                        dst[0] = scale(v, mask);
                    } else if(count==2){
                        for(U i=0;i<nc;++i){
                            auto v=scale(p[i].line[x],scan.maxv);
                            if(channel[i])dst[3]=v;
                            else dst[0]=dst[1]=dst[2]=v;
                        }
                    } else if (count == 1)
                        dst[0] = dst[1] = dst[2] = scale(p[0].line[x], scan.maxv);
                    else
                        for (U i = 0; i < nc; ++i)
                            dst[channel[i] == 3 ? 3 : 2 - channel[i]] = scale(p[i].line[x], scan.maxv);
                    if (!table&&(count==1||count==3))
                        dst[3] = 255;
                }
                rows.finish(y);
                for (U i = 0; i < nc; ++i)
                    p[i].line.swap(p[i].prev);
            }
            scan.bits.end();
            pos = scan.bits.p;
        } else
            check(m >= 224 && m <= 254);
    }
    check(false);
}
} // namespace jls
