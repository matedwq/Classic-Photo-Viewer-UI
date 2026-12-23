// ASTC block modes and simplex interpolation, Khronos Data Format 1.3, section 23.
struct Quant {
    U bits, base = 1;
    U length(U count) const {
        return count * bits + (base == 3 ? (count * 8 + 4) / 5 : base == 5 ? (count * 7 + 2) / 3 : 0);
    }
    int expand(U low, U digit, bool weight) const {
        if (base == 1) {
            U target = weight ? 6 : 8, v = low, n = bits;
            while (n < target) {
                v = (v << bits) | low;
                n += bits;
            }
            v >>= n - target;
            return int(v + (weight && v > 32));
        }
        bool trit = base == 3;
        if (!bits) {
            constexpr int map[] = {0, 16, 32, 48, 64};
            return map[trit ? digit * 2 : digit];
        }
        U x = low >> 1, mask = (low & 1) ? (weight ? 127 : 511) : 0;
        if (weight) {
            U b = bits == 1 ? 0 : bits == 2 ? (trit ? 69 : 66) * x : 33 * x;
            U factor = bits == 1 ? (trit ? 50 : 28) : bits == 2 ? (trit ? 23 : 13) : 11;
            U v = (mask & 32) | (((digit * factor + b) ^ mask) >> 2);
            return int(v + (v > 32));
        }
        constexpr U factors[][7] = {{0, 204, 93, 44, 22, 11, 5}, {0, 113, 54, 26, 13, 6, 0}};
        U b = x << (10 - bits);
        if (bits == 2)
            b += x * (trit ? 22 : 12);
        if (bits == 3)
            b += trit ? x * 5 : x * 2 + (x >> 1);
        if (bits >= 4)
            b += x >> (2 * (bits - 4) + U(!trit));
        return int((mask & 128) | (((digit * factors[!trit][bits] + b) ^ mask) >> 2));
    }
    void unpack(Bits &reader, int *dst, U count, bool weight) const {
        constexpr U trits[] = {2, 2, 1, 2, 1}, quints[] = {3, 2, 2};
        while (count) {
            U group = std::min(count, base == 3 ? 5u : base == 5 ? 3u : 1u);
            U v = 0, shift = 0, low[5], d[5]{};
            for (U j = 0; j < group; j++) {
                low[j] = reader.take(bits);
                U n = base == 3 ? trits[j] : base == 5 ? quints[j] : 0;
                if (n) {
                    v |= reader.take(n) << shift;
                    shift += n;
                }
            }
            if (base == 3) {
                U c = v & 31;
                if ((v & 28) == 28) {
                    c = ((v >> 3) & 28) | (v & 3);
                    d[4] = d[3] = 2;
                } else if ((v & 96) == 96) {
                    d[4] = 2;
                    d[3] = v >> 7;
                } else {
                    d[4] = v >> 7;
                    d[3] = (v >> 5) & 3;
                }
                if ((c & 3) == 3) {
                    d[2] = 2;
                    d[1] = c >> 4;
                    d[0] = std::min(2u, (c >> 2) & 3);
                } else if ((c & 12) == 12) {
                    d[2] = d[1] = 2;
                    d[0] = c & 3;
                } else {
                    d[2] = c >> 4;
                    d[1] = (c >> 2) & 3;
                    d[0] = c & 3;
                }
            } else if (base == 5) {
                if ((v & 102) == 6) {
                    d[0] = d[1] = 4;
                    d[2] = (v & 1) ? 4 : (v >> 3) & 3;
                } else {
                    U c = v & 31;
                    d[2] = v >> 5;
                    if ((v & 6) == 6) {
                        d[2] = 4;
                        c = (v & 25) | ((~v >> 4) & 6);
                    }
                    if ((c & 7) == 5) {
                        d[1] = 4;
                        d[0] = c >> 3;
                    } else {
                        d[0] = c & 7;
                        d[1] = c >> 3;
                    }
                }
            }
            for (U j = 0; j < group; j++)
                *dst++ = expand(low[j], d[j], weight);
            count -= group;
        }
    }
};
struct Endpoints {
    int lo[4]{0, 0, 0, 255}, hi[4]{0, 0, 0, 255};
    bool hdr{}, hdrAlpha{};
    void high(const int *v, U m) {
        hdr = true;
        if (m == 2 || m == 3) {
            int x = v[0], y = v[1], a = 0, b = 0;
            if (m == 2) {
                a = (x <= y ? 16 * x : 16 * y + 8);
                b = (x <= y ? 16 * y : 16 * x - 8);
            } else {
                int shift = x & 128 ? 2 : 1, mask = (1 << (3 + shift)) - 1;
                a = ((y & ~mask) << 4) | ((x & 127) << shift);
                b = std::min(4095, a + ((y & mask) << shift));
            }
            for (int i = 0; i < 3; i++) {
                lo[i] = a;
                hi[i] = b;
            }
            return;
        }
        if (m == 7) {
            // ASTC table C.2.20. Low five bits hold the secondary fields.
            constexpr int place[6][7] = {{9, 8, 7, 10, 6, 54, 53},   {8, 21, 7, 37, 6, 10, 9},
                                         {9, 8, 7, 6, 55, 54, 53},   {8, 21, 7, 37, 6, 54, 53},
                                         {22, 21, 38, 37, 6, 7, 53}, {22, 21, 38, 37, 6, 54, 53}};
            int t = (v[0] >> 6) | ((v[1] >> 7) << 2) | ((v[2] >> 7) << 3), major = t == 15  ? 0
                                                                                   : t < 12 ? t >> 2
                                                                                            : t & 3;
            int mode = t == 15 ? 5 : t < 12 ? t & 3 : 4;
            int fields[] = {v[0] & 63, v[1] & 31, v[2] & 31, v[3] & 31};
            int bits[] = {v[1] >> 6, v[1] >> 5, v[2] >> 6, v[2] >> 5, v[3] >> 7, v[3] >> 6, v[3] >> 5};
            for (int i = 0; i < 7; i++) {
                auto j = place[mode][i];
                fields[j / 16] |= (bits[i] & 1) << (j % 16);
            }
            if (mode != 5) {
                fields[1] = fields[0] - fields[1];
                fields[2] = fields[0] - fields[2];
            }
            std::swap(fields[0], fields[major]);
            for (int i = 0; i < 3; i++) {
                int step = 1 << std::max(1, mode);
                hi[i] = std::clamp(step * fields[i], 0, 4095);
                lo[i] = std::clamp(step * (fields[i] - fields[3]), 0, 4095);
            }
            return;
        }
        int major = (v[4] >> 7) | ((v[5] >> 7) << 1);
        if (major == 3) {
            for (int i = 0; i < 3; i++) {
                lo[i] = (v[2 * i] & 127) * 32;
                hi[i] = (v[2 * i + 1] & 127) * 32;
                if (i != 2) {
                    lo[i] = v[2 * i] * 16;
                    hi[i] = v[2 * i + 1] * 16;
                }
            }
        } else {
            int k = (v[1] >> 7) | ((v[2] >> 7) << 1) | ((v[3] >> 7) << 2);
            int base = v[0] + 4 * (v[1] & 64), down = v[1] & 63, side[] = {v[2] & 63, v[3] & 63};
            int step = 8 >> (k / 2);
            if (k == 2 || k == 5 || k == 7)
                base |= (v[2] & 64) << 3;
            if (k == 3)
                base |= (v[4] & 64) << 3;
            if (k == 4 || k == 6)
                base |= ((v[4] & 32) << 4) | ((v[5] & 32) << 5);
            if (k == 5 || k == 7)
                base |= (v[3] & 64) << 4;
            if (k >= 6)
                base |= (v[4] & 64) << 5;
            if (k == 2)
                down |= v[3] & 64;
            if (k == 3 || k >= 5)
                down |= v[5] & 64;
            if (k == 5)
                down |= (v[4] & 64) << 1;
            lo[0] = std::max(0, (base - down) * step);
            hi[0] = base * step;
            for (int j = 0; j < 2; j++) {
                if (k != 2 && k != 5 && k != 7)
                    side[j] |= v[2 + j] & 64;
                if (k == 1 || k == 4)
                    side[j] |= (v[4 + j] & 64) << 1;
                U n = k == 0 || k == 2 ? 7 : k == 4 || k == 6 ? 5 : 6;
                int diff = sign(v[4 + j] & ((1u << n) - 1), n);
                hi[1 + j] = std::max(0, (base - side[j]) * step);
                lo[1 + j] = std::clamp((base - side[j] - down - diff) * step, 0, 4095);
            }
            std::swap(lo[0], lo[major]);
            std::swap(hi[0], hi[major]);
        }
        if (m == 14) {
            lo[3] = v[6];
            hi[3] = v[7];
        }
        if (m == 15) {
            hdrAlpha = true;
            U k = (v[6] >> 7) | ((v[7] >> 6) & 2);
            if (k == 3) {
                lo[3] = (v[6] & 127) * 32;
                hi[3] = (v[7] & 127) * 32;
            } else {
                int step = 16 >> k;
                lo[3] = ((v[6] & 127) | (((v[7] & 127) << (k + 1)) & 0x780)) * step;
                hi[3] = std::clamp(lo[3] + step * sign(v[7] & (63 >> k), 6 - k), 0, 4095);
            }
        }
    }
    void decode(int *v, U m) {
        if (m == 2 || m == 3 || m == 7 || m == 11 || m >= 14) {
            high(v, m);
            return;
        }
        if (m == 1) {
            v[0] = (v[0] >> 2) | (v[1] & 192);
            v[1] = std::min(255, v[0] + (v[1] & 63));
        }
        if (m == 6 || m == 10) {
            for (int c = 0; c < 3; c++) {
                lo[c] = v[c] * v[3] >> 8;
                hi[c] = v[c];
            }
            if (m == 10) {
                lo[3] = v[4];
                hi[3] = v[5];
            }
            return;
        }
        for (U c = 0; c <= m / 4; c++) {
            int a = v[2 * c], z = v[2 * c + 1];
            if (m == 5 || m == 9 || m == 13) {
                a = (a >> 1) | (z & 128);
                z = a + sign((z >> 1) & 63, 6);
            }
            lo[c] = a;
            hi[c] = z;
        }
        if (m <= 5) {
            if (m >= 4) {
                lo[3] = lo[1];
                hi[3] = hi[1];
            }
            lo[1] = lo[2] = lo[0];
            hi[1] = hi[2] = hi[0];
        } else if (lo[0] + lo[1] + lo[2] > hi[0] + hi[1] + hi[2]) {
            for (int j = 0; j < 4; j++) {
                if (j < 2) {
                    lo[j] = (lo[j] + lo[2]) >> 1;
                    hi[j] = (hi[j] + hi[2]) >> 1;
                }
                std::swap(lo[j], hi[j]);
            }
        }
        for (int j = 0; j < 4; j++) {
            lo[j] = clamp8(lo[j]);
            hi[j] = clamp8(hi[j]);
        }
    }
    P mix(int w, int w2, U plane) const {
        P p;
        for (U c = 0; c < 4; c++) {
            int t = c == plane ? w2 : w;
            int value = (64 - t) * lo[c] + t * hi[c];
            if (c == 3 ? hdrAlpha : hdr) {
                U lns = (value + 2) >> 2, mantissa = lns & 2047;
                U mant = mantissa < 512     ? 3 * mantissa
                         : mantissa >= 1536 ? 5 * mantissa - 2048
                                            : 4 * mantissa - 512;
                U code = ((lns >> 11) << 10) + (mant >> 3);
                if (c == 3)
                    p[3] = byte(std::min(1.f, halfValue(code)) * 255 + .5f);
                else
                    p[2 - c] = halfCode(code);
            } else
                p[c == 3 ? 3 : 2 - c] = byte((value + 32) >> 6);
        }
        return p;
    }
};
struct Partitions {
    U sx[4], sy[4], sz[4], bias[4], parts;
    Partitions(U seed, U n, bool small) : parts(n) {
        if (n == 1)
            return;
        seed += 1024 * (n - 1);
        U z = seed;
        z ^= z >> 15;
        z *= 0xeede0891u;
        z ^= z >> 5;
        z += z << 16;
        z ^= z >> 7;
        z ^= z >> 3;
        z ^= z << 6;
        z ^= z >> 17;
        U a = seed & 2 ? 4 : 5, b = n == 3 ? 6 : 5;
        if (!(seed & 1))
            std::swap(a, b);
        for (U i = 0; i < n; i++) {
            U x = z >> (8 * i) & 15, y = z >> (8 * i + 4) & 15;
            sx[i] = ((x * x) >> a) << small;
            sy[i] = ((y * y) >> b) << small;
            U depth=std::rotr(z,int((26+4*i)%16+16))&15;
            sz[i]=((depth*depth)>>(seed&16?a:b))<<small;
            bias[i] = z >> (14 - 4 * i);
        }
    }
    U choose(U x, U y, U layer) const {
        U best = 0, largest = 0;
        for (U i = 0; i < parts; i++) {
            U s = (sx[i] * x + sy[i] * y + sz[i]*layer + bias[i]) & 63;
            if (s > largest) {
                largest = s;
                best = i;
            }
        }
        return best;
    }
};
void astc(B block, P *out, U w, U h, U depth=1, U layer=0) {
    Bits r{block};
    U m = r.take(11);
    if ((m & 511) == 508) {
        check(depth>1 || ((m & 1024) && (block[1] & 8)));
        P p;
        for (U i = 0; i < 4; i++) {
            auto v = le(block, 8 + 2 * i, 2);
            p[i == 3 ? 3 : 2 - i] =
                m & 512 ? (i == 3 ? byte(std::min(1.f, halfValue(v)) * 255 + .5f) : halfCode(v))
                        : byte(v >> 8);
        }
        std::fill_n(out, w * h, p);
        return;
    }
    U a = (m >> 5) & 3, b = (m >> 7) & 3, gx, gy, dual = m >> 10, high = (m >> 9) & 1, range = (m >> 4) & 1;
    U gz=1;
    if (depth>1) {
        if (m&3) {
            range|=(m&3)<<1;
            gx=a+2; gy=b+2; gz=((m>>2)&3)+2;
        } else {
            range|=(m>>1)&6;
            if (b==3) {
                check(a<3);
                gx=a==0?6:2; gy=a==1?6:2; gz=a==2?6:2;
            } else {
                gx=b==0?6:a+2;
                gy=b==1?6:(m>>9)+2;
                gz=b==2?6:b==1?(m>>9)+2:a+2;
                dual=high=0;
            }
        }
    } else if (m & 3) {
        range |= (m & 3) << 1;
        switch ((m >> 2) & 3) {
        case 0:
            gx = b + 4;
            gy = a + 2;
            break;
        case 1:
            gx = b + 8;
            gy = a + 2;
            break;
        case 2:
            gx = a + 2;
            gy = b + 8;
            break;
        default:
            gx = b & 2 ? (b & 1) + 2 : a + 2;
            gy = b & 2 ? a + 2 : b + 6;
        }
    } else {
        range |= (m >> 1) & 6;
        if (b == 2) {
            gx = a + 6;
            gy = (m >> 9) + 6;
            dual = high = 0;
        } else if (b == 3) {
            check(a < 2);
            gx = a ? 10 : 6;
            gy = a ? 6 : 10;
        } else {
            gx = b ? a + 2 : 12;
            gy = b ? 12 : a + 2;
        }
    }
    constexpr Quant ranges[] = {{1},    {0, 3}, {2},    {0, 5}, {1, 3}, {3},    {1, 5},
                                {2, 3}, {4},    {2, 5}, {3, 3}, {5},    {3, 5}, {4, 3},
                                {6},    {4, 5}, {5, 3}, {7},    {5, 5}, {6, 3}, {8}};
    U count = gx * gy * gz * (dual + 1);
    check(range >= 2 && count <= 64 && gx <= w && gy <= h && gz<=depth);
    auto weight = ranges[high * 6 + range - 2];
    U total = weight.length(count);
    check(total >= 24 && total <= 96);
    U tail = 128 - total, n = r.take(2) + 1, seed = n == 1 ? 0 : r.take(10), mode = r.take(n == 1 ? 4 : 6),
      cem[4]{};
    check(!dual || n < 4);
    if (n == 1 || !(mode & 3))
        std::fill_n(cem, n, n == 1 ? mode : mode >> 2);
    else {
        U extra = n * 3 - 4;
        tail -= extra;
        mode |= Bits{block, tail}.take(extra) << 6;
        for (U j = 0; j < n; j++)
            cem[j] = 4 * ((mode & 3) - 1 + ((mode >> (2 + j)) & 1)) + ((mode >> (2 + n + 2 * j)) & 3);
    }
    U plane = 4;
    if (dual) {
        tail -= 2;
        plane = Bits{block, tail}.take(2);
    }
    U values = 0;
    for (U i = 0; i < n; i++)
        values += 2 * (cem[i] / 4 + 1);
    check(values <= 18 && tail >= r.pos + ranges[4].length(values));
    U q = 20;
    while (ranges[q].length(values) > tail - r.pos)
        --q;
    int e[18], weights[65]{};
    ranges[q].unpack(r, e, values, false);
    Endpoints palettes[4];
    U at = 0;
    for (U i = 0; i < n; i++) {
        palettes[i].decode(e + at, cem[i]);
        at += 2 * (cem[i] / 4 + 1);
    }
    static constexpr auto reversed = [] {
        std::array<byte, 256> t{};
        for (U i = 1; i < 256; i++)
            t[i] = byte((t[i >> 1] >> 1) | ((i & 1) << 7));
        return t;
    }();
    byte bytes[16];
    for (U i = 0; i < 16; i++)
        bytes[i] = reversed[block[15 - i]];
    Bits wr{bytes};
    weight.unpack(wr, weights, count, true);
    Partitions subsets(seed, n, w * h * depth < 32);
    U z=depth==1?0:(((1024+depth/2)/(depth-1))*layer*(gz-1)+32)>>6;
    for (U y = 0; y < h; y++)
        for (U x = 0; x < w; x++) {
            auto grid = [](U v, U size, U g) {
                return (((1024 + size / 2) / (size - 1)) * v * (g - 1) + 32) >> 6;
            };
            U u = grid(x, w, gx), v = grid(y, h, gy), i = (u >> 4) + gx * (v >> 4);
            i+=(z>>4)*gx*gy;
            int fx = u & 15, fy = v & 15, xy = (fx * fy + 8) >> 4;
            auto interp = [&](U offset) {
                auto read = [&](U j) { return weights[std::min(count, (j + i) * (1 + dual) + offset)]; };
                if (depth>1) {
                    // Traverse the four corners of the simplex in descending
                    // fractional order. Ties give the intervening corner zero weight.
                    int p=fx,q=fy,t=z&15;
                    U s=1,j=gx,k=gx*gy;
                    if (p<q) {std::swap(p,q);std::swap(s,j);}
                    if (q<t) {std::swap(q,t);std::swap(j,k);}
                    if (p<q) {std::swap(p,q);std::swap(s,j);}
                    return ((16-p)*read(0)+(p-q)*read(s)+(q-t)*read(s+j)+t*read(s+j+k)+8)>>4;
                }
                return ((16 - fx - fy + xy) * read(0) + (fx - xy) * read(1) + (fy - xy) * read(gx) +
                        xy * read(gx + 1) + 8) >>
                       4;
            };
            out[y * w + x] =
                palettes[n == 1 ? 0 : subsets.choose(x, y, layer)].mix(interp(0), dual ? interp(1) : 0, plane);
        }
}
