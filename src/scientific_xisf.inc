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
    bool flat16() const {
        return codec.empty()&&inlineData.empty()&&plane.channels==1&&plane.count==1&&
               plane.bytes==2&&plane.kind==Kind::uint;
    }
    // Read at most 32 rows at a time. Integer codes are mapped to display
    // bytes before area weighting, exactly as in render's UInt16 LUT.
    Image reduce16(TiffInput input,U edge) const {
        U w=plane.w,h=plane.h,longest=std::max(w,h);
        auto scale=[&](U n){return std::max(1u,(n*edge+longest/2)/longest);};
        U tw=scale(w),th=scale(h);
        Image im{tw,th,V(size_t(tw)*th*4,255)};
        std::vector<Size> sums(tw);
        Size area=Size(w)*h;
        V rows;
        for(U y=0;y<h;y+=32){
            U count=std::min(32u,h-y);
            auto data=fetch(input,plane.offset+2*Size(y)*w,2*Size(count)*w,rows);
            for(U j=0;j<count;++j){
                auto line=data.data()+size_t(2)*w*j;
                const U bottom=(y+j+1)*th;
                for(U top=(y+j)*th;top<bottom;){
                    U r=top/h,end=std::min(bottom,(r+1)*h);
                    for(U i=0;i<tw;++i){
                        U left=i*w,right=left+w,a=left/tw,b=(right-1)/tw;
                        auto sample=[&](U x){
                            auto p=line+2*x;
                            U n=plane.big?p[0]*256u+p[1]:p[1]*256u+p[0];
                            return (n+128)/257;
                        };
                        U v=0;
                        for(U k=a+1;k<b;++k)v+=sample(k);
                        v=v*tw+sample(a)*(std::min(right,(a+1)*tw)-left);
                        if(b!=a)v+=sample(b)*(right-b*tw);
                        sums[i]+=Size(v)*(end-top);
                        if(end==(r+1)*h){
                            auto dst=im.pixels.data()+4*(size_t(r)*tw+i);
                            dst[0]=dst[1]=dst[2]=uint8_t((sums[i]+area/2)/area);
                            sums[i]=0;
                        }
                    }
                    top=end;
                }
            }
        }
        return im;
    }
    Image draw(TiffInput input,U edge,U page=0) const {
        check(page<plane.count);
        const Size single=plane.bytesPerPlane(),total=single*plane.count;
        auto picture=[&](B samples){
            check(samples.size()==total);
            if(plane.count==1||!plane.planar||plane.channels==1)
                return render(plane,samples.subspan(page*single,single),edge);
            V interleaved(single);
            const Size channel=single/(plane.complex?plane.channels/2:plane.channels);
            for(U c=0;c<(plane.complex?plane.channels/2:plane.channels);++c)
                std::memcpy(interleaved.data()+c*channel,samples.data()+(c*plane.count+page)*channel,channel);
            return render(plane,interleaved,edge);
        };
        // The shell stream has a 64 MiB read budget. Use the embedded
        // image only when the selected attachment cannot fit. Never enlarge
        // it and never substitute it for an open or a zoom operation.
        if(!page&&edge&&input.read&&length>(64u<<20)&&preview)return preview->draw(input,edge);
        if(edge&&edge<=1024&&edge<std::max(plane.w,plane.h)&&input.read&&flat16())
            return reduce16(input,edge);
        V stored,decoded;
        if(input.read&&plane.count>1&&codec.empty()&&inlineData.empty()){
            V slice(single);
            const U channels=plane.planar?(plane.complex?plane.channels/2:plane.channels):1u;
            const auto stride=single/channels;
            for(U c=0;c<channels;++c)
                input.read(input.context,plane.offset+(c*plane.count+page)*stride,
                           std::span(slice).subspan(c*stride,stride));
            return render(plane,slice,edge);
        }
        auto expand=[&](B src,U plain,V& dst){
            if(src.size()==plain)dst.insert(dst.end(),src.begin(),src.end());
            else if(codec=="lz4"||codec=="lz4hc"){
                auto pos=dst.size();
                dst.resize(pos+plain);
                check(lz4_block(src,std::span(dst).subspan(pos)).size()==plain);
            }else{
                auto part=codec=="zlib"?deflate::inflate_zlib(src,plain):decompress_zstd(src,plain);
                check(part.size()==plain);
                if(blocks.size()==1||dst.capacity()<part.size())dst=std::move(part);
                else dst.insert(dst.end(),part.begin(),part.end());
            }
        };
        // Unshuffled subblocks are independently compressed. A page may
        // straddle any block boundary, including inside a complex sample.
        if(plane.count>1&&blocks.size()>1&&shuffle<=1){
            const U channels=plane.planar?(plane.complex?plane.channels/2:plane.channels):1u;
            const Size step=single/channels;
            V result(single);
            Size filePos=0,plainPos=0,copied=0;
            for(auto [packed,plain]:blocks){
                decoded.clear();
                for(U c=0;c<channels;++c){
                    const Size begin=(c*plane.count+page)*step;
                    const Size lo=std::max(begin,plainPos),hi=std::min(begin+step,plainPos+plain);
                    if(lo>=hi)continue;
                    if(decoded.empty()){
                        B chunk=inlineData.empty()?fetch(input,plane.offset+filePos,packed,stored)
                                                  :B(inlineData).subspan(filePos,packed);
                        expand(chunk,plain,decoded);
                    }
                    std::memcpy(result.data()+c*step+(lo-begin),decoded.data()+(lo-plainPos),hi-lo);
                    copied+=hi-lo;
                }
                plainPos+=plain;
                filePos+=packed;
            }
            check(copied==single);
            return render(plane,result,edge);
        }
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
            if(blocks.size()>1)decoded.reserve(total);
            for(auto [packed,plain]:blocks){
                auto src=data.first(packed);
                data=data.subspan(packed);
                expand(src,plain,decoded);
            }
            check(data.empty()&&decoded.size()==total);
            data=decoded;
            if(shuffle>1){
                const auto count=data.size()/shuffle;
                V pixels(data.size());
                for(U k=0;k<shuffle;++k)
                    for(size_t i=0;i<count;++i)pixels[i*shuffle+k]=data[k*count+i];
                std::copy(data.begin()+count*shuffle,data.end(),pixels.begin()+count*shuffle);
                return picture(pixels);
            }
        }
        return picture(data);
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
// Some early monolithic files left sampleFormat empty. Require an
// uncompressed attachment, matching FITS dimensions and an unambiguous
// width. The ordinary block checks below still require an exact byte count.
S legacyFormat(S children,const Plane& p){
    check(p.channels==1 && p.count==1);
    U flags=0;
    for(U i=0;i<64;++i){
        children=trim(children);
        if(!children.starts_with("<FITSKeyword "))break;
        auto end=children.find("/>");
        check(end!=S::npos);
        auto tag=children.substr(13,end-13);
        auto key=attr(tag,"name"),v=attr(tag,"value");
        if(key=="BITPIX"){check(v=="16");flags|=1;}
        if(key=="NAXIS"){check(v=="2");flags|=2;}
        if(key=="NAXIS1"){check(number<U>(v)==p.w);flags|=4;}
        if(key=="NAXIS2"){check(number<U>(v)==p.h);flags|=8;}
        children.remove_prefix(end+2);
    }
    check(flags==15);
    return "UInt16";
}
Frame image(S attrs,S body,Size first,Size total,S dataTag={},S children={}){
    Frame f;
    auto& p=f.plane;
    auto geometry=attr(attrs,"geometry");
    p.w=number<U>(next(geometry,":"));
    p.h=geometry.find(':')==S::npos?1:number<U>(next(geometry,":"));
    unsigned axes=2;
    while(geometry.find(':')!=S::npos){
        const auto n=number<U>(next(geometry,":"));
        check(n&&p.count<=65536/n&&++axes<=8);
        p.count*=n;
    }
    p.channels=number<U>(geometry);
    const auto color=attr(attrs,"colorSpace");
    check(p.channels<3?(color.empty()||color=="Gray"):(color.empty()||color=="RGB"));
    auto storage=attr(attrs,"pixelStorage"),order=attr(attrs,"byteOrder");
    check(storage.empty()||storage=="Planar"||storage=="Normal");
    p.planar=storage!="Normal";
    check(order.empty()||order=="little"||order=="big");
    p.big=order=="big";
    auto type=attr(attrs,"sampleFormat");
    if(type.empty()&&attr(attrs,"location").starts_with("attachment:")&&attr(attrs,"compression").empty())
        type=legacyFormat(children,p);
    if(type.starts_with("UInt")){
        const U depth=number<U>(type.substr(4));
        check(depth==8||depth==16||depth==32||depth==64);
        p.bytes=depth/8;
        p.lo=0;p.hi=std::ldexp(1.,int(depth))-1.;
    }else{
        p.complex=type=="Complex32"||type=="Complex64";
        check(p.complex||type=="Float32"||type=="Float64");
        if(p.complex){
            // A complex sample consists of adjacent real and imaginary
            // scalars, even when its colour channels occupy separate planes.
            check(p.channels==1||p.channels==3);
            p.channels*=2;
        }
        p.kind=Kind::floating;
        p.bytes=type.ends_with("32")?4:8;
        if(!p.complex){p.lo=0;p.hi=1;}
        auto bounds=attr(attrs,"bounds");
        if(!bounds.empty()){
            p.lo=number<double>(next(bounds,":"));p.hi=number<double>(bounds);
            check(p.lo<p.hi);
        }
    }
    auto loc=attr(attrs,"location");
    auto mode=next(loc,":");
    auto properties=mode=="embedded"?dataTag:attrs;
    auto comp=attr(properties,"compression");
    if(mode=="attachment"){
        f.plane.offset=number<Size>(next(loc,":"));f.length=number<Size>(loc);
        check(p.offset>=first&&p.offset<=total&&f.length&&f.length<=total-p.offset);
        p.astroPlane=true;
    }else{
        check(mode=="inline"||(mode=="embedded"&&!dataTag.empty()));
        f.inlineData=inlineBytes(body,mode=="embedded"?attr(dataTag,"encoding"):loc);
        f.length=f.inlineData.size();
    }
    p.validate();
    auto extent=mul(p.bytesPerPlane(),p.count);
    check(extent<=(comp.empty()&&p.count==1?384u:256u)<<20);
    if(comp.empty())check(f.length==extent);
    else{
        check(f.length<=256u<<20);
        auto codec=next(comp,":");
        Size raw=number<Size>(next(comp,":"));
        check(raw==extent);
        if(codec.ends_with("+sh")){
            codec.remove_suffix(3);
            f.shuffle=number<U>(comp);
            check(f.shuffle&&f.shuffle<=16);
        }else check(comp.empty());
        check(codec=="lz4"||codec=="lz4hc"||codec=="zlib"||codec=="zstd");
        f.codec=codec;
        auto parts=attr(properties,"subblocks");
        Size remaining=f.length;
        if(parts.empty())f.blocks.emplace_back(U(remaining),U(raw));
        else{
            while(!parts.empty()){
                auto pair=next(parts,":");
                auto a=number<U>(next(pair,",")),b=number<U>(pair);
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
Scene xisf(TiffInput input,bool* flat16){
    V tmp;
    auto header=fetch(input,0,16,tmp);
    auto n=bits(header,8,4);
    // Some producers fill the reserved bytes with ASCII zeros.
    auto reserved=bits(header,12,4);
    check(n&&n<=16u<<20&&(!reserved||reserved==0x30303030));
    auto xml=text(fetch(input,16,n,tmp));
    std::vector<astro::Frame> frames;
    std::vector<S> stack;
    bool root=false;
    S pending;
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
            check(stack.size()!=2||pending.empty());
            stack.pop_back();
            // A monolithic header can be followed by an XML signature.
            // It supplies no display data. This reader makes no trust claims.
            if(stack.empty())break;
            continue;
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
            if(astro::attr(tag,"location")=="embedded"){
                check(!single);
                pending=tag;
            }else frames.push_back(astro::image(tag,single?S{}:xml.substr(0,xml.find('<')),16+n,input.length,
                                                 {},single?S{}:xml.substr(0,16384)));
        }else if(stack.size()==2&&stack.back()=="Image"&&name=="Data"&&!pending.empty()){
            check(!single);
            frames.push_back(astro::image(pending,xml.substr(0,xml.find('<')),16+n,input.length,tag));
            pending={};
        }
        if(stack.size()==2&&pending.empty()&&stack.back()=="Image"&&name=="Thumbnail"&&!frames.empty()&&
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
    result.pages=0;
    for(const auto& f:frames){
        check(f.plane.count<=65536-result.pages);
        result.pages+=f.plane.count;
    }
    result.preview=input.read&&bool(frames.front().preview);
    if(flat16)*flat16=frames.size()==1&&!result.preview&&frames.front().flat16();
    result.draw=[input,frames=std::move(frames)](U page,U edge){
        for(const auto& f:frames){
            if(page<f.plane.count)return f.draw(input,edge,page);
            page-=f.plane.count;
        }
        throw std::runtime_error("XISF page index");
    };
    return result;
}
