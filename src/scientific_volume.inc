// Attached NRRD bzip2 streams. A single bounded inverse BWT buffer is
// reused for each block. Validate both block and combined checksums.
V nrrdBzip(B b,size_t expected) {
    check(b.size()>=14 && text(b).starts_with("BZh") && b[3]>='1' && b[3]<='9');
    size_t pos=32,capacity=100000u*(b[3]-'0');
    auto read=[&](U n) {
        check(pos+n<=8*b.size());
        U v=0;
        while(n--) {
            v=v*2+((b[pos/8]>>(7-pos%8))&1);
            ++pos;
        }
        return v;
    };
    V out,block;
    std::vector<U> links;
    out.reserve(expected);
    U combined=0;
    for(U blocks=0;;++blocks) {
        U first=read(24),second=read(24);
        if(first==0x177245 && second==0x385090) {
            check(read(32)==combined && out.size()==expected && (pos+7)/8==b.size());
            return out;
        }
        check(blocks<4096 && first==0x314159 && second==0x265359);
        U checksum=read(32);
        check(!read(1));
        U origin=read(24),flags=read(16);
        V alphabet;
        for(U i=0;i<16;++i)if(flags&(32768>>i))
            for(U j=0;j<16;++j)if(read(1))alphabet.push_back(uint8_t(i*16+j));
        U n=U(alphabet.size())+2,groups=read(3),selectors=read(15);
        check(n>=3 && groups>=2 && groups<=6 && selectors && selectors<=18002);
        V ids{0,1,2,3,4,5},order(selectors);
        auto front=[](V& stack,size_t k){
            uint8_t v=stack[k];
            for(;k;--k)stack[k]=stack[k-1];
            return stack[0]=v;
        };
        for(auto &id:order) {
            U k=0;
            while(read(1))check(++k<groups);
            id=front(ids,k);
        }
        struct Tree {
            U start[21]{},end[21]{},offset[21]{};
            U values[258]{};
        } trees[6]{};
        for(U i=0;i<groups;++i) {
            auto &t=trees[i];
            U len=read(5);
            V lengths(n);
            for(auto &l:lengths) {
                while(read(1)) {
                    len=read(1)?len-1:len+1;
                    check(len && len<=20);
                }
                check(len && len<=20);
                l=uint8_t(len);
            }
            U k=0,code=0;
            for(U j=1;j<=20;++j) {
                t.offset[j]=k;t.start[j]=code;
                for(U l=0;l<n;++l)if(lengths[l]==j) {
                    t.values[k++]=l;
                    ++code;
                }
                check(code<=1u<<j);
                t.end[j]=code;
                code*=2;
            }
        }
        block.clear();
        U weight=1;
        for(U i=0;;++i) {
            check(i/50<selectors);
            auto &t=trees[order[i/50]];
            U code=0,len=0;
            do {
                check(++len<=20);
                code=code*2+read(1);
            }while(code>=t.end[len]);
            check(code>=t.start[len]);
            U sym=t.values[t.offset[len]+code-t.start[len]];
            if(sym==n-1)break;
            if(sym<2) {
                size_t run=(sym+1)*weight;
                check(run<=capacity-block.size());
                block.insert(block.end(),run,alphabet[0]);
                weight*=2;
            } else {
                check(block.size()<capacity);
                block.push_back(front(alphabet,sym-1));
                weight=1;
            }
        }
        check(origin<block.size());
        U offsets[257]{};
        for(auto c:block)++offsets[c+1];
        for(U j=1;j<=256;++j)offsets[j]+=offsets[j-1];
        links.resize(block.size());
        for(U j=0;j<block.size();++j)links[offsets[block[j]]++]=j;
        U prev=256,same=0,crc=~0u;
        for(size_t j=0;j<block.size();++j) {
            origin=links[origin];
            U v=block[origin],run=1;
            if(same==4) {run=v;v=prev;same=0;prev=256;}
            else {same=v==prev?same+1:1;prev=v;}
            check(run<=expected-out.size());
            for(U k=0;k<run;++k) {
                crc^=v<<24;
                for(U bit=0;bit<8;++bit)crc=(crc<<1)^((crc>>31)*0x04c11db7u);
                out.push_back(uint8_t(v));
            }
        }
        check(same!=4 && ~crc==checksum);
        combined=std::rotl(combined,1)^checksum;
    }
}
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
// Continuous packed planes may share a byte at a slice boundary.
Scene packedPlanes(S name,TiffInput input,Plane p,U depth) {
    p.validate();
    Size count=p.bytesPerPlane();
    check(p.offset<=input.length && (count*p.count*depth+7)/8<=input.length-p.offset);
    p.lo=0;p.hi=(1u<<depth)-1;
    Scene s{{name,p.w,p.h}};
    s.pages=p.count;
    s.draw=[p,input,depth,count](U i,U edge) {
        check(i<p.count);
        Size start=count*i*depth;
        V tmp,plane(size_t(count),0);
        B b=fetch(input,p.offset+start/8,((start&7)+count*depth+7)/8,tmp);
        for (size_t j=0,bit=start&7;j<count;++j,bit+=depth)
            plane[j]=uint8_t((b[bit/8]>>(bit&7))&((1u<<depth)-1));
        return render(p,plane,edge);
    };
    return s;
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
    // CIFTI-2 stores matrix axes in dimensions 5 and 6. Preserve
    // contiguous rows as a scalar matrix, without guessing anatomy.
    U start=3;
    if (v2 && axes>=6 && p.w==1 && p.h==1 && dim(3)==1 && dim(4)==1 &&
        b.u32(504)>=3000 && b.u32(504)<3100) {
        p.w=dim(5);p.h=dim(6);p.flip=false;start=7;
    }
    for (U i = start; i <= axes; i++) {
        auto n = dim(i);
        check(n <= 65536 / p.count);
        p.count *= n;
    }
    bool binary=b.u16(v2 ? 12 : 70)==1;
    switch (b.u16(v2 ? 12 : 70)) {
    case 1:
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
    check(b.u16(v2 ? 14 : 72) == (binary ? 1 : p.bytes * p.channels * 8));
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
    // NIfTI RGB_VECTOR / RGBA_VECTOR: component is dimension five,
    // after both slices and time points. Read just the requested frame.
    U intent=v2?b.u32(504):b.u16(68);
    if(!analyze&&axes>=5&&(intent==2003||intent==2004)){
        const U components=intent==2003?3:4;
        check(dim(5)==components&&!binary&&p.channels==1&&p.kind==Kind::uint&&p.bytes<=2);
        const U frames=dim(3)*dim(4);
        p.channels=components;p.planar=true;p.count/=components;
        p.gain=1;p.bias=p.lo=0;p.hi=p.bytes==1?255:65535;
        p.validate();
        const Size size=p.bytesPerPlane()/components;
        check(size*components*p.count<=input.length-p.offset);
        Scene result{{"NIfTI",p.w,p.h}};
        result.pages=p.count;
        result.draw=[input,p,size,frames](U page,U edge){
            check(page<p.count);
            V pixels(p.bytesPerPlane()),tmp;
            for(U c=0;c<p.channels;++c){
                Size index=(page/frames*p.channels+c)*frames+page%frames;
                auto part=fetch(input,p.offset+size*index,size,tmp);
                std::memcpy(pixels.data()+c*size,part.data(),size);
            }
            return render(p,pixels,edge);
        };
        return result;
    }
    if (binary) return packedPlanes(analyze ? "Analyze" : "NIfTI",input,p,1);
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
    case 101:
        return packedPlanes("MRC",input,p,4);
    case 0:
        // IMOD stamp and flags override the MRC2014 signed-byte default.
        if (b.u32(152)!=0x444f4d49 || (b.u32(156)&1)) p.kind=Kind::sint;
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
    auto result=volume("MRC", input, {p});
    if (b.u32(64)==2 && b.u32(68)==1 && b.u32(72)==3) {
        std::swap(result.info.width,result.info.height);
        result.draw=[draw=std::move(result.draw)](U page,U edge) {
            auto a=draw(page,edge);
            Image out{a.height,a.width,V(a.pixels.size())};
            for (U y=0;y<a.height;y++) for (U x=0;x<a.width;x++)
                std::memcpy(out.pixels.data()+4*(size_t(a.width-1-x)*a.height+a.height-1-y),
                            a.pixels.data()+4*(size_t(y)*a.width+x),4);
            return out;
        };
    }
    return result;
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
    else if (type=="int64" || type=="int64_t" || type=="long long" || type=="long long int" ||
             type=="signed long long" || type=="signed long long int") {
        p.bytes=8;p.kind=Kind::sint;
    } else if (type=="uint64" || type=="uint64_t" || type=="unsigned long long" || type=="unsigned long long int")
        p.bytes=8;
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
    if (axes>=3 && first==2 && k=="complex") {
        p.complex=true;p.channels=2;p.w=axis();--axes;
    } else if (axes >= 3 && first <= 4 &&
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
    if (axes==3 && p.channels==1 && !kinds.empty()) {
        next(kinds);
        auto last=next(kinds);
        if (last=="RGB-color" || last=="RGBA-color" || last=="3-color" || last=="4-color") {
            p.channels=axis();
            check(p.channels==((last=="RGB-color" || last=="3-color")?3u:4u));
            p.planar=true;
            if (p.bytes==1) {p.lo=0;p.hi=255;}
            --axes;
        }
    }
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
    } else if (encoding=="bzip2" || encoding=="bz2") {
        check(skip<=pack::limit-n);
        *buf=nrrdBzip(payload,size_t(n)+skip);
        p.offset=skip;
    } else if (encoding=="hex") {
        check(skip<=payload.size());
        p.offset=0;
        buf->reserve(size_t(n));
        int high=-1;
        for (unsigned c:payload.subspan(skip)) {
            if (c==' ' || c=='\r' || c=='\n' || c=='\t') continue;
            int v=c>='0' && c<='9' ? int(c-'0') : int(c|32)-'a'+10;
            check(v>=0 && v<16 && (v>=10 || (c>='0' && c<='9')) && buf->size()<n);
            if (high<0) high=v;
            else {buf->push_back(uint8_t(16*high+v));high=-1;}
        }
        check(high<0 && buf->size()==n);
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
            else if (p.kind==Kind::uint && p.bytes==8)
                v=number<Size>(token);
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
V riceSamples(B data, U samples, U blockSize, U word,U bytes) {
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
    V out(size_t(samples)*bytes);
    for (U i=0;i<samples;) {
        U code=read(word==1?3:word==2?4:5), end=i+std::min(blockSize,samples-i);
        U escape=word==1?7:word==2?15:26;
        check(code<=escape);
        for (;i<end;++i) {
            U diff=0;
            if (code==escape) diff=read(word*8);
            else if (code) {
                U zeros=0;
                while (!read(1)) check(++zeros <= (UINT32_MAX>>(code-1)));
                diff=(zeros<<(code-1))|read(code-1);
            }
            previous+=(diff>>1)^(0u-(diff&1));
            for (U k=0;k<bytes;++k)
                out[bytes*i+bytes-1-k]=uint8_t(previous>>(8*k));
        }
    }
    check((pos+7)/8==data.size());
    return out;
}
// FITS tiled image convention, IRAF PLIO run instructions. The VM can
// only append to the current tile, and its line list is big-endian int16.
V maskTile(B data,U count,U bytes){
    check(data.size()>=6&&!(data.size()&1));
    auto word=[&](U i){return U(bits(data,size_t(i)*2,2,true));};
    U first=3,n=word(2);
    if(n&32768){
        first=word(1);
        n=word(3)+32768u*word(4);
        check(first>=5);
    }
    check(first<=n&&n==data.size()/2);
    V out(size_t(count)*bytes);
    U pos=0,value=1;
    auto emit=[&](U run){
        check(run<=count-pos);
        for(U end=pos+run;pos<end;++pos)
            for(U j=0;j<bytes;++j)out[size_t(pos)*bytes+bytes-1-j]=uint8_t(value>>(8*j));
    };
    for(U i=first;i<n;++i){
        auto op=word(i)>>12,arg=word(i)&4095;
        switch(op){
        case 0:check(arg<=count-pos);pos+=arg;break;
        case 1:check(++i<n);value=arg+4096*word(i);break;
        case 2:case 6:value+=arg;if(op==6)emit(1);break;
        case 3:case 7:check(value>=arg);value-=arg;if(op==7)emit(1);break;
        case 4:emit(arg);break;
        case 5:check(arg&&arg<=count-pos);pos+=arg-1;emit(1);break;
        default:check(false);
        }
        check(value<=0xffffff);
    }
    check(pos==count);
    return out;
}
// FITS subtractive dithering specifies this exact 10,000-element sequence.
// The tile index, not the page traversal order, chooses the initial offset.
V unquantize(B tile,U bytes,double scale,double zero,U row,U dither,int64_t blank,bool keepZero){
    static const auto noise=[]{
        std::array<float,10000> result{};
        Size state=1;
        for(auto& x:result){state=(state*16807)%2147483647;x=float(double(state)/2147483647.);}
        return result;
    }();
    check(std::isfinite(scale)&&std::isfinite(zero)&&scale!=0);
    U seed=(row+dither-1)%10000,at=U(noise[seed]*500);
    V out(tile.size()/4*bytes);
    for(U i=0;i<tile.size()/4;++i){
        auto code=std::bit_cast<int32_t>(U(bits(tile,4*i,4,true)));
        double value=code==blank?nanValue:keepZero&&code==-2147483646?0:
            (double(code)-noise[at]+.5)*scale+zero;
        Size u=bytes==4?Size(std::bit_cast<U>(float(value))):std::bit_cast<Size>(value);
        for(U j=0;j<bytes;++j)out[size_t(i)*bytes+bytes-1-j]=uint8_t(u>>(8*j));
        if(++at==10000){seed=(seed+1)%10000;at=U(noise[seed]*500);}
    }
    return out;
}
#include "scientific_hcompress.inc"

struct FitsTable {
    bool compressed{},bytes{},column{},shorts{},wide{},scaleColumn{},zeroColumn{},scaleDouble{},zeroDouble{},keepZero{},subtractive{};
    int64_t blank=INT64_MIN;
    U dither=1;
    int depth{};
    U axes{},w{},h=1,z{},tw{},th=1,tz=1,block=32,word=4;
    Size heap=0;
    // FITS stores axis 3 fastest among the page dimensions. A unit
    // tile on each higher axis leaves the row addressing unchanged.
    std::array<U,10> extra{};
    bool unitTiles=true;
    S codec;
    void card(S key,S value) {
        if (key=="ZIMAGE") compressed=value=="T";
        else if (key=="TFORM1"){
            wide=value.starts_with("'1QB")||value.starts_with("'QB");
            bytes=wide||value.starts_with("'1PB")||value.starts_with("'PB");
            shorts=value.starts_with("'1PI")||value.starts_with("'PI");
        }
        else if(key=="TFORM2")scaleDouble=value.starts_with("'1D")||value.starts_with("'D");
        else if(key=="TFORM3")zeroDouble=value.starts_with("'1D")||value.starts_with("'D");
        else if(key=="TTYPE2")scaleColumn=value.starts_with("'ZSCALE");
        else if(key=="TTYPE3")zeroColumn=value.starts_with("'ZZERO");
        else if(key=="ZBLANK")blank=number<int64_t>(value);
        else if(key=="ZDITHER0")dither=number<U>(value);
        else if(key=="ZQUANTIZ"){
            keepZero=value.starts_with("'SUBTRACTIVE_DITHER_2");
            subtractive=keepZero||value.starts_with("'SUBTRACTIVE_DITHER_1");
        }
        else if (key=="TTYPE1") column=value.starts_with("'COMPRESSED_DATA");
        else if (key=="ZCMPTYPE") codec=trim(value.substr(1,value.size()-2));
        else if (key=="ZBITPIX") depth=number<int>(value);
        else if (key=="ZNAXIS") axes=number<U>(value);
        else if (key=="ZNAXIS1") w=number<U>(value);
        else if (key=="ZNAXIS2") h=number<U>(value);
        else if (key=="ZNAXIS3") z=number<U>(value);
        else if(key.size()==7 && key.starts_with("ZNAXIS") && key[6]>='4' && key[6]<='9')
            extra[key[6]-'0']=number<U>(value);
        else if(key.size()==6 && key.starts_with("ZTILE") && key[5]>='4' && key[5]<='9')
            unitTiles&=number<U>(value)==1;
        else if (key=="ZTILE3") tz=number<U>(value);
        else if (key=="ZTILE1") tw=number<U>(value);
        else if (key=="ZTILE2") th=number<U>(value);
        else if (key=="THEAP") heap=number<U>(value);
        else if (key=="ZVAL1"&&codec=="RICE_1") block=number<U>(value);
        else if (key=="ZVAL2"&&codec=="RICE_1") word=number<U>(value);
    }
    Scene open(TiffInput input, Plane p, U stride, U rows, Size size) const {
        check(tz==1);
        bool quantized=codec=="RICE_1"&&depth<0;
        if(quantized)check(!wide&&scaleColumn&&zeroColumn&&scaleDouble&&zeroDouble&&subtractive&&stride==24&&word==4&&dither&&dither<=10000);
        if(wide)check(stride>=16);
        p.count=axes>=3?z:1;
        check(unitTiles&&p.count);
        for(U i=4;i<=axes;++i){
            check(extra[i]&&extra[i]<=65536/p.count);
            p.count*=extra[i];
        }
        p.w=w;p.h=h;p.bytes=U(std::abs(depth))/8;
        p.kind=depth<0?Kind::floating:depth==8?Kind::uint:Kind::sint;
        p.validate();
        U width=tw?tw:w;
        check(width<=w && th && th<=h && stride>=8 && size<=128u<<20);
        U nx=(w+width-1)/width,ny=(h+th-1)/th;
        check(rows==Size(nx)*ny*p.count && rows<=65536);
        Size base=Size(stride)*rows,first=heap?heap:base;
        check(first>=base && first<=size);
        Scene result{{"FITS",w,h}};
        result.pages=p.count;
        // Never retain string views into the temporary header buffer.
        result.draw=[input,p,width,height=th,nx,perPlane=nx*ny,stride,size,first,rice=codec=="RICE_1",
                     shuffle=codec=="GZIP_2",group=block,wordSize=word,descriptor=wide?8u:4u,
                     hcomp=codec=="HCOMPRESS_1",plio=codec=="PLIO_1",quantized,seed=dither,missing=blank,keep=keepZero](U page,U edge) {
            check(page<p.count);
            V storage,packed;
            auto table=fetch(input,p.offset+Size(page)*perPlane*stride,Size(perPlane)*stride,storage);
            V out(p.bytesPerPlane());
            Size work=0;
            for(U i=0;i<perPlane;++i) {
                Size off=Size(i)*stride;
                Size n=bits(table,off,descriptor,true),relative=bits(table,off+descriptor,descriptor,true);
                if(plio)n=mul(n,2);
                check(relative<=size-first);
                Size start=first+relative;
                check(n && start<=size && n<=size-start && (work+=n)<=size);
                auto data=fetch(input,p.offset+start,n,packed);
                U x=(i%nx)*width,y=(i/nx)*height;
                U columns=std::min(width,p.w-x),lines=std::min(height,p.h-y),count=columns*lines;
                U bytes=p.bytes;
                auto tile=hcomp?hcompress::unpack(data,columns,lines,bytes):
                          plio?maskTile(data,count,bytes):
                          rice?riceSamples(data,count,group,wordSize,quantized?4:bytes):
                     deflate::inflate_gzip(data,(!shuffle && bytes==2?4:bytes)*count);
                if(quantized){
                    Header row{table,true};
                    tile=unquantize(tile,bytes,row.wide(off+8),row.wide(off+16),page*perPlane+i,seed,missing,keep);
                }
                if (shuffle && bytes>1) {
                    check(tile.size()==bytes*count);
                    for (U j=0;j<lines;++j) {
                        auto dst=out.data()+bytes*((y+j)*p.w+x);
                        for (U k=0;k<bytes;++k)
                            for (U t=0;t<columns;++t)
                                dst[t*bytes+k]=tile[k*count+j*columns+t];
                    }
                    continue;
                }
                // Older FITS encoders compress sign-extended machine words.
                if (!rice && bytes==2 && tile.size()==4*count) {
                    for(U j=0;j<count;++j) {
                        check((tile[4*j]==0&&tile[4*j+1]==0)||
                              (tile[4*j]==255&&tile[4*j+1]==255&&tile[4*j+2]>=128));
                        tile[2*j]=tile[4*j+2];
                        tile[2*j+1]=tile[4*j+3];
                    }
                    tile.resize(2*count);
                }
                check(tile.size()==bytes*count);
                for (U j=0;j<lines;++j)
                    std::memcpy(out.data()+bytes*((y+j)*p.w+x),tile.data()+bytes*j*columns,bytes*columns);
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
        bool image = !unit, end = false, spectral = false, randomGroups = false;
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
            else if (key=="CTYPE3")
                spectral=!value.starts_with("'RGB")&&!value.starts_with("'COLOR")&&value!="''";
            else if (key == "GROUPS")
                randomGroups=value=="T";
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
        if(randomGroups)check(!unit&&axes>=2&&!dims[1]&&groups&&groups<=65536);
        for (U j = randomGroups?2:1; j <= axes; j++)
            samples = mul(samples, dims[j]);
        check(samples <= input.length);
        p.bytes = U(std::abs(depth)) / 8;
        p.kind = depth < 0 ? Kind::floating : depth == 8 ? Kind::uint : Kind::sint;
        Size size = mul(mul(samples + params, groups), p.bytes);
        check(size <= input.length - p.offset);
        if(randomGroups&&samples){
            // FITS random groups start with PCOUNT parameter words. Skip
            // them independently in every group, retaining singleton axes.
            p.w=dims[2];p.h=axes>2?dims[3]:1;
            auto count=samples/p.w/p.h;
            check(count<=65536/groups);
            p.count=U(count);
            std::vector<Plane> list;
            for(U k=0;k<groups;++k){
                auto q=p;
                q.offset+=((params+samples)*k+params)*p.bytes;
                list.push_back(q);
            }
            images.push_back(volume("FITS",input,std::move(list)));
        }else if (image && axes >= 1 && samples && !params && groups == 1) {
            p.w = dims[1];
            p.h = axes==1?1:dims[2];
            p.channels = !spectral && axes == 3 && dims[3] == 3 ? 3 : 1;
            p.planar = true;
            Size count = samples / p.channels / p.w / p.h;
            check(count <= 65536);
            p.count = U(count);
            images.push_back(volume("FITS",input,{p}));
        } else if (!image && table.compressed && table.column && (table.axes>=1&&table.axes<=9) &&
                   depth==8 && axes==2 && groups==1 &&
                   (table.depth==8 || table.depth==16 || table.depth==32 || table.depth==-32 || table.depth==-64) &&
                   ((table.shorts&&table.codec=="PLIO_1"&&table.depth>0)||
                    (table.bytes&&((table.codec=="RICE_1" && (table.depth<0||table.word>=U(table.depth)/8) &&
                      (table.word==1||table.word==2||table.word==4))||
                      (table.codec=="HCOMPRESS_1"&&table.depth>0)||
                      table.codec=="GZIP_1" || table.codec=="GZIP_2")))) {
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
