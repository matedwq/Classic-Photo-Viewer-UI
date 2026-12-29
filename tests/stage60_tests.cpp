#include "animation_rows.hpp"
#include "av1_color.hpp"
#include "camera_tone.hpp"
#include "decode_policy.hpp"
#include "deflate.hpp"
#include "gif_playback.hpp"
#include "heif_icc.hpp"
#include "professional.hpp"
#include "stage40_patterns.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <iostream>

namespace {
using namespace cpv;
using namespace patterns;

void patches(){
    for(bool stale:{false,true}){
        camera_tone::Curves curves{};
        const bool improved=camera_tone::refine(curves,[&](bool validation,auto accept){
            for(unsigned i=1;i<255;++i)for(unsigned k=0;k<3;++k){
                const double x=i;
                const double change=(3+k)*std::sin(x/255*3.14159265);
                accept(k,x,x+(validation&&stale?-change:change));
            }
        });
        check(improved!=stale,"camera validation");
        for(const auto& curve:curves){
            check(curve(0)==0&&curve(255)==255,"camera endpoints");
            for(unsigned i=1;i<256;++i)check(curve(i)>curve(i-1),"monotone response");
        }
    }
}

void bands(){
    Image a{521,257,{}},b=a,visible;
    for(auto* p:{&a,&b})p->pixels.resize(std::size_t(p->width)*p->height*4);
    AnimationRows first,second;
    for(unsigned y=0;y<257;++y){
        for(unsigned x=0;x<521;++x){
            auto i=(521*y+x)*4;
            a.pixels[i]=b.pixels[i]=std::uint8_t(x);
            a.pixels[i+3]=std::uint8_t(y/13);
            b.pixels[i+3]=std::uint8_t((y+3)/13);
            if(y==47&&x==520)b.pixels[i+2]=77;
        }
    }
    auto aa=a,bb=b;
    check(first.pack(aa)&&second.pack(bb),"compact fixture");
    first.expand(visible);
    check(visible.pixels==a.pixels,"first frame");
    for(int i=0;i<3;++i){
        second.expand(visible,&first);
        check(visible.pixels==b.pixels,"shifted run boundaries");
        first.expand(visible,&second);
        check(visible.pixels==a.pixels,"rewind");
    }
    // Differing palettes must override identical indices, including after
    // a retained presentation surface is released back to the decoder.
    Gif gif;gif.width=131;gif.height=257;gif.loop_count=0;
    GifFrame frame;frame.image={131,257,{}};
    frame.indices.resize(131*257);
    frame.palette={{1,2,3,255},{5,6,7,255}};
    gif.frames.push_back(frame);
    frame.indices.back()=1;gif.frames.push_back(frame);
    frame.palette[0][0]=44;gif.frames.push_back(frame);
    frame.indices[128]=1;gif.frames.push_back(frame);
    GifPlayback player(std::move(gif));
    auto retained=player.indexed_surface();
    for(unsigned i=1;i<=12;++i){
        check(player.advance(),"advance");
        const auto& p=player.image().pixels;
        check(p[0]==(i%4>=2?44:1)&&p[p.size()-4]==(i%4?5:1)&&
              p[128*4]==(i%4==3?5:p[0]),"indexed source");
    }
    check(retained&&retained->pixels[0]==1&&retained->pixels[128*4]==1,"retained frame");
}

void transfers(){
    Av1NativeRaster r{};
    for(unsigned depth:{8,10,12})for(unsigned n:{1,3}){
        r.sequence.depth=depth;r.sequence.mono=n==1;
        r.sequence.sx=r.sequence.sy=0;r.plane_count=n;
        r.planes={};
        for(unsigned k=0;k<n;++k){
            auto& p=r.planes[k];p.width=257;p.height=80;
            for(unsigned i=0;i<257*80;++i)p.samples.push_back(std::uint16_t((i+789*k)% (1u<<depth)));
        }
        for(unsigned tr:{16,18})for(unsigned pr:{9,12})for(unsigned full:{0,1}){
            Av1DisplayColor color{pr,tr,0,full};
            auto fast=av1_to_bgra(r,true,0,2,&color);
            ScopedDecodePolicy scalar({true,true});
            auto ref=av1_to_bgra(r,true,0,1,&color);
            check(fast.pixels==ref.pixels,"PQ/HLG native code lookup");
        }
    }
}

void alpha(){
    Bytes b{255,216};
    auto box=[&](std::string_view name,const Bytes& data,unsigned seq=1,unsigned size=0){
        Bytes body{'J','P',0,1};put(body,seq);put(body,8+(size?size:unsigned(data.size())));
        append(body,name);body.insert(body.end(),data.begin(),data.end());marker(b,235,body);
    };
    Bytes f;append(f,"jpxt");put(f,0);append(f,"jpxtirfpacfp");box("ftyp",f);
    Bytes table{8};for(unsigned i=0;i<256;++i)put(table,256*i,2);box("TONE",table);
    Bytes spec;put(spec,10);append(spec,"LPTS");put(spec,0,2);put(spec,11);append(spec,"OCON");put(spec,0x820000,3);
    box("SPEC",spec);
    Bytes as;put(as,18);append(as,"AMUL");put(as,0x1000,2);put(as,0);put(as,0);
    put(as,11);append(as,"OCON");put(as,0x031000,3);
    put(as,26);append(as,"CURV");put(as,0x1510,2);put(as,0);
    put(as,std::bit_cast<unsigned>(1.f/255));put(as,0);put(as,0);
    put(as,9);append(as,"LDCT");as.push_back(0);box("ASPC",as);
    auto a=jpeg();
    box("ALFA",Bytes(a.begin(),a.begin()+20),1,unsigned(a.size()));
    box("RESI",jpeg({255,216},true));
    check(!hdr_signature(jpeg(b)),"truncated ALFA");
    box("ALFA",Bytes(a.begin()+20,a.end()),2,unsigned(a.size()));
    std::vector<float> f32;
    auto im=decode_hdr(jpeg(b),{0,1,false,&f32});
    check(im.pixels.size()==256&&im.pixels[3]==128&&f32[3]==128.f/255&&
          std::abs(f32[0]-129*256/65535.f)<1e-6,"straight alpha and residual");
}

void gain(){
    // The MP offset is relative to the TIFF origin in the APP2 segment.
    Bytes m;append(m,"urn:iso:std:iso:ts:21496:-1");m.push_back(0);put(m,0);m.push_back(128);
    for(auto v:{0,3,2,2,1,0,0,1,1,1,0,0,0,0,1,0,0}){put(m,v);put(m,1);}
    auto original=mpf(m,226);
    check(!hdr_signature(original),"unspecified alternate primaries");
    const auto raw=128/255.;
    const auto reference=std::pow((raw+.055)/1.055,2.4);
    for(unsigned space:{0,1,3}){
        auto data=original;
        auto profile=matrix(space);
        auto layer=jpeg();
        Bytes icc;append(icc,"ICC_PROFILE");icc.insert(icc.end(),{0,1,1});
        icc.insert(icc.end(),profile.begin(),profile.end());
        Bytes extra;marker(extra,226,icc);
        data.insert(data.end()-layer.size()+2,extra.begin(),extra.end());
        set(data,52,unsigned(layer.size()+m.size()+4+extra.size()));
        std::vector<float> linear;
        decode_hdr(data,{0,1,false,&linear,8});
        MatrixIcc transform;read_matrix_icc(transform,profile,false);
        for(unsigned j=0;j<3;++j){
            double expected=0;
            for(unsigned i=0;i<3;++i)expected+=(4>>i)*reference*transform.columns[i][j];
            check(std::abs(linear[j]-expected)<.003,"alternate ICC primaries");
        }
    }
}
void repeats(){
    for(unsigned stride:{517,4097,7661,32768}){
        Bytes original(stride*35,197);
        for(unsigned k=0;k<35;k+=7)original[k*stride+stride-1]=53;
        const auto stream=deflate::encode_zlib(original,3,deflate::BlockMode::dynamic);
        check(deflate::inflate_zlib(stream,original.size())==original,"merged matches");
        Bytes rows;
        deflate::inflate_zlib_rows(stream,stride,35,[&](auto row){rows.insert(rows.end(),row.begin(),row.end());});
        check(rows==original,"merged matches across rows");
    }
}
}
int main()try{
    patches();bands();transfers();alpha();gain();repeats();
    return 0;
}catch(const std::exception& e){
    std::cerr<<e.what()<<'\n';
    return 1;
}
