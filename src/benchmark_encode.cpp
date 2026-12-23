#include "benchmark_encode.hpp"
#include "deflate.hpp"

namespace cpv::bench::encode {
namespace {
void chunk(Bytes& dst,const char* name,View v){
    be(dst,unsigned(v.size()));
    auto at=dst.size();tag(dst,name);append(dst,v);
    unsigned crc=~0u;
    for(;at<dst.size();++at){
        crc^=dst[at];
        for(int i=0;i<8;++i)crc=(crc>>1)^((0u-(crc&1))&0xedb88320u);
    }
    be(dst,~crc);
}
Bytes png(const Source& s,bool alpha,unsigned frames){
    Bytes out{137,80,78,71,13,10,26,10},header;
    be(header,s.w);be(header,s.h);
    header.insert(header.end(),{8,std::uint8_t(alpha?6:2),0,0,0});
    chunk(out,"IHDR",header);
    unsigned seq=0;
    if(frames>1){
        Bytes control;be(control,frames);be(control,0);chunk(out,"acTL",control);
    }
    for(unsigned f=0;f<frames;++f){
        if(frames>1){
            Bytes fc;be(fc,seq++);be(fc,s.w);be(fc,s.h);be(fc,0);be(fc,0);
            be(fc,1,2);be(fc,20,2);be(fc,0,2);chunk(out,"fcTL",fc);
        }
        Bytes rows(std::size_t(s.h)*(1+s.w*(alpha?4:3)));
        auto p=rows.data();
        for(int y=0;y<s.h;++y){
            poll(s.stop);
            *p++=1; // Sub
            Rgba last{};
            for(int x=0;x<s.w;++x){
                auto c=s.pixel(x,y,f);
                *p++=std::uint8_t(c.r-last.r);*p++=std::uint8_t(c.g-last.g);
                *p++=std::uint8_t(c.b-last.b);
                if(alpha)*p++=std::uint8_t(c.a-last.a);
                last=c;
            }
        }
        auto z=deflate::encode_zlib(rows,3,deflate::BlockMode::dynamic);
        if(!f)chunk(out,"IDAT",z);
        else{Bytes part;be(part,seq++);append(part,z);chunk(out,"fdAT",part);}
    }
    chunk(out,"IEND",{});return out;
}
Bytes gif(const Source& s,unsigned frames){
    Bytes out{'G','I','F','8','9','a'};
    le(out,s.w,2);le(out,s.h,2);out.insert(out.end(),{247,0,0});
    for(unsigned i=0;i<256;++i){
        le(out,(i>>5)*255/7,1);le(out,((i>>2)&7)*255/7,1);le(out,(i&3)*85,1);
    }
    out.insert(out.end(),{0x21,255,11,'N','E','T','S','C','A','P','E','2','.','0',3,1,0,0,0});
    // LZW dictionary keyed by (prefix, next palette entry).
    std::vector<std::uint16_t> table(4096*256);
    std::vector<unsigned> keys;
    for(unsigned f=0;f<frames;++f){
        out.insert(out.end(),{0x21,249,4,4,5,0,0,0,44,0,0,0,0});
        le(out,s.w,2);le(out,s.h,2);out.insert(out.end(),{0,8});
        Bits code;
        unsigned next=258,width=9,prefix=4096;
        auto clear=[&](){
            code.put(256,width);
            for(auto i:keys)table[i]=0;
            keys.clear();next=258;width=9;
        };
        clear();
        for(int y=0;y<s.h;++y){
            poll(s.stop);
            for(int x=0;x<s.w;++x){
                auto c=s.pixel(x,y,f);
                unsigned ix=(c.r&224)|((c.g>>3)&28)|(c.b>>6);
                if(prefix==4096){prefix=ix;continue;}
                unsigned key=prefix*256+ix;
                if(table[key]){prefix=table[key];continue;}
                code.put(prefix,width);
                if(next==4096)clear();
                else{
                    if(next==(1u<<width))++width;
                    table[key]=std::uint16_t(next++);keys.push_back(key);
                }
                prefix=ix;
            }
        }
        code.put(prefix,width);
        if(width<12&&next==(1u<<width))++width;
        code.put(257,width);
        for(std::size_t i=0;i<code.b.size();i+=255){
            auto n=std::min<std::size_t>(255,code.b.size()-i);
            le(out,unsigned(n),1);append(out,View(code.b).subspan(i,n));
        }
        out.push_back(0);
    }
    out.push_back(59);return out;
}
}
Bytes make(unsigned i,std::stop_token stop){
    constexpr Scene scenes[]={Scene::landscape,Scene::city,Scene::portrait,Scene::graphics,
        Scene::transparency,Scene::graphics,Scene::night,Scene::landscape,Scene::city,
        Scene::portrait,Scene::landscape,Scene::city,Scene::graphics,Scene::motion,
        Scene::motion,Scene::motion,Scene::entropy,Scene::entropy};
    static_assert(std::size(scenes)==cases.size());
    auto c=cases.at(i);
    poll(stop);
    Source s{int(c.w),int(c.h),scenes[i],stop};
    switch(c.format){
    case 0:return jpeg(s,i==1);
    case 1:case 9:return png(s,i!=3,c.frames);
    case 2:case 8:return webp(s,i==6,c.frames);
    case 3:case 4:return heif(s,c.format==4,i==8||i==10);
    case 5:return jxl(s,i==12);
    case 6:return bitmap(c.w,c.h);
    case 7:return gif(s,c.frames);
    default:throw std::invalid_argument("Unknown CPV-2 profile");
    }
}
}
