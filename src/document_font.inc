// Embedded sfnt outlines only. Hint programs and external font resolution
// are never executed. Each instance belongs to one page builder.
struct OutlineFont {
    Bytes file;
    B glyf, loca, hmtx, cmap, symbols;
    U em{}, glyphs{}, metrics{}, stride{};
    std::map<U, Str> outlines;
    size_t remaining = 200000;
    explicit OutlineFont(Bytes data,U face=0) : file(std::move(data)) {
        U start=0;
        if(view(file).starts_with("ttcf")){
            U faces=be(file,8);
            check(faces<=1024 && face<faces);
            start=be(file,12+face*4);
            check(start<=file.size());
        }else check(face==0);
        U count = be(file, start+4, 2);
        check(count && count <= 256);
        auto table = [&](S name) -> B {
            for (U i = 0; i < count; ++i) {
                U p = start + 12 + 16 * i;
                if (view(slice(file, p, 4)) == name)
                    return slice(file, be(file, p + 8), be(file, p + 12));
            }
            return {};
        };
        auto head = table("head");
        em = be(head, 18, 2);
        stride = be(head, 50, 2) ? 4 : 2;
        glyphs = be(table("maxp"), 4, 2);
        metrics = be(table("hhea"), 34, 2);
        check(em >= 16 && em <= 16384 && metrics && metrics <= glyphs);
        glyf = table("glyf");
        loca = table("loca");
        hmtx = table("hmtx");
        check(!glyf.empty() && loca.size() >= (glyphs + 1) * stride && hmtx.size() >= metrics * 4);
        auto cm = table("cmap");
        if (cm.empty())
            return;
        U n = be(cm, 2, 2);
        check(n <= 256);
        for (U i = 0; i < n; ++i) {
            U p = 4 + 8 * i, off = be(cm, p + 4);
            auto platform = be(cm, p, 2);
            if (platform != 0 && platform != 3 && (platform != 1 || !cmap.empty()))
                continue;
            U fmt = be(cm, off, 2);
            // Microsoft symbol cmaps often store an 8-bit PDF code at
            // U+F000 plus that code. Do not let this replace a Unicode cmap.
            if(platform==3&&be(cm,p+2,2)==0&&(fmt==4||fmt==6)){
                symbols=slice(cm,off,be(cm,size_t(off)+2,2));
                continue;
            }
            if (fmt == 0 || fmt == 6) {
                if (cmap.empty())
                    cmap = slice(cm, off, be(cm, size_t(off) + 2, 2));
                continue;
            }
            if (fmt != 4 && fmt != 10 && fmt != 12 && fmt != 13)
                continue;
            if(cmap.empty()||be(cmap,0,2)!=12)
                cmap = slice(cm, off, be(cm, size_t(off) + (fmt == 4 ? 2 : 4), fmt == 4 ? 2 : 4));

        }
    }
    U map(U ch) const {
        if(auto id=lookup(cmap,ch))return id;
        if(ch<=255)if(auto id=lookup(symbols,0xf000+ch))return id;
        return lookup(symbols,ch);
    }
    static U lookup(B cmap,U ch){
        if (cmap.empty())
            return 0;
        U format=be(cmap,0,2);
        if (format==0) return ch<256 ? be(cmap,6+ch,1) : 0;
        if (format==4 && ch>65535) return 0;
        if (format == 6) {
            U start = be(cmap, 6, 2), n = be(cmap, 8, 2);
            return ch >= start && ch - start < n ? be(cmap, 10 + 2 * (ch - start), 2) : 0;
        }
        if(format==10){
            U base=be(cmap,12),count=be(cmap,16);
            return ch>=base && ch-base<count ? be(cmap,20+2*(ch-base),2) : 0;
        }
        bool wide = format==12 || format==13;
        U n = wide ? be(cmap, 12) : be(cmap, 6, 2) / 2;
        check(n && n <= 65536);
        U l = 0, h = n;
        while (l < h) {
            U i = (l + h) / 2;
            if (be(cmap, wide ? 20 + 12 * i : 14 + 2 * i, wide ? 4 : 2) < ch)
                l = i + 1;
            else
                h = i;
        }
        if (l == n)
            return 0;
        U first = be(cmap, wide ? 16 + 12 * l : 16 + 2 * n + 2 * l, wide ? 4 : 2);
        if (ch < first)
            return 0;
        if (wide)
            return be(cmap, 24 + 12 * l) + (format==13 ? 0 : ch-first);
        U delta = be(cmap, 16 + 4 * n + 2 * l, 2), base = 16 + 6 * n + 2 * l, off = be(cmap, base, 2);
        U gid = off ? be(cmap, base + off + 2 * (ch - first), 2) : ch;
        return off && !gid ? 0 : (gid + delta) & 65535;
    }
    double advance(U gid) const { return double(be(hmtx, 4 * std::min(gid, metrics - 1), 2)) / em; }
    struct Pt {
        double x, y;
        bool on;
    };
    static Pt mid(Pt a, Pt b) { return {(a.x + b.x) / 2, (a.y + b.y) / 2, true}; }
    void outline(U id, Str &path, Matrix m, U depth) {
        check(depth < 10 && id < glyphs);
        charge(remaining, 1);
        auto offset = [&](U i) { return be(loca, i * stride, stride) * (stride == 2 ? 2 : 1); };
        auto a = offset(id), end = offset(id + 1);
        check(a <= end);
        B b = slice(glyf, a, end - a);
        if (b.empty())
            return;
        U pos = 10;
        auto read = [&](U n) {
            U v = be(b, pos, n);
            pos += n;
            return v;
        };
        auto signedValue = [&](U n) {
            auto v = read(n);
            return n == 1 ? int(int8_t(v)) : int(int16_t(v));
        };
        int contours = int16_t(be(b, 0, 2));
        if (contours < 0) {
            U flags;
            do {
                flags = read(2);
                auto child = read(2);
                check(flags & 2);
                U n = flags & 1 ? 2 : 1;
                Matrix t;
                t.e = signedValue(n);
                t.f = signedValue(n);
                auto scale = [&]() { return signedValue(2) / 16384.; };
                if (flags & 8)
                    t.a = t.d = scale();
                else if (flags & 64) {
                    t.a = scale();
                    t.d = scale();
                } else if (flags & 128) {
                    t.a = scale();
                    t.b = scale();
                    t.c = scale();
                    t.d = scale();
                }
                // TrueType composite glyph placement uses the component
                // matrix only when SCALED_COMPONENT_OFFSET is specified.
                if(flags&0x0800){
                    check(!(flags&0x1000));
                    double x=t.e,y=t.f;
                    t.e=t.a*x+t.c*y;t.f=t.b*x+t.d*y;
                }
                if(flags&4){t.e=std::round(t.e);t.f=std::round(t.f);}
                outline(child, path, m * t, depth + 1);
            } while (flags & 32);
            return;
        }
        if (!contours)
            return;
        check(contours <= 1024);
        std::vector<U> ends;
        for (int j = 0; j < contours; ++j) {
            auto last = read(2) + 1;
            check(ends.empty() || last > ends.back());
            ends.push_back(last);
        }
        U n = ends.back();
        check(n <= 8192);
        charge(remaining, n);
        auto instructions = read(2);
        pos += instructions;
        std::vector<U> flags;
        while (flags.size() < n) {
            auto f = read(1);
            auto repeat = f & 8 ? read(1) + 1 : 1;
            check(repeat <= n - flags.size());
            flags.insert(flags.end(), repeat, f);
        }
        std::vector<Pt> points(n);
        for (U axis = 0; axis < 2; axis++) {
            int current = 0;
            for (U i = 0; i < n; ++i) {
                bool same = flags[i] & (16u << axis);
                if (flags[i] & (2u << axis))
                    current += (same ? 1 : -1) * int(read(1));
                else if (!same)
                    current += signedValue(2);
                (axis ? points[i].y : points[i].x) = current;
                points[i].on = flags[i] & 1;
            }
        }
        auto emit = [&](char cmd, Pt p) {
            path += cmd;
            path += fmt(p.x * m.a + p.y * m.c + m.e) + " " + fmt(p.x * m.b + p.y * m.d + m.f);
            check(path.size() < 512u * 1024);
        };
        U start = 0;
        for (auto last : ends) {
            auto first = points[start], prev = points[last - 1];
            auto origin = prev.on ? prev : first.on ? first : mid(first, prev);
            emit('M', origin);
            bool control = false;
            for (U i = start; i < last; ++i) {
                auto p = points[i];
                if (p.on) {
                    if (control) {
                        emit('Q', prev);
                        emit(' ', p);
                    } else
                        emit('L', p);
                } else if (control) {
                    emit('Q', prev);
                    emit(' ', mid(prev, p));
                }
                control = !p.on;
                prev = p;
            }
            if (control) {
                emit('Q', prev);
                emit(' ', origin);
            }
            path += 'Z';
            start = last;
        }
    }
    const Str &shape(U id) {
        if (auto it = outlines.find(id); it != outlines.end())
            return it->second;
        Str path;
        outline(id, path, {}, 0);
        return outlines.emplace(id, std::move(path)).first->second;
    }
};
