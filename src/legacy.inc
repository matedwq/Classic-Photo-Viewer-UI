namespace legacy {
struct Cursor {
    B b;
    size_t pos = 0;
    B take(size_t n) {
        auto s = slice(b, pos, n);
        pos += n;
        return s;
    }
    U word(U n = 2) { return be(take(n), 0, n); }
    U var() {
        U x = 0;
        for (U i = 0; i < 5; i++) {
            U c = word(1);
            check(x <= UINT32_MAX >> 7);
            x = x * 128 + (c & 127);
            if (c < 128)
                return x;
        }
        throw std::runtime_error("Invalid variable-length integer");
    }
    size_t left() const { return b.size() - pos; }
};
// Apple PackBits and Amiga ByteRun1. QuickDraw also packs 16-bit words.
void unpack(Cursor &r, std::span<byte> dst, U unit = 1) {
    while (!dst.empty()) {
        U c = r.word(1);
        if (c == 128)
            continue;
        size_t n = (c < 128 ? c + 1 : 257 - c) * unit;
        check(n <= dst.size());
        if (c < 128)
            std::memcpy(dst.data(), r.take(n).data(), n);
        else {
            auto v = r.take(unit);
            if (unit == 1)
                std::memset(dst.data(), v[0], n);
            else
                for (size_t i = 0; i < n; i += unit)
                    std::memcpy(dst.data() + i, v.data(), unit);
        }
        dst = dst.subspan(n);
    }
}
void mono(Output &o, B data, U stride, bool oneWhite) {
    o.allocate();
    for (U y = 0; y < o.info.height; y++)
        for (U x = 0; x < o.info.width; x++) {
            byte v = bool(data[size_t(y) * stride + x / 8] & (128 >> (x & 7))) == oneWhite ? 255 : 0;
            o.put(size_t(y) * o.info.width + x, {v, v, v, 255});
        }
}
bool mobile(B b, Output &o) {
    if (b[0] != 0 && b[0] != 16)
        return false;
    if (!b[0] && !b[1] && b[2]) {
        Cursor r{b, 2};
        try {
            U w = r.var(), h = r.var();
            if (w && h && w <= 65536 && h <= 65536 && r.left() == size_t((w + 7) / 8) * h) {
                if (o.init("WBMP", w, h))
                    mono(o, b.subspan(r.pos), (w + 7) / 8, true);
                return true;
            }
        } catch (const std::runtime_error &) {
            return false;
        }
    }
    // Nokia OTA bitmaps are a continuous bit string without row padding.
    U n = b[0] ? 2 : 1;
    if (b.size() > 2 + 2 * n && b[1 + 2 * n] == 1) {
        U w = be(b, 1, n), h = be(b, 1 + n, n);
        if (w && h && b.size() == 2 + 2 * n + (size_t(w) * h + 7) / 8) {
            if (o.init("OTB", w, h)) {
                o.allocate();
                auto src = b.subspan(2 + 2 * n);
                for (size_t i = 0; i < size_t(w) * h; ++i) {
                    byte v = (src[i / 8] & (128 >> (i & 7))) ? 0 : 255;
                    o.put(i, {v, v, v, 255});
                }
            }
            return true;
        }
    }
    return false;
}
bool mac(B b, Output &o) {
    bool wrapped = b.size() > 640 && is(b.subspan(65), "PNTG");
    if (wrapped)
        b = b.subspan(128);
    if (b.size() < 512 + 1440 || b.size() > 102400 || be(b, 0) > 3)
        return false;
    if (!wrapped && !std::all_of(b.begin() + 308, b.begin() + 512, [](byte c) { return !c; }))
        return false;
    // Raw MacPaint lacks a magic number. Verify the complete run stream
    // before claiming this input, even on a properties-only request.
    std::array<byte, 72> line{};
    Cursor r{b, 512};
    std::vector<byte> pixels;
    if (o.decode)
        pixels.reserve(72 * 720);
    try {
        for (U y = 0; y < 720; ++y) {
            unpack(r, line);
            if (o.decode)
                pixels.insert(pixels.end(), line.begin(), line.end());
        }
    } catch (const std::runtime_error &) {
        return false;
    }
    if (o.init("MacPaint", 576, 720))
        mono(o, pixels, 72, false);
    return true;
}
// SuperView RGFX stores alpha first. IFF DEEP specifies component order
// independently. Both use big-endian channels and interleaved scanlines.
void deep(B b, Output &o) {
    bool rgfx = is(b.subspan(8),"RGFX");
    size_t length=be(b,4);
    // SuperView omits ancillary chunk headers from FORM length. Permit
    // only this discrepancy, with a complete, length-checked final RBOD.
    if(rgfx && length<=b.size()-8 && b.size()-8-length<=32)length=b.size()-8;
    Cursor r{slice(b,8,length),4};
    B head,body,palette,layout;
    for (unsigned i=0;r.left();++i) {
        check(i<4096);
        auto tag=r.take(4);
        U size=r.word(4);
        auto data=r.take(size);
        if (is(tag,rgfx?"RGHD":"DGBL")) head=data;
        else if (is(tag,rgfx?"RBOD":"DBOD")) body=data;
        else if (is(tag,"RCOL")) palette=data;
        else if (is(tag,"DPEL")) layout=data;
        if ((size&1)&&r.left()) r.take(1);
    }
    U w,h,n,bytes,compression;
    bool indexed=false;
    std::array<U,4> channel{2,1,0,3};
    if (rgfx) {
        w=be(head,8); h=be(head,12);
        check(w==be(head,16)&&h==be(head,20)&&!be(head,0)&&!be(head,4));
        U type=be(head,48);
        compression=be(head,36);
        check(compression==0||compression==2);
        indexed=type==1;
        if (indexed) {
            check(palette.size()==776);
            palette=palette.subspan(8);
        }
        bool alpha=(type&0x40000000u)!=0;
        type&=~0x40000000u;
        check(indexed||(alpha?(type==4||type==128||type==512):(type==2||type==64||type==256)));
        bytes=type<=4?1:type<=128?2:4;
        n=indexed?1:alpha?4:3;
        if (alpha) channel={3,2,1,0};
        check(be(head,24)==8*bytes*(indexed?1:3)&&be(head,28)==8*bytes*n);
    } else {
        w=be(head,0,2);h=be(head,2,2);compression=be(head,4,2);
        n=be(layout,0);
        check(!compression&&(n==3||n==4)&&layout.size()==4+n*4);
        bytes=be(layout,6,2)/8;
        check(bytes==1||bytes==2);
        U seen=0;
        for(U j=0;j<n;++j){
            U id=be(layout,4+j*4,2);
            check(id>=1&&id<=n&&!(seen&(1u<<id))&&be(layout,6+j*4,2)==bytes*8);
            seen|=1u<<id;
            channel[j]=id==4?3:3-id;
        }
    }
    if(!o.init(rgfx?"RGFX":"DEEP",w,h))return;
    size_t count=size_t(w)*h;
    size_t expected=count*n*bytes;
    check(expected<=256u<<20);
    std::vector<byte> unpacked;
    if(compression){
        check(be(body,0)==expected);
        unpacked=deflate::inflate_zlib(body.subspan(4),expected);
        body=unpacked;
    }
    check(body.size()==expected);
    o.allocate();
    for(size_t i=0;i<count;++i){
        P color{0,0,0,255};
        if(indexed){
            auto p=palette.data()+3*body[i];
            color={p[2],p[1],p[0],255};
        }else for(U j=0;j<n;++j){
            auto offset=(i*n+j)*bytes;
            auto &dst=color[channel[j]];
            if(bytes==1)dst=body[offset];
            else if(bytes==2)dst=byte((be(body,offset,2)+128)/257);
            else{
                float value=std::bit_cast<float>(be(body,offset));
                check(std::isfinite(value));
                dst=byte(std::clamp(value,0.f,1.f)*255+.5f);
            }
        }
        o.put(i,color);
    }
}

// Maya stores tiles from the lower left. Packed tiles contain independent
// byte planes in descending channel order, including the optional alpha.
void maya(B b,Output &o) {
    Cursor file{slice(b,8,be(b,4)),4};
    B header,tiles;
    auto chunk=[](Cursor &r,B &id) {
        id=r.take(4);
        U n=r.word(4);
        auto data=r.take(n);
        r.take((0u-n)&3);
        return data;
    };
    B id;
    for(U i=0;file.left();++i) {
        check(i<4096);
        B data=chunk(file,id);
        if(is(id,"TBHD"))header=data;
        if(is(id,"FOR4") && is(data,"TBMP"))tiles=data.subspan(4);
    }
    U w=be(header,0),h=be(header,4),flags=be(header,12),bytes=be(header,16,2)+1;
    U count=be(header,18,2),compression=be(header,20);
    check((flags&1) && bytes<=2 && compression<=1 && count && !tiles.empty());
    if(!o.init("CIMG",w,h))return;
    o.allocate();
    U channels=(flags&2)?4:3;
    Cursor parts{tiles};
    size_t remaining=size_t(w)*h;
    std::vector<byte> planes;
    for (U i=0;parts.left();++i) {
        check(i<131072);
        auto data=chunk(parts,id);
        if(!is(id,"RGBA"))continue;
        Cursor t{data};
        U x=t.word(),y=t.word(),right=t.word(),top=t.word();
        check(count && x<=right && right<w && y<=top && top<h);
        --count;
        size_t n=size_t(right+1-x)*(top+1-y);
        check(n<=remaining && n*channels*bytes<=64u<<20);
        remaining-=n;
        bool packed=t.left()<n*channels*bytes;
        if(packed) {
            check(compression);
            planes.resize(n*channels*bytes);
            for(size_t k=0;k<planes.size();) {
                U code=t.word(1),len=(code&127)+1;
                check(len<=planes.size()-k);
                if(code&128)std::fill_n(planes.data()+k,len,byte(t.word(1)));
                else std::memcpy(planes.data()+k,t.take(len).data(),len);
                k+=len;
            }
        }
        size_t k=0;
        for(U j=y;j<=top;++j)
            for(U a=x;a<=right;++a,++k) {
                P color{0,0,0,255};
                for(U c=0;c<channels;++c) {
                    U v;
                    if(packed) {
                        v=planes[k+c*n];
                        if(bytes==2)v=v*256+planes[k+(c+channels)*n];
                    } else v=t.word(bytes);
                    color[(c+7-channels)%4]=byte(bytes==2?(v+128)/257:v);
                }
                o.put(size_t(h-j-1)*w+a,color);
            }
    }
    check(!count && !remaining);
}
void iff(B b, Output &o) {
    bool contiguous = is(b.subspan(8), "ACBM");
    bool chunky = is(b.subspan(8), "PBM ");
    Cursor r{slice(b, 8, be(b, 4)), 4};
    B head, pal, body;
    U cam = 0;
    for (U i = 0; r.pos < r.b.size(); ++i) {
        check(i < 4096);
        auto tag = r.take(4);
        U n = r.word(4);
        auto data = r.take(n);
        if (is(tag, "BMHD"))
            head = data;
        else if (is(tag, "CMAP"))
            pal = data;
        else if (is(tag, "CAMG"))
            cam = be(data, 0);
        else if (is(tag, contiguous ? "ABIT" : "BODY"))
            body = data;
        if ((n & 1) && r.left())
            r.take(1);
    }
    check(head.size() >= 20 && !body.empty());
    U w = be(head, 0, 2), h = be(head, 2, 2), planes = head[8], mask = head[9], pack = head[10], key = be(head, 12, 2);
    if (is(b.subspan(8),"RGB8")) {
        check(planes==25 && pack==4);
        if(!o.init("RGB8",w,h))return;
        o.allocate();
        Cursor rle{body};
        size_t pixels=size_t(w)*h;
        for(size_t i=0;i<pixels;) {
            auto c=rle.take(4);
            U run=c[3]&127;
            if(!run)run=rle.word(1);
            if(!run)run=rle.word(2);
            check(run && run<=pixels-i);
            for(U j=0;j<run;++j)o.put(i++,{c[2],c[1],c[0],byte(c[3]&128?0:255)});
        }
        return;
    }
    check(planes && mask <= 2 && pack <= 1 &&
          (chunky ? planes == 8 && !mask : planes <= 8 || planes == 24 || planes == 32 || planes == 48 || planes == 64));
    check(!contiguous || !pack);
    bool ham = (cam & 0x800) != 0, ehb = (cam & 128) != 0;
    check(!ham || planes == 5 || planes == 6 || planes == 8);
    if (!o.init(chunky ? "IFF PBM" : "ILBM", w, h))
        return;
    std::array<P, 256> colors{};
    U count = U(std::min<size_t>(256, pal.size() / 3));
    for (U i = 0; i < 256; i++) {
        byte g = byte(i * 255 / ((1u << std::min(planes, 8u)) - 1));
        colors[i] = i < count ? P{pal[i * 3 + 2], pal[i * 3 + 1], pal[i * 3], 255} : P{g, g, g, 255};
    }
    if (planes == 6 && !ham && (ehb || count == 32))
        for (U i = 0; i < 32; ++i)
            for (U c = 0; c < 3; ++c)
                colors[32 + i][c] = colors[i][c] / 2;
    U pitch = chunky ? (w + 1) & ~1u : ((w + 15) / 16) * 2, lines = chunky ? 1 : planes + (mask == 1);
    check(uint64_t(pitch) * lines * h <= 320u * 1024 * 1024);
    std::vector<byte> row(size_t(lines) * pitch);
    Cursor src{body};
    o.allocate();
    for (U y = 0; y < h; y++) {
        if (contiguous) {
            for (U i=0;i<lines;++i)
                std::memcpy(row.data()+i*pitch,slice(body,(size_t(i)*h+y)*pitch,pitch).data(),pitch);
        } else if (pack)
            for (U i = 0; i < lines; i++)
                unpack(src, std::span(row).subspan(i * pitch, pitch));
        else
            std::memcpy(row.data(), src.take(row.size()).data(), row.size());
        P held = colors[0];
        for (U x = 0; x < w; x++) {
            U v = 0;
            auto bit = [&](U p) { return U((row[p * pitch + x / 8] >> (7 - (x & 7))) & 1); };
            if (planes > 32) {
                P col{0,0,0,255};
                for(U component=0;component<planes/16;++component){
                    unsigned sample=0;
                    for(U i=0;i<16;++i)sample|=bit(component*16+i)<<i;
                    col[component==3?3:2-component]=byte((sample+128)/257);
                }
                if(mask==1&&!bit(planes)) col[3]=0;
                o.put(size_t(y)*w+x,col);
                continue;
            }
            if (chunky)
                v = row[x];
            else
                for (U i = 0; i < planes; ++i)
                    v |= bit(i) << i;
            P col;
            if (planes >= 24)
                col = {byte(v >> 16), byte(v >> 8), byte(v), planes == 32 ? byte(v >> 24) : byte(255)};
            else if (ham) {
                U q = std::max(planes,6u) - 2, t = v >> q;
                if (!t)
                    held = colors[v];
                else {
                    U val = v & ((1u << q) - 1);
                    auto &c = held[t == 1 ? 0 : t == 2 ? 2 : 1];
                    c = q == 4 ? byte(val * 17) : byte((val << 2) | (c & 3));
                }
                col = held;
            } else
                col = colors[v];
            if ((mask == 1 && !bit(planes)) || (mask == 2 && v == key))
                col[3] = 0;
            o.put(size_t(y) * w + x, col);
        }
    }
}
// Photo CD stores Base/16, Base/4 and Base as two luma rows followed
// by the corresponding pair of subsampled PhotoYCC chroma rows.
void pcd(B b, Output &o, U index=0) {
    bool overview=is(b,"PCD_OPA");
    U rotation = overview ? 0 : b[0xe02] & 3;
    U w = 768, h = 512, offset = 96 * 2048;
    if (overview) {
        check(index<be(b,10,2));
        w=192;h=128;offset=5*2048+index*192*128*3/2;
    } else {
        if (o.length(b)<offset+w*h*3/2) {w=384;h=256;offset=23*2048;}
        if (o.length(b)<offset+w*h*3/2) {w=192;h=128;offset=4*2048;}
    }
    if (!o.init("PCD", rotation & 1 ? h : w, rotation & 1 ? w : h))
        return;
    if (w>384 && o.edge && o.edge <= 384) {
        w = 384;
        h = 256;
        offset = 23 * 2048;
    }
    if (w>192 && o.edge && o.edge <= 192) {
        w = 192;
        h = 128;
        offset = 4 * 2048;
    }
    auto src = o.payload(b, offset, size_t(w) * h * 3 / 2);
    U outW = rotation & 1 ? h : w, outH = rotation & 1 ? w : h;
    o.im = {outW, outH, std::vector<byte>(size_t(w) * h * 4)};
    auto clip = [](int x) { return byte(std::clamp((x + 512) >> 10, 0, 255)); };
    for (U y = 0; y < h; y++) {
        auto row = src.data() + (y / 2) * 3 * w;
        auto chroma = row + 2 * w;
        for (U x = 0; x < w; x++) {
            int l = row[(y & 1) * w + x] * 1390, cb = chroma[x / 2] - 156, cr = chroma[w / 2 + x / 2] - 137;
            U i = rotation == 1   ? (w - 1 - x) * h + y
                  : rotation == 2 ? (h - 1 - y) * w + w - 1 - x
                  : rotation == 3 ? x * h + h - 1 - y
                                  : y * w + x;
            o.put(i, {clip(l + 2271 * cb), clip(l - 441 * cb - 949 * cr), clip(l + 1865 * cr), 255});
        }
    }
}
Scene contactSheet(B b) {
    check(b.size()>=5*2048);
    Scene scene{{"PCD",192,128}};
    scene.pages=std::min(be(b,10,2),U((b.size()-5*2048)/(192*128*3/2)));
    check(scene.pages);
    scene.draw=[b](U index,U edge) {
        Output o{{},{},true,edge};
        pcd(b,o,index);
        return std::move(o.im);
    };
    return scene;
}
bool boxed(B b) noexcept {
    if (b.size() < 24 || !is(b.subspan(4), "jP  ") || !is(b.subspan(16), "ftyp"))
        return false;
    auto type = b.subspan(20);
    return is(type, "jpm ") || is(type, "jpx ") || is(type, "jpxb");
}
void page(B b, Output &o) {
    bool jpm = is(b.subspan(20), "jpm ");
    B full, overview;
    if (jpm) {
        Cursor r{b};
        for (U n = 0; r.left() && n < 4096; ++n) {
            U size = r.word(4);
            auto tag = r.take(4);
            check(size >= 8);
            auto data = r.take(size - 8);
            if (!is(tag, "jp2c") || data.size() < 42 || be(data, 40, 2) != 3)
                continue;
            auto [w, h] = j2k_size(data);
            if (full.empty() || size_t(w) * h > size_t(be(full, 8)) * be(full, 12)) {
                overview = full;
                full = data;
            }
        }
        check(!full.empty());
    } else
        full = b;
    auto [w, h] = j2k_size(full);
    if (!o.init(jpm ? "JPM" : "JPX", w, h))
        return;
    if (!overview.empty() && o.edge && std::max(be(overview, 8), be(overview, 12)) >= o.edge &&
        std::abs(int64_t(be(overview, 8)) * h - int64_t(be(overview, 12)) * w) <= int(w + h))
        full = overview;
    o.im = decode_j2k(full, o.edge);
}
#include "bpg.inc"
#include "flashpix.inc"
#include "flif.inc"
#include "jpeg_xs.inc"
#include "pict.inc"
#include "specialist.inc"
#include "brushes.inc"
#include "bilevel.inc"
#include "jbig2.inc"
#include "legacy_scan.inc"
bool read(B b, Output &o) {
    if (be(b,0)==0x5380f634) {softimage(b,o);return true;}
    if (is(b,"\033P") || (b[0]==144 && (b[1]==113 || (b[1]>=48 && b[1]<=59)))) {sixel(b,o);return true;}
    if (wavefront(b)) {rla(b,o);return true;}
    if (b.size() >= 512 && be(b, 0) == 0xd0cf11e0 && be(b, 4) == 0xa1b11ae1) {
        FlashPix(b).decode(o);
        return true;
    }
    if (jbig(b,o))return true;
    if (is(b,"P7 332")) {xv(b,o);return true;}
    if (be(b,0)==0xff575043) {wpg(b,o);return true;}
    if (b.size()>=1024&&be(b,0,3)==0xab0101) {viff(b,o);return true;}
    if (!b[0]&&b[1]&&b[1]<32&&b.size()>=12) {
        try {
            U w,h;
            auto packed=read_g3(b,w,h,o.decode);
            if(o.init("FAX",w,h))rows(o,[&](U x,U y){
                return gray(packed[size_t(y)*((w+7)/8)+x/8]&(128>>(x%8))?0:255);
            });
            return true;
        } catch(const std::runtime_error&) {}
    }
    if (is(b, "FLIF")) {
        flif::read(b, o);
        return true;
    }
    if (be(b, 0, 2) == 0xff10) {
        xs::decode(b, o);
        return true;
    }
    if (be(b, 0) == 0x425047fb) {
        bpg(b, o);
        return true;
    }
    if (b.size()>=12 && is(b,"FOR4") && is(b.subspan(8),"CIMG"))
        maya(b,o);
    else if (b.size()>=24 && is(b,"CAT ") && is(b.subspan(12),"FORM") && is(b.subspan(20),"ILBM"))
        iff(b.subspan(12),o);
    else if (is(b,"PCD_OPA"))
        pcd(b,o);
    else if (boxed(b))
        page(b, o);
    else if (b.size() >= 12 && is(b, "FORM") && (is(b.subspan(8),"RGFX") || is(b.subspan(8),"DEEP")))
        deep(b,o);
    else if (b.size() >= 12 && is(b, "FORM") &&
             (is(b.subspan(8), "ILBM") || is(b.subspan(8), "PBM ") || is(b.subspan(8),"ACBM") || is(b.subspan(8),"RGB8")))
        iff(b, o);
    else if (b.size() >= 4096 && is(b.subspan(2048), "PCD_IPI"))
        pcd(b, o);
    else if (picture(b))
        pict(b, o);
    else if (b.size() >= 526 && picture(b.subspan(512)))
        pict(b.subspan(512), o);
    else
        return mobile(b, o) || mac(b, o) || cut(b,o);
    return true;
}
} // namespace legacy
