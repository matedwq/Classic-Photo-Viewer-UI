// Macintosh QuickDraw pictures. Only raster records are rendered. Never
// invoke QuickTime, a font service or external picture handlers.
bool picture(B b) {
    return b.size() >= 14 && be(b, 2, 2) != be(b, 6, 2) && be(b, 4, 2) != be(b, 8, 2) &&
           (be(b, 10) == 0x001102ff || (be(b, 10, 2) == 0x1101 && (!be(b, 0, 2) || be(b, 0, 2) == (b.size() & 65535))));
}
void pict(B b, Output &o) {
    bool wide = !b[10];
    Cursor r{b, wide ? 14u : 12u};
    auto region = [&]() {
        U n = r.word();
        check(n >= 2);
        r.take(n - 2);
    };
    for (U ops = 0; ops < 8192 && r.left(); ++ops) {
        if (wide && (r.pos & 1))
            r.take(1);
        U code = r.word(wide ? 2 : 1);
        if (code == 0xff)
            break;
        if (code == 0x8200) {
            auto qt = r.take(r.word(4));
            // ImageDescription follows a variable-length matte and mask.
            for (size_t i = 0; i + 86 <= qt.size() && i < 65536; ++i) {
                if (!is(qt.subspan(i + 4), "jpeg"))
                    continue;
                U n = be(qt, i), w = be(qt, i + 32, 2), h = be(qt, i + 34, 2), len = be(qt, i + 44);
                if (n < 86 || n > qt.size() - i || !w || !h || len > qt.size() - i - n)
                    continue;
                auto jpeg = qt.subspan(i + n, len);
                if (jpeg.size() < 4 || be(jpeg, 0, 2) != 0xffd8)
                    continue;
                if (o.init("PICT", w, h)) {
                    o.im = decode_jpeg(jpeg);
                    check(o.im.width == w && o.im.height == h);
                }
                return;
            }
            continue;
        }
        if (code == 0x90 || code == 0x91 || (code >= 0x98 && code <= 0x9b)) {
            bool direct = code >= 0x9a;
            if (direct)
                r.take(4);
            U raw = r.word(), pitch = raw & 0x3fff;
            auto rect = r.take(8);
            auto side = [&](U a) { return int(int16_t(be(rect, a + 4, 2))) - int(int16_t(be(rect, a, 2))); };
            check(side(0) > 0 && side(2) > 0);
            U w = U(side(2)), h = U(side(0)), bits = 1, pack = 0, channels = 1;
            std::array<P, 256> pal{};
            pal[0] = {255, 255, 255, 255};
            pal[1] = {0, 0, 0, 255};
            if (raw & 0x8000) {
                auto map = r.take(36);
                pack = be(map, 2, 2);
                bits = be(map, 18, 2);
                channels = be(map, 20, 2);
                if (!direct) {
                    r.take(4);
                    U flags = r.word(), count = r.word() + 1;
                    check(count <= 256);
                    for (U i = 0; i < count; i++) {
                        U k = r.word();
                        if (flags & 0x8000)
                            k = i;
                        check(k < 256);
                        byte red = byte(r.word() >> 8), green = byte(r.word() >> 8), blue = byte(r.word() >> 8);
                        pal[k] = {blue, green, red, 255};
                    }
                }
            }
            r.take(18);
            if (code & 1)
                region();
            check(bits == 1 || bits == 2 || bits == 4 || bits == 8 || bits == 16 || bits == 32);
            check(pitch >= (w * bits + 7) / 8 && pack <= 4 && (bits != 32 || channels == 3 || channels == 4));
            if (!o.init("PICT", w, h))
                return;
            bool packed = code >= 0x98 && pitch >= 8 && pack != 1 && pack != 2;
            bool planar = packed && bits == 32;
            U bytes = planar ? w * channels : pack == 2 ? w * 3 : pitch;
            check(pack != 2 || bits == 32);
            check(uint64_t(bytes) * h <= 256u * 1024 * 1024);
            std::vector<byte> row(bytes);
            o.allocate();
            for (U y = 0; y < h; y++) {
                if (packed) {
                    U len = r.word(pitch > 250 ? 2 : 1);
                    Cursor line{r.take(len)};
                    unpack(line, row, bits == 16 ? 2 : 1);
                } else
                    std::memcpy(row.data(), r.take(bytes).data(), bytes);
                for (U x = 0; x < w; x++) {
                    P p;
                    if (bits <= 8) {
                        U k = (row[(x * bits) / 8] >> (8 - bits - ((x * bits) & 7))) & ((1u << bits) - 1);
                        p = pal[k];
                        check(p[3]);
                    } else if (bits == 16) {
                        U v = U(row[2 * x]) * 256 + row[2 * x + 1];
                        p = {scale(v & 31, 31), scale((v >> 5) & 31, 31), scale((v >> 10) & 31, 31), 255};
                    } else if (planar) {
                        auto i = (channels - 3) * w + x;
                        p = {row[i + 2 * w], row[i + w], row[i], channels == 4 ? row[x] : byte(255)};
                    } else {
                        U i = (pack == 2 ? 3 : 4) * (x + 1);
                        p = {row[i - 1], row[i - 2], row[i - 3], 255};
                    }
                    o.put(size_t(y) * w + x, p);
                }
            }
            return;
        }
        if (code == 1 || (code >= 0x70 && code <= 0x77) || (code >= 0x80 && code <= 0x87))
            region();
        else if (code == 0xa1) {
            r.take(2);
            r.take(r.word());
        } else if (code == 0x0c00)
            r.take(24);
        else if (code >= 0x100 && code < 0x8000)
            r.take((code >> 8) * 2);
        else if (code >= 0x8100)
            r.take(r.word(4));
        else if (code >= 0x8000 || code == 0 || code == 0x1c || code == 0x1e)
            continue;
        else if (code == 2 || code == 9 || code == 10 || code == 16 || code == 32)
            r.take(8);
        else if (code == 3 || code == 5 || code == 8 || code == 13 || code == 0x15 || code == 0x16 || code == 0xa0)
            r.take(2);
        else if (code == 4)
            r.take(1);
        else if ((code >= 6 && code <= 15) || code == 0x21)
            r.take(4);
        else if (code == 0x1a || code == 0x1b || code == 0x1d || code == 0x1f || code == 0x22)
            r.take(6);
        else if (code >= 0x30 && code < 0x60) {
            if ((code & 15) < 8)
                r.take(8);
        } else if (code >= 0x28 && code <= 0x2b) {
            r.take(code == 0x28 ? 4 : code == 0x2b ? 2 : 1);
            r.take(r.word(1));
        } else
            break;
    }
    throw std::runtime_error("Unsupported QuickDraw picture");
}
