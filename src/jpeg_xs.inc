// ISO/IEC 21122-1, single-column, full-sampling 5/3 pictures.
namespace xs {
struct Bitstream {
    B data;
    size_t pos{};
    U bits(U count) {
        U v = 0;
        while (count--) {
            check(pos < data.size() * 8);
            v = v * 2 + ((data[pos / 8] >> (7 - (pos & 7))) & 1);
            ++pos;
        }
        return v;
    }
    void align() { pos = (pos + 7) & ~size_t(7); }
    void finish() {
        align();
        check(pos == data.size() * 8);
    }
};
struct Band {
    U component, x, y, width, lines, gtli, mode;
};
using Planes = std::array<std::vector<int>, 3>;
void packet(Cursor &r, std::span<Band> bands, U line, Planes &planes, U pitch, U row, U fractional) {
    Bitstream head{r.take(5)};
    bool raw = head.bits(1);
    U len = head.bits(15), glen = head.bits(13), slen = head.bits(11);
    check(!slen);
    U ns = 0;
    for (auto &b : bands)
        if (!raw && b.mode == 2)
            ns += (b.width + 31) / 32;
    Bitstream significance{r.take((ns + 7) / 8)}, gcli{r.take(glen)}, data{r.take(len)};
    for (auto &b : bands) {
        auto dst = planes[b.component].data() + size_t(b.y + row * b.lines + line) * pitch + b.x;
        bool skip = false;
        for (U x = 0; x < b.width; x += 4) {
            if (!raw && b.mode == 2 && !(x & 31))
                skip = significance.bits(1) != 0;
            if (skip)
                continue;
            U g;
            if (raw)
                g = gcli.bits(4);
            else {
                g = b.gtli;
                while (gcli.bits(1))
                    check(++g <= 15);
            }
            if (g <= b.gtli)
                continue;
            U sign = data.bits(4), value[4]{};
            for (U k = g; k > b.gtli; --k) {
                U mask = data.bits(4);
                for (U i = 0; i < 4; ++i)
                    value[i] = value[i] * 2 + ((mask >> (3 - i)) & 1);
            }
            for (U i = 0; i < 4 && x + i < b.width; ++i)
                if (value[i]) {
                    U mag = value[i] << (b.gtli + fractional);
                    if (b.gtli)
                        mag += 1u << (b.gtli + fractional - 1);
                    dst[x + i] = (sign & (8 >> i)) ? -int(mag) : int(mag);
                }
        }
    }
    gcli.finish();
    data.finish();
}
void lift53(int *p, U n, U stride, std::vector<int> &tmp) {
    if (n < 2)
        return;
    U low = (n + 1) / 2;
    for (U i = 0; i < n; ++i)
        tmp[i] = p[(i / 2 + (i % 2) * low) * stride];
    for (U i = 0; i < n; i += 2)
        tmp[i] -= (tmp[i ? i - 1 : 1] + tmp[i + 1 < n ? i + 1 : i - 1] + 2) >> 2;
    for (U i = 1; i < n; i += 2)
        tmp[i] += (tmp[i - 1] + tmp[i + 1 < n ? i + 1 : i - 1]) >> 1;
    for (U i = 0; i < n; ++i)
        p[i * stride] = tmp[i];
}
void decode(B b, Output &o) {
    Cursor r{b, 2};
    B header, cdt, wgt;
    for (U i = 0; i < 256 && r.left() >= 4 && be(b, r.pos, 2) != 0xff20; ++i) {
        U m = r.word(), len = r.word();
        check(len >= 2);
        auto payload = r.take(len - 2);
        if (m == 0xff12)
            header = payload;
        else if (m == 0xff13)
            cdt = payload;
        else if (m == 0xff14)
            wgt = payload;
        else
            check(m == 0xff50 || m == 0xff15);
    }
    check(header.size() == 24);
    U w = be(header, 8, 2), h = be(header, 10, 2), sliceHeight = be(header, 14, 2);
    U c = header[16], bw = header[19], fq = header[20] >> 4, dx = header[22] >> 4, dy = header[22] & 15;
    check(!be(header, 12, 2) && sliceHeight && (c == 1 || c == 3) && header[17] == 4 && header[18] == 8 && ((bw == 20 && fq == 8) || (bw >= 8 && bw <= 16 && !fq)) && !header[21] && header[23] == 64 && dx >= 1 && dx <= 5 && dy <= 2 && dy <= dx &&
          cdt.size() == 2 * c && wgt.size() == 2 * c * (1 + dx + 2 * dy));
    U depth = cdt[0];
    for (U i = 0; i < c; i++)
        check(cdt[2 * i] == depth && cdt[2 * i + 1] == 17);
    check(depth >= 8 && depth <= 16 && depth <= bw && w && h && w <= 16384 && h <= 16384 && size_t(w) * h <= 16u * 1024 * 1024 &&
          !(w % (1u << dx)) && !(h % (1u << dy)));
    if (!o.init("JPEG XS", w, h))
        return;
    Planes planes;
    for (U i = 0; i < c; ++i)
        planes[i].resize(size_t(w) * h);
    std::vector<Band> list;
    auto add = [&](U x, U y, U width, U lines) {
        for (U i = 0; i < c; ++i)
            list.push_back({i, x, y, width, lines, 0, 0});
    };
    U width = w >> dx, height = h >> dy;
    add(0, 0, width, 1);
    for (U i = 0; i < dx - dy; ++i) {
        add(width, 0, width, 1);
        width *= 2;
    }
    U first = U(list.size());
    for (U i = 0; i < dy; ++i) {
        add(width, 0, width, 1u << i);
        add(0, height, width, 1u << i);
        add(width, height, width, 1u << i);
        width *= 2;
        height *= 2;
    }
    for (U y = 0; y < (h >> dy); y++) {
        if (!(y % sliceHeight))
            check(r.word() == 0xff20 && r.word() == 4 && r.word() == y / sliceHeight);
        U len = r.word(3), quant = r.word(1), refine = r.word(1);
        Bitstream modes{r.take((list.size() + 3) / 4)};
        for (U j = 0; j < list.size(); j++) {
            auto &band = list[j];
            band.gtli = U(std::clamp(int(quant) - int(wgt[j * 2]) - int(wgt[j * 2 + 1] < refine), 0, 15));
            band.mode = modes.bits(2);
            check(!(band.mode & 1));
        }
        Cursor pr{r.take(len)};
        packet(pr, std::span(list).first(first), 0, planes, w, y, fq);
        for (U base = first; base < list.size(); base += 3 * c)
            for (U line = 0; line < list[base].lines; ++line)
                for (U i = 0; i < 3; i++)
                    packet(pr, std::span(list).subspan(base + i * c, c), line, planes, w, y, fq);
    }
    check(r.word() == 0xff11);
    std::vector<int> tmp(std::max(w, h));
    for (U i = 0; i < c; i++) {
        auto p = planes[i].data();
        for (U d = dx; d; --d) {
            U nx = w >> (d - 1), ny = h >> std::min(d, dy);
            for (U y = 0; y < ny * (d <= dy ? 2 : 1); y++)
                lift53(p + y * w, nx, 1, tmp);
            if (d <= dy)
                for (U x = 0; x < nx; x++)
                    lift53(p + x, ny * 2, w, tmp);
        }
    }
    OpaqueRows rows(o);
    rows.start(true);
    auto code = [&](U i, size_t p) {
        int v = planes[i][p];
        U max = (1u << depth) - 1;
        const unsigned shift=bw-depth;
        int rounded=v+(1<<(bw-1))+(shift?(1<<(shift-1)):0);
        return scale(U(std::clamp(rounded>>shift,0,int(max))),max);
    };
    for (U y=0; y<h; ++y) {
        auto dst=rows.line(y);
        for (U x=0; x<w; ++x, dst+=4) {
            size_t p=size_t(y)*w+x;
            byte red=code(0,p);
            dst[0]=c==3?code(2,p):red;
            dst[1]=c==3?code(1,p):red;
            dst[2]=red;
            dst[3]=255;
        }
        rows.finish(y);
    }
}
} // namespace xs
