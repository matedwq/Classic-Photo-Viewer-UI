// Legacy raster readers. No adjacent palette or other external file is opened.
template<class Pixel> void rows(Output &o, Pixel pixel, bool opaque=true) {
    OpaqueRows out(o);
    out.start(opaque);
    for (U y=0;y<o.info.height;++y) {
        auto dst=out.line(y);
        for (U x=0;x<o.info.width;++x) {
            auto p=pixel(x,y);
            std::memcpy(dst+4*x,p.data(),4);
        }
        out.finish(y);
    }
}
P gray(byte v) {return {v,v,v,255};}
void xv(B b,Output &o) {
    Reader r{b,6};
    auto w=r.number(),h=r.number();
    check(r.number()==255);
    r.separator();
    if(!o.init("XV 332",w,h))return;
    auto data=slice(b,r.pos,size_t(w)*h);
    rows(o,[&](U x,U y){
        auto v=data[size_t(y)*w+x];
        return P{scale(v&3,3),scale((v>>2)&7,7),scale(v>>5,7),255};
    });
}
void viff(B b,Output &o) {
    check(b.size()>=1024&&b[1]==1&&b[2]==1);
    bool little=b[4]==4||b[4]==8;
    auto field=[&](U k){return little?le(b,520+k*4):be(b,520+k*4);};
    U w=field(0),h=field(1),c=field(10),type=field(11),map=field(13),n=field(16);
    check(field(7)==1&&!field(12)&&field(9)==1&&c>=1&&c<=4);
    check(type<=2||type==4);
    check(!map||(map==1&&field(14)==1&&field(15)==3&&n&&n<=256&&type==1&&c==1));
    if(!o.init("VIFF",w,h))return;
    auto palette=slice(b,1024,map?3*n:0);
    size_t count=size_t(w)*h;
    auto data=slice(b,1024+palette.size(),type?count*c*type:size_t((w+7)/8)*h);
    if(!type){
        check(c==1);
        rows(o,[&](U x,U y){return gray(data[size_t(y)*((w+7)/8)+x/8]&(1u<<(x&7))?0:255);});
        return;
    }
    auto value=[&](size_t i)->int {
        if(type==1)return data[i];
        U v=little?le(data,i*type,type):be(data,i*type,type);
        return type==2?int(int16_t(v)):int(int32_t(v));
    };
    int lo=0,hi=255;
    if(type!=1){
        lo=hi=value(0);
        for(size_t i=1;i<count*c;i++){
            auto v=value(i);lo=std::min(lo,v);hi=std::max(hi,v);
        }
    }
    rows(o,[&](U x,U y){
        auto i=size_t(y)*w+x;
        auto get=[&](U k){return hi==lo?byte(0):byte((int64_t(value(i+count*k))-lo)*255/(int64_t(hi)-lo));};
        byte v=get(0);
        if(map){
            check(v<n);
            return P{palette[2*n+v],palette[n+v],palette[v],255};
        }
        if(c<3)return P{v,v,v,c==2?get(1):byte(255)};
        return P{get(2),get(1),v,c==4?get(3):byte(255)};
    },c%2!=0);
}
// Dr. Halo CUT has no magic. Validate every row and its terminating
// packet before claiming the signature. A standalone index is grayscale.
bool cut(B b,Output &o) {
    if(b.size()<9||b[4]||b[5])return false;
    U w=le(b,0,2),h=le(b,2,2);
    if(!w||!h||w>65535||size_t(w)*h>64u<<20||b.size()<6+size_t(h)*5)return false;
    auto pass=[&](OpaqueRows* out){
        size_t pos=6;
        for(U y=0;y<h;y++){
            if(b.size()-pos<2)return false;
            U n=le(b,pos,2);pos+=2;
            if(!n||n>b.size()-pos||b[pos+n-1])return false;
            size_t end=pos+n-1;
            U x=0;
            byte* dst=out?out->line(y):nullptr;
            while(pos<end){
                U code=b[pos++],run=code&127,bytes=code&128?1:run;
                if(!run||run>w-x||bytes>end-pos)return false;
                if(dst)for(U k=0;k<run;k++){
                    auto p=gray(b[pos+(bytes==1?0:k)]);
                    std::memcpy(dst+4*(x+k),p.data(),4);
                }
                pos+=bytes;x+=run;
            }
            if(x!=w)return false;
            ++pos;
            if(out)out->finish(y);
        }
        return pos==b.size();
    };
    if(!pass(nullptr))return false;
    if(o.init("CUT",w,h)){
        OpaqueRows out(o);out.start(true);check(pass(&out));
    }
    return true;
}
void wpg(B b,Output &o) {
    check(b.size()>=16&&b[9]==22&&(b[10]==1||b[10]==2)&&!le(b,12,2));
    bool v2=b[10]==2;
    Cursor r{b,le(b,4)};
    check(r.pos>=16&&r.pos<b.size());
    std::array<P,256> colors{};
    for(U k=0;k<256;++k)colors[k]=gray(byte(k));
    colors[1]=gray(255);
    auto number=[&](){
        U n=r.word(1);
        if(n!=255)return n;
        n=le(r.take(2),0,2);
        return n<32768?n:((n&32767)<<16)|le(r.take(2),0,2);
    };
    B data;
    U w=0,h=0,bits=0;
    // WPG 1 graphics are expressed in bottom-up page units. Build only
    // numeric geometry and palette colors, never embed document markup.
    U pageW=0,pageH=0,pen=1;
    std::string shapes,stroke="#000000",fill="none";
    auto rgb=[&](U i){
        auto v=colors[i];
        std::string s="#000000";
        for (U j=0;j<6;j++)
            s[j+1]="0123456789abcdef"[(v[2-j/2]>>(j%2?0:4))&15];
        return s;
    };
    bool compressed=true;
    for(U count=0;r.left()&&count<65536;count++){
        if(v2)r.take(1);
        auto tag=r.word(1);
        if(v2)number();
        B rec=r.take(number());
        if (!v2 && tag==15 && rec.size()>=6) {
            pageW=le(rec,2,2);pageH=le(rec,4,2);
        } else if (!v2 && tag==1 && rec.size()>=2) {
            fill=rec[0]?rgb(rec[1]):"none";
        } else if (!v2 && tag==2 && rec.size()>=4) {
            stroke=rec[0]?rgb(rec[1]):"none";
            pen=std::max(1u,le(rec,2,2));
        } else if (!v2 && pageW && pageH && tag>=5 && tag<=9) {
            check(shapes.size()<=4u<<20);
            auto pt=[&](U i){return int(int16_t(le(rec,2*i,2)));};
            auto n=[](int v){return std::to_string(v);};
            if (tag==7)
                shapes+="<rect x='"+n(pt(0))+"' y='"+n(int(pageH)-pt(1)-pt(3))+"' width='"+n(pt(2))+"' height='"+n(pt(3))+"'";
            else if (tag==9)
                shapes+="<ellipse cx='"+n(pt(0))+"' cy='"+n(int(pageH)-pt(1))+"' rx='"+n(pt(2))+"' ry='"+n(pt(3))+"'";
            else {
                U countPoints=tag==5?2:le(rec,0,2);
                shapes+=tag==8?"<polygon points='":"<polyline points='";
                for (U i=0;i<countPoints;i++) {
                    U j=2*i+U(tag!=5);
                    shapes+=n(pt(j))+","+n(int(pageH)-pt(j+1))+" ";
                }
                shapes+="'";
            }
            shapes+=" fill='"+(tag<=6?"none":fill)+"' stroke='"+stroke+"' stroke-width='"+n(int(pen))+"'/>";
        } else if(tag==(v2?12u:14u)){
            U first=le(rec,0,2),end=le(rec,2,2),step=v2?4:3;
            check(first<end&&end<=256&&size_t(end-first)*step<=rec.size()-4);
            for(U k=first;k<end;k++){
                auto i=4+(k-first)*step;
                colors[k]={rec[i+2],rec[i+1],rec[i],255};
            }
        }else if(v2?tag==14:(tag==11||tag==20)){
            if(tag==20)rec=slice(rec,10,rec.size()-10);
            U depth=le(rec,4,v2?1:2);
            if(v2){
                constexpr U depths[]={0,1,2,4,8,0,0,0,24};
                if(depth>=std::size(depths)||!depths[depth]||rec.size()<6||rec[5]>1)continue;
                depth=depths[depth];
            }
            if(depth!=1&&depth!=2&&depth!=4&&depth!=8&&depth!=24)continue;
            if(!data.empty()&&depth<=bits)continue;
            bits=depth;w=le(rec,0,2);h=le(rec,2,2);
            compressed=!v2||rec[5];
            data=slice(rec,v2?6:10,rec.size()-(v2?6:10));
            if(!v2||depth==24)break;
        }
    }
    if (data.empty() && !shapes.empty()) {
        U side=std::max(pageW,pageH),limit=std::min(4096u,side);
        w=std::max(1u,pageW*limit/side); h=std::max(1u,pageH*limit/side);
        if (!o.init("WPG",w,h)) return;
        auto svg="<svg width='"+std::to_string(w)+"' height='"+std::to_string(h)+"' viewBox='0 0 "+
            std::to_string(pageW)+" "+std::to_string(pageH)+"'>"+shapes+"</svg>";
        read_svg(B(reinterpret_cast<const byte*>(svg.data()),svg.size()),&o.im,o.edge);
        return;
    }
    check(!data.empty());
    if(!o.init("WPG",w,h))return;
    size_t stride=(size_t(w)*bits+7)/8,total=stride*h;
    std::vector<byte> buffer;
    if(compressed){
        Cursor src{data};buffer.reserve(total);
        U unit=1;
        while(buffer.size()<total){
            U code=src.word(1),n=code&127;
            size_t left=total-buffer.size();
            if(v2&&code==0x7d){unit=src.word(1);check(unit&&unit<=8);continue;}
            if((!v2&&!code)||(v2&&code==0xfe)){
                U repeat=src.word(1)+U(v2);
                check(repeat&&buffer.size()>=stride&&buffer.size()%stride==0&&repeat<=left/stride);
                while(repeat--){
                    auto i=buffer.size();buffer.resize(i+stride);
                    std::memcpy(buffer.data()+i,buffer.data()+i-stride,stride);
                }
            }else if((!v2&&code==128)||(v2&&(code==0x7f||code==0xff))){
                n=(src.word(1)+U(v2))*unit;check(n&&n<=left);
                buffer.insert(buffer.end(),n,code==0x7f?0:255);
            }else{
                check(!v2||(code!=0x7e&&code!=0xfd));
                n+=U(v2);check(n&&n*unit<=left);
                auto part=src.take(code&128?unit:n*unit);
                U repeat=code&128?n:1;
                while(repeat--)buffer.insert(buffer.end(),part.begin(),part.end());
            }
        }
        data=buffer;
    }
    check(data.size()>=total);
    rows(o,[&](U x,U y){
        auto line=data.subspan(stride*y,stride);
        if(bits==24)return P{line[3*x+2],line[3*x+1],line[3*x],255};
        return colors[(line[x*bits/8]>>(8-bits-x*bits%8))&((1u<<bits)-1)];
    });
}
