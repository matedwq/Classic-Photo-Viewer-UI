// ETC2 and EAC, OpenGL ES 3.2 section 8.8. Selectors run down columns.
constexpr int modifiers[][2] = {{2, 8}, {5, 17}, {9, 29}, {13, 42}, {18, 60}, {24, 80}, {33, 106}, {47, 183}};
int expand4(int v) { return (v & 15) * 17; }
int expand5(int v) { return (v << 3) | (v >> 2); }
int expand6(int v) { return (v << 2) | (v >> 4); }
int expand7(int v) { return (v << 1) | (v >> 6); }
P color(int r, int g, int b) { return {clamp8(b), clamp8(g), clamp8(r), 255}; }
P adjust(P p, int value) { return color(p[2] + value, p[1] + value, p[0] + value); }
void etc(B b, P *out, U type) {
    bool clear = type == Punch && !(b[3] & 2);
    int end[2][3]{}, mode = 0;
    for (int j = 0; j < 3; j++) {
        if ((b[3] & 2) || type == Punch) {
            int a = b[j] >> 3, v = a + sign(b[j] & 7, 3);
            if (v < 0 || v > 31) {
                mode = j + 1;
                break;
            }
            end[0][j] = expand5(a);
            end[1][j] = expand5(v);
        } else {
            end[0][j] = expand4(b[j] >> 4);
            end[1][j] = expand4(b[j]);
        }
    }
    check(!mode || type != ETC);
    if (mode == 3) {
        int o[] = {expand6((b[0] >> 1) & 63), expand7((b[0] & 1) * 64 + ((b[1] >> 1) & 63)),
                   expand6((b[1] & 1) * 32 + (b[2] & 24) + (b[2] & 3) * 2 + (b[3] >> 7))};
        int h[] = {expand6(((b[3] >> 1) & 62) + (b[3] & 1)), expand7(b[4] >> 1),
                   expand6((b[4] & 1) * 32 + (b[5] >> 3))};
        int v[] = {expand6((b[5] & 7) * 8 + (b[6] >> 5)), expand7((b[6] & 31) * 4 + (b[7] >> 6)),
                   expand6(b[7] & 63)};
        for (int y = 0; y < 4; y++)
            for (int x = 0; x < 4; x++) {
                P p{0, 0, 0, 255};
                for (int c = 0; c < 3; c++)
                    p[2 - c] = clamp8((x * (h[c] - o[c]) + y * (v[c] - o[c]) + 4 * o[c] + 2) >> 2);
                out[y * 4 + x] = p;
            }
        return;
    }
    P pal[2][4]{};
    constexpr int distances[] = {3, 6, 11, 16, 23, 32, 41, 64};
    if (mode == 1) {
        int d = distances[((b[3] >> 1) & 6) | (b[3] & 1)];
        auto a = color(expand4(((b[0] >> 1) & 12) | (b[0] & 3)), expand4(b[1] >> 4), expand4(b[1]));
        auto z = color(expand4(b[2] >> 4), expand4(b[2]), expand4(b[3] >> 4));
        pal[0][0] = a;
        pal[0][1] = adjust(z, d);
        pal[0][2] = z;
        pal[0][3] = adjust(z, -d);
    } else if (mode == 2) {
        int a = ((b[0] & 127) << 5) | ((b[1] & 16)) | (b[1] & 8) | ((b[1] & 3) << 1) | (b[2] >> 7);
        int z = ((b[2] & 127) << 5) | (b[3] >> 3);
        int d = distances[(b[3] & 4) | ((b[3] & 1) << 1) | (a >= z)];
        for (int i = 0; i < 2; i++) {
            int v = i ? z : a;
            P p = color(expand4(v >> 8), expand4(v >> 4), expand4(v));
            pal[0][2 * i] = adjust(p, d);
            pal[0][2 * i + 1] = adjust(p, -d);
        }
    } else
        for (int i = 0; i < 2; i++) {
            auto p = color(end[i][0], end[i][1], end[i][2]);
            auto m = modifiers[(b[3] >> (i ? 2 : 5)) & 7];
            for (int j = 0; j < 4; j++)
                pal[i][j] = adjust(p, clear && !(j & 1) ? 0 : (j < 2 ? 1 : -1) * m[j & 1]);
        }
    U indices = be(b, 4);
    for (U j = 0; j < 16; j++) {
        U s = ((indices >> j) & 1) | ((indices >> (j + 15)) & 2),
          region = mode ? 0 : (j >> ((b[3] & 1) ? 1 : 3)) & 1;
        out[(j % 4) * 4 + j / 4] = clear && s == 2 ? P{} : pal[region][s];
    }
}
void eac(B b, P *dst, U c, bool sn) {
    static constexpr int negative[][4] = {{3, 6, 9, 15}, {3, 7, 10, 13}, {2, 5, 8, 13}, {2, 4, 6, 13},
                                          {3, 6, 8, 12}, {3, 7, 9, 11},  {4, 7, 8, 11}, {3, 5, 8, 11},
                                          {2, 6, 8, 10}, {2, 5, 8, 10},  {2, 4, 8, 10}, {2, 5, 7, 10},
                                          {3, 4, 7, 10}, {1, 2, 3, 10},  {4, 6, 8, 9},  {3, 5, 7, 9}};
    int base = sn ? std::max(-127, sign(b[0], 8)) : int(b[0]), factor = b[1] >> 4;
    Wide v = (Wide(be(b, 2)) << 16) | be(b, 6, 2);
    for (U i = 0; i < 16; i++) {
        U index = (v >> (45 - i * 3)) & 7;
        int d = negative[b[1] & 15][index & 3];
        if (index & 4)
            d = 1 - d;
        d = -d;
        int n = base * 8 + (sn ? 0 : 4) + d * std::max(1, factor * 8);
        dst[(i % 4) * 4 + i / 4][c] = c == 3 ? clamp8(base + d * factor)
                                      : sn   ? clamp8(((n + 1023) * 255 + 1023) / 2046)
                                             : clamp8(n >> 3);
    }
}
void mobile(B b, P *out, U t) {
    if (t <= ETCAlpha) {
        etc(b.last(8), out, t);
        if (t == ETCAlpha)
            eac(b.first(8), out, 3, false);
    } else {
        bool sn = t == EACS || t == EAC2S;
        std::fill_n(out, 16, P{0, 0, 0, 255});
        eac(b.first(8), out, 2, sn);
        if (t >= EAC2)
            eac(b.last(8), out, 1, sn);
    }
}
