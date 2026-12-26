#pragma once
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace patterns {
using Bytes=std::vector<std::uint8_t>;
inline void check(bool ok,const char* what){if(!ok)throw std::runtime_error(what);}
inline void append(Bytes& b,std::string_view s){b.insert(b.end(),s.begin(),s.end());}
inline void put(Bytes& b,unsigned v,unsigned n=4){while(n)b.push_back(std::uint8_t(v>>(8*--n)));}
inline void set(Bytes& b,unsigned pos,unsigned v){for(unsigned i=0;i<4;++i)b.at(pos+i)=std::uint8_t(v>>(24-8*i));}
inline void marker(Bytes& b,unsigned tag,const Bytes& body){
    put(b,0xff00|tag,2);put(b,unsigned(body.size()+2),2);
    b.insert(b.end(),body.begin(),body.end());
}
inline Bytes jpeg(Bytes b={255,216},bool plusOne=false,unsigned size=8){
    Bytes q(65,1);q[0]=0;marker(b,219,q);
    Bytes frame{8};put(frame,size,2);put(frame,size,2);
    frame.insert(frame.end(),{1,1,17,0});marker(b,192,frame);
    Bytes h(36);h[1]=h[19]=1;h[17]=plusOne?4:0;h[18]=16;
    marker(b,196,h);marker(b,218,{1,1,0,0,63,0});
    check(size==8||(!plusOne&&size%16==0),"test JPEG geometry");
    if(size==8)put(b,plusOne?0x43:0x3f,1);
    else b.insert(b.end(),size*size/256,0);
    put(b,0xffd9,2);
    return b;
}
inline Bytes mpf(const Bytes& metadata,unsigned tag,unsigned padding=0,unsigned size=8){
    Bytes mp(54);
    mp[0]=mp[1]='M';mp[3]=42;mp[7]=8;mp[9]=1;
    mp[10]=176;mp[11]=2;mp[13]=7;mp[17]=32;mp[21]=22;
    Bytes layer{255,216};marker(layer,tag,metadata);layer=jpeg(layer,false,size);
    set(mp,42,unsigned(layer.size()));
    Bytes app{'M','P','F',0};app.insert(app.end(),mp.begin(),mp.end());
    Bytes b{255,216};marker(b,226,app);b=jpeg(b,false,size);
    b.resize(b.size()+padding);
    set(b,56,unsigned(b.size()-10));
    b.insert(b.end(),layer.begin(),layer.end());
    return b;
}
inline Bytes gain(unsigned size){
    Bytes m;append(m,"http://ns.adobe.com/xap/1.0/");m.push_back(0);
    append(m,"<rdf:Description xmlns:x='http://ns.adobe.com/hdr-gain-map/1.0/' "
        "x:GainMapMin='0' x:GainMapMax='3' x:Gamma='1.8' x:HDRCapacityMax='3'/>");
    return mpf(m,225,0,size);
}
// D50 PCS, shared linear TRC. Rows list red, green and blue colourants.
inline Bytes matrix(unsigned space){
    constexpr double columns[][3][3]={
        {{.5151,.2412,-.00105},{.292,.6922,.0419},{.1571,.0666,.7840}},
        {{.609756,.311124,.019481},{.205240,.625656,.060890},{.149224,.063220,.744839}},
        {{.797675,.288040,0},{.135192,.711874,0},{.031353,.000086,.825210}},
        {{.673459,.279033,-.001931},{.165661,.675338,.029980},{.125100,.045629,.797162}}
    };
    Bytes b(276);
    set(b,0,276);b[8]=4;set(b,12,0x6d6e7472);set(b,16,0x52474220);
    set(b,20,0x58595a20);set(b,36,0x61637370);set(b,128,6);
    for(unsigned i=0;i<3;++i){
        unsigned tag=unsigned("rgb"[i])<<24,p=132+12*i,q=204+20*i;
        set(b,p,tag|0x58595a);set(b,p+4,q);set(b,p+8,20);set(b,q,0x58595a20);
        for(unsigned j=0;j<3;++j)set(b,q+8+4*j,unsigned(std::lround(columns[space][i][j]*65536)));
        set(b,p+36,tag|0x545243);set(b,p+40,264);set(b,p+44,12);
    }
    set(b,264,0x63757276);
    return b;
}
}
