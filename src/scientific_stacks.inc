// Image Cytometry Standard. Treat all filenames in the header as metadata.
// Version 1 companions have already been joined by the local viewer.
namespace stacks {
bool ics(S s) {
    return s.size()>=17 && (s[0]=='\t'||s[0]==' ') &&
        (s.substr(1).starts_with("\nics_version")||s.substr(1).starts_with("\r\nics_version"));
}
Scene cytometry(TiffInput input){
    V tmp;
    auto header=text(fetch(input,0,std::min<Size>(input.length,1u<<20),tmp));
    S rest=header,version,order,sizes,byteOrder,compression,format,sign;
    U significant=0;
    bool ended=false;
    while(!rest.empty()){
        const auto n=rest.find('\n');
        check(n!=S::npos&&n<=65536);
        auto line=trim(rest.substr(0,n));
        rest.remove_prefix(n+1);
        auto group=next(line);
        if(group=="end"){ended=true;break;}
        if(group=="ics_version")version=trim(line);
        else if(group=="layout"){
            auto key=next(line);
            if(key=="order")order=line;
            if(key=="sizes")sizes=line;
            if(key=="significant_bits")significant=number<U>(line);
        }else if(group=="representation"){
            auto key=next(line);
            if(key=="format")format=trim(line);
            if(key=="compression")compression=trim(line);
            if(key=="sign")sign=trim(line);
            if(key=="byte_order")byteOrder=line;
        }else if(group=="source")check(next(line)!="file");
    }
    check(ended&&(version=="1.0"||version=="2.0")&&next(order)=="bits");
    Plane p;
    const auto depth=number<U>(next(sizes));
    check(depth==8||depth==16||depth==32||depth==64);
    p.bytes=depth/8;
    check(significant<=depth);
    if(format=="real"){
        check(depth==32||depth==64);
        p.kind=Kind::floating;
    }else{
        check(format=="integer"&&(sign.empty()||sign=="signed"||sign=="unsigned"));
        if(sign=="signed")p.kind=Kind::sint;
        if(significant!=depth)p.precision=significant;
    }
    if(!trim(byteOrder).empty()){
        for(U i=0;i<p.bytes;++i){
            U v=number<U>(next(byteOrder));
            if(!i)p.big=(v==p.bytes);
            check(v==(p.big?p.bytes-i:i+1));
        }
        check(trim(byteOrder).empty());
    }
    // Keep independent channels as pages, except for explicitly interleaved RGB.
    auto axis=next(order);
    if(axis=="ch"||axis=="c"){
        p.channels=number<U>(next(sizes));check(p.channels==3||p.channels==1);
        axis=next(order);
    }
    check(axis=="x"&&next(order)=="y");
    p.w=number<U>(next(sizes));p.h=number<U>(next(sizes));
    while(!trim(order).empty()){
        auto dim=next(order);
        check(dim!="bits"&&dim!="x"&&dim!="y");
        auto n=number<U>(next(sizes));check(n&&n<=65536/p.count);
        p.count*=n;
    }
    check(trim(sizes).empty());
    p.validate();
    p.offset=header.size()-rest.size();
    if(compression.empty()||compression=="uncompressed")return volume("ICS",input,{p});
    check(compression=="gzip");
    const auto size=mul(p.bytesPerPlane(),p.count);
    check(size<=(256u<<20));
    auto bytes=fetch(input,p.offset,input.length-p.offset,tmp);
    auto storage=std::make_shared<V>(deflate::inflate_gzip(bytes,size_t(size)));
    check(storage->size()==size);
    p.offset=0;
    return volume("ICS",TiffInput(*storage),{p},storage);
}

bool lif(S s){
    return s.size()>=17&&s.starts_with(S("p\0\0\0",4))&&s[8]=='*'&&s.substr(13,4)==S("<\0L\0",4);
}
// Compare ASCII tag names and decimal numbers only. Do not interpret
// experiment paths, external XML references or embedded attachments.
std::string fields(B b){
    check(!(b.size()&1));
    std::string s(b.size()/2,' ');
    for(size_t i=0;i<s.size();++i)if(!b[2*i+1]&&b[2*i]<128)s[i]=char(b[2*i]);
    return s;
}
S attribute(S tag,S key){
    if(tag.ends_with('/'))tag.remove_suffix(1);
    return astro::attr(tag,key);
}
struct Segment{Size offset,size;};
struct Axis{Size step;U n;};
Scene leica(TiffInput input){
    V tmp;
    Header h{fetch(input,0,13,tmp)};
    auto n=h.u32(9);
    check(n<=16u<<20&&h.u32(4)==5+2*n);
    auto data=fields(fetch(input,13,2*n,tmp));
    S xml=data;
    check(xml.starts_with("<LMSDataContainerHeader "));
    const auto tag=xml.substr(24,xml.find('>')-24);
    const auto version=number<U>(attribute(tag,"Version"));
    check(version==1||version==2);
    const U width=version==1?4:8;
    std::map<std::string,Segment,std::less<>> blocks;
    for(Size pos=13+2*n;pos<input.length;){
        Header block{fetch(input,pos,14+width,tmp)};
        check(block.u32(0)==112&&block.b[8]=='*'&&block.b[9+width]=='*');
        const auto length=bits(block.b,9,width);
        auto chars=block.u32(10+width);
        check(chars&&chars<=512&&block.u32(4)==6+width+2*chars);
        pos+=14+width;
        auto name=fields(fetch(input,pos,2*chars,tmp));
        pos+=2*chars;
        check(length<=input.length-pos&&blocks.size()<65536);
        check(blocks.emplace(std::move(name),Segment{pos,length}).second);
        pos+=length;
    }
    std::vector<Plane> planes;
    while(true){
        auto found=xml.find("<ImageDescription>");
        if(found==S::npos)break;
        xml.remove_prefix(found+18);
        auto end=xml.find("</ImageDescription>");
        check(end!=S::npos);
        auto body=xml.substr(0,end);
        xml.remove_prefix(end+19);
        // Attachments can themselves contain an empty experiment with
        // a Memory tag. Resolve the actual image's following sibling.
        auto closing=xml.find("</Image>");
        check(closing!=S::npos&&closing<xml.find("<ImageDescription>"));
        xml.remove_prefix(closing+8);
        auto memory=xml.find("<Memory ");
        check(memory!=S::npos&&memory<xml.find("<ImageDescription>"));
        xml.remove_prefix(memory+8);
        auto block=blocks.find(attribute(xml.substr(0,xml.find('>')),"MemoryBlockID"));
        check(block!=blocks.end());
        if(!block->second.size)continue;
        std::vector<Axis> axes;
        std::vector<std::pair<Plane,Size>> channels;
        for(auto key:{S("<ChannelDescription "),S("<DimensionDescription ")}){
            auto part=body;
            for(;;){
                auto j=part.find(key);if(j==S::npos)break;
                part.remove_prefix(j+key.size());auto k=part.find('>');check(k!=S::npos&&k<65536);
                auto item=part.substr(0,k);part.remove_prefix(k+1);
                auto step=number<Size>(attribute(item,"BytesInc"));
                if(key[1]=='C'){
                    Plane p;
                    auto depth=number<U>(attribute(item,"Resolution"));
                    auto type=number<U>(attribute(item,"DataType"));
                    check(depth&&depth<=32&&type<=1&&channels.size()<256);
                    p.bytes=depth<=8?1:depth<=16?2:4;
                    if(type){check(depth==32);p.kind=Kind::floating;}
                    else if(depth!=8*p.bytes)p.precision=depth;
                    channels.emplace_back(p,step);
                }else{
                    auto count=number<U>(attribute(item,"NumberOfElements"));
                    check(count&&axes.size()<24);
                    if(count>1){check(step);axes.push_back({step,count});}
                }
            }
        }
        check(!channels.empty()&&axes.size()>=2);
        // In XZ acquisitions the second sampled dimension is Z. Keep the
        // acquisition order, including wavelength, stage, time and channels.
        auto a=axes[0],b=axes[1];
        Size count=1;
        for(size_t i=2;i<axes.size();++i)count=mul(count,axes[i].n);
        check(mul(count,channels.size())<=65536-planes.size());
        for(U i=0;i<count;++i){
            Size index=i,off=0;
            for(size_t j=2;j<axes.size();++j){
                auto delta=mul(index%axes[j].n,axes[j].step);
                check(delta<=block->second.size-off);
                off+=delta;index/=axes[j].n;
            }
            for(auto [p,channel]:channels){
                p.w=a.n;p.h=b.n;p.validate();
                check(a.step==p.bytes&&b.step==Size(p.w)*p.bytes);
                check(channel<=block->second.size-off&&p.bytesPerPlane()<=block->second.size-off-channel);
                p.offset=block->second.offset+off+channel;
                planes.push_back(p);
            }
        }
    }
    return volume("Leica LIF",input,std::move(planes));
}
}
