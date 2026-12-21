// MRI volumes use the fixed header only. Ignore descriptions, patient
// information and any referenced path embedded in the file.
bool nifti(B b) {
    if (b.size() < 348)
        return false;
    auto magic = text(b).substr(344, 4);
    auto n = bits(b, 0, 4);
    if (n == 348 || n == 0x5c010000)
        return magic == S("n+1\0", 4) || magic == S("ni1\0", 4);
    return b.size() >= 540 && (n == 540 || n == 0x1c020000) &&
           (text(b).substr(4, 4) == S("n+2\0", 4) || text(b).substr(4, 4) == S("ni2\0", 4));
}
Scene mri(TiffInput input, B data) {
    Header b{data};
    b.big = b.u32(0) > 540;
    bool v2 = b.u32(0) == 540;
    auto dim = [&](U k) {
        auto n = bits(data, (v2 ? 16 : 40) + k * (v2 ? 8 : 2), v2 ? 8 : 2, b.big);
        check(n && n <= 65536);
        return U(n);
    };
    U axes = dim(0);
    check(axes >= 2 && axes <= 7);
    Plane p;
    p.big = b.big;
    p.w = dim(1);
    p.h = dim(2);
    p.flip = true;
    for (U i = 3; i <= axes; i++) {
        auto n = dim(i);
        check(n <= 65536 / p.count);
        p.count *= n;
    }
    switch (b.u16(v2 ? 12 : 70)) {
    case 2:
        break;
    case 256:
        p.kind = Kind::sint;
        break;
    case 4:
        p.kind = Kind::sint;
        p.bytes = 2;
        break;
    case 512:
        p.bytes = 2;
        break;
    case 8:
        p.kind = Kind::sint;
        p.bytes = 4;
        break;
    case 768:
        p.bytes = 4;
        break;
    case 1024:
        p.kind = Kind::sint;
        p.bytes = 8;
        break;
    case 1280:
        p.bytes = 8;
        break;
    case 16:
    case 64:
    case 32:
    case 1792: {
        U t = b.u16(v2 ? 12 : 70);
        p.kind = Kind::floating;
        p.bytes = t == 16 || t == 32 ? 4 : 8;
        p.complex = t == 32 || t == 1792;
        if (p.complex)
            p.channels = 2;
        break;
    }
    case 128:
    case 2304:
        p.channels = b.u16(v2 ? 12 : 70) == 128 ? 3 : 4;
        p.lo = 0;
        p.hi = 255;
        break;
    default:
        check(false);
    }
    check(b.u16(v2 ? 14 : 72) == p.bytes * p.channels * 8);
    if (v2)
        p.offset = bits(data, 168, 8, b.big);
    else {
        auto n = b.real(108);
        check(n >= 348 && n <= 4294967296. && std::trunc(n) == n);
        p.offset = Size(n);
    }
    check(p.offset >= (v2 ? 540 : 348) && p.offset <= input.length);
    bool analyze = !nifti(data);
    if (!analyze && p.channels == 1) {
        double gain = v2 ? b.wide(176) : b.real(112), bias = v2 ? b.wide(184) : b.real(116);
        if (gain && std::isfinite(gain) && std::isfinite(bias)) {
            p.gain = gain;
            p.bias = bias;
        }
        if (b.u16(v2 ? 346 : 254)) {
            auto x = v2 ? b.wide(400) : b.real(280), y = v2 ? b.wide(440) : b.real(300);
            if (std::isfinite(x) && x < 0)
                p.mirror = true;
            if (std::isfinite(y) && y < 0)
                p.flip = false;
        }
    }
    return volume(analyze ? "Analyze" : "NIfTI", input, {p});
}
Scene mrc(TiffInput input, B data) {
    Header b{data};
    check(data.size() >= 1024);
    b.big = data[212] == 17 || (!data[212] && b.u32(0) > 65536);
    Plane p;
    p.big = b.big;
    p.w = b.u32(0);
    p.h = b.u32(4);
    p.count = b.u32(8);
    p.flip = true;
    p.offset = 1024ull + b.u32(92);
    switch (b.u32(12)) {
    case 0:
        p.kind = Kind::sint;
        break;
    case 1:
    case 3:
        p.kind = Kind::sint;
        p.bytes = 2;
        break;
    case 2:
    case 4:
        p.kind = Kind::floating;
        p.bytes = 4;
        break;
    case 6:
        p.bytes = 2;
        break;
    case 12:
        p.kind = Kind::half;
        p.bytes = 2;
        break;
    case 16:
        p.channels = 3;
        p.lo = 0;
        p.hi = 255;
        break;
    default:
        check(false);
    }
    if (b.u32(12) == 3 || b.u32(12) == 4) {
        p.complex = true;
        p.channels = 2;
    }
    return volume("MRC", input, {p});
}
Scene nrrd(TiffInput input, B data) {
    S header = text(data);
    auto end = header.find("\n\n");
    U sep = 2;
    if (end == S::npos || header.substr(0, end).find("\r\n\r\n") != S::npos) {
        end = header.find("\r\n\r\n");
        sep = 4;
    }
    check(end != S::npos && end < 65536);
    header = header.substr(0, end);
    S type, encoding, sizes, kinds;
    Plane p;
    p.offset = end + sep;
    U axes = 0;
    bool tail = false;
    U skip = 0, lines = 0;
    while (!header.empty()) {
        auto line = trim(next(header, "\n"));
        if (line.empty() || line[0] == '#')
            continue;
        auto key = next(line, ":");
        line = trim(line);
        if (line.starts_with('='))
            continue; // custom key/value pair
        if (key == "type")
            type = line;
        if (key == "encoding")
            encoding = line;
        if (key == "dimension")
            axes = number<U>(line);
        if (key == "sizes")
            sizes = line;
        if (key == "kinds")
            kinds = line;
        if (key == "endian") {
            check(line == "big" || line == "little");
            p.big = line == "big";
        }
        if (key == "byte skip" || key == "byteskip") {
            if (line == "-1")
                tail = true;
            else
                skip = number<U>(line);
        }
        if (key == "line skip" || key == "lineskip")
            lines = number<U>(line);
        check(key != "data file" && key != "datafile");
    }
    check(axes >= 1 && axes <= 8);
    if (type == "int8" || type == "int8_t" || type == "signed char" || type == "char")
        p.kind = Kind::sint;
    else if (type == "short" || type == "short int" || type == "signed short" || type == "signed short int" ||
             type == "int16" || type == "int16_t") {
        p.kind = Kind::sint;
        p.bytes = 2;
    } else if (type == "ushort" || type == "unsigned short" || type == "unsigned short int" || type == "uint16" ||
               type == "uint16_t")
        p.bytes = 2;
    else if (type == "int" || type == "int32" || type == "int32_t" || type == "signed int") {
        p.kind = Kind::sint;
        p.bytes = 4;
    } else if (type == "uint" || type == "uint32" || type == "uint32_t" || type == "unsigned int")
        p.bytes = 4;
    else if (type == "float" || type == "double") {
        p.kind = Kind::floating;
        p.bytes = type == "float" ? 4 : 8;
    } else
        check(type == "uchar" || type == "unsigned char" || type == "uint8" || type == "uint8_t");
    auto axis = [&] {
        auto n = number<U>(next(sizes));
        check(n && n <= 65536);
        return n;
    };
    auto first = axis();
    auto k = next(kinds);
    if (axes >= 3 && first <= 4 &&
        (k == "RGB-color" || k == "RGBA-color" || k == "3-color" || k == "4-color" || k == "color" || k == "vector" ||
         k == "list" || first == 1)) {
        check(first != 2);
        p.channels = first;
        p.w = axis();
        --axes;
        if (first > 1 && p.bytes == 1) {
            p.lo = 0;
            p.hi = 255;
        }
    } else
        p.w = first;
    p.h = axes == 1 ? 1 : axis();
    for (U i = 2; i < axes; i++) {
        U n = axis();
        check(n <= 65536 / p.count);
        p.count *= n;
    }
    check(trim(sizes).empty());
    p.validate();
    Size n = mul(p.bytesPerPlane(), p.count);
    check(lines <= 65536);
    for (U i = 0; i < lines; ++i) {
        check(p.offset < data.size());
        auto lf = text(data).find('\n', p.offset);
        check(lf != S::npos);
        p.offset = lf + 1;
    }
    if (encoding == "raw")
        p.offset += skip;
    if (tail) {
        check(encoding == "raw" && p.offset <= input.length && n <= input.length - p.offset);
        p.offset = input.length - n;
    }
    if (encoding == "raw")
        return volume("NRRD", input, {p});
    check(n <= pack::limit && p.offset <= input.length);
    V tmp;
    auto payload = fetch(input, p.offset, input.length - p.offset, tmp);
    auto buf = std::make_shared<V>();
    if (encoding == "gzip" || encoding == "gz") {
        check(skip <= pack::limit - n);
        *buf = deflate::inflate_gzip(payload, size_t(n) + skip);
        p.offset = skip;
    } else if (encoding == "ASCII" || encoding == "ascii" || encoding == "text" || encoding == "txt") {
        check(!skip);
        p.offset = 0;
        S q = text(payload);
        buf->reserve(size_t(n));
        p.big = false;
        for (size_t i = 0; i < n; i += p.bytes) {
            auto token = next(q, " \r\n\t");
            Size v = 0;
            if (p.kind == Kind::floating)
                v = p.bytes == 4 ? Size(std::bit_cast<U>(number<float>(token)))
                                 : std::bit_cast<Size>(number<double>(token));
            else
                v = Size(number<int64_t>(token));
            for (U j = 0; j < p.bytes; j++)
                buf->push_back(uint8_t(v >> (8 * j)));
        }
    } else
        check(false);
    return volume("NRRD", TiffInput(*buf), {p}, buf);
}
// FITS tiled images store variable-length byte arrays in a binary-table heap.
// Rice differences are folded signed values, accumulated modulo the word size.
V rice16(B data, U samples, U blockSize, U word) {
    check(data.size() >= word && blockSize && blockSize <= 1024);
    U previous = U(bits(data,0,word,true));
    size_t pos = word*8;
    auto read = [&](U n) {
        check(pos+n <= data.size()*8);
        U result = 0;
        while (n) {
            U available = 8 - U(pos&7), take = std::min(n,available);
            result = (result<<take) | ((data[pos/8]>>(available-take)) & ((1u<<take)-1));
            pos+=take;
            n-=take;
        }
        return result;
    };
    V out(size_t(samples)*2);
    for (U i=0;i<samples;) {
        U code=read(word==2?4:5), end=i+std::min(blockSize,samples-i);
        U escape=word==2?15:26;
        check(code<=escape);
        for (;i<end;++i) {
            U diff=0;
            if (code==escape) diff=read(word*8);
            else if (code) {
                U zeros=0;
                while (!read(1)) check(++zeros <= (UINT32_MAX>>(code-1)));
                diff=(zeros<<(code-1))|read(code-1);
            }
            previous=(previous+((diff>>1)^(0u-(diff&1))))&65535;
            out[2*i]=uint8_t(previous>>8);
            out[2*i+1]=uint8_t(previous);
        }
    }
    check((pos+7)/8==data.size());
    return out;
}
struct FitsTable {
    bool compressed{},bytes{},column{};
    int depth{};
    U axes{},w{},h{},tw{},th=1,block=32,word=4;
    Size heap=0;
    S codec;
    void card(S key,S value) {
        if (key=="ZIMAGE") compressed=value=="T";
        else if (key=="TFORM1") bytes=value.starts_with("'1PB")||value.starts_with("'PB");
        else if (key=="TTYPE1") column=value.starts_with("'COMPRESSED_DATA");
        else if (key=="ZCMPTYPE") codec=trim(value.substr(1,value.size()-2));
        else if (key=="ZBITPIX") depth=number<int>(value);
        else if (key=="ZNAXIS") axes=number<U>(value);
        else if (key=="ZNAXIS1") w=number<U>(value);
        else if (key=="ZNAXIS2") h=number<U>(value);
        else if (key=="ZTILE1") tw=number<U>(value);
        else if (key=="ZTILE2") th=number<U>(value);
        else if (key=="THEAP") heap=number<U>(value);
        else if (key=="ZVAL1"&&codec=="RICE_1") block=number<U>(value);
        else if (key=="ZVAL2"&&codec=="RICE_1") word=number<U>(value);
    }
    Scene open(TiffInput input, Plane p, U stride, U rows, Size size) const {
        p.w=w;p.h=h;p.bytes=2;p.kind=Kind::sint;
        p.validate();
        U width=tw?tw:w;
        check(width<=w && th && th<=h && stride>=8 && size<=128u<<20);
        U nx=(w+width-1)/width,ny=(h+th-1)/th;
        check(rows==nx*ny && rows<=65536);
        Size base=Size(stride)*rows,first=heap?heap:base;
        check(first>=base && first<=size);
        Scene result{{"FITS",w,h}};
        result.pages=1;
        // Never retain string views into the temporary header buffer.
        result.draw=[input,p,width,height=th,nx,rows,stride,size,first,rice=codec=="RICE_1",
                     group=block,wordSize=word](U page,U edge) {
            check(page==0);
            V storage;
            auto table=fetch(input,p.offset,size,storage);
            V out(p.bytesPerPlane());
            Size work=0;
            for(U i=0;i<rows;++i) {
                Size off=Size(i)*stride;
                Size n=bits(table,off,4,true),start=first+bits(table,off+4,4,true);
                check(n && start<=size && n<=size-start && (work+=n)<=size);
                auto data=table.subspan(size_t(start),size_t(n));
                U x=(i%nx)*width,y=(i/nx)*height;
                U columns=std::min(width,p.w-x),lines=std::min(height,p.h-y),count=columns*lines;
                auto tile=rice?rice16(data,count,group,wordSize):deflate::inflate_gzip(data,4*count);
                // Older FITS encoders compress sign-extended machine words.
                if (!rice && tile.size()==4*count) {
                    for(U j=0;j<count;++j) {
                        check((tile[4*j]==0&&tile[4*j+1]==0)||
                              (tile[4*j]==255&&tile[4*j+1]==255&&tile[4*j+2]>=128));
                        tile[2*j]=tile[4*j+2];
                        tile[2*j+1]=tile[4*j+3];
                    }
                    tile.resize(2*count);
                }
                check(tile.size()==2*count);
                for (U j=0;j<lines;++j)
                    std::memcpy(out.data()+2*((y+j)*p.w+x),tile.data()+2*j*columns,2*columns);
            }
            return render(p,out,edge);
        };
        return result;
    }
};

Scene fits(TiffInput input) {
    Size pos = 0;
    std::vector<Scene> images;
    for (U unit = 0; pos < input.length; unit++) {
        check(unit < 512);
        V tmp;
        auto block = fetch(input, pos, std::min<Size>(input.length - pos, 2880 * 32), tmp);
        if (unit && !text(block).starts_with("XTENSION"))
            break;
        Plane p;
        p.big = true;
        p.flip = true;
        FitsTable table;
        U axes = 0;
        int depth = 0;
        Size params = 0, groups = 1;
        std::array<U, 10> dims{};
        bool image = !unit, end = false;
        size_t i = 0;
        for (; i + 80 <= block.size(); i += 80) {
            S card = text(block.subspan(i, 80)), key = trim(card.substr(0, 8));
            if (key == "END") {
                end = true;
                break;
            }
            if (card[8] != '=')
                continue;
            auto value = trim(card.substr(10));
            value = trim(value.substr(0, value.find('/')));
            if (unit && !image && !value.empty()) table.card(key,value);
            if (key == "SIMPLE")
                check(value == "T");
            else if (key == "XTENSION")
                image = value.starts_with("'IMAGE");
            else if (key == "BITPIX")
                depth = number<int>(value);
            else if (key == "NAXIS")
                axes = number<U>(value);
            else if (key.size() == 6 && key.starts_with("NAXIS") && key[5] >= '1' && key[5] <= '9')
                dims[key[5] - '0'] = number<U>(value);
            else if (key == "PCOUNT")
                params = number<U>(value);
            else if (key == "GCOUNT")
                groups = number<U>(value);
            else if (key == "BSCALE" || key == "BZERO" || key == "BLANK") {
                std::string s(value);
                std::replace(s.begin(), s.end(), 'D', 'E');
                (key == "BLANK" ? p.blank : key == "BSCALE" ? p.gain : p.bias) = number<double>(s);
            }
        }
        check(end && axes < dims.size() &&
              (depth == 8 || depth == 16 || depth == 32 || depth == 64 || depth == -32 || depth == -64));
        p.offset = pos + (i / 2880 + 1) * 2880;
        check(p.offset <= input.length);
        Size samples = axes ? 1 : 0;
        for (U j = 1; j <= axes; j++)
            samples = mul(samples, dims[j]);
        check(samples <= input.length);
        p.bytes = U(std::abs(depth)) / 8;
        p.kind = depth < 0 ? Kind::floating : depth == 8 ? Kind::uint : Kind::sint;
        Size size = mul(mul(samples + params, groups), p.bytes);
        check(size <= input.length - p.offset);
        if (image && axes >= 2 && samples && !params && groups == 1) {
            p.w = dims[1];
            p.h = dims[2];
            p.channels = axes == 3 && dims[3] == 3 ? 3 : 1;
            p.planar = true;
            Size count = samples / p.channels / p.w / p.h;
            check(count <= 65536);
            p.count = U(count);
            images.push_back(volume("FITS",input,{p}));
        } else if (!image && table.compressed && table.column && table.bytes && table.axes==2 &&
                   table.depth==16 && depth==8 && axes==2 && groups==1 &&
                   ((table.codec=="RICE_1"&&(table.word==2||table.word==4))||table.codec=="GZIP_1")) {
            images.push_back(table.open(input,p,dims[1],dims[2],size));
        }
        if (input.read && !images.empty()) break;
        pos = p.offset + (size + 2879) / 2880 * 2880;
    }
    check(!images.empty());
    if (images.size()==1) return std::move(images.front());
    Scene result{images.front().info};
    result.pages=0;
    for (auto &s:images) {
        check(s.pages<=65536-result.pages);
        result.pages+=s.pages;
    }
    result.draw=[images=std::move(images)](U page,U edge) {
        for (auto &s:images) {
            if (page<s.pages) return s.draw(page,edge);
            page-=s.pages;
        }
        throw std::runtime_error("FITS page");
    };
    return result;
}
