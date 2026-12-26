// PS3.5 data elements. Only the pixel module and transfer syntax are used.
// The data set is never enumerated into user-facing metadata.
struct Medical {
    Header b;
    size_t at = 0;
    U visits = 0;
    bool explicitVR = true;
    struct Element {
        U tag, n;
    };
    U tag() const { return (b.u16(at) << 16) | b.u16(at + 2); }
    Element read() {
        check(++visits <= 65536);
        U key = tag(), n = 0;
        if (!explicitVR || (key >> 16) == 65534) {
            n = b.u32(at + 4);
            at += 8;
        } else {
            auto vr = text(scene::slice(b.b, at + 4, 2));
            if (vr == "OB" || vr == "OW" || vr == "OF" || vr == "OD" || vr == "OL" || vr == "OV" || vr == "SQ" ||
                vr == "UC" || vr == "UN" || vr == "UR" || vr == "UT" || vr == "SV" || vr == "UV") {
                n = b.u32(at + 8);
                at += 12;
            } else {
                n = b.u16(at + 6);
                at += 8;
            }
        }
        return {key, n};
    }
    B take(U n) {
        auto data = scene::slice(b.b, at, n);
        at += n;
        return data;
    }
    void skip(U stop, U depth) {
        check(depth < 24);
        for (;;) {
            auto e = read();
            if (e.tag == stop) {
                check(!e.n);
                return;
            }
            if (e.n == UINT32_MAX)
                skip(e.tag == 0xfffee000 ? 0xfffee00d : 0xfffee0dd, depth + 1);
            else
                take(e.n);
        }
    }
};
S field(B bytes) {
    auto t = text(bytes);
    while (!t.empty() && t.back() == 0)
        t.remove_suffix(1);
    return trim(t.substr(0, t.find('\\')));
}
Image medicalRle(B b, Plane p, U edge) {
    auto n = scene::le(b, 0);
    check(b.size() >= 64 && n == p.channels * p.bytes && n <= 15);
    V pixels(p.bytesPerPlane());
    for (U i = 0; i < n; i++) {
        auto pos = scene::le(b, 4 + i * 4);
        size_t end = i + 1 < n ? scene::le(b, 8 + i * 4) : b.size();
        check(pos >= 64 && end <= b.size() && pos < end);
        U k = 0, size = p.w * p.h;
        while (k < size) {
            check(pos < end);
            U op = b[pos++];
            if (op == 128)
                continue;
            U run = op < 128 ? op + 1 : 257 - op;
            check(run <= size - k && (op < 128 ? run : 1) <= end - pos);
            for (U j = 0; j < run; j++)
                pixels[(k++) * n + i] = b[pos + (op < 128 ? j : 0)];
            pos += op < 128 ? run : 1;
        }
    }
    p.planar = false;
    p.big = true;
    return render(p, pixels, edge);
}
Scene dicom(TiffInput input, B header, bool expanded = false) {
    Medical m{{header}};
    if (!expanded && header.size() >= 132 && text(header).substr(128, 4) == "DICM")
        m.at = 132;
    S syntax;
    while (!expanded && (m.tag() >> 16) == 2) {
        auto e = m.read();
        auto value = m.take(e.n);
        if (e.tag == 0x20010)
            syntax = field(value);
    }
    if (syntax == "1.2.840.10008.1.2.1.99") {
        V tmp;
        auto bytes = fetch(input, m.at, input.length - m.at, tmp);
        auto owned = std::make_shared<V>();
        try {
            *owned = deflate::inflate_raw_bounded(bytes, pack::limit);
        } catch (const std::runtime_error &) {
            // Some writers retain the gzip trailer without a gzip header.
            if (bytes.size() > 8 && bits(bytes, bytes.size() - 4, 4) <= pack::limit) {
                auto size = bits(bytes, bytes.size() - 4, 4);
                *owned = deflate::inflate_raw_bounded(bytes.first(bytes.size() - 8), pack::limit);
                check(owned->size() == size && scene::crc(*owned) == bits(bytes, bytes.size() - 8, 4));
            } else {
                if (bytes.empty() || bytes.back() != 0)
                    throw;
                *owned = deflate::inflate_raw_bounded(bytes.first(bytes.size() - 1), pack::limit);
            }
        }
        auto result = dicom(TiffInput(*owned), *owned, true);
        result.draw = [draw = std::move(result.draw), owned](U i, U edge) { return draw(i, edge); };
        return result;
    }
    bool rle = syntax == "1.2.840.10008.1.2.5";
    bool encapsulated=syntax=="1.2.840.10008.1.2.1.98";
    bool compressed = rle || encapsulated || syntax.starts_with("1.2.840.10008.1.2.4.");
    m.b.big = syntax == "1.2.840.10008.1.2.2" || (syntax.empty() && !m.at && header[0] == 0 && header[1] == 8);
    check(compressed || m.b.big || syntax.empty() || syntax == "1.2.840.10008.1.2" || syntax == "1.2.840.10008.1.2.1");
    m.explicitVR = syntax.empty() ? (m.at + 6 <= header.size() && header[m.at + 4] >= 'A' && header[m.at + 4] <= 'Z' &&
                                     header[m.at + 5] >= 'A' && header[m.at + 5] <= 'Z')
                                  : syntax != "1.2.840.10008.1.2";
    Plane p;
    p.big = m.b.big;
    S photo;
    bool libido=false,acr=false;
    B descriptors[3]{}, tables[3]{}, extended;
    S voi;
    double window = 0, center = nanValue;
    U width = 0, high = UINT32_MAX, length = 0;
    while (true) {
        auto e = m.read();
        if (e.tag == 0x7fe00010 || e.tag == 0x7fe00008 || e.tag == 0x7fe00009) {
            if (e.tag != 0x7fe00010) {
                p.kind = Kind::floating;
                width = e.tag == 0x7fe00008 ? 32 : 64;
            }
            length = e.n;
            break;
        }
        if (e.n == UINT32_MAX) {
            m.skip(0xfffee0dd, 0);
            continue;
        }
        auto v = m.take(e.n);
        if (e.tag==0x80010){
            libido=text(v).starts_with("ACRNEMA_LIBIDO_1.");
            acr=text(v).starts_with("ACR-NEMA ");
        }
        if (e.tag==0x7fe00001) extended=v;
        if ((e.tag >> 16) != 40 || v.empty())
            continue;
        auto scalar = [&]() {
            check(v.size() == 2);
            return U(bits(v, 0, 2, p.big));
        };
        U id = e.tag & 65535;
        if (id >= 0x1101 && id <= 0x1103) descriptors[id-0x1101] = v;
        if (id >= 0x1201 && id <= 0x1203) tables[id-0x1201] = v;
        switch (id) {
        case 2:
            p.channels = scalar();
            break;
        case 4:
            photo = field(v);
            break;
        case 6:
            p.planar = scalar() != 0;
            break;
        case 8:
            p.count = number<U>(field(v));
            break;
        case 16:
            p.h = scalar();
            break;
        case 17:
            p.w = scalar();
            break;
        case 18:
            if(libido)p.count=scalar();
            break;
        case 256:
            width = scalar();
            break;
        case 257:
            p.precision = scalar();
            break;
        case 258:
            high = scalar();
            break;
        case 259:
            p.kind = scalar() ? Kind::sint : Kind::uint;
            break;
        case 0x1056:
            voi = field(v);
            break;
        case 0x1050:
            center = number<double>(field(v));
            break;
        case 0x1051:
            window = number<double>(field(v));
            break;
        case 0x1052:
            p.bias = number<double>(field(v));
            break;
        case 0x1053:
            p.gain = number<double>(field(v));
            break;
        }
    }
    if(libido){
        check(!compressed);
        std::swap(p.w,p.h);
        if(width==24 && p.channels==1 && p.precision==24 && high==23){
            p.channels=3;
            width=p.precision=8;
            high=7;
            photo="RGB";
        }
    }
    const bool packed=acr&&!compressed&&!p.big&&p.channels==1&&width==12&&p.precision==12;
    if(packed)width=16;
    check(width == 1 || width == 8 || width == 16 || width == 32 || (width == 64 && p.kind == Kind::floating));
    p.bytes = std::max(1u, width / 8);
    if (!p.precision)
        p.precision = width;
    if (high == UINT32_MAX)
        high = p.precision - 1;
    check(high < width && high + 1 >= p.precision);
    p.shift = high + 1 - p.precision;
    p.offset = m.at;
    p.validate();
    if (photo == "PALETTE COLOR") {
        check(p.channels == 1 && !compressed && (width == 8 || width == 16));
        check(descriptors[0].size() == 6);
        U n = U(bits(descriptors[0],0,2,p.big));
        if (!n) n = 65536;
        p.firstIndex = int(bits(descriptors[0],2,2,p.big));
        if (p.kind == Kind::sint) p.firstIndex = int16_t(p.firstIndex);
        p.palette = std::make_shared<std::vector<Pixel>>(n,Pixel{0,0,0,255});
        for (U c=0;c<3;++c) {
            check(std::ranges::equal(descriptors[0],descriptors[c]));
            U depth = U(bits(descriptors[c],4,2,p.big));
            check(depth==8 || depth==16);
            bool words = tables[c].size()==2*n;
            check(words || (depth==8 && tables[c].size()==n+(n&1)));
            for (U i=0;i<n;++i) {
                U v = words ? U(bits(tables[c],2*i,2,p.big)) : tables[c][i];
                (*p.palette)[i][2-c] = uint8_t(depth==16 ? (v+128)/257 : v);
            }
        }
        p.gain = 1;
        p.bias = p.lo = 0;
        p.hi = 255;
    } else if (p.channels == 1) {
        check(photo.empty() || photo == "MONOCHROME1" || photo == "MONOCHROME2" || compressed);
        p.invert = photo == "MONOCHROME1";
        if(std::isfinite(center)&&window>0&&(voi=="LINEAR_EXACT"||voi=="SIGMOID")) {
            // PS3.3 C.11.2. The exact and sigmoid functions have no
            // half-sample displacement or width-minus-one correction.
            p.lo=center-window/2;
            p.hi=center+window/2;
            p.sigmoid=voi=="SIGMOID";
        } else if (std::isfinite(center) && window >= 1) {
            p.lo = center - window / 2;
            p.hi = center + window / 2 - 1;
            if (window == 1)
                p.hi = std::nextafter(p.lo, std::numeric_limits<double>::infinity());
        } else if (width == 8 && p.precision == 8 && p.kind == Kind::uint && p.gain == 1 && !p.bias) {
            p.lo = 0;
            p.hi = 255;
        }
    } else {
        check(p.channels == 3 && (compressed || photo == "RGB" || photo == "YBR_FULL" || photo == "YBR_FULL_422" || photo=="YBR_PARTIAL_422"));
        p.ybr = photo.starts_with("YBR");
        p.partialYbr=photo=="YBR_PARTIAL_422";
        if(p.partialYbr)check(!p.planar&&width==8&&p.precision==8);
        p.lo = 0;
        p.hi = std::ldexp(1., p.precision) - 1;
    }
    if (!compressed) {
        check(length != UINT32_MAX && p.offset <= input.length && length <= input.length - p.offset);
        auto size = p.bytesPerPlane();
        if(packed){
            check(!(size%4) && size<=pack::limit);
            const Size stride=size/4*3;
            check(mul(stride,p.count)<=length);
            Scene s{{"ACR",p.w,p.h}};
            s.pages=p.count;
            s.draw=[input,p,size,stride](U i,U edge){
                check(i<p.count);
                V tmp,raw(size);
                auto src=fetch(input,p.offset+i*stride,stride,tmp);
                for(size_t j=0,k=0;j<src.size();j+=3,k+=4){
                    raw[k]=src[j];
                    raw[k+1]=src[j+1]&15;
                    raw[k+2]=static_cast<std::uint8_t>((src[j+1]>>4)|(src[j+2]<<4));
                    raw[k+3]=src[j+2]>>4;
                }
                return render(p,raw,edge);
            };
            return s;
        }
        if (width != 1 && photo != "YBR_FULL_422" && !p.partialYbr) {
            check(mul(size, p.count) <= length);
            return volume(acr||libido?"ACR":"DICOM", input, {p});
        }
        bool binary = width == 1;
        check(binary ? p.channels == 1 : p.bytes == 1 && p.channels == 3 && !(p.w & 1));
        check((binary ? (mul(size, p.count) + 7) / 8 : mul(size / 3 * 2, p.count)) <= length);
        Scene s{{"DICOM", p.w, p.h}};
        s.pages = p.count;
        s.draw = [input, p, binary, size](U i, U edge) {
            check(i < p.count);
            V tmp, raw(size);
            if (binary) {
                auto start = Size(i) * size;
                B src = fetch(input, p.offset + start / 8, (size + start % 8 + 7) / 8, tmp);
                for (size_t j = 0; j < size; ++j) {
                    size_t k = j + start % 8;
                    raw[j] = (src[k / 8] >> (k % 8)) & 1;
                }
            } else {
                B src = fetch(input, p.offset + (size / 3 * 2) * i, size / 3 * 2, tmp);
                for (size_t j = 0; j < src.size(); j += 4)
                    for (U k = 0; k < 2; k++) {
                        auto out = raw.data() + (j / 2 + k) * 3;
                        out[0] = src[j + k];
                        out[1] = src[j + 2];
                        out[2] = src[j + 3];
                    }
            }
            return render(p, raw, edge);
        };
        return s;
    }
    check(length == UINT32_MAX);
    auto table = m.read();
    check(table.tag == 0xfffee000 && (!table.n || table.n == 4 * p.count));
    auto offsets = m.take(table.n);
    if (offsets.empty() && !extended.empty()) {
        check(extended.size()==8*p.count);
        offsets=extended;
    }
    U stride=offsets.size()==8*p.count?8:4;
    Size base = m.at, pos = base;
    struct Fragment {
        Size start;
        U length;
    };
    std::vector<std::vector<Fragment>> frames;
    V tmp;
    for (U i = 0; i < 65536; ++i) {
        auto chunk = fetch(input, pos, 8, tmp);
        if (scene::le(chunk, 0) == 0xe0ddfffe)
            break;
        check(scene::le(chunk, 0) == 0xe000fffe);
        auto n = scene::le(chunk, 4);
        check(n && n <= input.length - pos - 8);
        bool boundary=frames.empty();
        if (!offsets.empty())
            boundary=frames.size()<p.count && bits(offsets,stride*frames.size(),stride)==pos-base;
        else if (p.count>1 && !frames.empty()) {
            if (rle || encapsulated) boundary=true;
            else {
                // Empty basic offset table. A JPEG frame may span several
                // fragments and only its final item ends in EOI (plus pad).
                auto last=frames.back().back();
                Size tail=std::min(last.length,3u);
                auto bytes=fetch(input,last.start+last.length-tail,tail,tmp);
                if (bytes.back()==0) bytes=bytes.first(bytes.size()-1);
                boundary=bytes.size()>=2 && bytes[bytes.size()-2]==255 && bytes.back()==217;
            }
        }
        if (boundary) frames.emplace_back();
        check(!frames.empty() && frames.size() <= p.count);
        frames.back().push_back({pos + 8, n});
        pos += 8 + n;
        if (input.read && frames.size() > 1)
            break;
    }
    check(!frames.empty() && (input.read || frames.size() == p.count));
    Scene s{{"DICOM", p.w, p.h}};
    s.pages = input.read ? 1 : p.count;
    const auto layout = photo == "RGB" ? JpegZeroBased::RGB : JpegZeroBased::YCbCr;
    s.draw = [input, p, rle, layout, encapsulated, frames = std::move(frames)](U i, U edge) {
        V data, tmp;
        B b;
        const auto &parts=frames.at(i);
        if (parts.size()==1) {
            auto &f=parts.front();
            check(f.length<=64u<<20);
            b=fetch(input,f.start,f.length,tmp);
        } else for (auto &f : parts) {
            check(f.length <= (64u << 20) - data.size());
            auto src = fetch(input, f.start, f.length, tmp);
            data.insert(data.end(), src.begin(), src.end());
        }
        if (!data.empty()) b=data;
        if (encapsulated) {
            auto size=p.bytesPerPlane();
            check(b.size()==size || ((size&1) && b.size()==size+1));
            return render(p,b.first(size),edge);
        }
        if (rle)
            return medicalRle(b, p, edge);
        auto polarity=[&](Image im){
            if(p.invert)for(size_t j=0;j<im.pixels.size();j+=4)
                for(U k=0;k<3;++k)im.pixels[j+k]^=255;
            return im;
        };
        if (has_j2k_signature(b)) {
            if (b.back() == 0)
                b = b.first(b.size() - 1);
            check(j2k_size(b) == std::pair{p.w, p.h});
            return polarity(decode_j2k(b, edge));
        }
        check(b.size() > 4 && b[0] == 255 && b[1] == 216);
        if (alternative_raster(b)) {
            auto info = extra_info(b);
            check(info.width == p.w && info.height == p.h);
            if(info.format=="JPEG-LS"&&p.channels==1&&p.bytes<=2&&!p.shift){
                // VOI and rescale must operate on the stored precision.
                V words(p.bytesPerPlane());
                decode_jls_plane(b,words,p.precision,p.bytes);
                auto q=p;q.big=false;
                return render(q,words,edge);
            }
            return polarity(decode_extra(b, edge));
        }
        U d = 1;
        while (edge && d < 8 && std::max(p.w, p.h) >= edge * 2 * d)
            d *= 2;
        auto im = decode_jpeg_reduced(b, d, layout);
        check(im.width == (p.w + d - 1) / d && im.height == (p.h + d - 1) / d);
        return polarity(std::move(im));
    };
    return s;
}
