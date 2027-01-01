// Nikon NIS-Elements chunked ND2. The trailing directory locates a plane
// without scanning image data. All file offsets remain 64-bit for streams.
namespace nikon {
constexpr S signature = "ND2 FILE SIGNATURE CHUNK NAME01!";
constexpr S tail = "ND2 CHUNK MAP SIGNATURE 0000001!";
constexpr S directory = "ND2 FILEMAP SIGNATURE NAME 0001!";
bool matches(S s) {
    return s.starts_with("\xda\xce\xbe\n") && s.size() >= 48 && s.substr(16,32) == signature;
}
struct Chunk {
    Size pos{}, length{};
    Size payload(TiffInput input, S name,Size* actual=nullptr) const {
        V tmp;
        auto header = fetch(input,pos,16+name.size(),tmp);
        check(bits(header,0,4)==0x0abeceda && text(header).substr(16)==name);
        auto span=bits(header,4,4), n=bits(header,8,8);
        check(span>=name.size() && span<=input.length-pos-16 && n<=input.length-pos-16-span);
        // Legacy directories sometimes record the allocation or a stale
        // size. Read only the payload validated at the named chunk itself.
        if(actual)*actual=n;
        else check(n==length);
        return pos+16+span;
    }
};
struct Layout {
    U width{}, height{}, stride{}, components{}, depth{}, valid{}, count{};
    U compression=~0u, type=1, tileW{}, tileH{};
    void set(S key,U x){
        if(key=="uiWidth")width=x;
        else if(key=="uiHeight")height=x;
        else if(key=="uiWidthBytes")stride=x;
        else if(key=="uiComp")components=x;
        else if(key=="uiBpcInMemory")depth=x;
        else if(key=="uiBpcSignificant")valid=x;
        else if(key=="uiSequenceCount")count=x;
        else if(key=="eCompression")compression=x;
        else if(key=="ePixelType")type=x;
        else if(key=="uiTileWidth")tileW=x;
        else if(key=="uiTileHeight")tileH=x;
    }
    void xml(S s){
        check(s.find("<variant ")!=S::npos);
        for(;;){
            auto p=s.find('<');
            if(p==S::npos)break;
            s.remove_prefix(p+1);
            auto end=s.find('>');
            check(end!=S::npos);
            auto tag=s.substr(0,end);
            s.remove_prefix(end+1);
            auto at=tag.find(" value=\"");
            if(at==S::npos||tag.find("lx_")==S::npos)continue;
            auto v=tag.substr(at+8);
            v=v.substr(0,v.find('"'));
            if(!v.empty() && v.front()>='0' && v.front()<='9')
                set(tag.substr(0,tag.find(' ')),number<U>(v));
        }
    }
    void binary(B b){
        check(b.size()>=2 && b[0]==11);
        size_t p=2+2*b[1];
        auto fields=bits(b,p,4), end=bits(b,p+4,8);
        check(end<=b.size() && fields<=256);
        p+=12;
        for(U i=0;i<fields;++i){
            check(p+2<=end);
            U code=b[p], n=b[p+1];
            p+=2;
            check(n && p+2*n<=end && !bits(b,p+2*n-2,2));
            std::string name;
            for(U j=0;j+1<n;++j){
                check(!b[p+j*2+1]);
                name+=char(b[p+j*2]);
            }
            p+=n*2;
            check(code>=1 && code<=6);
            if(code==2||code==3)set(name,U(bits(b,p,4)));
            p+=code==1?1:code<=3?4:8;
        }
        check(p==end);
    }
};
// A multi-wavelength acquisition may also contain three components.
// Only group them as a colour camera when the plane metadata says so.
bool rgb(S meta,U components,bool lv){
    if(lv){
        constexpr S tag("\x03\x0cu\0i\0C\0o\0m\0p\0C\0o\0u\0n\0t\0\0\0",26);
        auto root=meta.find(tag);
        if(root==S::npos||meta.size()-root<tag.size()+4)return false;
        auto child=meta.find(tag,root+tag.size()+4);
        return child!=S::npos && meta.substr(child+tag.size(),4)==S("\3\0\0\0",4) &&
               uint8_t(meta[root+tag.size()])==components;
    }
    auto plane=meta.find("<uiCompCount ");
    if(plane==S::npos)return false;
    plane=meta.find("<uiCompCount ",plane+1);
    if(plane==S::npos)return false;
    auto field=meta.substr(plane);
    return field.substr(0,field.find('>')).find("value=\"3\"")!=S::npos;
}
Scene open(TiffInput input){
    V scratch;
    auto footer=fetch(input,input.length-40,40,scratch);
    check(text(footer).starts_with(tail));
    auto pos=bits(footer,32,8);
    auto size=bits(fetch(input,pos,16,scratch),8,8);
    check(size && size<=16u<<20);
    auto start=Chunk{pos,size}.payload(input,directory);
    auto map=fetch(input,start,size,scratch);
    Chunk attrs,meta;
    bool lv=false;
    std::vector<Chunk> planes;
    size_t cursor=0;
    constexpr S prefix="ImageDataSeq|";
    for(;;){
        check(cursor<map.size());
        auto remaining=text(map).substr(cursor);
        auto end=remaining.find('!');
        check(end<1024);
        auto key=remaining.substr(0,end+1);
        cursor+=key.size();
        if(key==tail)break;
        Chunk record{bits(map,cursor,8),bits(map,cursor+8,8)};
        cursor+=16;
        if(key=="ImageAttributesLV!"||key=="ImageAttributes!"){
            attrs=record;lv=key=="ImageAttributesLV!";
        }else if(key=="ImageMetadataSeqLV|0!"||key=="ImageMetadataSeq|0!")meta=record;
        else if(key.starts_with(prefix)){
            U index=number<U>(key.substr(prefix.size(),key.size()-prefix.size()-1));
            check(index<65536 && record.length>8);
            if(index>=planes.size())planes.resize(index+1);
            check(!planes[index].length);
            planes[index]=record;
        }
    }
    check(attrs.length && attrs.length<=65536 && !planes.empty());
    auto begin=attrs.payload(input,lv?"ImageAttributesLV!":"ImageAttributes!",&attrs.length);
    check(attrs.length<=65536);
    auto info=fetch(input,begin,attrs.length,scratch);
    Layout a;
    if(lv)a.binary(info);else a.xml(text(info));
    check(a.count && a.count<=65536 && a.components && a.components<=64);
    // Acquisition can stop before the requested count, and the index can
    // contain extra calibration frames. Keep populated slots in numeric order.
    std::vector<U> sequence;
    for(U i=0;i<std::min<size_t>(planes.size(),a.count);++i)
        if(planes[i].length>8)sequence.push_back(i);
    check(!sequence.empty());
    check((a.depth==8||a.depth==16||a.depth==32) && a.valid && a.valid<=a.depth);
    check((a.compression==0||a.compression==2) && (a.type==1||(a.type==2&&a.depth==32)));
    check((!a.tileW||a.tileW==a.width)&&(!a.tileH||a.tileH==a.height));
    Plane p;
    p.w=a.width;p.h=a.height;p.bytes=a.depth/8;
    p.kind=a.type==2?Kind::floating:Kind::uint;
    if(p.kind==Kind::uint && a.valid!=a.depth)p.precision=a.valid;
    if(a.components%3==0 && meta.length){
        auto where=meta.payload(input,lv?"ImageMetadataSeqLV|0!":"ImageMetadataSeq|0!",&meta.length);
        auto data=fetch(input,where,std::min<Size>(meta.length,1u<<20),scratch);
        if(rgb(text(data),a.components,lv)){
            p.channels=3;p.bgr=true;
            if(p.kind==Kind::uint){p.lo=0;p.hi=std::ldexp(1.,int(a.valid))-1;}
        }
    }
    p.validate();
    auto channels=a.components/p.channels;
    check(a.count<=65536/channels && mul(a.width,a.components*p.bytes)<=a.stride);
    check(mul(a.stride,a.height)<=256u<<20);
    Scene scene{{"ND2",p.w,p.h}};
    scene.pages=channels*U(sequence.size());
    scene.draw=[input,p,a,channels,sequence=std::move(sequence),planes=std::move(planes)](U page,U edge){
        U frame=sequence.at(page/channels), group=page%channels;
        auto item=planes[frame];
        auto offset=item.payload(input,"ImageDataSeq|"+std::to_string(frame)+"!",&item.length)+8;
        check(item.length>8);
        const size_t raw=size_t(a.stride)*p.h;
        V bytes,selected;
        if(a.compression==2 && channels==1 && raw==p.bytesPerPlane()){
            check(item.length-8==raw);
            return render(p,fetch(input,offset,raw,bytes),edge);
        }
        // Keep just the selected channel group, dropping padding while
        // inflating or reading interleaved rows in bounded strips.
        selected.resize(p.bytesPerPlane());
        const U unit=p.bytes*p.channels;
        U y=0;
        auto consume=[&](B row){
            check(y<p.h && row.size()==a.stride);
            auto out=selected.data()+size_t(y++)*p.w*unit;
            if(channels==1)std::memcpy(out,row.data(),size_t(unit)*p.w);
            else {
                // Constant-size loads also handle unaligned Nikon rows. Keep
                // the original bytes, including unused bits and float NaNs.
                auto gather=[&](auto size){
                    auto src=row.data()+group*size;
                    for(U x=0;x<p.w;++x)
                        std::memcpy(out+x*size,src+x*channels*size,size);
                };
                switch(unit){
                    case 1:gather(1u);break;
                    case 2:gather(2u);break;
                    case 4:gather(4u);break;
                    case 6:gather(6u);break;
                    default:gather(unit);break;
                }
            }
        };
        if(!a.compression){
            auto stream=fetch(input,offset,item.length-8,bytes);
            deflate::inflate_zlib_rows(stream,a.stride,p.h,consume);
        }else{
            check(item.length-8==raw);
            while(y<p.h){
                U lines=std::min(p.h-y,std::max(1u,(512u<<10)/a.stride));
                auto strip=fetch(input,offset+Size(y)*a.stride,Size(lines)*a.stride,bytes);
                for(U j=0;j<lines;++j)consume(strip.subspan(size_t(j)*a.stride,a.stride));
            }
        }
        check(y==p.h);
        return render(p,selected,edge);
    };
    return scene;
}
// First-generation ND boxes contain repeated JPEG 2000 codestreams.
// Index only full-size SIZ records. Avoid loading XML or other planes.
Scene legacy(TiffInput input,bool posterOnly){
    V tmp;
    check(nd_footer(fetch(input,input.length-40,40,tmp),true));
    std::vector<Chunk> pages;
    U w=0,h=0,visited=0;
    for(Size at=0;at+8<=input.length;){
        check(++visited<=65536);
        auto header=fetch(input,at,8,tmp);
        auto n=bits(header,0,4,true);
        check(n>=8&&n<=input.length-at);
        if(text(header).substr(4)=="jp2c"){
            check(n>=32 && n<=64u<<20);
            auto siz=fetch(input,at+8,24,tmp);
            check(text(siz).starts_with("\xff\x4f\xff\x51"));
            const U x=U(bits(siz,8,4,true)),y=U(bits(siz,12,4,true));
            if(pages.empty()){
                w=x;h=y;
                check(w&&h&&w<=65536&&h<=65536&&Size(w)*h<=32u<<20);
            }
            if(w==x&&h==y)pages.push_back({at+8,n-8});
            if(posterOnly)break;
        }
        at+=n;
    }
    check(!pages.empty());
    Scene s{{"ND2",w,h}};
    s.pages=U(pages.size());
    s.draw=[input,pages=std::move(pages),w,h](U page,U edge){
        V tmp;
        auto c=pages.at(page);
        auto data=fetch(input,c.pos,c.length,tmp);
        check(j2k_size(data)==std::pair{w,h});
        return decode_j2k(data,edge);
    };
    return s;
}
} // namespace nikon
