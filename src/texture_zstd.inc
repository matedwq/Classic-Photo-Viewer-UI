// KTX2 supercompression scheme 2. Bounded single-frame RFC 8878 decoder.
// No dictionaries, skippable frames or cross-level history.
namespace zframe {
// RFC 8878 content checksum, low word of XXH64 with seed zero.
U checksum(B b) {
    constexpr Wide p = 11400714785074694791ull, q = 14029467366897019727ull, r = 1609587929392839161ull,
                   s = 9650029242287828579ull, t = 2870177450012600261ull;
    auto lane = [&](Wide value, Wide x) { return std::rotl(value + q * x, 31) * p; };
    auto next = [&]() {
        Wide v = 0;
        std::memcpy(&v, b.data(), 8);
        b = b.subspan(8);
        return v;
    };
    size_t length = b.size();
    Wide h = t;
    if (length >= 32) {
        Wide a[] = {p + q, q, 0, Wide(0) - p};
        while (b.size() >= 32)
            for (auto &v : a)
                v = lane(v, next());
        h = std::rotl(a[0], 1) + std::rotl(a[1], 7) + std::rotl(a[2], 12) + std::rotl(a[3], 18);
        for (auto v : a)
            h = (h ^ lane(0, v)) * p + s;
    }
    h += length;
    while (b.size() >= 8)
        h = std::rotl(h ^ lane(0, next()), 27) * p + s;
    if (b.size() >= 4) {
        h = std::rotl(h ^ (le(b, 0) * p), 23) * q + r;
        b = b.subspan(4);
    }
    for (auto v : b)
        h = std::rotl(h ^ (v * t), 11) * p;
    h = (h ^ (h >> 33)) * q;
    h = (h ^ (h >> 29)) * r;
    return U(h ^ (h >> 32));
}
struct Back {
    B b;
    U end;
    explicit Back(B data) : b(data), end(U(data.size() * 8)) {
        check(!b.empty() && b.back());
        end -= 9 - std::bit_width(b.back());
    }
    U take(U n) {
        check(n <= end && n <= 31);
        end -= n;
        Wide v = 0;
        for (U i = 0; i < (n + end % 8 + 7) / 8; i++)
            v |= Wide(b[end / 8 + i]) << (8 * i);
        return U(v >> (end % 8)) & ((1u << n) - 1);
    }
};
struct State {
    U symbol, n, next;
};
struct Fse {
    State slots[512]{};
    U log = 0;
    bool valid = false;
    void spread(const int *freq, U symbols, U bits) {
        log = bits;
        U count = 1u << bits, end = count, at = 0, next[256]{};
        for (U s = 0; s < symbols; s++) {
            if (freq[s] < 0) {
                check(end);
                slots[--end].symbol = s;
                next[s] = 1;
            } else
                next[s] = freq[s];
        }
        check(end);
        for (U s = 0; s < symbols; s++)
            for (int j = 0; j < freq[s]; j++) {
                slots[at].symbol = s;
                do {
                    at = (at + count / 2 + count / 8 + 3) & (count - 1);
                } while (at >= end);
            }
        check(!at);
        for (U i = 0; i < count; i++) {
            auto &slot = slots[i];
            U x = next[slot.symbol]++;
            check(x && x < 2 * count);
            slot.n = bits + 1 - std::bit_width(x);
            slot.next = (x << slot.n) - count;
        }
        valid = true;
    }
    U description(B b, U cap, U maximum) {
        Bits r{b};
        U bits = r.take(4) + 5;
        check(bits <= cap);
        int freq[256]{};
        U n = 0, left = 1u << bits;
        while (left) {
            U power = std::bit_width(left + 1) - 1, cut = (2u << power) - 2 - left;
            U v = r.take(power);
            if (v >= cut && r.take(1))
                v += (1u << power) - cut;
            check(n < maximum && v <= left + 1);
            freq[n++] = int(v) - 1;
            if (v == 1) {
                U run = 0;
                do {
                    run = r.take(2);
                    n += run;
                    check(n <= maximum);
                } while (run == 3);
            } else
                left -= v ? v - 1 : 1;
        }
        spread(freq, n, bits);
        return (r.pos + 7) / 8;
    }
    void set(B &b, U mode, std::span<const int> standard, U bits, U cap, U maximum) {
        switch (mode) {
        case 0:
            spread(standard.data(), U(standard.size()), bits);
            break;
        case 1:
            check(!b.empty() && b[0] < maximum);
            log = 0;
            slots[0] = {b[0], 0, 0};
            valid = true;
            b = b.subspan(1);
            break;
        case 2: {
            U n = description(b, cap, maximum);
            b = b.subspan(n);
            break;
        }
        case 3:
            check(valid);
            break;
        }
    }
};
struct Tree {
    struct Code {
        byte value, n;
    };
    Code tab[2048]{};
    U bits = 0;
    B read(B b) {
        check(!b.empty());
        U first = b[0], n = 0;
        byte weight[256]{};
        if (first >= 128) {
            n = first - 127;
            auto v = slice(b, 1, (n + 1) / 2);
            for (U i = 0; i < n; i++)
                weight[i] = (v[i / 2] >> (i & 1 ? 0 : 4)) & 15;
            b = b.subspan(1 + v.size());
        } else {
            auto v = slice(b, 1, first);
            Fse f;
            U at = f.description(v, 6, 12);
            Back r(v.subspan(at));
            U state[] = {r.take(f.log), r.take(f.log)};
            for (U j = 0;; j ^= 1) {
                check(n < 255);
                auto a = f.slots[state[j]];
                weight[n++] = byte(a.symbol);
                if (a.n > r.end) {
                    check(n < 255);
                    weight[n++] = byte(f.slots[state[j ^ 1]].symbol);
                    break;
                }
                state[j] = a.next + r.take(a.n);
            }
            b = b.subspan(first + 1);
        }
        U sum = 0;
        for (U i = 0; i < n; i++) {
            check(weight[i] <= 11);
            sum += (1u << weight[i]) >> 1;
        }
        bits = std::bit_width(sum);
        check(bits && bits <= 11);
        U missing = (1u << bits) - sum;
        check(std::has_single_bit(missing));
        weight[n++] = byte(std::bit_width(missing));
        U at = 0;
        for (U j = 1; j <= bits; j++)
            for (U i = 0; i < n; i++)
                if (weight[i] == j) {
                    U width = 1u << (j - 1);
                    check(at + width <= 2048);
                    std::fill_n(tab + at, width, Code{byte(i), byte(bits + 1 - j)});
                    at += width;
                }
        check(at == 1u << bits);
        return b;
    }
    void stream(B b, std::span<byte> dest) const {
        check(bits);
        Back r(b);
        for (auto &v : dest) {
            U width = std::min(bits, r.end), peek = r.take(width) << (bits - width);
            Code c = tab[peek];
            check(c.n <= width);
            r.end += width - c.n;
            v = c.value;
        }
        check(!r.end);
    }
    void decode(B b, std::span<byte> dst, bool four) const {
        if (!four) {
            stream(b, dst);
            return;
        }
        U len = U(dst.size() + 3) / 4, at = 6;
        check(dst.size() >= 3 * len);
        for (U i = 0; i < 3; i++) {
            U n = le(b, i * 2, 2);
            stream(slice(b, at, n), dst.subspan(len * i, len));
            at += n;
        }
        stream(b.subspan(at), dst.subspan(len * 3));
    }
};
struct Decoder {
    Fse l, m, d;
    Tree tree;
    U history[3] = {1, 4, 8};
    std::vector<byte> out, lit;
    U limit;
    explicit Decoder(U size) : limit(size) { out.reserve(size); }
    B literals(B b) {
        check(!b.empty());
        U type = b[0] & 3, mode = (b[0] >> 2) & 3;
        if (type < 2) {
            U hdr = mode == 3 ? 3 : mode == 1 ? 2 : 1;
            U n = le(b, 0, hdr) >> (hdr == 1 ? 3 : 4);
            check(n <= 131072);
            auto payload = slice(b, hdr, type ? 1 : n);
            if (type)
                lit.assign(n, payload[0]);
            else
                lit.assign(payload.begin(), payload.end());
            return b.subspan(hdr + payload.size());
        }
        Bits r{b, 4};
        U w = mode < 2 ? 10 : mode == 2 ? 14 : 18, size = r.take(w), length = r.take(w);
        check(size <= 131072);
        auto data = slice(b, r.pos / 8, length);
        lit.resize(size);
        if (type == 2)
            data = tree.read(data);
        tree.decode(data, lit, mode != 0);
        return b.subspan(r.pos / 8 + length);
    }
    void compressed(B b) {
        b = literals(b);
        check(!b.empty());
        U n = b[0];
        b = b.subspan(1);
        U p = 0;
        if (n) {
            if (n == 255) {
                n = 0x7f00 + le(b, 0, 2);
                b = b.subspan(2);
            } else if (n >= 128) {
                n = ((n - 128) << 8) + le(b, 0, 1);
                b = b.subspan(1);
            }
            check(!b.empty() && !(b[0] & 3) && n <= 43690);
            U mode = b[0];
            b = b.subspan(1);
            constexpr int lengthFreq[] = {4, 3, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 1, 1,  1,  2,  2,
                                          2, 2, 2, 2, 2, 2, 2, 3, 2, 1, 1, 1, 1, 1, -1, -1, -1, -1};
            constexpr int distanceFreq[] = {1, 1, 1, 1, 1, 1, 2, 2, 2, 1,  1,  1,  1,  1, 1,
                                            1, 1, 1, 1, 1, 1, 1, 1, 1, -1, -1, -1, -1, -1};
            constexpr int matchFreq[] = {1, 4, 3, 2, 2, 2, 2, 2, 2, 1, 1,  1,  1,  1,  1,  1,  1, 1,
                                         1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,  1,  1,  1,  1,  1,  1, 1,
                                         1, 1, 1, 1, 1, 1, 1, 1, 1, 1, -1, -1, -1, -1, -1, -1, -1};
            l.set(b, mode >> 6, lengthFreq, 6, 9, 36);
            d.set(b, (mode >> 4) & 3, distanceFreq, 5, 8, 32);
            m.set(b, (mode >> 2) & 3, matchFreq, 6, 9, 53);
            Back r(b);
            U ls = r.take(l.log), ds = r.take(d.log), ms = r.take(m.log);
            constexpr U lb[] = {16, 18, 20, 22, 24, 28, 32, 40, 48, 64},
                        lext[] = {1, 1, 1, 1, 2, 2, 3, 3, 4, 6};
            constexpr U mb[] = {35, 37, 39, 41, 43, 47, 51, 59, 67, 83, 99},
                        mext[] = {1, 1, 1, 1, 2, 2, 3, 3, 4, 4, 5};
            for (U i = 0; i < n; i++) {
                auto a = l.slots[ls], z = m.slots[ms], off = d.slots[ds];
                U distance = (1u << off.symbol) + r.take(off.symbol);
                U mc = z.symbol, lc = a.symbol;
                U match = mc < 32   ? mc + 3
                          : mc < 43 ? mb[mc - 32] + r.take(mext[mc - 32])
                                    : (1u << (mc - 36)) + 3 + r.take(mc - 36);
                U copy = lc < 16   ? lc
                         : lc < 26 ? lb[lc - 16] + r.take(lext[lc - 16])
                                   : (1u << (lc - 19)) + r.take(lc - 19);
                if (i + 1 < n) {
                    ls = a.next + r.take(a.n);
                    ms = z.next + r.take(z.n);
                    ds = off.next + r.take(off.n);
                }
                if (distance <= 3) {
                    U index = distance - 1 + U(copy == 0);
                    distance = index == 3 ? history[0] - 1 : history[index];
                    if (index >= 2)
                        history[2] = history[1];
                    if (index)
                        history[1] = history[0];
                } else {
                    distance -= 3;
                    history[2] = history[1];
                    history[1] = history[0];
                }
                history[0] = distance;
                check(p + copy <= lit.size() && out.size() + copy + match <= limit);
                out.insert(out.end(), lit.begin() + p, lit.begin() + p + copy);
                p += copy;
                check(distance && distance <= out.size());
                auto start = out.size();
                out.resize(start + match);
                if (distance >= match)
                    std::memcpy(out.data() + start, out.data() + start - distance, match);
                else
                    for (size_t j = start; j < out.size(); j++)
                        out[j] = out[j - distance];
            }
            check(!r.end);
        }
        check(out.size() + lit.size() - p <= limit);
        out.insert(out.end(), lit.begin() + p, lit.end());
    }
};
} // namespace zframe
std::vector<byte> zstd(B b, U size) {
    check(le(b, 0) == 0xfd2fb528 && b.size() >= 6);
    U flags = b[4];
    check(!(flags & 11));
    bool single = flags & 32;
    U pos = single ? 5 : 6;
    U n = flags >> 6 ? (1u << (flags >> 6)) : U(single);
    if (n) {
        if (n == 8)
            check(!le(b, pos + 4));
        check(size == le(b, pos, std::min(n, 4u)) + (n == 2 ? 256u : 0u));
        pos += n;
    }
    zframe::Decoder state(size);
    for (U i = 0;; i++) {
        check(i <= 8192);
        U hdr = le(b, pos, 3);
        pos += 3;
        U count = hdr >> 3, kind = (hdr >> 1) & 3;
        check(kind < 3 && count <= 131072);
        B part = slice(b, pos, kind == 1 ? 1 : count);
        pos += U(part.size());
        size_t start = state.out.size();
        if (kind == 2)
            state.compressed(part);
        else {
            check(count <= size - start);
            if (kind == 1)
                state.out.insert(state.out.end(), count, part[0]);
            else
                state.out.insert(state.out.end(), part.begin(), part.end());
        }
        check(state.out.size() - start <= 131072);
        if (hdr & 1)
            break;
    }
    check(state.out.size() == size && b.size() == pos + ((flags & 4) ? 4 : 0));
    if (flags & 4)
        check(zframe::checksum(state.out) == le(b, pos));
    return std::move(state.out);
}
