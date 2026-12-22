// PVRTC1. Interpolate the two low-frequency images at texel centers,
// then apply the local modulation. The grid wraps in both dimensions.
template<bool two, bool second> void pvrtc(B b, Output &o) {
    U w = o.im.width, h = o.im.height, sx = two ? 8 : 4, cols = std::max(w / sx, 2u),
      rows = std::max(h / 4, 2u);
    // PVRTC-II uses row-major rectangular block grids. Only the first
    // generation uses a twiddled index and a two-word minimum dimension.
    if(second){cols=(w+sx-1)/sx;rows=(h+3)/4;}
    else check(std::has_single_bit(w) && std::has_single_bit(h));
    struct Word {
        int colors[2][4];
        byte weights[32];
        U mode;
        bool hard;
    };
    check(size_t(cols) * rows <= 2300000);
    std::vector<Word> grid(size_t(cols) * rows);
    U minor = std::min(cols, rows);
    for (U y = 0; y < rows; y++)
        for (U x = 0; x < cols; x++) {
            U index = ((x | y) & ~(minor - 1)) * minor;
            if(second)index=y*cols+x;
            else for (U m = 1; m < minor; m <<= 1)
                index += (2 * (x & m) + (y & m)) * m;
            auto &g = grid[y * cols + x];
            U mod = le(b, 8 * index), pair = le(b, 8 * index + 4);
            g.hard=second&&(pair&32768);
            for (U i = 0; i < 2; i++) {
                auto c = g.colors[i];
                U v = (pair >> (16 * i)) & 65535;
                if (!i)
                    v &= 65534;
                if (second ? (pair>>31) : (v & 32768)) {
                    c[0] = (v >> 10) & 31;
                    c[1] = (v >> 5) & 31;
                    c[2] = v & 31;
                    c[3] = 15;
                    if (!i)
                        c[2] |= c[2] >> 4;
                } else {
                    c[0] = (v >> 7) & 30;
                    c[1] = (v >> 3) & 30;
                    c[2] = (v << 1) & 30;
                    c[3] = ((v >> 11) & 14) | (second&&i);
                    c[0] |= c[0] >> 4;
                    c[1] |= c[1] >> 4;
                    c[2] |= c[2] >> (i ? 4 : 3);
                }
            }
            g.mode = pair & 1;
            if (two && g.mode) {
                if (mod & 1) {
                    g.mode = 2 + ((mod >> 20) & 1);
                    mod = (mod & ~(1u << 20)) | ((mod >> 1) & (1u << 20));
                }
                mod = (mod & ~1u) | ((mod >> 1) & 1);
            }
            for (U j = 0; j < 4 * sx; j++) {
                if (two && !g.mode) {
                    g.weights[j] = byte((mod & 1) * 8);
                    mod >>= 1;
                } else if (!two || !((j + j / sx) & 1)) {
                    constexpr byte map[] = {0, 3, 5, 8, 0, 4, 12, 8};
                    g.weights[j] = map[(mod & 3) + (!two && g.mode ? 4 : 0)];
                    mod >>= 2;
                }
            }
        }
    auto get = [&](U x, U y) -> const Word & {
        if(second)return grid[(y/4%rows)*cols+x/sx%cols];
        return grid[((y / 4) & (rows - 1)) * cols + ((x / sx) & (cols - 1))];
    };
    auto weight = [&](U x, U y) { return get(x, y).weights[y % 4 * sx + x % sx]; };
    for (U y = 0; y < h; y++)
        for (U x = 0; x < w; x++) {
            auto &g = get(x, y);
            int t = weight(x, y);
            if (two && g.mode && ((x + y) & 1)) {
                int hsum = weight(x?x-1:cols*sx-1,y) + weight(x + 1, y), vsum = weight(x,y?y-1:rows*4-1) + weight(x, y + 1);
                t = g.mode == 1 ? (hsum + vsum + 2) / 4 : ((g.mode == 2 ? hsum : vsum) + 1) / 2;
            }
            U u = x+cols*sx-sx/2, v = y+rows*4-2;
            const bool hard=second && get(u,v).hard;
            if(hard&&!two&&g.mode){
                // In hard areas the modulation selects a local endpoint.
                if(t==4)t=3;
                if(t==12)t=5;
            }
            int fx = u % sx, fy = v % 4;
            P p{};
            for (int c = 0; c < 4; c++) {
                int z[2];
                for (U i = 0; i < 2; i++) {
                    auto sample = [&](U a, U d) { return get(a, d).colors[i][c]; };
                    int val = (sample(u, v) * (int(sx) - fx) + sample(u + sx, v) * fx) * (4 - fy) +
                              (sample(u, v + 4) * (int(sx) - fx) + sample(u + sx, v + 4) * fx) * fy;
                    if(hard)val=g.colors[i][c]*int(4*sx);
                    int k = (two ? 1 : 0) + (c == 3 ? 0 : 1);
                    z[i] = (val >> k) + (val >> (k + (c == 3 ? 4 : 5)));
                }
                int d = t == 12 ? 4 : t;
                p[c == 3 ? 3 : 2 - c] = byte(c == 3 && t == 12 ? 0 : ((8 - d) * z[0] + d * z[1]) / 8);
            }
            o.put(size_t(y) * w + x, p);
        }
}
