// Qualification tool. Build with the same options and link to cpv_thumbnail_core.
// Independent source pixels check channel order before comparing the scalar
// area integrator with native kernels, including fractional output edges.
#include "decode_policy.hpp"
#include "deflate.hpp"
#include "scene.hpp"
#include <algorithm>
#include <array>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace {
using V=cpv::pack::Bytes;
using U=unsigned;
void add(V& v,U x,U n=2){
    for(U i=0;i<n;++i)v.push_back(std::uint8_t(x>>(8*i)));
}
V text(std::string_view s){return V(s.begin(),s.end());}
void field(V& f,U group,U id,std::string_view vr,V v,bool sequence=false){
    if(v.size()%2)v.push_back(vr=="CS"?' ':0);
    add(f,group);add(f,id);
    f.insert(f.end(),vr.begin(),vr.end());
    const bool wide=vr=="OB"||vr=="OW";
    if(wide)add(f,0);
    add(f,sequence?~0u:U(v.size()),wide?4:2);
    f.insert(f.end(),v.begin(),v.end());
}
void rle(V& bytes,const V& indices){
    V block;
    add(block,1,4);add(block,64,4);block.resize(64);
    for(size_t pos=0;pos<indices.size();){
        const auto left=indices.size()-pos;
        if(left>=5&&std::all_of(indices.begin()+pos,indices.begin()+pos+5,
            [&](auto x){return x==indices[pos];})){
            block.push_back(252);block.push_back(indices[pos]);pos+=5;
        }else{
            auto n=std::min<size_t>(left,29);
            block.push_back(std::uint8_t(n-1));
            block.insert(block.end(),indices.begin()+pos,indices.begin()+pos+n);
            pos+=n;
        }
    }
    if(block.size()%2)block.push_back(0);
    field(bytes,0x7fe0,16,"OB",{},true);
    for(U size:{0u,U(block.size())}){
        add(bytes,0xfffe);add(bytes,0xe000);add(bytes,size,4);
        if(size)bytes.insert(bytes.end(),block.begin(),block.end());
    }
    add(bytes,0xfffe);add(bytes,0xe0dd);add(bytes,0,4);
}
void check(bool ok){if(!ok)throw std::runtime_error("DICOM control mismatch");}
U colour(U x,U channel){return (x*(13+channel*2)+19*channel+41)&255;}
void verify(U w,U h,U layout,U compression){
    const bool palette=layout>=2,negative=layout==3;
    V header(128),data;
    header.insert(header.end(),{'D','I','C','M'});
    field(header,2,16,"UI",text(compression==2?"1.2.840.10008.1.2.5":
          compression?"1.2.840.10008.1.2.1.99":"1.2.840.10008.1.2.1"));
    auto number=[&](U id,U val){V x;add(x,val);field(data,40,id,"US",x);};
    number(2,palette?1:3);
    field(data,40,4,"CS",text(palette?"PALETTE COLOR":"RGB"));
    if(!palette)number(6,layout);
    number(16,h);number(17,w);
    number(256,8);number(257,8);number(258,7);number(259,negative);
    const int origin=negative?-44:7;
    if(palette){
        V descriptor;
        add(descriptor,149);add(descriptor,U(origin));add(descriptor,negative?16:8);
        for(U c=0;c<3;++c)field(data,40,0x1101+c,negative?"SS":"US",descriptor);
        for(U c=0;c<3;++c){
            V table;
            for(U i=0;i<149;++i)add(table,colour(i,c)*(negative?257:1),negative?2:1);
            field(data,40,0x1201+c,"OW",table);
        }
    }
    V expected(4*w*h,255),raw(w*h*(palette?1:3));
    for(U p=0;p<w*h;++p){
        auto b=std::uint8_t(p%83<16?74:(p*181+p/73)&255);
        if(palette)raw[p]=b;
        const int index=std::clamp((negative&&b>127?int(b)-256:int(b))-origin,0,148);
        for(U c=0;c<3;++c){
            const auto v=std::uint8_t(colour(palette?U(index):p,c));
            if(!palette)raw[layout?c*w*h+p:3*p+c]=v;
            expected[4*p+2-c]=v;
        }
    }
    if(compression==2)rle(data,raw);
    else field(data,0x7fe0,16,"OB",raw);
    if(compression==1){
        auto z=cpv::deflate::encode_zlib(data);
        header.insert(header.end(),z.begin()+2,z.end()-4);
        if(header.size()&1)header.push_back(0);
    }else header.insert(header.end(),data.begin(),data.end());
    auto scene=cpv::parse_scene(header);
    for(U edge:{0u,1u,19u,96u,128u,256u,512u,1024u}){
        auto fast=scene.draw(0,edge);
        cpv::ScopedDecodePolicy scalar({true,true,true});
        auto ref=cpv::parse_scene(header).draw(0,edge);
        check(fast.width==ref.width&&fast.height==ref.height&&fast.pixels==ref.pixels);
        if(!edge)check(fast.width==w&&fast.height==h&&fast.pixels==expected);
    }
    if(compression==1){
        header.insert(header.end(),{7,9});
        bool rejected=false;
        try{(void)cpv::parse_scene(header).draw(0,0);}catch(const std::exception&){rejected=true;}
        check(rejected);
    }
}
}
int main(){
    U cases=0;
    for(auto shape:{std::array<U,2>{31,19},{259,511},{1003,601}}){
        for(U kind=0;kind<4;++kind)for(U compression=0;compression<(kind<2?2u:3u);++compression){
            try{verify(shape[0],shape[1],kind,compression);}
            catch(const std::exception& e){
                std::cerr<<shape[0]<<" "<<shape[1]<<" "<<kind<<" "<<compression<<" "<<e.what()<<"\n";
                return 1;
            }
            ++cases;
        }
    }
    std::cout<<cases<<" DICOM controls, "<<cases*8<<" scalar/native bitmap pairs verified\n";
}
