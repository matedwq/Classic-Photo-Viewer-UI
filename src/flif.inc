// FLIF16 scanline and progressive coding. Arithmetic state is continuous across model
// descriptions and pixels. All contexts are private to this image.
namespace flif {
struct Range {
    int low = 0, high = 255;
};
struct Model {
    int zero = 1000, sign = 2048;
    using Prob = std::array<int, 17>;
    std::array<Prob, 2> exponent;
    Prob mantissa{1900, 1850, 1800, 1750, 1650, 1600, 1600, 2048, 2048,
                  2048, 2048, 2048, 2048, 2048, 2048, 2048, 2048};
    Model() {
        exponent.fill(
            {1000, 1200, 1500, 1750, 2000, 2300, 2800, 2400, 2300, 2048, 2048, 2048, 2048, 2048, 2048, 2048, 2048});
    }
};
struct Decoder {
    Cursor r;
    U interval = 1u << 24, value;
    std::array<int, 4096> next{};
    explicit Decoder(B b) : r{b}, value(r.word(3)) {
        for (int i = 2; i < 4095; ++i)
            next[i] = std::min(4094, i + (4096 - i + 9) / 19);
        // Pin successive all-one outcomes to the rounded ideal probability,
        // avoiding accumulated rounding error at the ends of the table.
        double v = 2048;
        while (v < 4093.5) {
            double nv = v + (4096 - v) / 19;
            next[int(v + 0.5)] = int(nv + 0.5);
            v = nv;
        }
    }
    bool choose(U span) {
        bool flag = value >= interval - span;
        if (flag) {
            value -= interval - span;
            interval = span;
        } else
            interval -= span;
        while (interval <= 65536) {
            interval <<= 8;
            value = (value << 8) | r.word(1);
        }
        return flag;
    }
    bool bit() { return choose(interval / 2); }
    bool adaptive(int &chance) {
        bool v = choose(U((uint64_t(interval) * U(chance) + 2048) >> 12));
        chance = v ? next[chance] : 4096 - next[4096 - chance];
        return v;
    }
    int uniform(int maxValue) {
        int a = 0;
        while (a < maxValue) {
            int m = (a + maxValue) / 2;
            if (bit())
                a = m + 1;
            else
                maxValue = m;
        }
        return a;
    }
    int number(Model &m, int low, int high) {
        check(low <= high);
        int bias = std::clamp(0, low, high);
        if (low == high || adaptive(m.zero))
            return bias;
        bool positive = low >= 0 || (high > 0 && adaptive(m.sign));
        int limit = positive ? high - bias : bias - low;
        check(limit > 0 && limit <= 131071);
        int e = 0;
        while ((2 << e) <= limit && !adaptive(m.exponent[positive][e]))
            ++e;
        int n = 1 << e;
        while (e) {
            --e;
            int test = n | (1 << e);
            if (test <= limit && adaptive(m.mantissa[e]))
                n = test;
        }
        return bias + (positive ? n : -n);
    }
};
using Bounds = std::array<Range, 16>;
struct Node {
    Model model;
    int property = -1, count = 0, threshold = 0;
    U branches[2]{};
};
struct Tree {
    std::vector<Node> nodes;
    Model a, b, c;
    U parse(Decoder &d, Bounds bounds, int n, U depth = 0) {
        check(depth <= 64 && nodes.size() < 32768);
        U id = U(nodes.size());
        nodes.emplace_back();
        int k = d.number(a, 0, n) - 1;
        if (k < 0)
            return id;
        Range limits = bounds[k];
        check(limits.low < limits.high);
        nodes[id].property = k;
        nodes[id].count = d.number(b, 1, 512);
        int split = d.number(c, limits.low, limits.high - 1);
        nodes[id].threshold = split;
        bounds[k] = {split + 1, limits.high};
        auto left = parse(d, bounds, n, depth + 1);
        bounds[k] = {limits.low, split};
        auto right = parse(d, bounds, n, depth + 1);
        nodes[id].branches[1] = left;
        nodes[id].branches[0] = right;
        return id;
    }
    Model &select(const int *values) {
        Node *p = &nodes.front();
        while (p->property >= 0) {
            if (p->count > 0) {
                --p->count;
                break;
            }
            auto child = p->branches[values[p->property] > p->threshold];
            if (!p->count) {
                p->count = -1;
                for (U id : p->branches)
                    nodes[id].model = p->model;
                return nodes[child].model;
            }
            p = &nodes[child];
        }
        return p->model;
    }
};
// A bucket narrows the residual interval. Discrete entries also snap
// the predictor to the nearest representable value (lower wins ties).
struct Bucket {
    Range span{1, 0};
    std::vector<int> allowed;
    int snap(int v) const {
        check(span.low <= span.high);
        if (allowed.empty())
            return std::clamp(v, span.low, span.high);
        auto it = std::lower_bound(allowed.begin(), allowed.end(), v);
        if (it == allowed.begin())
            return *it;
        return it == allowed.end() || v - it[-1] <= *it - v ? it[-1] : *it;
    }
    bool contains(int v) const { return v >= span.low && v <= span.high && snap(v) == v; }
};
bool animated(B b) {
    return b.size() >= 10 && is(b, "FLIF") && b[4] >= 0x51 && b[4] <= 0x64;
}
void read(B file, Output &o, Scene *movie = nullptr) {
    check(file.size() >= 10 && file[4] >= 0x31 && file[4] <= 0x64 && file[5] >= '0' && file[5] <= '2');
    bool progressive = (file[4] & 16) == 0;
    U channels = file[4] & 15, count = channels;
    check(channels == 1 || channels == 3 || channels == 4);
    Cursor r{file, 6};
    U w = 1 + r.var(), h = 1 + r.var();
    U frames = animated(file) ? 2 + r.var() : 1;
    check(frames <= 1024 && (!animated(file) || frames >= 2) && w && h);
    for (U i = 0;; i++) {
        check(i < 256);
        U tag = r.word(1);
        if (!tag)
            break;
        check(tag >= 32);
        r.take(3);
        r.take(r.var());
    }
    check(size_t(w) * h <= 16u * 1024 * 1024 / frames);
    if (!o.init("FLIF", w, h))
        return;
    Decoder d(file.subspan(r.pos));
    std::array<Range, 5> lim{};
    int peak = 0;
    for (U c = 0; c < channels; ++c) {
        int bits = file[5] == '0' ? 1 + d.uniform(15) : (file[5] == '1' ? 8 : 16);
        lim[c].high = (1 << bits) - 1;
        peak = std::max(peak, lim[c].high);
    }
    const auto original = lim;
    bool skip = channels == 4 && d.bit();
    if (frames > 1) {
        U loops = U(d.uniform(100));
        std::vector<U> delays(frames);
        for (auto &ms : delays)
            ms = U(d.uniform(60000));
        if (movie) {
            movie->info = o.info;
            movie->frames = frames;
            movie->plays = loops;
            movie->durationNS.reserve(frames);
            for(auto ms:delays)movie->durationNS.push_back(uint64_t(std::max(1u,ms))*1000000);
            movie->delay = [ms = std::move(delays)](unsigned i) { return ms.at(i); };
        }
    }
    check(!d.bit());
    std::array<std::vector<int>, 4> compact;
    int order[] = {0, 1, 2, 3};
    bool subtract = false, ycc = false;
    int yMax = 0, stride = 0;
    std::vector<std::array<int, 4>> palette;
    bool indexedAlpha = false;
    std::array<std::vector<Bucket>, 4> buckets;
    auto domain = [&](U c, int y, int co) {
        Range r = lim[c];
        if (c == 1 || c == 2) {
            if (subtract) {
                r.low = std::max(r.low, -y);
                r.high = std::min(r.high, original[order[c]].high - y);
            }
            if (ycc) {
                int v = std::min(4 * y + 3, 4 * (yMax - y));
                int a = std::abs(co);
                int lo = c == 1 ? -v : std::max(-2 * y - 1, 2 * (y - yMax) + 2 * ((a + 1) / 2));
                int hi = c == 1 ? v : std::min(2 * y + 1 - 2 * (a / 2), 2 * (yMax - y));
                r.low = std::max(lo, r.low);
                r.high = std::min(hi, r.high);
            }
        }
        return r;
    };
    int last = -1;
    std::vector<int> duplicate(frames > 1 ? frames : 0, -1);
    std::vector<std::pair<U, U>> changed;
    while (d.bit()) {
        int t = d.uniform(13);
        check(t > last);
        last = t;
        Model m;
        if (t == 0) {
            for (U c = 0; c < channels; c++) {
                int n = d.number(m, 0, lim[c].high), v = 0;
                lim[c].high = n;
                for (int j = 0; j <= n; j++) {
                    v = d.number(m, v, original[c].high - n + j);
                    compact[c].push_back(v++);
                }
            }
        } else if (t == 1) {
            check(channels >= 3);
            ycc = true;
            yMax = std::max({lim[0].high, lim[1].high, lim[2].high}) | 3;
            lim[0].high = yMax;
            lim[1] = lim[2] = {-yMax, yMax};
        } else if (t == 3) {
            check(channels >= 3 && !ycc);
            subtract = d.number(m, 0, 1) != 0;
            auto old = lim;
            int seen = 0;
            for (U c = 0; c < channels; ++c) {
                int k = d.number(m, 0, int(channels) - 1);
                check(!(seen & (1 << k)));
                seen |= 1 << k;
                order[c] = k;
                lim[c] = old[k];
                if (subtract && c && c < 3)
                    lim[c].low -= lim[0].high;
            }
        } else if (t == 4) {
            for (U c = 0; c < channels; c++) {
                auto &x = lim[c];
                x.low = d.number(m, x.low, x.high);
                x.high = d.number(m, x.low, x.high);
            }
        } else if (t == 5 || t == 6) {
            indexedAlpha = t == 5;
            check(palette.empty() && channels >= (indexedAlpha ? 4u : 3u));
            int n = d.number(m, 1, 30000);
            bool sorted = d.number(m, 0, 1) != 0;
            Model value[4];
            palette.reserve(n);
            for (int j = 0; j < n; ++j) {
                std::array<int, 4> entry{};
                auto prev = j ? palette.back() : entry;
                for (U c : {3u, 0u, 1u, 2u}) {
                    if (c == 3 && !indexedAlpha)
                        continue;
                    auto r = domain(c, entry[0], entry[1]);
                    if (j && sorted) {
                        bool reuse = indexedAlpha ? (c == 3 || (c == 0 && entry[3] == prev[3]))
                                                  : (c == 0 || (c == 1 && entry[0] == prev[0]));
                        if (reuse)
                            r.low = prev[c];
                    }
                    entry[c] = d.number(value[c], r.low, r.high);
                    if (c == 3 && skip && !entry[c])
                        break;
                }
                palette.push_back(entry);
            }
            lim[0] = lim[2] = {0, 0};
            lim[1] = {0, n - 1};
            if (indexedAlpha)
                lim[3] = {1, 1};
        } else if (t == 7) {
            check(channels >= 3 && palette.empty());
            int rows = lim[0].high - lim[0].low + 1;
            stride = 1 + (lim[1].high - lim[1].low) / 4;
            check(rows <= 1024 && size_t(rows) * stride <= 1024 * 1024);
            Model fields[6];
            auto load = [&](U c, Range r) {
                Bucket b;
                if (!d.number(fields[0], 0, 1))
                    return b;
                auto &a = b.span;
                a.low = d.number(fields[1], r.low, r.high);
                a.high = d.number(fields[2], a.low, r.high);
                if (a.high - a.low >= 2 && d.number(fields[3], 0, 1)) {
                    constexpr int caps[] = {255, 510, 5, 255};
                    int n = d.number(fields[4], 2, std::min(caps[c], a.high - a.low));
                    b.allowed.push_back(a.low);
                    for (int k = 1; k < n - 1; ++k)
                        b.allowed.push_back(d.number(fields[5], b.allowed.back() + 1, a.high + 1 - n + k));
                    b.allowed.push_back(a.high);
                }
                return b;
            };
            buckets[0].push_back(load(0, lim[0]));
            buckets[1].resize(rows);
            for (int i = 0; i < rows; ++i) {
                int y = i + lim[0].low;
                if (buckets[0][0].contains(y))
                    buckets[1][i] = load(1, domain(1, y, 0));
            }
            if (lim[2].low < lim[2].high) {
                buckets[2].resize(size_t(rows) * stride);
                for (int i = 0; i < rows; ++i)
                    for (int j = 0; j < stride; ++j) {
                        Range r{131071, -131071};
                        bool present = false;
                        for (int k = 0; k < 4; ++k) {
                            int co = lim[1].low + 4 * j + k;
                            present |= buckets[1][i].contains(co);
                            auto bounds = domain(2, i + lim[0].low, co);
                            r.low = std::min(r.low, bounds.low);
                            r.high = std::max(r.high, bounds.high);
                        }
                        if (present)
                            buckets[2][i * stride + j] = load(2, r);
                    }
                // Empty child buckets create holes even in a continuous
                // parent interval. Restore those before predicting Co.
                for (int i = 0; i < rows; ++i) {
                    auto &b = buckets[1][i];
                    std::vector<int> valid;
                    for (int v = b.span.low; v <= b.span.high; ++v) {
                        auto child = buckets[2][i * stride + (v - lim[1].low) / 4].span;
                        if (child.low <= child.high && b.contains(v))
                            valid.push_back(v);
                    }
                    if (valid.empty())
                        b.span = {1, 0};
                    else
                        b.span = {valid.front(), valid.back()};
                    b.allowed = std::move(valid);
                }
            }
            if (channels == 4)
                buckets[3].push_back(load(3, lim[3]));
        } else if (t == 10 && frames > 1) {
            for (U f = 1; f < frames; ++f)
                duplicate[f] = d.number(m, -1, int(f) - 1);
        } else if (t == 11 && frames > 1) {
            // Non-duplicate rows store leading and trailing unchanged
            // spans in two passes, with a shared adaptive model.
            check(size_t(frames) * h <= 1048576);
            changed.resize(size_t(frames) * h, {0, w});
            for (U f = 1; f < frames; ++f)
                if (duplicate[f] < 0)
                    for (U y = 0; y < h; ++y)
                        changed[f * h + y].first = U(d.number(m, 0, int(w)));
            for (U f = 1; f < frames; ++f)
                if (duplicate[f] < 0)
                    for (U y = 0; y < h; ++y) {
                        auto &span = changed[f * h + y];
                        span.second = w - U(d.number(m, 0, int(w - span.first)));
                    }
        } else if (t == 12 && frames > 1) {
            count = 5;
            if (channels == 1)
                lim[1] = lim[2] = {0, 0};
            if (channels < 4)
                lim[3] = {1, 1};
            lim[4] = {0, d.number(m, 1, int(frames) - 1)};
        } else
            throw std::runtime_error("Unsupported FLIF transform");
    }
    int invisibleMode = progressive && skip && lim[3].low == 0 ? d.uniform(2) : 0;
    const size_t area = size_t(w) * h;
    std::array<Tree, 5> trees;
    // A scanline duplicate has no entropy and cannot introduce a new
    // predictor value. Map each logical frame to its original slot. The
    // progressive stream has independent seed samples, so keep those slots.
    std::vector<size_t> baseOf(frames);
    size_t words=0;
    for(U f=0;f<frames;++f){
        if(!progressive&&f&&duplicate[f]>=0)baseOf[f]=baseOf[unsigned(duplicate[f])];
        else {baseOf[f]=words;words+=area;}
    }
    std::array<std::vector<int>, 5> planes;
    for (U c = 0; c < count; ++c)
        planes[c].assign(words, lim[c].low);
    auto readTrees = [&] {
        for (U c = 0; c < count; ++c) {
            auto delta = [&](U k) {
                int v = lim[k].high - lim[k].low;
                return Range{-v, v};
            };
            if (!delta(c).high)
                continue;
            Bounds props{};
            int n = 0;
            if (c < 3) {
                for (U k = 0; k < c; ++k)
                    props[n++] = lim[k];
                if (count >= 4)
                    props[n++] = lim[3];
            }
            if (!progressive)
                props[n++] = lim[c];
            props[n++] = {0, 2};
            if (progressive && (c == 1 || c == 2))
                props[n++] = delta(0);
            for (int j = 0; j < (progressive ? 4 : 5); ++j)
                props[n++] = delta(c);
            if (progressive) {
                props[n++] = lim[c];
                if (c != 2) {
                    props[n++] = delta(c);
                    props[n++] = delta(c);
                }
            }
            trees[c].nodes.clear();
            trees[c].parse(d, props, n);
        }
    };
    // Both passes use coordinates on the final grid. A refinement
    // fills alternate rows or alternate columns, never a scaled copy.
    auto plane = [&](U c, int z, int mode) {
        auto &p = planes[c];
        bool vertical = progressive && (z & 1);
        U dx = 1u << (z / 2), dy = 1u << ((z + 1) / 2);
        size_t up = size_t(w) * dy;
        for (U y = progressive && !vertical ? dy : 0; y < h; y += dy * (1 + (progressive && !vertical)))
            for (U f = 0; f < frames; ++f) {
                if(!progressive&&f&&duplicate[f]>=0)continue;
                size_t base = baseOf[f] + y * w;
                U start = 0, stop = w;
                if (f && !changed.empty()) {
                    auto span = changed[f * h + y];
                    start = span.first / dx * dx;
                    stop = span.second;
                    if (vertical && start > dx && !(start & dx))
                        start -= dx;
                }
                for (U x = vertical ? dx : 0; x < w; x += dx * (1 + vertical)) {
                    size_t i = base + x;
                    if (f && duplicate[f] >= 0) {
                        p[i] = p[size_t(duplicate[f]) * area + y * w + x];
                        continue;
                    }
                    bool invisible = skip && c < 3 && !planes[3][i];
                    if (!invisible) {
                        if (x < start || x >= stop) {
                            if (c != 4)
                                p[i] = p[baseOf[f-1]+size_t(y)*w+x];
                            continue;
                        }
                        if (count == 5 && c < 4 && planes[4][i]) {
                            U distance = U(planes[4][i]);
                            check(distance <= f);
                            p[i] = p[baseOf[f-distance]+size_t(y)*w+x];
                            continue;
                        }
                    }
                    int props[16]{}, n = 0;
                    if (c < 3) {
                        for (U j = 0; j < c; ++j)
                            props[n++] = planes[j][i];
                        if (count >= 4)
                            props[n++] = planes[3][i];
                    }
                    Range range = palette.empty() ? domain(c, props[0], props[1]) : lim[c];
                    auto snap = [&](int v) {
                        if (c < 4 && !(count == 5 && c == 3) && !buckets[c].empty()) {
                            size_t k = 0;
                            if (c == 1 || c == 2) {
                                check(props[0] >= lim[0].low && props[0] <= lim[0].high);
                                k = size_t(props[0] - lim[0].low);
                                if (c == 2) {
                                    check(props[1] >= lim[1].low && props[1] <= lim[1].high);
                                    k = k * stride + (props[1] - lim[1].low) / 4;
                                }
                            }
                            const auto &b = buckets[c][k];
                            range = b.span;
                            return b.snap(v);
                        }
                        check(range.low <= range.high);
                        return std::clamp(v, range.low, range.high);
                    };
                    int pred;
                    if (!progressive) {
                        int l = x ? p[i - 1] : y ? p[i - w] : invisible ? (lim[c].low + lim[c].high) / 2 : lim[c].low;
                        int t = y ? p[i - w] : l, tl = x && y ? p[i - w - 1] : t;
                        int g = l + t - tl;
                        pred = std::clamp(g, std::min(l, t), std::max(l, t));
                        if (invisible) {
                            p[i] = pred;
                            continue;
                        }
                        pred = snap(pred);
                        props[n++] = pred;
                        props[n++] = pred == g ? 0 : pred == l ? 1 : pred == t ? 2 : 0;
                        props[n++] = x && y ? l - tl : 0;
                        props[n++] = x && y ? tl - t : 0;
                        props[n++] = y && x + 1 < w ? t - p[i - w + 1] : 0;
                        props[n++] = y >= 2 ? p[i - 2 * w] - t : 0;
                        props[n++] = x >= 2 ? p[i - 2] - l : 0;
                    } else {
                        // Rotate the stencil. a and b bracket the missing sample,
                        // s is its predecessor along the line being reconstructed.
                        size_t across = vertical ? dx : up, along = vertical ? up : dx;
                        bool more = vertical ? x + dx < w : y + dy < h;
                        bool before = vertical ? y != 0 : x != 0, after = vertical ? y + dy < h : x + dx < w;
                        int a = p[i - across], s = before ? p[i - along] : a;
                        int b = more ? p[i + across] : invisible ? a : s;
                        int aa = before ? p[i - across - along] : a, ab = after ? p[i - across + along] : a;
                        int ba = more && before ? p[i + across - along] : s,
                            bb = more && after ? p[i + across + along] : b;
                        int avg = (a + b) >> 1, g = s + a - aa, g2 = s + b - ba;
                        int mid = std::clamp(avg, std::min(g, g2), std::max(g, g2));
                        int predictor = invisible ? invisibleMode : mode;
                        pred = predictor == 0   ? avg
                               : predictor == 1 ? mid
                                                : std::clamp(s, std::min(a, b), std::max(a, b));
                        if (invisible) {
                            p[i] = pred;
                            continue;
                        }
                        pred = snap(pred);
                        props[n++] = mid == avg ? 0 : mid == g ? 1 : 2;
                        if (c == 1 || c == 2) {
                            const auto &l = planes[0];
                            props[n++] = l[i] - ((l[i - across] + l[more ? i + across : i - across]) >> 1);
                        }
                        props[n++] = a - b;
                        props[n++] = a - ((aa + ab) >> 1);
                        props[n++] = s - ((aa + ba) >> 1);
                        props[n++] = b - ((ba + bb) >> 1);
                        props[n++] = pred;
                        if (c != 2) {
                            props[n++] = y >= dy * 2 ? p[i - up * 2] - (vertical ? s : a) : 0;
                            props[n++] = x >= dx * 2 ? p[i - dx * 2] - (vertical ? a : s) : 0;
                        }
                    }
                    if (c == 4) {
                        range.high = std::min(range.high, int(f));
                        if (progressive && pred > range.high)
                            pred = 0;
                    }
                    // A forced value consumes neither bits nor a tree split count.
                    p[i] = range.low == range.high
                               ? range.low
                               : pred + d.number(trees[c].select(props), range.low - pred, range.high - pred);
                }
            }
    };
    if (!progressive) {
        readTrees();
        for (U c : {4u, 3u, 0u, 1u, 2u})
            if (c < count && lim[c].high > lim[c].low)
                plane(c, 0, 0);
    } else {
        int top = 0;
        while ((1u << (top / 2)) < w || (1u << ((top + 1) / 2)) < h)
            ++top;
        int split = d.uniform(top);
        for (U c = 0; c < count; ++c) {
            trees[c].nodes.emplace_back();
            for (U f = 0; f < frames; ++f)
                planes[c][f * area] = lim[c].low + d.uniform(lim[c].high - lim[c].low);
        }
        auto refine = [&](int start, int end) {
            bool automatic = d.bit();
            int mode[5], level[5];
            for (U c = 0; c < count; ++c) {
                mode[c] = d.uniform(3) - 1;
                level[c] = start;
            }
            U first = count >= 4 ? count - 1 : 0;
            bool constant = lim[0].low == lim[0].high;
            int lag[] = {0, constant ? 0 : 2, constant ? 1 : 4, 0, 0};
            for (U left = count * (start - end + 1); left; --left) {
                U c = first;
                if (automatic) {
                    for (U j = 0; j < count; ++j)
                        if (level[j] > level[first] + lag[j])
                            c = j;
                    while (level[c] < end)
                        c = (c + 1) % count;
                } else
                    c = U(d.uniform(int(count) - 1));
                int z = level[c]--;
                check(z >= end);
                if (lim[c].high > lim[c].low)
                    plane(c, z, mode[c] < 0 ? d.uniform(2) : mode[c]);
            }
        };
        refine(top, split + 1);
        readTrees();
        refine(split, 0);
    }
    bool checksum = d.bit();
    U expected = 0;
    if (checksum) {
        expected = U(d.uniform(65535)) << 16;
        expected |= U(d.uniform(65535));
    }
    U crc = ~((w << 16) + h);
    static constexpr auto lut = []() {
        std::array<U, 256> t{};
        for (U k = 0; k < 256; k++) {
            U v = k;
            for (int j = 0; j < 8; j++)
                v = (v >> 1) ^ ((v & 1) ? 0xedb88320u : 0);
            t[k] = v;
        }
        return t;
    }();
    auto feed = [&](byte v) { crc = (crc >> 8) ^ lut[(crc ^ v) & 255]; };
    // Keep only the first frame for thumbnail conversion. Reuse
    // the consumed predictor planes for the planar checksum pass.
    // FrameLookback is consumed before conversion. Its plane can be
    // returned before allocating the first display surface.
    std::vector<int>().swap(planes[4]);
    std::vector<Image> images;
    std::vector<unsigned> index;
    if (movie){
        images.reserve(frames);
        index.reserve(frames);
    }
    for (U f = 0; f < (movie ? frames : 1u); ++f) {
        // Transform 10 names an already decoded frame. Resolve chains once,
        // without losing the independent delay at each position.
        if(f&&duplicate[f]>=0){
            index.push_back(index.at(unsigned(duplicate[f])));
            continue;
        }
        if(movie)index.push_back(unsigned(images.size()));
        const auto base = baseOf[f];
        Output temp{o.info, {}, true, o.edge};
        auto &out = f ? temp : o;
        OpaqueRows rows(out);
        rows.start(channels != 4);
        for (U y = 0; y < h; ++y) {
            auto dst = rows.line(y);
            for (U x = 0; x < w; ++x) {
                size_t i = base + size_t(y) * w + x;
                int values[4] = {0, 0, 0, 255};
                std::array<int, 4> indexed{};
                if (!palette.empty()) {
                    int k = planes[1][i];
                    // Invisible indices can be spatial predictions.
                    indexed = palette[std::clamp(k, 0, int(palette.size()) - 1)];
                }
                for (U c = 0; c < channels; ++c) {
                    int v = !palette.empty() && (c < 3 || indexedAlpha) ? indexed[c] : planes[c][i];
                    values[order[c]] =
                        v + (subtract && c > 0 && c < 3 ? (palette.empty() ? planes[0][i] : indexed[0]) : 0);
                }
                if (ycc) {
                    int yv = values[0], co = values[1], cg = values[2];
                    int blue = yv - (cg >> 1) - (co >> 1);
                    values[0] = blue + co;
                    values[1] = yv + ((cg + 1) >> 1);
                    values[2] = blue;
                }
                for (U c = 0; c < channels; c++) {
                    auto &v = values[c];
                    if (!compact[c].empty()) {
                        check(U(v) < compact[c].size());
                        v = compact[c][v];
                    }
                    if (skip && channels == 4 && values[3] == 0 && c < 3)
                        v = 0;
                    check(U(v) <= U(original[c].high));
                }
                if (channels == 1)
                    values[1] = values[2] = values[0];
                // The first plane is already in checksum order. In grayscale
                // this eliminates the entire second pass.
                if (checksum) {
                    feed(byte(values[0]));
                    if (peak > 255)
                        feed(byte(values[0] >> 8));
                    for (U c = 1; c < channels; ++c)
                        planes[c][i] = values[c];
                }
                if (peak != 255) {
                    for (U k = 0; k < (channels == 4 ? 4u : 3u); ++k)
                        values[k] = (values[k] * 255 + peak / 2) / peak;
                }
                *dst++ = byte(values[2]);
                *dst++ = byte(values[1]);
                *dst++ = byte(values[0]);
                *dst++ = byte(values[3]);
            }
            rows.finish(y);
        }
        if (checksum) {
            for (U c = 1; c < channels; c++)
                for (size_t i = 0; i < size_t(w) * h; i++) {
                    feed(byte(planes[c][base + i]));
                    if (peak > 255)
                        feed(byte(planes[c][base + i] >> 8));
                    if (c == 1 || c == 2) {
                        feed(0);
                        if (peak > 255)
                            feed(0);
                    }
                }
        }
        // FLIF16 stores the checksum of the first image only.
        if (checksum) {
            check(~crc == expected);
            checksum = false;
        }
        if(movie){
            // Some encoders use a complete frame for a hold rather than a
            // duplicate transform. Share only after an exact BGRA comparison.
            if(f&&images[index[f-1]].pixels==out.im.pixels)index[f]=index[f-1];
            else images.push_back(std::move(out.im));
        }
    }
    if (movie) {
        auto surfaces = std::make_shared<const std::vector<Image>>(std::move(images));
        auto order=std::make_shared<const std::vector<unsigned>>(std::move(index));
        movie->draw = [surfaces,order](U i, U) { return surfaces->at(order->at(i)); };
        movie->present=[surfaces,order,last=~0u](unsigned i,Image& out)mutable{
            auto which=order->at(i);
            if(last==which&&!out.pixels.empty())return false;
            out=surfaces->at(which);
            last=which;
            return true;
        };
    }
}
Scene sequence(B b) {
    Scene movie;
    Output out{{}, {}, true, 0};
    read(b, out, &movie);
    return movie;
}
} // namespace flif
