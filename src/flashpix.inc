// Read-only CFB subset for the FlashPix image store. Read directories
// and small headers first, then fetch just the chosen resolution stream.
struct FlashPix {
    using V = std::vector<byte>;
    B file;
    U sectorSize;
    std::vector<U> fat, smallFat;
    V directory, mini;
    size_t budget = 320u * 1024 * 1024;
    B sector(U id) const { return slice(file, (size_t(id) + 1) * sectorSize, sectorSize); }
    static void append(std::vector<U> &v, B b) {
        for (size_t off = 0; off < b.size(); off += 4)
            v.push_back(le(b, off));
    }
    V chain(U id, size_t limit, bool small = false, bool exact = true) {
        auto &table = small ? smallFat : fat;
        U unit = small ? 64 : sectorSize;
        V buf;
        check(limit <= budget);
        while (id != 0xfffffffeu) {
            check(id < table.size() && buf.size() < limit);
            auto bytes = small ? slice(mini, size_t(id) * 64, 64) : sector(id);
            auto n = std::min<size_t>(unit, limit - buf.size());
            buf.insert(buf.end(), bytes.begin(), bytes.begin() + n);
            id = table[id];
        }
        check(!exact || buf.size() == limit);
        budget -= buf.size();
        return buf;
    }
    B entry(U i) const { return slice(directory, size_t(i) * 128, 128); }
    V stream(B e) {
        auto n = le(e, 120);
        check(sectorSize == 512 || !le(e, 124));
        return chain(le(e, 116), n, n < 4096);
    }
    static std::string name(B e) {
        U n = le(e, 64, 2);
        check(n <= 64 && n >= 2 && !(n & 1));
        std::string result;
        for (U j = 0; j + 2 < n; j += 2) {
            if (e[j + 1])
                return {};
            result += char(e[j]);
        }
        return result;
    }
    std::vector<B> children(B parent) const {
        std::vector<U> stack{le(parent, 76)};
        std::vector<B> values;
        while (!stack.empty()) {
            U k = stack.back();
            stack.pop_back();
            if (k == UINT32_MAX)
                continue;
            check(values.size() < 512);
            auto e = entry(k);
            values.push_back(e);
            stack.push_back(le(e, 68));
            stack.push_back(le(e, 72));
        }
        return values;
    }
    explicit FlashPix(B b) : file(b) {
        U shift = le(b, 30, 2);
        check((shift == 9 || shift == 12) && le(b, 32, 2) == 6 && le(b, 56) == 4096);
        sectorSize = 1u << shift;
        U count = le(b, 44);
        check(count && count <= 4096);
        U dif = le(b, 68), per = sectorSize / 4 - 1;
        B indexes = slice(b, 76, 436);
        for (U n = 0; n < count; ++n) {
            if (n >= 109 && (n - 109) % per == 0) {
                indexes = sector(dif);
                dif = le(indexes, per * 4);
            }
            append(fat, sector(le(indexes, 4 * (n < 109 ? n : (n - 109) % per))));
        }
        directory = chain(le(b, 48), 4 << 20, false, false);
        B root = entry(0);
        check(root[66] == 5 && le(root, 80) == 0x56616700);
        auto small = chain(le(b, 60), size_t(le(b, 64)) * sectorSize);
        append(smallFat, small);
        check(le(root, 120) <= 32u * 1024 * 1024);
        if (le(root, 120))
            mini = chain(le(root, 116), le(root, 120));
    }
    void decode(Output &o) {
        B store, contents, selected;
        for (auto e : children(entry(0)))
            if (name(e) == "Data Object Store 000001")
                store = e;
        check(!store.empty());
        V header;
        U width = 0, height = 0, best = 0;
        for (auto folder : children(store)) {
            auto label = name(folder);
            if (label == "\005Image Contents") {
                contents = folder;
                continue;
            }
            if (!label.starts_with("Resolution "))
                continue;
            B hd, dt;
            for (auto sub : children(folder)) {
                auto key = name(sub);
                if (key == "Subimage 0000 Header")
                    hd = sub;
                if (key == "Subimage 0000 Data")
                    dt = sub;
            }
            if (hd.empty() || dt.empty())
                continue;
            auto v = stream(hd);
            U w = le(v, 32), h = le(v, 36), side = std::max(w, h);
            check(w && h && w <= 65536 && h <= 65536 && size_t(w) * h <= 64u * 1024 * 1024);
            if (side > std::max(width, height)) {
                width = w;
                height = h;
            }
            if (!best || (best < o.edge ? side > best : o.edge ? side >= o.edge && side < best : side > best)) {
                header = std::move(v);
                selected = dt;
                best = side;
            }
        }
        check(best);
        if (!o.init("FPX", width, height))
            return;
        U w = le(header, 32), h = le(header, 36), n = le(header, 40), tw = le(header, 44), th = le(header, 48),
          c = le(header, 52);
        check(tw && th && tw <= 65536 && th <= 65536 && c && c <= 4 && n <= 65536 && le(header, 60) == 16);
        U nx = (w + tw - 1) / tw;
        check(n == nx * ((h + th - 1) / th) && size_t(n) * tw * th <= 96u * 1024 * 1024);
        auto records = slice(header, 28ull + le(header, 56), size_t(n) * 16);
        auto data = stream(selected);
        V property;
        std::array<B, 256> tablesById{};
        o.im = {w, h, V(size_t(w) * h * 4)};
        size_t work = 0;
        for (U i = 0; i < n; ++i) {
            auto rec = records.subspan(16 * i, 16);
            U type = le(rec, 8);
            // A zero length is emitted by some writers for a final JPEG
            // tile. Bound it by the next offset or by the stream end.
            size_t start=28ull+le(rec,0), len=le(rec,4);
            if (type==2 && !len) {
                size_t end=i+1<n?28ull+le(records,(i+1)*16):data.size();
                check(start<end && end<=data.size());
                len=end-start;
            }
            auto tileBytes=type==1?B{}:slice(data,start,len);
            work += tileBytes.size();
            check(work <= 256u * 1024 * 1024);
            U ox = i % nx * tw, oy = i / nx * th;
            Image tile;
            if (type == 2) {
                check(tileBytes.size() >= 4 && be(tileBytes, 0, 2) == 0xffd8);
                if (property.empty() && rec[15]) {
                    check(!contents.empty());
                    property = stream(contents);
                    const size_t at = le(property, 44);
                    U entries = le(property, at + 4);
                    check(entries <= 4096);
                    for (U j = 0; j < entries; ++j) {
                        U tag = le(property, at + 8 + 8 * j);
                        if ((tag & 0xff00ffffu) != 0x03000001u)
                            continue;
                        size_t p = at + le(property, at + 12 + 8 * j);
                        check(le(property, p) == 65);
                        B streamBytes = slice(property, p + 8, le(property, p + 4));
                        check(streamBytes.size() >= 4 && be(streamBytes, 0, 2) == 0xffd8 &&
                              be(streamBytes, streamBytes.size() - 2, 2) == 0xffd9);
                        tablesById[(tag >> 16) & 255] = streamBytes.subspan(2, streamBytes.size() - 4);
                    }
                }
                B tables = tablesById[rec[15]];
                check((!rec[15] || !tables.empty()) && len <= 8u * 1024 * 1024 && tables.size() <= 65536);
                V jpeg{255, 216};
                jpeg.insert(jpeg.end(), tables.begin(), tables.end());
                jpeg.insert(jpeg.end(), tileBytes.begin() + 2, tileBytes.end());
                // A self-contained tile may prefix SOF with APP markers and its own tables.
                size_t at=2;
                for (U k=0;;++k) {
                    check(k<1024 && be(tileBytes,at,1)==255);
                    U tag=be(tileBytes,at+1,1);
                    if (tag==192 || tag==193 || tag==194) break;
                    check((tag>=224 && tag<=239) || tag==219 || tag==196 || tag==254 || tag==221);
                    U len=be(tileBytes,at+2,2);
                    check(len>=2);
                    at+=2+len;
                }
                check(be(tileBytes,at+5,2)==th && be(tileBytes,at+7,2)==tw);
                tile = decode_jpeg(jpeg);
                check(tile.width == tw && tile.height == th);
            } else {
                check(type==1 || (type==0 && tileBytes.size()==size_t(tw)*th*c));
            }
            if (type==2) {
                for (U y=0;y<std::min(th,h-oy);y++)
                    std::memcpy(o.im.pixels.data()+4*(size_t(oy+y)*w+ox),
                                tile.pixels.data()+size_t(y)*tw*4,4*std::min(tw,w-ox));
                continue;
            }
            for (U y = 0; y < std::min(th, h - oy); y++)
                for (U x = 0; x < std::min(tw, w - ox); x++) {
                    U at = y * tw + x;
                    auto v = type == 1 ? rec.data() + 12 : tileBytes.data() + at * c;
                    P col{c >= 3 ? v[2] : v[0], c >= 3 ? v[1] : v[0], v[0],
                          (c == 2 || c == 4) ? v[c - 1] : byte(255)};
                    o.put(size_t(oy + y) * w + ox + x, col);
                }
        }
    }
};
