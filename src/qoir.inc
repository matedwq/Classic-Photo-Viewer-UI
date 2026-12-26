// QOIR File Format, doc/qoir_file_format.md. The VM and its colour history
// restart for every 64 x 64 tile. No dictionary or whole-frame LZ buffer.
namespace qoir {
B expand(B src, std::span<byte> out) {
    size_t p=0, n=0;
    auto length=[&](U nibble) {
        size_t k=nibble;
        if (k==15) {
            U more;
            do {
                check(p<src.size());
                more=src[p++];
                k+=more;
            } while (more==255);
        }
        return k;
    };
    while (p<src.size()) {
        auto token=src[p++];
        size_t count=length(token>>4);
        check(count<=out.size()-n && count<=src.size()-p);
        std::memcpy(out.data()+n,src.data()+p,count);
        p+=count;
        n+=count;
        if (p==src.size()) break;
        auto distance=le(src,p,2);
        p+=2;
        count=length(token&15)+4;
        check(distance && distance<=n && count<=out.size()-n);
        for (size_t i=0;i<count;++i,++n) out[n]=out[n-distance];
    }
    return out.first(n);
}
void unpack(B src, std::span<P> pixels) {
    P prev{0,0,0,255};
    std::array<P,64> cache;
    cache.fill(prev);
    U cursor=0;
    Reader r{src};
    while (r.pos<src.size()) {
        U op=r.take(), count=1;
        bool delta=true;
        auto add=[&](U packed,U bits,U channels) {
            U bias=bits==8?0u:1u<<(bits-1), mask=(1u<<bits)-1;
            for (U i=0;i<channels;++i,packed>>=bits)
                prev[i]=byte(prev[i]+(packed&mask)-bias);
        };
        if (!(op&3)) {
            delta=false;
            prev=cache[op>>2];
        } else if ((op&3)==1) add(op>>2,2,3);
        else if ((op&3)==2) {
            int g=int(op>>2)-32,v=r.take();
            prev[0]=byte(prev[0]+g+(v&15)-8);
            prev[1]=byte(prev[1]+g);
            prev[2]=byte(prev[2]+g+(v>>4)-8);
        } else if ((op&7)==3) {
            U rest=le(src,r.pos,2);
            r.pos+=2;
            add((op>>3)|(rest<<5),7,3);
        } else if (op<=0xd7) {
            delta=false;
            count=1+(op==0xd7?r.take():op>>3);
        } else if (op==0xdf) add(r.take(),2,4);
        else if (op==0xe7) {
            add(le(src,r.pos,2),4,4);
            r.pos+=2;
        } else if (op==0xff) prev[3]=byte(prev[3]+r.take());
        else {
            const U channels=op==0xef?4:3;
            add(le(src,r.pos,channels),8,channels);
            r.pos+=channels;
        }
        if (delta) cache[cursor++&63]=prev;
        check(count<=pixels.size());
        std::fill_n(pixels.begin(),count,prev);
        pixels=pixels.subspan(count);
    }
    check(pixels.empty());
}
void decode(B b,Output &o) {
    B tiles;
    U w=0,h=0,format=0,loss=0;
    bool end=false;
    for (U index=0;!b.empty();++index) {
        check(index<65536 && b.size()>=12 && !le(b,8));
        B payload=slice(b,12,le(b,4));
        if (!index) {
            check(is(b,"QOIR") && payload.size()>=8);
            w=le(payload,0,3);
            h=le(payload,4,3);
            format=payload[3]&15;
            loss=payload[7]&7;
            check(format>=1 && format<=3);
        } else if (is(b,"QPIX")) {
            check(tiles.empty() && !payload.empty());
            tiles=payload;
        } else if (is(b,"QEND")) {
            check(payload.empty() && b.size()==12);
            end=true;
        } else check(!is(b,"QOIR"));
        b=b.subspan(12+payload.size());
    }
    check(end && !tiles.empty());
    if (!o.init("QOIR",w,h)) return;
    OpaqueRows rows(o);
    rows.start(format==1);
    std::vector<byte> strip, scratch;
    if (!rows.row.empty()) strip.resize(size_t(w)*std::min(64u,h)*4);
    std::array<P,4096> decoded;
    std::array<byte,256> levels{};
    if (loss) {
        const U bits=8-loss;
        for (U i=0;i<256;++i) {
            U v=i&((1u<<bits)-1);
            U j=bits;
            while (j<8) {v=(v<<j)|v;j*=2;}
            levels[i]=byte(v>>(j-8));
        }
    }
    for (U y=0;y<h;y+=64) {
        const U th=std::min(64u,h-y);
        auto base=strip.empty()?rows.line(y):strip.data();
        for (U x=0;x<w;x+=64) {
            U tw=std::min(64u,w-x);
            U len=le(tiles,0,3),kind=le(tiles,3,1);
            check(kind<=3 && len<=16384);
            auto src=slice(tiles,4,len);
            tiles=tiles.subspan(4+len);
            if (kind&2) {
                if (scratch.empty()) scratch.resize(65536);
                src=expand(src,scratch);
            }
            if (kind&1) unpack(src,std::span(decoded).first(tw*th));
            else {
                check(src.size()==4*tw*th);
                std::memcpy(decoded.data(),src.data(),src.size());
            }
            for (U i=0;i<tw*th;++i) {
                auto& p=decoded[i];
                if (loss) for (auto& c:p) c=levels[c];
                if (format==1) p[3]=255;
                if (format==3 && p[3]!=255)
                    for (U c=0;c<3;++c) p[c]=p[3]?byte(std::min(255,(p[c]*255+p[3]/2)/p[3])):0;
            }
            for (U r=0;r<th;++r) std::memcpy(base+4*(r*w+x),decoded.data()+r*tw,tw*4);
        }
        if (!strip.empty()) for (U j=0;j<th;++j) {
            std::memcpy(rows.line(y+j),strip.data()+4*j*w,4*w);
            rows.finish(y+j);
        }
    }
    check(tiles.empty());
}
} // namespace qoir
