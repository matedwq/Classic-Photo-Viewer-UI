// Softimage packets are interleaved by scanline, then by channel group.
void softimage(B b, Output &o) {
    check(is(slice(b,88,4),"PICT"));
    U w=be(b,92,2), h=be(b,94,2);
    Cursor r{b,104};
    struct Packet { U depth, mode, mask; };
    Packet groups[4]{};
    U used=0, count=0;
    for (;;) {
        auto a=r.take(4);
        check(count<4 && a[0]<=1 && (a[1]==8 || a[1]==16) && a[2]<=2 &&
              a[3] && !(a[3] & (used|15u)));
        groups[count++]={a[1],a[2],a[3]};
        used|=a[3];
        if (!a[0]) break;
    }
    check((used&224)==224);
    if (!o.init("PIC",w,h)) return;
    OpaqueRows target(o);
    target.start(!(used&16));
    for (U y=0;y<h;y++) {
        auto row=target.line(y);
        std::memset(row,255,size_t(w)*4);
        for (U j=0;j<count;j++) {
            auto [depth,mode,mask]=groups[j];
            for (U x=0;x<w;) {
                U n=w-x;
                bool repeat=false;
                if (mode==1) {
                    n=r.word(1);
                    repeat=true;
                } else if (mode==2) {
                    U v=r.word(1);
                    repeat=v>=128;
                    n=v==128?r.word():repeat?v-127:v+1;
                }
                check(n && n<=w-x);
                P values{};
                for (U k=0;k<n;k++,x++) {
                    for (U c=0;c<4;c++) if (mask&(128u>>c)) {
                        if (!k || !repeat)
                            values[c]=depth==8?byte(r.word(1)):byte((r.word()+128)/257);
                        row[4*x+(c==3?3:2-c)]=values[c];
                    }
                }
            }
        }
        target.finish(y);
    }
}

// Wavefront active window. The offset table runs from bottom to top.
// RPF uses the same color/matte records before its auxiliary channels.
bool wavefront(B b) {
    if (b.size()<744 || b[26]!=255 || b[27]<252 || b[27]>254) return false;
    auto n=be(b,20,2);
    return (n==1 || n==3) && be(b,22,2)<=1 && be(b,18,2)<=4;
}
void rla(B b, Output &o) {
    auto word=[&](U i){return be(b,i,2);};
    auto dim=[&](U off){
        int n=int16_t(word(off+2))-int16_t(word(off))+1;
        check(n>0);
        return U(n);
    };
    U w=dim(8),h=dim(12),nc=word(20),matte=word(22);
    check(!word(612) && b.size()>=740+4*h);
    if (!o.init(is(b.subspan(400),"RPF")?"RPF":"RLA",w,h)) return;
    OpaqueRows target(o);
    target.start(!matte);
    std::vector<U> samples(w);
    for (U y=0;y<h;y++) {
        Cursor r{b,be(b,740+4*(h-1-y))};
        check(r.pos>=740+4*h);
        auto row=target.line(y);
        if (!matte) std::memset(row,255,size_t(w)*4);
        for (U c=0;c<nc+matte;c++) {
            U depth=word(c==nc?662:658), type=word(c==nc?660:18);
            if (!depth) depth=8;
            check(depth<=32 && (type<=2 || (type==4 && depth==32)));
            auto payload=r.take(r.word());
            auto store=[&](U x,byte v){
                auto p=row+4*x;
                if (c==nc) p[3]=v;
                else if (nc==1) p[0]=p[1]=p[2]=v;
                else p[2-c]=v;
            };
            if (type==4) {
                check(payload.size()==4*w);
                for (U x=0;x<w;x++) {
                    float v=std::bit_cast<float>(be(payload,x*4));
                    store(x,v>0?byte(std::min(v,1.f)*255+.5f):byte(0));
                }
                continue;
            }
            Cursor runs{payload};
            U planes=(depth+7)/8;
            for (U plane=0;plane<planes;plane++) {
                for (U x=0;x<w;) {
                    U code=runs.word(1), n=code<128?code+1:256-code;
                    check(n<=w-x);
                    auto part=runs.take(code<128?1:n);
                    for (U i=0;i<n;i++,x++)
                        samples[x]=(plane?samples[x]<<8:0u)|part[code<128?0:i];
                }
            }
            check(!runs.left());
            auto max=(std::uint64_t(1)<<depth)-1;
            for (U x=0;x<w;x++)
                store(x,depth==8?byte(samples[x]):byte((255*(samples[x]&max)+max/2)/max));
        }
        target.finish(y);
    }
}

// DEC HLS uses blue as zero degrees. Sixel bands may be repainted,
// including after a register is redefined. Never execute terminal escapes.
P sixColor(U model,U a,U b,U c) {
    check(b<=100 && c<=100);
    auto percent=[](U v){return byte((255*v+50)/100);};
    if (model==2) {
        check(a<=100);
        return {percent(c),percent(b),percent(a),255};
    }
    check(model==1 && a<=360);
    double l=b*.01, k=std::min(l,1-l)*c*.01;
    auto channel=[&](int offset) {
        double t=std::fmod((a+240)/30.+offset,12.);
        return byte(std::clamp(l-k*std::clamp(std::min(t-3,9-t),-1.,1.),0.,1.)*255+.5);
    };
    return {channel(4),channel(8),channel(0),255};
}
void sixel(B b, Output &o) {
    check(b.size()<=64u<<20);
    Cursor r{b,b[0]==144?1u:2u};
    auto digit=[&](){return r.left() && b[r.pos]>='0' && b[r.pos]<='9';};
    auto number=[&](){
        U n=0;
        while (digit()) {
            n=n*10+b[r.pos++]-48;
            check(n<=65536);
        }
        return n;
    };
    auto params=[&](U *v,U count){
        for (U i=0;;i++) {
            check(i<count);
            v[i]=number();
            if (!r.left() || b[r.pos]!=';') return;
            r.pos++;
            if (i+1==count && !digit()) return;
        }
    };
    U header[3]{};
    params(header,3);
    check(r.word(1)=='q');
    const auto start=r.pos;
    U w=0,h=0;
    for (U pass=0;pass<2;pass++) {
        r.pos=start;
        std::array<P,1024> colors{};
        constexpr U defaults[]={0,0x3333cc,0xcc2121,0x33cc33,0xcc33cc,0x33cccc,0xcccc33,0x878787,
                                0x424242,0x545499,0x994242,0x549954,0x995499,0x549999,0x999954,0xcccccc};
        if(pass)for (U i=0;i<colors.size();i++) {
            U z=defaults[i%16];
            colors[i]={byte(z),byte(z>>8),byte(z>>16),255};
        }
        U x=0,y=0,id=7,work=0;
        bool data=false;
        while (r.left()) {
            U ch=b[r.pos++];
            if (ch==156 || (ch==27 && r.word(1)=='\\')) break;
            if (ch<=32) continue;
            if (ch=='"') {
                U a[4]{};
                params(a,4);
                w=std::max(w,a[2]); h=std::max(h,a[3]);
            } else if (ch=='#') {
                U a[5]{};
                params(a,5);
                id=a[0];
                check(id<colors.size());
                if (a[1] && pass) colors[id]=sixColor(a[1],a[2],a[3],a[4]);
            } else if (ch=='$') x=0;
            else if (ch=='-') {x=0;y+=6;check(y<=65542);}
            else {
                U n=1;
                if (ch=='!') {
                    n=std::max(1u,number());
                    ch=r.word(1);
                }
                check(ch>=63 && ch<=126 && n<=65536-x && (work+=n)<=128u<<20);
                U bits=ch-63;
                if (!pass) {
                    // Combine an uninterrupted run of data columns. The
                    // union has exactly the same highest painted scanline.
                    auto startColumn=r.pos;
                    while(r.pos<b.size()&&unsigned(b[r.pos]-63)<64){
                        bits|=b[r.pos++]-63;
                    }
                    const auto extra=U(r.pos-startColumn);
                    check(extra<=65536-x-n && (work+=extra)<=128u<<20);
                    n+=extra;
                    w=std::max(w,x+n);
                    if (bits) h=std::max(h,y+U(std::bit_width(bits)));
                } else if(bits){
                    check(y+U(std::bit_width(bits))<=h && x+n<=w);
                    const auto color=colors[id];
                    auto band=size_t(y)*w+x;
                    do {
                        auto pos=band+size_t(std::countr_zero(bits))*w;
                        o.put(pos,color);
                        for(U i=1;i<n;++i)o.put(pos+i,color);
                        bits&=bits-1;
                    } while(bits);
                }
                data=true;x+=n;
            }
        }
        check(data);
        if (!pass) {
            if (!o.init("SIXEL",w,h)) return;
            o.allocate();
            if (header[1]!=1)
                for (size_t i=3;i<o.im.pixels.size();i+=4) o.im.pixels[i]=255;
        }
    }
}
