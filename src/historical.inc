// First still only. Never follow a profile name or a QuickTime reference.
U decimal(S token) {
    U value=0;
    auto result=std::from_chars(token.data(),token.data()+token.size(),value);
    check(result.ec==std::errc{}&&result.ptr==token.data()+token.size());
    return value;
}
void cals(B b,Output &o) {
    auto header=slice(b,0,2048);
    U width=0,height=0,turn=0,type=0;
    for(U i=0;i<16;++i) {
        S v(reinterpret_cast<const char*>(header.data()+128*i),128);
        auto key=v.substr(0,v.find(':'));
        if(key!="rpelcnt"&&key!="rorient"&&key!="rtype")continue;
        v.remove_prefix(key.size()+1);
        auto number=[&] {
            auto pos=v.find_first_not_of(" \t,");
            check(pos!=S::npos);v.remove_prefix(pos);
            auto digits=v.substr(0,v.find_first_not_of("0123456789"));
            v.remove_prefix(digits.size());
            return decimal(digits);
        };
        if(key=="rtype")type=number();
        else if(key=="rpelcnt"){width=number();height=number();}
        else {
            auto first=number(),next=number();
            check(first<360&&first%90==0&&next==(first+270)%360);
            turn=first/90;
        }
    }
    check(type==1);
    if(!o.init("CALS",turn&1?height:width,turn&1?width:height))return;
    auto bits=decode_tiff_fax(b.subspan(2048),width,height,4,0,1);
    rows(o,[&](U x,U y){
        U a=turn==1?width-1-y:turn==2?width-1-x:turn==3?y:x;
        U d=turn==1?x:turn==2?height-1-y:turn==3?height-1-x:y;
        return gray(bits[size_t(d)*((width+7)/8)+a/8]&(128>>(a&7))?0:255);
    });
}
void qtif(B b,Output &o) {
    B desc,data;
    for(U i=0;!b.empty();++i) {
        check(i<1024&&b.size()>=8);
        size_t n=be(b,0),prefix=8;
        if(n==1){check(!be(b,8));n=be(b,12);prefix=16;}
        else if(!n)n=b.size();
        check(n>=prefix&&n<=b.size());
        auto payload=b.subspan(prefix,n-prefix);
        if(is(b.subspan(4),"idsc")){check(desc.empty());desc=payload;}
        if(is(b.subspan(4),"idat")){check(data.empty());data=payload;}
        b=b.subspan(n);
    }
    check(desc.size()>=86&&be(desc,0)>=86&&be(desc,0)<=desc.size()&&!data.empty());
    auto codec=desc.subspan(4);
    U w=be(desc,32,2),h=be(desc,34,2),depth=be(desc,82,2);
    if(!o.init("QTIF",w,h))return;
    if(is(codec,"raw ")) {
        check(depth==24||depth==32);
        U stride=(w*(depth/8)+1)&~1u;
        if(data.size()==size_t(w)*(depth/8)*h)stride=w*(depth/8);
        check(data.size()>=size_t(h)*stride);
        rows(o,[&](U x,U y){
            auto p=data.data()+size_t(y)*stride+x*(depth/8);
            if(depth==32)return P{p[3],p[2],p[1],p[0]};
            return P{p[2],p[1],p[0],255};
        },depth==24);
        return;
    }
    if(is(codec,"jpeg"))o.im=decode_jpeg(data);
    else if(is(codec,"png "))o.im=decode_png(data);
    else check(false);
    check(o.im.width==w&&o.im.height==h);
}
void miff(B b,Output &o) {
    S header(reinterpret_cast<const char*>(b.data()),std::min<size_t>(b.size(),1<<20));
    auto end=header.find(":\032");
    check(end!=S::npos);
    header=header.substr(0,end);
    std::map<std::string,S> fields;
    std::vector<U> profiles;
    for(U n=0;;n++) {
        auto pos=header.find_first_not_of(" \n\t\r\f");
        if(pos==S::npos)break;
        check(n<4096);
        header.remove_prefix(pos);
        if(header.front()=='{'){
            pos=header.find('}');check(pos!=S::npos);
            header.remove_prefix(pos+1);continue;
        }
        auto eq=header.find_first_of("= \n\t\r");
        check(eq!=S::npos&&header[eq]=='=');
        std::string key(header.substr(0,eq));header.remove_prefix(eq+1);
        for(auto& c:key)if(c>='A'&&c<='Z')c+=32;
        check(!header.empty());
        S value;
        if(header.front()=='{'){
            auto close=header.find('}');check(close!=S::npos);
            value=header.substr(1,close-1);header.remove_prefix(close+1);
        }else{
            value=header.substr(0,header.find_first_of(" \n\t\r\f"));
            header.remove_prefix(value.size());
        }
        if(key=="profile")profiles.push_back(0);
        else if(key.starts_with("profile-")){
            auto size=decimal(value);
            check(size>0);profiles.push_back(size);
        }
        fields[key]=value;
    }
    auto w=decimal(fields["columns"]),h=decimal(fields["rows"]),depth=decimal(fields["depth"]);
    auto space=fields["colorspace"],mode=fields["compression"];
    bool indexed=fields["class"]=="PseudoClass",grey=space=="Gray"||space=="GRAY"||space=="LinearGray";
    bool alpha=fields["matte"]=="True"||fields["matte"]=="true"||
        fields["alpha-trait"]=="Blend"||fields["alpha-trait"]=="Update";
    check((indexed||fields["class"]=="DirectClass")&&(depth==8||depth==16||depth==32));
    bool ycbcr=space=="YCbCr"&&!indexed;
    check(space.empty()||space=="sRGB"||space=="RGB"||grey||ycbcr);
    check(fields["montage"].empty()&&fields["quantum:format"]!="floating-point"&&
          (fields["number-meta-channels"].empty()||fields["number-meta-channels"]=="0"));
    bool run=mode=="RLE"||mode=="RunlengthEncoded";
    check(mode.empty()||mode=="None"||mode=="Undefined"||run||mode=="Zip"||mode=="LZW"||mode=="JPEG");
    if(!o.init("MIFF",w,h))return;
    Cursor reader{b,end+2};
    // Earlier versions place the size in the header, newer ones
    // prefix each payload with its own big-endian length.
    for(auto length:profiles)reader.take(length?length:reader.word(4));
    U bytes=depth/8;
    const bool little=fields["endian"]=="LSB";
    auto sample=[&] {
        auto s=reader.take(bytes);
        return little?le(s,0,bytes):be(s,0,bytes);
    };
    auto channel=[&] {return byte((std::uint64_t(sample())*255+((1ull<<depth)-1)/2)/((1ull<<depth)-1));};
    std::vector<P> palette;
    if(indexed){
        auto colors=decimal(fields["colors"]);
        check(colors&&colors<=65536);palette.resize(colors);
        for(auto& p:palette){auto r=channel(),g=channel(),blue=channel();p={blue,g,r,255};}
    }
    std::vector<byte> plain;
    size_t expected=size_t(w)*h*bytes*((indexed||grey?1:3)+unsigned(alpha));
    // Some MIFF writers retained a JPEG export preference on raw RGB
    // samples. Only accept this variant with a complete exact-size raster.
    if(mode=="JPEG")check(!indexed&&!grey&&!alpha&&reader.left()==expected&&
                           (expected<2||be(b,reader.pos,2)!=0xffd8));
    if(mode=="Zip"||mode=="LZW"){
        // The historical LZW name is used for length-prefixed zlib
        // records. The native inflater verifies the actual stream.
        std::vector<byte> stream;
        check(expected<=256ull<<20);
        while(reader.left()){
            auto size=reader.word(4);
            check(size&&size<=reader.left());
            auto chunk=reader.take(size);
            stream.insert(stream.end(),chunk.begin(),chunk.end());
            if(reader.left()>=3&&is(b.subspan(reader.pos),"id="))break;
        }
        // MIFF writers commonly end the last row with Z_SYNC_FLUSH.
        // A sync flush ends on a byte boundary without the final block.
        if(stream.size()>=6&&be(stream,stream.size()-4)==65535) {
            check((stream[0]&15)==8&&stream[0]<128&&!(stream[1]&32)&&be(stream,0,2)%31==0);
            stream.insert(stream.end(),{3,0});
            plain=deflate::inflate_raw(B(stream).subspan(2),expected);
        } else plain=deflate::inflate_zlib(stream,expected);
        reader={plain};
    }
    P p{};U remaining=0;
    rows(o,[&](U,U){
        if(!remaining){
            if(indexed){auto i=sample();check(i<palette.size());p=palette[i];}
            else if(grey)p=gray(channel());
            else if(ycbcr){
                double y=channel(),cb=channel()-128.,cr=channel()-128.;
                auto clamp=[](double v){return byte(std::clamp(v+.5,0.,255.));};
                p={clamp(y+1.772*cb),clamp(y-.344136*cb-.714136*cr),clamp(y+1.402*cr),255};
            }else{auto red=channel(),green=channel(),blue=channel();p={blue,green,red,255};}
            if(alpha)p[3]=channel();
            remaining=run?reader.word(1)+1:1;
        }
        --remaining;return p;
    },!alpha);
    check(!remaining);
}
bool historical(B b,Output &o) {
    if(is(b,"id=ImageMagick")||is(b,"Id=ImageMagick"))miff(b,o);
    else if(is(b,"srcdocid:"))cals(b,o);
    else if(b.size()>=8&&(is(b.subspan(4),"idsc")||is(b.subspan(4),"idat")))qtif(b,o);
    else return false;
    return true;
}
