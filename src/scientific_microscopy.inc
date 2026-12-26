// CZI segments are 32-byte aligned. Expose individual full-scale subblocks,
// retaining only the byte ranges for each channel, tile or time point.
Scene czi(TiffInput input) {
    struct Block { Plane p; U codec; Size size; };
    std::vector<Block> pages;
    V tmp;
    Size pos = 0;
    for (U i = 0; pos < input.length; i++) {
        check(i < 65536);
        auto seg = fetch(input, pos, 32, tmp);
        Size allocated = bits(seg, 16, 8), used = bits(seg, 24, 8);
        check(allocated <= input.length - pos - 32 && used <= allocated);
        if (!used)
            used = allocated;
        if (text(seg).starts_with("ZISRAWSUBBLOCK")) {
            auto block = fetch(input, pos + 32, std::min<Size>(used, 1024), tmp);
            Header h{block};
            check(text(block).substr(16, 2) == "DV");
            U dims = h.u32(44), type = h.u32(18), codec = h.u32(34);
            check(dims >= 2 && dims <= 40);
            Plane p;
            U slices = 1;
            bool reduced = false;
            for (U k = 0; k < dims; k++) {
                U start = 48 + k * 20;
                auto n = h.u32(start + 8), stored = h.u32(start + 16);
                if (!stored)
                    stored = n;
                if (stored != n)
                    reduced = true;
                check(stored > 0 && stored <= 65536);
                auto axis = text(block).substr(start, 4);
                if (axis.starts_with("X"))
                    p.w = stored;
                else if (axis.starts_with("Y"))
                    p.h = stored;
                else {
                    check(slices <= 65536 / stored);
                    slices *= stored;
                }
            }
            Size offset = std::max(256u, 48 + dims * 20) + Size(h.u32(0));
            Size n = bits(block, 8, 8);
            check(offset <= used && n <= used - offset);
            if (!reduced && (codec==0 || codec==1 || codec==4 || codec==5 || codec==6) && p.w && p.h) {
                if (type == 1)
                    p.bytes = 2;
                else if (type == 2 || type == 13) {
                    p.kind = Kind::floating;
                    p.bytes = type == 2 ? 4 : 8;
                } else if (type==8 || type==10) {
                    // Bgr96Float or Gray64ComplexFloat.
                    p.kind=Kind::floating;
                    p.bytes=4;p.bgr=type==8;p.complex=type==10;
                    p.channels=p.complex?2:3;
                } else if (type==11) {
                    // Bgr192ComplexFloat: three interleaved complex pairs.
                    p.kind=Kind::floating;p.bytes=4;p.bgr=true;p.complex=true;p.channels=6;
                } else if (type==12) {
                    p.bytes=4;
                } else if (type == 3 || type == 4 || type == 9) {
                    p.channels = type == 9 ? 4 : 3;
                    p.bytes = type == 4 ? 2 : 1;
                    p.bgr = true;
                    p.lo = 0;
                    p.hi = type == 4 ? 65535 : 255;
                } else
                    check(type == 0);
                p.count = slices;
                p.validate();
                Size required = mul(p.bytesPerPlane(), slices);
                if (!codec) check(n==required);
                else check(n && n<=pack::limit && required<=pack::limit && (codec>=5 || slices==1));
                p.offset = pos + 32 + offset;
                pages.push_back({p,codec,n});
                if (input.read)
                    break;
            }
        }
        pos += 32 + allocated;
    }
    check(!pages.empty());
    Scene result{{"CZI", pages.front().p.w, pages.front().p.h}};
    result.pages=0;
    for (auto &block:pages) {
        check(block.p.count<=65536-result.pages);
        result.pages+=block.p.count;
    }
    result.draw=[input,pages=std::move(pages)](U page,U edge)->Image {
        for (auto &block:pages) {
            auto &p=block.p;
            if (page>=p.count) {page-=p.count;continue;}
            V storage;
            auto n=p.bytesPerPlane();
            if (!block.codec) return render(p,fetch(input,p.offset+page*n,n,storage),edge);
            B src=fetch(input,p.offset,block.size,storage);
            if (block.codec==1) {
                U d=1;
                while (edge && d<8 && std::max(p.w,p.h)>=Size(edge)*2*d) d*=2;
                auto im=decode_jpeg_reduced(src,d);
                check(im.width==(p.w+d-1)/d && im.height==(p.h+d-1)/d);
                return im;
            }
            if (block.codec==4) {
                Image im;
                auto info=read_jxr(src,&im,nullptr,edge);
                check(info.width==p.w && info.height==p.h);
                return im;
            }
            bool split=false;
            if (block.codec==6) {
                check(!src.empty() && src[0]<=src.size());
                if (src[0]==3) {
                    check(src[1]==1 && src[2]<=1);
                    split=src[2]!=0;
                } else check(src[0]==1);
                src=src.subspan(src[0]);
            }
            auto decoded=decompress_zstd(src,U(n*p.count));
            if (!split) return render(p,B(decoded).subspan(page*n,n),edge);
            // Zstd1 stores the low and high bytes of each 16-bit sample separately.
            check(p.bytes==2);
            V plane(n);
            for (size_t j=0;j<n/2;++j) {
                plane[2*j]=decoded[page*n/2+j];
                plane[2*j+1]=decoded[decoded.size()/2+page*n/2+j];
            }
            return render(p,plane,edge);
        }
        throw std::runtime_error("CZI plane");
    };
    return result;
}

// Attached PDS3 labels only. Never resolve an external file from a label.
Scene planetary(TiffInput input, B data) {
    S src = text(data), storage = "BAND_SEQUENTIAL", type;
    U record = 0, index = 0, depth = 0;
    bool bytes = false, image = false;
    Plane p;
    for (U i = 0; i < 4096 && !src.empty(); ++i) {
        auto line = trim(next(src, "\r\n"));
        if (line == "END")
            break;
        auto key = trim(next(line, "="));
        line = trim(line);
        if (line.starts_with('"'))
            line.remove_prefix(1);
        auto v = next(line, " \"\t");
        if (key == "RECORD_BYTES")
            record = number<U>(v);
        if (key == "^IMAGE") {
            index = number<U>(v);
            bytes = line.find("<BYTES>") != S::npos;
        }
        if (key == "OBJECT")
            image = v == "IMAGE";
        if (!image)
            continue;
        if (key == "END_OBJECT")
            break;
        if (key == "LINES")
            p.h = number<U>(v);
        if (key == "LINE_SAMPLES")
            p.w = number<U>(v);
        if (key == "SAMPLE_BITS")
            depth = number<U>(v);
        if (key == "BANDS")
            p.count = number<U>(v);
        if (key == "BAND_STORAGE_TYPE")
            storage = v;
        if (key == "SAMPLE_TYPE")
            type = v;
        if (key == "LINE_PREFIX_BYTES" || key == "LINE_SUFFIX_BYTES")
            check(v == "0");
        if (key == "ENCODING_TYPE")
            check(v == "N/A" || v == "NONE" || v == "UNCOMPRESSED");
    }
    check(index && (bytes || record) && (depth == 8 || depth == 16 || depth == 32 || depth == 64));
    p.offset = mul(index - 1, bytes ? 1 : record);
    p.bytes = depth / 8;
    p.big = !(type.starts_with("LSB") || type.starts_with("PC") || type.starts_with("VAX"));
    if (type == "IEEE_REAL" || type == "PC_REAL" || type == "REAL") {
        check(depth >= 32);
        p.kind = Kind::floating;
    } else if (type == "MSB_INTEGER" || type == "LSB_INTEGER" || type == "INTEGER" || type == "VAX_INTEGER")
        p.kind = Kind::sint;
    else
        check(type == "UNSIGNED_INTEGER" || type == "MSB_UNSIGNED_INTEGER" || type == "LSB_UNSIGNED_INTEGER" ||
              type == "BYTE");
    if (p.count == 3) {
        p.planar = storage == "BAND_SEQUENTIAL";
        check(p.planar || storage == "SAMPLE_INTERLEAVED");
        p.channels = 3;
        p.count = 1;
        if (depth == 8) {
            p.lo = 0;
            p.hi = 255;
        }
    } else
        check(p.count == 1 || storage == "BAND_SEQUENTIAL");
    return volume("PDS", input, {p});
}
