// FLIF16 scanline coding. Arithmetic state is continuous across model
// descriptions and pixels. All contexts are private to this image.
namespace flif {
struct Range {
    int low = 0, high = 255;
};
struct Model {
    int zero = 1000, sign = 2048;
    using Prob = std::array<int, 17>;
    std::array<Prob, 2> exponent;
    Prob mantissa{1900, 1850, 1800, 1750, 1650, 1600, 1600, 2048, 2048, 2048, 2048, 2048, 2048, 2048, 2048, 2048, 2048};
    Model() { exponent.fill({1000, 1200, 1500, 1750, 2000, 2300, 2800, 2400, 2300, 2048, 2048, 2048, 2048, 2048, 2048, 2048, 2048}); }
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
        check(limit > 0 && limit <= 65536);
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
using Bounds = std::array<Range, 10>;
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
bool animated(B b){
    return b.size()>=10 && is(b,"FLIF") && (b[4]=='Q'||b[4]=='S'||b[4]=='T');
}
void read(B file, Output &o, Scene* movie=nullptr) {
    check(file.size() >= 10 && file[5] == '1' &&
          (animated(file) || file[4]=='1' || file[4]=='3' || file[4]=='4'));
    U channels = file[4]&15;
    Cursor r{file, 6};
    U w = 1 + r.var(), h = 1 + r.var();
    U frames=animated(file)?2+r.var():1;
    check(frames<=1024 && (!animated(file)||frames>=2) && w && h);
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
    bool skip = channels == 4 && d.bit();
    if(frames>1){
        U loops=U(d.uniform(100));
        std::vector<U> delays(frames);
        for(auto &ms:delays)ms=U(d.uniform(60000));
        if(movie){
            movie->info=o.info;
            movie->frames=frames;
            movie->plays=loops;
            movie->delay=[ms=std::move(delays)](unsigned i){return ms.at(i);};
        }
    }
    check(!d.bit());
    std::array<Range, 4> lim{};
    std::array<std::vector<int>, 4> compact;
    int order[] = {0, 1, 2, 3};
    bool subtract = false, ycc = false;
    int last = -1;
    std::vector<int> duplicate(frames>1?frames:0,-1);
    std::vector<std::pair<U,U>> changed;
    while (d.bit()) {
        int t = d.uniform(13);
        check(t > last);
        last = t;
        Model m;
        if (t == 0) {
            for (U c = 0; c < channels; c++) {
                int n = d.number(m, 0, 255), v = 0;
                lim[c].high = n;
                for (int j = 0; j <= n; j++) {
                    v = d.number(m, v, 255 - n + j);
                    compact[c].push_back(v++);
                }
            }
        } else if (t == 1) {
            check(channels >= 3 && compact[0].empty());
            ycc = true;
            lim[1] = lim[2] = {-255, 255};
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
        } else if(t==10 && frames>1){
            for(U f=1;f<frames;++f)duplicate[f]=d.number(m,-1,int(f)-1);
        } else if(t==11 && frames>1){
            // Non-duplicate rows store leading and trailing unchanged
            // spans in two passes, with a shared adaptive model.
            check(size_t(frames)*h<=1048576);
            changed.resize(size_t(frames)*h,{0,w});
            for(U f=1;f<frames;++f)if(duplicate[f]<0)
                for(U y=0;y<h;++y)changed[f*h+y].first=U(d.number(m,0,int(w)));
            for(U f=1;f<frames;++f)if(duplicate[f]<0)
                for(U y=0;y<h;++y){
                    auto &span=changed[f*h+y];
                    span.second=w-U(d.number(m,0,int(w-span.first)));
                }
        } else
            throw std::runtime_error("Unsupported FLIF transform");
    }
    std::array<Tree, 4> trees;
    std::array<std::vector<int16_t>, 4> planes;
    for (U c = 0; c < channels; c++) {
        int n = 0;
        Bounds props{};
        if (c < 3) {
            for (U i = 0; i < c; i++)
                props[n++] = lim[i];
            if (channels == 4)
                props[n++] = lim[3];
        }
        props[n++] = lim[c];
        props[n++] = {0, 2};
        int diff = lim[c].high - lim[c].low;
        for (U j = 0; j < 5; j++)
            props[n++] = {-diff, diff};
        if (diff)
            trees[c].parse(d, props, n);
        planes[c].assign(size_t(w) * h * frames, int16_t(lim[c].low));
    }
    for (U c : {3u, 0u, 1u, 2u}) {
        if (c >= channels || lim[c].low == lim[c].high)
            continue;
        auto &p = planes[c];
        // Arithmetic contexts are shared across frames, spatial neighbours
        // are confined to the current frame. FLIF interleaves by scanline.
        for (U y = 0; y < h; ++y)
          for (U frame=0;frame<frames;++frame)
            for (U x = 0; x < w; ++x) {
                size_t i = (size_t(frame)*h+y)*w+x;
                if(frame && duplicate[frame]>=0){
                    p[i]=p[(size_t(duplicate[frame])*h+y)*w+x];
                    continue;
                }
                if(frame && !changed.empty()){
                    auto [first,end]=changed[frame*h+y];
                    if(x<first||x>=end){
                        p[i]=p[i-size_t(w)*h];
                        continue;
                    }
                }
                Range range = lim[c];
                int props[10]{}, n = 0;
                if (c < 3) {
                    for (U j = 0; j < c; j++)
                        props[n++] = planes[j][i];
                    if (channels == 4)
                        props[n++] = planes[3][i];
                }
                if (subtract && c && c < 3) {
                    range.low = std::max(range.low, -props[0]);
                    range.high = std::min(range.high, 255 - props[0]);
                }
                if (ycc && (c == 1 || c == 2)) {
                    int yv = props[0], co = std::abs(props[1]);
                    int v = std::min(4 * yv + 3, 4 * (255 - yv));
                    int lo = c == 1 ? -v : std::max(-2 * yv - 1, 2 * (yv - 255) + 2 * ((co + 1) / 2));
                    int hi = c == 1 ? v : std::min(2 * yv + 1 - 2 * (co / 2), 2 * (255 - yv));
                    range.low = std::max(lo, range.low);
                    range.high = std::min(hi, range.high);
                }
                check(range.low <= range.high);
                bool invisible = skip && c < 3 && !planes[3][i];
                int l = x ? p[i - 1] : y ? p[i - w] : invisible ? (lim[c].low + lim[c].high) / 2 : lim[c].low;
                int t = y ? p[i - w] : l, tl = x && y ? p[i - w - 1] : t;
                int g = l + t - tl,
                    pred = std::clamp(std::clamp(g, std::min(l, t), std::max(l, t)), range.low, range.high);
                props[n++] = pred;
                props[n++] = pred == g ? 0 : pred == l ? 1 : pred == t ? 2 : 0;
                props[n++] = x && y ? l - tl : 0;
                props[n++] = x && y ? tl - t : 0;
                props[n++] = y && x + 1 < w ? t - p[i - w + 1] : 0;
                props[n++] = y >= 2 ? p[i - 2 * w] - t : 0;
                props[n++] = x >= 2 ? p[i - 2] - l : 0;
                if (!invisible)
                    pred += d.number(trees[c].select(props), range.low - pred, range.high - pred);
                p[i] = int16_t(pred);
            }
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
    std::vector<Image> images;
    if(movie)images.reserve(frames);
    for(U f=0;f<(movie?frames:1u);++f){
        const auto base=size_t(f)*w*h;
        Output temp{o.info,{},true,o.edge};
        auto &out=f?temp:o;
        OpaqueRows rows(out);
        rows.start(channels != 4);
        for (U y = 0; y < h; ++y) {
            auto dst = rows.line(y);
            for (U x = 0; x < w; ++x) {
                size_t i = base+size_t(y) * w + x;
                int values[4] = {0, 0, 0, 255};
                for (U c = 0; c < channels; c++)
                    values[order[c]] = planes[c][i] + (subtract && c > 0 && c < 3 ? planes[0][i] : 0);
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
                    check(U(v) <= 255);
                }
                if (channels == 1)
                    values[1] = values[2] = values[0];
                // The first plane is already in checksum order. In grayscale
                // this eliminates the entire second pass.
                if (checksum){
                    feed(byte(values[0]));
                    for (U c = 1; c < channels; ++c)
                        planes[c][i] = int16_t(values[c]);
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
                    feed(byte(planes[c][base+i]));
                    if (c == 1 || c == 2)
                        feed(0);
                }
        }
        // FLIF16 stores the checksum of the first image only.
        if(checksum){check(~crc==expected);checksum=false;}
        if(movie)images.push_back(std::move(out.im));
    }
    if(movie){
        auto surfaces=std::make_shared<const std::vector<Image>>(std::move(images));
        movie->draw=[surfaces](U i,U){return surfaces->at(i);};
    }
}
Scene sequence(B b){
    Scene movie;
    Output out{{},{},true,0};
    read(b,out,&movie);
    return movie;
}
} // namespace flif
