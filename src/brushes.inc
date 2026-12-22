// Immutable index of sampled tips. Decoding an individual page or thumbnail
// never expands the remaining members. GIMP masks store ink, not luminance.
bool brushSignature(B b) {
    if(b.size()<24)return false;
    if(is(b.subspan(20),"GIMP")||is(b.subspan(20),"GPAT"))return true;
    if((be(b,0,2)==6||be(b,0,2)==7||be(b,0,2)==10)&&is(b.subspan(4),"8BIMsamp"))return true;
    if((be(b,0,2)==1||be(b,0,2)==2)&&be(b,2,2)&&be(b,4,2)==2&&
       be(b,6)>=33&&be(b,6)<=b.size()-10)return true;
    S header(reinterpret_cast<const char*>(b.data()),std::min<size_t>(b.size(),2048));
    auto nl=header.find('\n');
    if(nl==S::npos||header.find("ncells:",nl)==S::npos)return false;
    auto end=header.find('\n',nl+1);
    return end!=S::npos&&b.size()-end>=25&&is(b.subspan(end+21),"GIMP");
}
struct Tip {
    U w,h,c;
    B data;
    bool mask=false,packed=false;
    Image image(U edge)const{
        Output o{{},{},true,edge};
        o.init("Tip",w,h);
        size_t stride=size_t(w)*c;
        std::vector<byte> line(packed?stride:0);
        size_t at=packed?size_t(h)*2:0;
        B src;
        rows(o,[&](U x,U y){
            if(!x){
                if(!packed)src=slice(data,stride*y,stride);
                else{
                    U n=be(data,size_t(y)*2,2);
                    Cursor r{slice(data,at,n)};at+=n;
                    unpack(r,line);
                    src=line;
                }
            }
            auto v=src[x*c];
            if(mask)return gray(byte(255-v));
            if(c<3)return P{v,v,v,c==2?src[2*x+1]:byte(255)};
            return P{src[x*c+2],src[x*c+1],v,c==4?src[x*c+3]:byte(255)};
        },mask||c==1||c==3);
        return std::move(o.im);
    }
};
Scene brushes(B b){
    std::vector<Tip> tips;
    auto add=[&](Tip t){
        check(tips.size()<8192&&t.w&&t.h&&t.w<=65536&&t.h<=65536&&size_t(t.w)*t.h<=64u<<20);
        check(t.c>=1&&t.c<=4&&t.data.size()>=(t.packed?size_t(t.h)*2:size_t(t.w)*t.h*t.c));
        tips.push_back(t);
    };
    S name="ABR";
    auto sample=[&](B entry){
        auto top=be(entry,0),left=be(entry,4);
        auto h=be(entry,8)-top,w=be(entry,12)-left;
        U bits=be(entry,16,2);
        check((bits==8||bits==16)&&entry.size()>18&&entry[18]<=1);
        add({w,h,bits/8,entry.subspan(19),true,entry[18]!=0});
    };
    if(is(b.subspan(4),"8BIMsamp")){
        U sub=be(b,2,2);
        check(sub==1||sub==2);
        Cursor chunk{slice(b,16,be(b,12))};
        while(chunk.left()){
            U len=chunk.word(4);
            Cursor record{chunk.take(len)};
            chunk.take((4-len%4)%4);
            record.take(record.word(1));
            record.take(sub==1?10:264);
            sample(record.b.subspan(record.pos));
        }
    }else if(be(b,0,2)==1||be(b,0,2)==2){
        U version=be(b,0,2),count=be(b,2,2);
        Cursor all{b,4};
        for(U i=0;i<count;i++){
            auto type=all.word();
            Cursor r{all.take(all.word(4))};
            if(type!=2)continue;
            r.take(6);
            if(version==2)r.take(size_t(r.word(4))*2);
            r.take(9);
            sample(r.b.subspan(r.pos));
        }
    }else{
        bool pat=is(b.subspan(20),"GPAT");
        name=pat?"PAT":"GBR";
        U count=1;
        if(!pat&&!is(b.subspan(20),"GIMP")){
            name="GIH";
            Reader r{b};
            auto skip=[&](){while(r.take()!=10)check(r.pos<2048);};
            skip();count=r.number();skip();
            b=b.subspan(r.pos);
        }
        check(count<=8192);
        for(U i=0;i<count;i++){
            U header=be(b,0),version=be(b,4),w=be(b,8),h=be(b,12),c=be(b,16);
            check(header>=(pat?24:28)&&header<=b.size()&&version==(pat?1u:2u));
            check(is(b.subspan(20),pat?"GPAT":"GIMP")&&w<=65536&&h<=65536&&c&&c<=4);
            auto src=slice(b,header,size_t(w)*h*c);
            add({w,h,c,src,!pat&&c==1});
            b=b.subspan(header+src.size());
        }
    }
    check(!tips.empty());
    Scene s{{name,tips.front().w,tips.front().h}};
    s.pages=U(tips.size());
    s.draw=[tips=std::move(tips)](U index,U edge){return tips.at(index).image(edge);};
    return s;
}
