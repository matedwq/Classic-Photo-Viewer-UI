// XISF 1.0 monolithic image blocks. Never expand XML entities, open URLs
// or follow external file paths. Index only top-level images, not thumbnails.
namespace astro {
struct Frame {
    Plane plane;
    Size length{};
    std::string codec;
    U shuffle{};
    std::vector<std::pair<U,U>> blocks;
    V inlineData;
    std::shared_ptr<Frame> preview;
    Image draw(TiffInput input,U edge) const {
        // The shell stream has a 64 MiB read budget. Use the embedded
        // image only when the selected attachment cannot fit. Never enlarge
        // it and never substitute it for an open or a zoom operation.
        if(edge&&input.read&&length>(64u<<20)&&preview)return preview->draw(input,edge);
        V stored,decoded;
        B data=inlineData;
        if(data.empty()){
            if(length<=256u<<20)data=fetch(input,plane.offset,length,stored);
            else {
                check(plane.astroPlane&&codec.empty());
                if(input.read){
                    stored.resize(length);
                    input.read(input.context,plane.offset,stored);
                    data=stored;
                }else{
                    check(input.length==input.memory.size());
                    data=input.memory.subspan(plane.offset,length);
                }
            }
        }
        if(!codec.empty()){
            decoded.reserve(plane.bytesPerPlane());
            for(auto [packed,plain]:blocks){
                auto src=data.first(packed);
                data=data.subspan(packed);
                if(packed==plain)decoded.insert(decoded.end(),src.begin(),src.end());
                else if(codec=="lz4"||codec=="lz4hc"){
                    auto pos=decoded.size();
                    decoded.resize(pos+plain);
                    check(lz4_block(src,std::span(decoded).subspan(pos)).size()==plain);
                }else{
                    auto part=codec=="zlib"?deflate::inflate_zlib(src,plain):decompress_zstd(src,plain);
                    check(part.size()==plain);
                    decoded.insert(decoded.end(),part.begin(),part.end());
                }
            }
            check(data.empty()&&decoded.size()==plane.bytesPerPlane());
            data=decoded;
            if(shuffle>1){
                const auto count=data.size()/shuffle;
                V pixels(data.size());
                for(U k=0;k<shuffle;++k)
                    for(size_t i=0;i<count;++i)pixels[i*shuffle+k]=data[k*count+i];
                std::copy(data.begin()+count*shuffle,data.end(),pixels.begin()+count*shuffle);
                return render(plane,pixels,edge);
            }
        }
        return render(plane,data,edge);
    }
};
S attr(S s,S name){
    S found;
    while(!(s=trim(s)).empty()){
        auto end=s.find('=');
        check(end!=S::npos);
        auto key=trim(s.substr(0,end));
        s=trim(s.substr(end+1));
        check(!s.empty()&&(s[0]=='"'||s[0]=='\''));
        auto n=s.find(s[0],1);
        check(n!=S::npos);
        if(key==name){
            check(found.empty());
            found=s.substr(1,n-1);
        }
        s.remove_prefix(n+1);
    }
    return found;
}
V inlineBytes(S s,S encoding){
    V out;
    const bool hex=encoding=="hex";
    check(hex||encoding=="base64");
    constexpr S alphabet="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    unsigned bitsLeft=0,acc=0,pad=0;
    for(char c:s){
        if(c==' '||c=='\t'||c=='\r'||c=='\n')continue;
        if(c=='='){check(!hex&&++pad<=2);continue;}
        check(!pad);
        if(hex){
            const bool digit=c>='0'&&c<='9';
            check(digit||((c|32)>='a'&&(c|32)<='f'));
            auto x=digit?int(c-'0'):(c|32)-'a'+10;
            acc=(acc<<4)|unsigned(x);bitsLeft+=4;
        }else{
            auto x=alphabet.find(c);
            check(x!=S::npos);
            acc=(acc<<6)|U(x);bitsLeft+=6;
        }
        if(bitsLeft>=8){
            bitsLeft-=8;
            out.push_back(uint8_t(acc>>bitsLeft));
        }
    }
    check(!out.empty()&&bitsLeft==2*pad&&!(acc&((1u<<bitsLeft)-1)));
    return out;
}
Frame image(S attrs,S body,Size first,Size total){
    Frame f;
    auto& p=f.plane;
    auto geometry=attr(attrs,"geometry");
    p.w=number<U>(next(geometry,":"));
    p.h=number<U>(next(geometry,":"));
    p.channels=number<U>(geometry);
    const auto color=attr(attrs,"colorSpace");
    check(p.channels<3?(color.empty()||color=="Gray"):color=="RGB");
    auto storage=attr(attrs,"pixelStorage"),order=attr(attrs,"byteOrder");
    check(storage.empty()||storage=="Planar"||storage=="Normal");
    p.planar=storage!="Normal";
    check(order.empty()||order=="little"||order=="big");
    p.big=order=="big";
    auto type=attr(attrs,"sampleFormat");
    if(type.starts_with("UInt")){
        const U depth=number<U>(type.substr(4));
        check(depth==8||depth==16||depth==32||depth==64);
        p.bytes=depth/8;
        p.lo=0;p.hi=std::ldexp(1.,int(depth))-1.;
    }else{
        check(type=="Float32"||type=="Float64");
        p.kind=Kind::floating;
        p.bytes=type=="Float32"?4:8;
        p.lo=0;p.hi=1;
        auto bounds=attr(attrs,"bounds");
        if(!bounds.empty()){
            p.lo=number<double>(next(bounds,":"));p.hi=number<double>(bounds);
            check(p.lo<p.hi);
        }
    }
    auto loc=attr(attrs,"location");
    auto mode=next(loc,":");
    auto comp=attr(attrs,"compression");
    if(mode=="attachment"){
        f.plane.offset=number<Size>(next(loc,":"));f.length=number<Size>(loc);
        check(p.offset>=first&&p.offset<=total&&f.length&&f.length<=total-p.offset);
        p.astroPlane=true;
    }else{
        check(mode=="inline");
        f.inlineData=inlineBytes(body,loc);
        f.length=f.inlineData.size();
    }
    p.validate();
    if(!comp.empty())check(p.bytesPerPlane()<=256u<<20);
    if(comp.empty())check(f.length==p.bytesPerPlane());
    else{
        check(f.length<=256u<<20);
        auto codec=next(comp,":");
        Size raw=number<Size>(next(comp,":"));
        check(raw==p.bytesPerPlane());
        if(codec.ends_with("+sh")){
            codec.remove_suffix(3);
            f.shuffle=number<U>(comp);
            check(f.shuffle&&f.shuffle<=16);
        }else check(comp.empty());
        check(codec=="lz4"||codec=="lz4hc"||codec=="zlib"||codec=="zstd");
        f.codec=codec;
        auto parts=attr(attrs,"subblocks");
        Size remaining=f.length;
        if(parts.empty())f.blocks.emplace_back(U(remaining),U(raw));
        else{
            while(!parts.empty()){
                auto a=number<U>(next(parts,":")),b=number<U>(next(parts,":"));
                check(a&&b&&a<=remaining&&b<=raw&&f.blocks.size()<65536);
                f.blocks.emplace_back(a,b);
                remaining-=a;raw-=b;
            }
            check(!remaining&&!raw);
        }
    }
    return f;
}
} // namespace astro
Scene xisf(TiffInput input){
    V tmp;
    auto header=fetch(input,0,16,tmp);
    auto n=bits(header,8,4);
    check(n&&n<=16u<<20&&!bits(header,12,4));
    auto xml=text(fetch(input,16,n,tmp));
    std::vector<astro::Frame> frames;
    std::vector<S> stack;
    bool root=false;
    while(!xml.empty()){
        auto start=xml.find('<');
        if(start==S::npos)break;
        xml.remove_prefix(start);
        if(xml.starts_with("<!--")||xml.starts_with("<?")||xml.starts_with("<![CDATA[")){
            S close=xml[1]=='?'?"?>":xml[2]=='-'?"-->":"]]>";
            auto end=xml.find(close);
            check(end!=S::npos);
            xml.remove_prefix(end+close.size());continue;
        }
        size_t i=1;
        for(;i<xml.size()&&xml[i]!='>';++i){
            if(xml[i]=='"'||xml[i]=='\''){
                i=xml.find(xml[i],i+1);check(i!=S::npos);
            }
        }
        check(i<xml.size());
        auto tag=trim(xml.substr(1,i-1));
        xml.remove_prefix(i+1);
        check(!tag.empty()&&tag[0]!='!');
        if(tag.front()=='/'){
            check(!stack.empty()&&trim(tag.substr(1))==stack.back());
            stack.pop_back();continue;
        }
        bool single=tag.ends_with('/');
        if(single)tag.remove_suffix(1);
        auto name=next(tag," \t\r\n");
        check(!name.empty()&&stack.size()<64);
        if(stack.empty()){
            check(!root&&name=="xisf"&&astro::attr(tag,"version")=="1.0");
            root=true;
        }else if(stack.size()==1&&name=="Image"){
            check(frames.size()<4096);
            frames.push_back(astro::image(tag,single?S{}:xml.substr(0,xml.find('<')),16+n,input.length));
        }
        if(stack.size()==2&&stack.back()=="Image"&&name=="Thumbnail"&&!frames.empty()&&
           frames.back().length>(64u<<20)&&!frames.back().preview){
            auto& parent=frames.back();
            try{
                auto small=astro::image(tag,single?S{}:xml.substr(0,xml.find('<')),16+n,input.length);
                auto& a=parent.plane;
                auto& b=small.plane;
                if(b.w<=a.w&&b.h<=a.h&&b.w<=4096&&b.h<=4096&&a.channels==b.channels&&
                   std::abs(double(b.w)*a.h-double(b.h)*a.w)<=std::max(a.w,a.h)&&
                   small.length<=(16u<<20)&&b.bytesPerPlane()<=(32u<<20))
                    parent.preview=std::make_shared<astro::Frame>(std::move(small));
            }catch(const std::runtime_error&){ /* Optional preview, master remains valid. */ }
        }
        if(!single)stack.push_back(name);
    }
    check(stack.empty()&&!frames.empty());
    Scene result{{"XISF",frames.front().plane.w,frames.front().plane.h}};
    result.pages=U(frames.size());
    result.preview=input.read&&bool(frames.front().preview);
    result.draw=[input,frames=std::move(frames)](U page,U edge){
        check(page<frames.size());
        return frames[page].draw(input,edge);
    };
    return result;
}
