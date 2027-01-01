// NITF 2.0, 2.1 / NSIF 1.0. Image segment lengths delimit raster data;
// text, TREs, graphics, file links and other segments are never interpreted.
namespace nitf {
bool matches(S head){return head.starts_with("NITF02.00")||head.starts_with("NITF02.10")||head.starts_with("NSIF01.00");}
struct Cursor {
    S s;
    S take(size_t n){
        check(n<=s.size());
        auto out=s.substr(0,n);s.remove_prefix(n);
        return out;
    }
    U decimal(U n){return number<U>(take(n));}
};
// Walk the structural markers of a C3 block. Never split at a marker
// inside a length-delimited APP segment or at a stuffed entropy byte.
Image jpegBlock(B& data,U divisor,U w,U h){
    check(data.size()>4 && data[0]==255 && data[1]==216);
    bool tables=false,nitf=false,baseline=false,scan=false;
    size_t pos=2,insert=0;
    for(U step=0;step<2048;++step){
        if(scan){
            while(pos<data.size()){
                auto p=std::find(data.begin()+pos,data.end(),255);
                pos=size_t(p-data.begin());
                check(pos+1<data.size());
                if(data[pos+1]!=0 && (data[pos+1]<208||data[pos+1]>215))break;
                pos+=2;
            }
            scan=false;
        }
        check(pos<data.size()&&data[pos]==255);
        while(pos<data.size()&&data[pos]==255)++pos;
        check(pos<data.size());
        U marker=data[pos++];
        if(marker==217){
            auto src=data.first(pos);
            data=data.subspan(pos);
            V rebuilt;
            if(!tables&&baseline&&nitf&&insert){
                auto t=jpeg_standard_tables();
                rebuilt.reserve(src.size()+4+t.size());
                rebuilt.insert(rebuilt.end(),src.begin(),src.begin()+insert);
                rebuilt.insert(rebuilt.end(),{255,196,uint8_t((t.size()+2)>>8),uint8_t(t.size()+2)});
                rebuilt.insert(rebuilt.end(),t.begin(),t.end());
                rebuilt.insert(rebuilt.end(),src.begin()+insert,src.end());
                src=rebuilt;
            }
            return decode_jpeg_reduced(src,divisor);
        }
        auto n=bits(data,pos,2,true);
        check(n>=2&&n<=data.size()-pos);
        if(marker==230&&n>=6&&text(data.subspan(pos+2,4))=="NITF")nitf=true;
        if(marker==196)tables=true;
        if(marker>=192&&marker<=195){
            check(n>=8&&bits(data,pos+3,2,true)==h&&bits(data,pos+5,2,true)==w);
            baseline=marker==192;
        }
        if(marker==218){
            if(!insert)insert=pos-2;
            scan=true;
        }
        pos+=n;
    }
    throw std::runtime_error("Invalid NITF JPEG block");
}
struct Segment {
    Plane p;
    Size length{};
    U columns{},rows{},w{},h{},depth{},bands{},band{};
    char mode{};
    bool t4{},mixed{},maskedJpeg{},maskedWavelet{};
    enum Coding{raw,masked,wavelet,jpeg,fax} coding{};
    void parse(B header,bool legacy){
        auto s=text(header);
        check(s.starts_with("IM")&&s.size()>380);
        // In 2.0 ISDWNG may insert an independent 40-byte event field.
        U event=legacy&&s.substr(284,6)=="999998"?40:0;
        check(s.size()>380+event&&s[290+event]=='0');
        Cursor c{s.substr(333+event)};
        p.h=c.decimal(8);p.w=c.decimal(8);
        auto type=trim(c.take(3)),space=trim(c.take(8));
        c.take(8);
        auto used=c.decimal(2);
        bool left=c.take(1)=="L";
        // N is "no coordinates" in 2.0, north UTM in 2.1.
        if(c.take(1)!=(legacy?"N":" "))c.take(60);
        c.take(c.decimal(1)*80);
        auto code=c.take(2);
        if(code=="NC")coding=raw;
        else if(code=="NM")coding=masked;
        else{
            auto rate=trim(c.take(4));
            if(code=="C8"||code=="M8"){coding=wavelet;maskedWavelet=code=="M8";}
            else if(code=="C3"||code=="M3"){coding=jpeg;maskedJpeg=code=="M3";}
            else{
                check(code=="C1");coding=fax;
                mixed=rate=="2DS"||rate=="2DH";
                t4=mixed||rate=="1D";
            }
        }
        bands=c.decimal(1);if(!bands&&!legacy)bands=c.decimal(5);
        check(bands&&bands<=256);
        std::array<S,3> names{};
        for(U i=0;i<bands;++i){
            auto name=trim(c.take(2));c.take(10);
            if(i<names.size())names[i]=name;
            auto tables=c.decimal(1);
            if(!tables)continue;
            auto n=c.decimal(5);
            check(n&&n<=65536&&bands==1&&(tables==1||tables==3));
            auto t=c.take(n*tables);
            p.palette=std::make_shared<std::vector<Pixel>>(n);
            for(U j=0;j<n;++j){
                auto k=tables==1?0:n;
                (*p.palette)[j]={uint8_t(t[j+2*k]),uint8_t(t[j+k]),uint8_t(t[j]),255};
            }
        }
        c.take(1);mode=c.take(1)[0];check(S("SBPR").find(mode)!=S::npos);
        columns=c.decimal(4);rows=c.decimal(4);w=c.decimal(4);h=c.decimal(4);
        if(!w&&columns==1)w=p.w;
        if(!h&&rows==1)h=p.h;
        check(w&&h&&columns&&rows&&Size(rows)*columns<=65536&&
              (columns-1)*Size(w)<p.w&&columns*Size(w)>=p.w&&
              (rows-1)*Size(h)<p.h&&rows*Size(h)>=p.h);
        depth=c.decimal(2);
        check(depth&&depth<=32&&used<=depth);
        p.big=true;p.bytes=depth<=8?1:depth<=16?2:4;
        p.precision=used?used:depth;p.shift=left?depth-p.precision:0;
        if(type=="SI")p.kind=Kind::sint;
        else if(type=="R"){check(depth==32);p.kind=Kind::floating;}
        else check(type=="INT"||type=="B");
        // True-colour images are also stored as MULTI with explicit
        // IREPBAND labels. Never infer RGB from the band count alone.
        if(space=="MULTI"&&bands==3&&names[1]=="G"&&
           ((names[0]=="R"&&names[2]=="B")||(names[0]=="B"&&names[2]=="R"))){
            p.channels=3;p.bgr=names[0]=="B";
        }else if(space=="RGB"||space=="YCbCr601"){
            check(bands==3);p.channels=3;p.ybr=space=="YCbCr601";
        }else check(space=="MONO"||space=="MULTI"||space=="RGB/LUT"||space=="NODISPLY");
        if(p.kind==Kind::uint){
            p.lo=0;p.hi=double((Size(1)<<p.precision)-1);
        }
        p.validate();
        if(coding==wavelet)check(columns==1&&rows==1&&bands==p.channels);
        if(coding==jpeg){
            check(bands==p.channels);
            if(maskedJpeg||columns*rows>1)
                check((bands==1||mode!='S')&&Size(columns)*rows*w*h<=(64u<<20));
        }
    }
    Image draw(TiffInput input,U edge)const{
        V tmp;
        auto src=fetch(input,p.offset,length,tmp);
        if(coding==wavelet){
            if(maskedWavelet){
                // M8 single-codestream blocks have offsets relative to
                // IMDATOFF. Do not pass mask fields to the J2K reader.
                Header mask{src,true};
                const auto first=mask.u32(0),bytes=mask.u16(4),pad=mask.u16(6);
                const auto start=10+(mask.u16(8)+7)/8;
                check((bytes==4||!bytes)&&!pad&&start+bytes<=first&&first<=src.size());
                const auto offset=bytes?mask.u32(start):0;
                check(offset<src.size()-first);
                src=src.subspan(first+offset);
            }
            auto info=j2k_info(src);
            check(info.width==p.w&&info.height==p.h);
            // A JP2 may duplicate the NITF lookup table. Apply it just
            // once. Reducing a plane of indices would invent colours.
            if(p.palette&&!info.indexed){
                check(info.precision==8&&depth==8&&bands==1);
                auto im=decode_j2k(src);
                V indices(p.bytesPerPlane());
                for(size_t i=0;i<indices.size();++i)indices[i]=im.pixels[4*i];
                return render(p,indices,edge);
            }
            return decode_j2k(src,edge);
        }
        if(coding==jpeg){
            U d=1;
            while(edge&&d<8&&std::max(p.w,p.h)>=Size(edge)*2*d)d*=2;
            if(!maskedJpeg&&columns*rows==1){
                Image im;
                try{im=decode_jpeg_reduced(src,d);}
                catch(const std::runtime_error&){im=jpegBlock(src,d,p.w,p.h);}
                check(im.width==(p.w+d-1)/d&&im.height==(p.h+d-1)/d);
                return im;
            }
            B offsets;
            if(maskedJpeg){
                Header mask{src,true};
                U first=mask.u32(0),start=10+(mask.u16(8)+7)/8;
                check(mask.u16(4)==4 && first<=src.size() && start+4*rows*columns<=first);
                offsets=src.subspan(start,4*rows*columns);
                src=src.subspan(first);
            }
            // Tile boundaries must stay on the same reduced IDCT grid.
            while(d>1&&(w%d||h%d))d/=2;
            U cw=(p.w+d-1)/d,ch=(p.h+d-1)/d;
            Image canvas{cw,ch,V(4*Size(cw)*ch)};
            size_t consumed=0;
            for(U i=0;i<columns*rows;++i){
                if(maskedJpeg){
                    auto at=bits(offsets,4*i,4,true);
                    if(at==UINT32_MAX)continue;
                    check(at>=consumed&&at<src.size());
                    consumed=at;
                }
                auto block=src.subspan(consumed);
                auto im=jpegBlock(block,d,w,h);
                consumed=src.size()-block.size();
                check(im.width==w/d&&im.height==h/d);
                U x=i%columns*im.width,y=i/columns*im.height;
                for(U j=0;j<std::min(ch-y,im.height);++j)
                    std::memcpy(canvas.pixels.data()+4*(Size(y+j)*cw+x),
                                im.pixels.data()+4*Size(j)*im.width,4*std::min(cw-x,im.width));
            }
            return canvas;
        }
        if(coding==fax){
            check(depth==1&&bands==1&&columns==1&&rows==1&&w==p.w&&h==p.h);
            auto packed=t4?decode_nitf_t4(src,w,h,mixed):decode_tiff_fax(src,w,h,4,0,1);
            const auto stride=(w+7)/8;
            check(packed.size()==stride*Size(h));
            V pixels(Size(w)*h);
            for(U y=0;y<h;++y)for(U x=0;x<w;++x)
                pixels[y*w+x]=(packed[y*stride+x/8]>>(7-x%8))&1;
            return render(p,pixels,edge);
        }
        const auto blocks=rows*columns;
        const Size samples=mul(w,h);
        const auto blockSize=(mul(mul(samples,depth),mode=='S'?1:bands)+7)/8;
        check(blockSize<=(256u<<20));
        B index;
        uint8_t missing=0;
        if(coding==masked){
            Header mask{src,true};
            auto first=mask.u32(0),bytes=mask.u16(4),pad=mask.u16(6),start=10+(mask.u16(8)+7)/8;
            const Size entries=blocks*(mode=='S'?bands:1);
            check((bytes==4||bytes==0)&&(pad==0||pad==4)&&first<=src.size()&&start+entries*(bytes+pad)<=first);
            if(depth==8&&mask.u16(8)==8)missing=src[10];
            index=src.subspan(start,size_t(entries)*bytes);
            src=src.subspan(first);
        }
        const bool direct=blocks==1&&p.w==w&&p.h==h&&index.empty()&&p.channels==bands&&p.bytes*8==depth;
        if(direct&&(bands==1||mode=='P'||mode=='B'||mode=='S')){
            check(src.size()>=p.bytesPerPlane());
            auto q=p;q.planar=mode!='P';
            return render(q,src.first(q.bytesPerPlane()),edge);
        }
        V pixels(p.bytesPerPlane(),missing);
        for(U tile=0;tile<blocks;++tile)for(U k=0;k<p.channels;++k){
            U b=band+k,slot=mode=='S'?b*blocks+tile:tile;
            Size offset=slot*blockSize;
            if(!index.empty()){
                offset=bits(index,4*slot,4,true);
                if(offset==0xffffffffu)continue;
            }
            check(offset<=src.size()&&blockSize<=src.size()-offset);
            auto block=src.subspan(size_t(offset),size_t(blockSize));
            U x0=tile%columns*w,y0=tile/columns*h;
            for(U y=0;y<std::min(h,p.h-y0);++y){
                auto dest=pixels.data()+((y+y0)*p.w+x0)*p.channels*p.bytes+k*p.bytes;
                Size i=mode=='B'?b*samples+y*Size(w):mode=='P'?y*Size(w)*bands+b:
                       mode=='R'?(y*Size(bands)+b)*w:y*Size(w);
                for(U x=0;x<std::min(w,p.w-x0);++x,i+=mode=='P'?bands:1){
                    if(depth==p.bytes*8)std::memcpy(dest,block.data()+i*p.bytes,p.bytes);
                    else{
                        auto pos=i*depth;
                        U n=U((pos%8+depth+7)/8);
                        auto v=bits(block,pos/8,n,true)>>(n*8-depth-pos%8);
                        v&=(Size(1)<<depth)-1;
                        for(U j=0;j<p.bytes;++j)dest[p.bytes-1-j]=uint8_t(v>>(j*8));
                    }
                    if(x+1<std::min(w,p.w-x0))dest+=p.channels*p.bytes;
                }
            }
        }
        return render(p,pixels,edge);
    }
};
Scene open(TiffInput input){
    V tmp;
    auto head=text(fetch(input,0,363,tmp));
    check(matches(head));
    const bool legacy=head.starts_with("NITF02.00");
    U event=legacy&&head.substr(280,6)=="999998"?40:0;
    if(event)head=text(fetch(input,0,363+event,tmp));
    check(head[296+event]=='0');
    auto count=number<U>(head.substr(360+event,3));
    Size pos=number<U>(head.substr(354+event,6));
    check(count&&count<=999&&pos>=363+event+16*count&&pos<=input.length);
    V directory;
    Cursor table{text(fetch(input,363+event,16*count,directory))};
    std::vector<Segment> parts;
    for(U i=0;i<count;++i){
        auto n=table.decimal(6);
        auto length=number<Size>(table.take(10));
        auto header=fetch(input,pos,n,tmp);
        pos+=n;
        if(length==9999999999ULL&&count==1)length=input.length-pos;
        check(length&&length<=input.length-pos);
        Segment part;
        part.parse(header,legacy);
        part.p.offset=pos;part.length=length;
        for(U b=0;b<part.bands;b+=part.p.channels){
            check(parts.size()<65536);
            part.band=b;parts.push_back(part);
        }
        pos+=length;
    }
    Scene result{{"NITF",parts.front().p.w,parts.front().p.h}};
    result.pages=U(parts.size());
    result.draw=[input,parts=std::move(parts)](U page,U edge){
        check(page<parts.size());
        return parts[page].draw(input,edge);
    };
    return result;
}
}
