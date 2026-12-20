// Independent LZ records with canonical Huffman tables. Bound solid chains and reject
// executable filters, PPM, encrypted records and split volumes.
struct Bits {
    B data;
    size_t bit = 0, limit;
    U get(U n) {
        check(n <= 24 && bit + n <= limit);
        U v = 0;
        while (n--) {
            v = v * 2 + ((data[bit / 8] >> (7 - bit % 8)) & 1);
            ++bit;
        }
        return v;
    }
};
struct Codes {
    U first[16]{}, offset[16]{}, count[16]{}, symbols[306]{};
    void build(B lengths) {
        *this = Codes{};
        check(lengths.size() <= 306);
        for (auto n : lengths) {
            check(n <= 15);
            if (n)
                count[n]++;
        }
        U used = 0;
        for (U n = 1; n <= 15; n++) {
            first[n] = 2 * (first[n - 1] + count[n - 1]);
            check(first[n] + count[n] <= (1u << n));
            offset[n] = used;
            for (U i = 0; i < lengths.size(); i++)
                if (lengths[i] == n)
                    symbols[used++] = i;
        }
    }
    U read(Bits &bits) const {
        U v = 0;
        for (U n = 1; n <= 15; ++n) {
            v = 2 * v + bits.get(1);
            if (v - first[n] < count[n])
                return symbols[offset[n] + v - first[n]];
        }
        throw std::runtime_error("Invalid archive code");
    }
};
struct Window {
    Bytes out;
    U history[4]{}, lastLength = 0, previousLow = 0, repeatLow = 0;
    Codes main, dist, low, run;
    Bytes table;
    void expand(B data, U expected, bool modern) {
        bool last = false;
        table.resize(modern ? 430 : 404);
        auto length = [](Bits &in, U slot, bool v5) {
            U n = slot < 8 ? 0 : (slot >> 2) - 1;
            return (v5 ? 2u : 3u) + (n ? ((4 + (slot & 3)) << n) + in.get(n) : slot);
        };
        for (U block = 0; !last; block++) {
            check(block < 1024 && !data.empty());
            bool fresh = true;
            Bits bits{data, 0, data.size() * 8};
            if (modern) {
                auto flags = bits.get(8), sum = bits.get(8);
                U bytes = 1 + ((flags >> 3) & 3);
                check(bytes <= 3);
                U size = le(data, 2, bytes);
                check(size && sum == ((0x5a ^ flags ^ size ^ (size >> 8) ^ (size >> 16)) & 255));
                bits = {slice(data, 2 + bytes, size), 0, size_t(size) * 8 - 7 + (flags & 7)};
                data = data.subspan(2 + bytes + size);
                fresh = flags & 128;
                last = flags & 64;
            } else {
                check(!bits.get(1));
                if (!bits.get(1))
                    std::fill(table.begin(), table.end(), 0);
            }
            if (fresh) {
                Bytes lengths;
                while (lengths.size() < 20) {
                    auto v = bits.get(4);
                    if (v == 15) {
                        auto n = bits.get(4);
                        if (n) {
                            check(lengths.size() + n + 2 <= 20);
                            lengths.insert(lengths.end(), n + 2, 0);
                            continue;
                        }
                    }
                    lengths.push_back(uint8_t(v));
                }
                Codes pre;
                pre.build(lengths);
                for (U i = 0; i < table.size();) {
                    U v = pre.read(bits);
                    if (v < 16) {
                        table[i] = uint8_t((v + (modern ? 0 : table[i])) & 15);
                        ++i;
                        continue;
                    }
                    auto n = (v & 1) ? 11 + bits.get(7) : 3 + bits.get(3);
                    check(i + n <= table.size() && (i || v >= 18));
                    auto item = v < 18 ? table[i - 1] : uint8_t(0);
                    std::fill_n(table.data() + i, n, item);
                    i += n;
                }
                B t = table;
                U m = modern ? 306 : 299, d = modern ? 64 : 60;
                main.build(t.first(m));
                dist.build(t.subspan(m, d));
                low.build(t.subspan(m + d, modern ? 16 : 17));
                run.build(t.subspan(m + d + (modern ? 16 : 17)));
                previousLow = repeatLow = 0;
            } else
                check(block > 0 || !out.empty());
            while (bits.bit < bits.limit) {
                U v = main.read(bits);
                if (v < 256) {
                    check(out.size() < expected);
                    out.push_back(uint8_t(v));
                    continue;
                }
                if (!modern && v == 256) {
                    if (!bits.get(1)) {
                        bits.get(1);
                        last = true;
                    } else
                        data = data.subspan((bits.bit + 7) / 8);
                    break;
                }
                check(v > (modern ? 256u : 257u));
                U n = 0, back = 0, index = 3;
                if (v == (modern ? 257u : 258u)) {
                    index = 0;
                    n = lastLength;
                    back = history[0];
                } else if (v <= (modern ? 261u : 262u)) {
                    index = v - (modern ? 258 : 259);
                    back = history[index];
                    n = length(bits, run.read(bits), modern) - (modern ? 0 : 1);
                } else if (!modern && v < 271) {
                    constexpr U sizes[] = {2, 2, 3, 4, 5, 6, 6, 6}, starts[] = {1, 5, 9, 17, 33, 65, 129, 193};
                    back = starts[v - 263] + bits.get(sizes[v - 263]);
                    n = 2;
                } else {
                    n = length(bits, v - (modern ? 262 : 271), modern);
                    U slot = dist.read(bits);
                    if (slot < 4)
                        back = slot + 1;
                    else {
                        U extra = modern || slot < 34 ? slot / 2 - 1 : slot < 48 ? 16 : 18;
                        check(extra <= 25);
                        back = 1 + (modern || slot < 34 ? ((2 + (slot & 1)) << extra)
                                    : slot < 48         ? (slot - 30) << 16
                                                        : (slot - 40) << 18);
                        if (extra < 4 || (!modern && slot <= 9))
                            back += bits.get(extra);
                        else {
                            back += bits.get(extra - 4) << 4;
                            if (repeatLow)
                                --repeatLow;
                            else {
                                U q = low.read(bits);
                                if (q == 16)
                                    repeatLow = 15;
                                else
                                    previousLow = q;
                            }
                            back += previousLow;
                        }
                    }
                    if (back >= (modern ? 257u : 8192u))
                        n++;
                    if (modern && back > 8192)
                        n++;
                    if (back > (modern ? 262144u : 262143u))
                        n++;
                }
                check(back && back <= out.size() && n && n <= expected - out.size());
                for (U j = index; j; j--)
                    history[j] = history[j - 1];
                history[0] = back;
                lastLength = n;
                while (n--) {
                    auto x = out[out.size() - back];
                    out.push_back(x);
                }
            }
        }
        check(out.size() == expected);
    }
};
