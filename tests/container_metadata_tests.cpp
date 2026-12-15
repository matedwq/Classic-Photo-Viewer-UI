#include "tiff_metadata.hpp"
#include "container_metadata.hpp"
#include <iostream>
#include <stdexcept>
#include <vector>
#include <algorithm>
#include <initializer_list>
using namespace cpv;using F=PropertyField;using U=std::uint64_t;
void require(bool b,const char* m){if(!b)throw std::runtime_error(m);}
std::string value(const ImageProperties& p,F f){for(auto& s:p.sections())for(auto& x:s.rows)if(x.field==f)return x.value;return {};}
struct Fixture{
    bool little,big;std::vector<std::uint8_t> b;
    unsigned field,entry,cb;
    Fixture(bool l,bool g):little(l),big(g),b(g?16:8),field(g?8:4),entry(g?20:12),cb(g?8:2){
        b[0]=b[1]=l?'I':'M';put(2,g?43:42,2);if(g)put(4,8,2);
    }
    void put(std::size_t p,U n,unsigned width){
        if(p+width>b.size())b.resize(p+width);
        for(unsigned i=0;i<width;++i)b[p+(little?i:width-1-i)]=static_cast<std::uint8_t>(n>>(8*i));
    }
    std::vector<std::uint8_t> nums(std::initializer_list<U> values,unsigned width){
        std::vector<std::uint8_t> a;
        for(U v:values)for(unsigned i=0;i<width;++i)a.push_back(static_cast<std::uint8_t>(v>>(8*(little?i:width-1-i))));
        return a;
    }
    struct Tag{unsigned id,type;U count;std::vector<std::uint8_t> data;};
    Tag number(unsigned id,U v,unsigned type=3){return {id,type,1,nums({v},type==3?2:type==16||type==18?8:4)};}
    Tag ascii(unsigned id,const char* str){std::string s(str);s.push_back(0);return {id,2,s.size(),{s.begin(),s.end()}};}
    Tag rat(unsigned id,U a,U z,bool sign=false){return {id,sign?10u:5u,1,nums({a,z},4)};}
    std::size_t dir(std::vector<Tag> tags,U next=0){
        if(b.size()%2)b.push_back(0);
        auto off=b.size();b.resize(off+cb+tags.size()*entry+field);put(off,tags.size(),cb);
        for(std::size_t i=0;i<tags.size();++i){
            auto& t=tags[i];auto p=off+cb+i*entry;
            put(p,t.id,2);put(p+2,t.type,2);put(p+4,t.count,field);
            auto pos=p+4+field;
            if(t.data.size()>field){if(b.size()%2)b.push_back(0);auto addr=b.size();put(pos,addr,field);b.insert(b.end(),t.data.begin(),t.data.end());}
            else std::copy(t.data.begin(),t.data.end(),b.begin()+pos);
        }
        put(off+cb+tags.size()*entry,next,field);return off;
    }
    void root(U off){put(big?8:4,off,field);}
};

using B=std::vector<std::uint8_t>;
void append(B& a,const B& b){a.insert(a.end(),b.begin(),b.end());}
void be(B& b,U v,unsigned n){for(unsigned i=n;i>0;--i)b.push_back(static_cast<std::uint8_t>(v>>(8*(i-1))));}
void le(B& b,U v,unsigned n){for(unsigned i=0;i<n;++i)b.push_back(static_cast<std::uint8_t>(v>>(8*i)));}
B box(const char* t,const B& d){B b;be(b,d.size()+8,4);b.insert(b.end(),t,t+4);append(b,d);return b;}
B chunk(const char* type,const B& d){
    B b;be(b,d.size(),4);b.insert(b.end(),type,type+4);append(b,d);
    std::uint32_t crc=0xffffffffu;for(std::size_t i=4;i<b.size();++i){crc^=b[i];for(unsigned j=0;j<8;++j)crc=(crc>>1)^((crc&1)?0xedb88320u:0);}
    be(b,crc^0xffffffffu,4);return b;
}
B tiff(bool little,bool big,bool bad=false){
    Fixture f(little,big);
    auto gps=f.dir({f.ascii(1,"S"),{2,5,3,f.nums({51,1,30,1,0,1},4)},f.ascii(3,"E"),{4,5,3,f.nums({71,1,bad?60u:15u,1,0,1},4)},
        {5,1,1,{1}},f.rat(6,25,2),{7,5,3,f.nums({8,1,9,1,21,2},4)},f.ascii(29,bad?"2025:02:29":"2024:02:29"),
        f.ascii(16,"T"),f.rat(17,0,1),f.ascii(14,"M"),f.rat(15,270,1),
        f.ascii(12,"K"),f.rat(13,0,1),f.rat(31,3,2),f.ascii(18,"WGS-84"),f.ascii(9,"A"),f.ascii(10,"3"),f.rat(11,1,2)});
    auto root=f.dir({f.ascii(271,"GPS Camera"),f.number(34853,gps,big?18:4)});
    f.root(root);return f.b;
}
B app1(const B& t){B b{255,225};be(b,t.size()+8,2);append(b,{'E','x','i','f',0,0});append(b,t);return b;}
B jpeg(const B& t,bool duplicate=false){
    B b{255,216,255,194,0,11,8,0,2,0,3,1,1,17,0};append(b,app1(t));if(duplicate)append(b,app1(t));append(b,{255,217});return b;
}
B png(const B& t,bool bad=false){
    B b{137,80,78,71,13,10,26,10};
    append(b,chunk("IHDR",{0,0,0,3,0,0,0,2,8,2,0,0,0}));
    auto exif=chunk("eXIf",t);if(bad)exif.back()^=1;append(b,exif);append(b,chunk("IEND",{}));return b;
}
B riffchunk(const char* tag,const B& d){B b;b.insert(b.end(),tag,tag+4);le(b,d.size(),4);append(b,d);if(d.size()&1)b.push_back(0);return b;}
B webp(const B& t,bool prefix){
    B b{'W','E','B','P'};append(b,riffchunk("VP8X",{8,0,0,0,2,0,0,1,0,0}));
    // Header-valid VP8L fixture; metadata tests intentionally do not decode entropy.
    B image{0x2f};le(image,2|(1<<14),4);image.push_back(0);append(b,riffchunk("VP8L",image));
    B exif;if(prefix)exif={'E','x','i','f',0,0};append(exif,t);append(b,riffchunk("EXIF",exif));
    B out{'R','I','F','F'};le(out,b.size(),4);append(out,b);return out;
}
B heif(const B& t,bool bad_ref=false,bool bad_offset=false,bool avif=false){
    B data{42};B exif;be(exif,bad_offset?0xffffffffu:6,4);append(exif,{'E','x','i','f',0,0});append(exif,t);append(data,exif);
    B f=box("ftyp",{'h','e','i','c',0,0,0,0,'m','i','f','1'});
    if(avif){f[8]='a';f[9]='v';f[10]='i';f[11]='f';}
    B meta{0,0,0,0};append(meta,box("pitm",{0,0,0,0,0,7}));
    B primary{2,0,0,0,0,7,0,0};const char* codec=avif?"av01":"hvc1";
    primary.insert(primary.end(),codec,codec+4);append(primary,{'a',0});
    B iinf{0,0,0,0,0,2};append(iinf,box("infe",primary));
    append(iinf,box("infe",{2,0,0,0,0,8,0,0,'E','x','i','f','b',0}));append(meta,box("iinf",iinf));
    B iloc{1,0,0,0,0x44,0,0,2,0,7,0,1,0,0,0,1};be(iloc,0,4);be(iloc,1,4);
    append(iloc,{0,8,0,1,0,0,0,2});be(iloc,1,4);be(iloc,5,4);be(iloc,6,4);be(iloc,exif.size()-5,4);
    append(meta,box("iloc",iloc));append(meta,box("idat",data));
    B refs{0,0,0,0};append(refs,box("cdsc",{0,8,0,1,0,static_cast<std::uint8_t>(bad_ref?8:7)}));
    append(meta,box("iref",refs));append(f,box("meta",meta));return f;
}
int main(){try{
    unsigned cases=0;
    auto verify=[](const ImageProperties& p){
        require(value(p,F::make)=="GPS Camera","camera");
        require(value(p,F::gps_latitude)=="-51.5"&&value(p,F::gps_longitude)=="71.25"&&value(p,F::gps_altitude)=="-12.5 m","coordinates");
        require(value(p,F::gps_date)=="2024-02-29 08:09:10.5 UTC","GPS timestamp");
        require(value(p,F::gps_direction)=="0 deg (true)"&&value(p,F::gps_track)=="270 deg (magnetic)"&&value(p,F::gps_speed)=="0 km/h","direction and zero speed");
        require(value(p,F::gps_accuracy)=="1.5 m"&&value(p,F::gps_datum)=="WGS-84"&&value(p,F::gps_mode)=="3D"&&value(p,F::gps_dop)=="0.5","GPS extra");
    };
    for(bool little:{false,true})for(bool big:{false,true}){
        auto t=tiff(little,big);ImageProperties p;inspect_tiff_metadata(p,t,true);verify(p);++cases;
        auto invalid=tiff(little,big,true);ImageProperties q;inspect_tiff_metadata(q,invalid);
        require(value(q,F::gps_longitude).empty()&&value(q,F::gps_date).empty()&&value(q,F::gps_latitude)=="-51.5","bad GPS");++cases;
        // Embedded EXIF uses classic TIFF in real files; BigTIFF also exercised
        // directly above, not advertised as a standardized container encoding.
        if(big)continue;
        for(auto b:{jpeg(t),png(t),webp(t,false),webp(t,true),heif(t),heif(t,false,false,true)}){
            auto q=inspect_image_properties(b,{"wrong.bmp","","","","",b.size()},3,2);verify(q);++cases;
            for(std::size_t n=0;n<b.size();++n){ImageProperties truncated;inspect_container_metadata(truncated,std::span<const std::uint8_t>(b).first(n));++cases;}
        }
        for(auto b:{jpeg(t,true),png(t,true),heif(t,true),heif(t,false,true),heif(t,true,false,true),heif(t,false,true,true)}){
            ImageProperties q;inspect_container_metadata(q,b);require(value(q,F::make).empty(),"ambiguous/invalid container metadata");++cases;
        }
    }
    std::cout<<"Native container EXIF and GPS "<<cases<<" bounded cases PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
