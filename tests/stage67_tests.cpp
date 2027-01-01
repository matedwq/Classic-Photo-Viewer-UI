#include "avc.hpp"
#include "grid_jobs.hpp"
#include "heif_playback.hpp"
#include "image_decode.hpp"
#include "thumbnail_decode.hpp"
#include <bit>
#include <iostream>
#include <string_view>

namespace {
using namespace cpv;
using B=std::vector<std::uint8_t>;
void check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
template<class F> void reject(F f){
    try{f();}catch(const std::exception&){return;}
    throw std::runtime_error("Unsupported AVC syntax accepted");
}
void add(B& a,const B& b){a.insert(a.end(),b.begin(),b.end());}
void be(B& a,std::size_t v,unsigned n=4){
    while(n)a.push_back(std::uint8_t(v>>(8*--n)));
}
B pack(std::initializer_list<unsigned> fields){
    B a;
    for(auto x:fields)be(a,x);
    return a;
}
B box(std::string_view name,const B& b){
    B a;be(a,b.size()+8);a.insert(a.end(),name.begin(),name.end());add(a,b);return a;
}
struct Writer {
    B bytes;
    unsigned n{};
    void bits(unsigned value,unsigned width=1){
        while(width){
            if(!n)bytes.push_back(0);
            bytes.back()|=std::uint8_t(((value>>--width)&1)<<(7-n));
            n=(n+1)%8;
        }
    }
    void ue(unsigned v){
        unsigned width=std::bit_width(v+1);
        bits(0,width-1);bits(v+1,width);
    }
    B finish(std::uint8_t header){
        bits(1);
        B result{header};
        unsigned run=0;
        for(auto b:bytes){
            if(run==2&&b<4){result.push_back(3);run=0;}
            result.push_back(b);run=b?0:run+1;
        }
        return result;
    }
};
B config(bool arithmetic=false){
    Writer s,p;
    s.bits(0x42c00a,24);s.ue(0);s.ue(0);s.ue(2);s.ue(0);s.bits(0);
    s.ue(0);s.ue(0);s.bits(12,4);
    p.ue(0);p.ue(0);p.bits(arithmetic);p.bits(0);
    p.ue(0);p.ue(0);p.ue(0);p.bits(0,3);p.ue(0);p.ue(0);p.ue(0);p.bits(4,3);
    auto seq=s.finish(0x67),pic=p.finish(0x68);
    B result{1,66,192,10,255,225};
    be(result,seq.size(),2);add(result,seq);result.push_back(1);be(result,pic.size(),2);add(result,pic);
    return result;
}
// A single IDR macroblock. Exercise I_PCM (including emulation prevention),
// I_16x16 DC with no AC and I_4x4 DC with an empty coded block pattern.
B sample(unsigned mode,unsigned y=128){
    Writer w;
    w.ue(0);w.ue(2);w.ue(0);w.bits(0,4);w.ue(0);w.bits(0,2);w.ue(0);w.ue(1);
    w.ue(mode);
    if(mode==25){
        while(w.n)w.bits(0);
        for(int i=0;i<384;++i)w.bits(i<256?y:128,8);
    }else if(mode==3){
        w.ue(0);w.ue(0);w.bits(1);
    }else{
        w.bits(65535,16);w.ue(0);w.ue(3);
    }
    auto frame=w.finish(0x65);B payload;be(payload,frame.size());add(payload,frame);return payload;
}
B still(const B& data,const B& cfg=config(),unsigned w=16,unsigned h=16){
    B f=box("ftyp",{'a','v','c','i',0,0,0,0,'m','i','f','1'}),meta(4);
    add(meta,box("pitm",{0,0,0,0,0,1}));
    B i{0,0,0,0,0,1};
    add(i,box("infe",{2,0,0,0,0,1,0,0,'a','v','c','1',0}));
    add(meta,box("iinf",i));
    B loc{1,0,0,0,0x44,0,0,1,0,1,0,1,0,0,0,1};
    be(loc,0);be(loc,data.size());
    add(meta,box("iloc",loc));add(meta,box("idat",data));
    B props=box("ispe",pack({0,w,h}));
    add(props,box("avcC",cfg));add(props,box("pixi",{0,0,0,0,3,8,8,8}));
    B groups=box("ipco",props);
    add(groups,box("ipma",{0,0,0,0,0,0,0,1,0,1,3,129,130,3}));
    add(meta,box("iprp",groups));add(f,box("meta",meta));return f;
}
B sequence(const B& a=sample(25,16),const B& b=sample(25,235),const B& cfg=config(),
           std::uint8_t w=16,std::uint8_t h=16,bool predictive=false,bool reorder=false){
    B f=box("ftyp",{'a','v','c','s',0,0,0,0,'m','s','f','1'});
    unsigned offset=unsigned(f.size())+8;
    B data=a;add(data,b);add(f,box("mdat",data));
    B entry(78);entry[7]=1;entry[25]=w;entry[27]=h;entry[41]=1;
    add(entry,box("avcC",cfg));
    B desc=pack({0,1});add(desc,box("avc1",entry));
    B table=box("stsd",desc);
    add(table,box("stsz",pack({0,0,2,unsigned(a.size()),unsigned(b.size())})));
    add(table,box("stco",pack({0,1,offset})));
    add(table,box("stsc",pack({0,1,1,2,1})));
    add(table,box("stts",pack({0,2,1,100,1,125})));
    if(reorder)add(table,box("ctts",pack({1u<<24,2,1,125,1,unsigned(-100)})));
    if(predictive)add(table,box("stss",pack({0,1,1})));
    B media=box("mdhd",pack({0,0,0,1000,225}));
    add(media,box("hdlr",pack({0,0,0x70696374})));
    add(media,box("minf",box("stbl",table)));
    B movie=box("mvhd",pack({0,0,0,1000,225}));
    add(movie,box("trak",box("mdia",media)));
    add(f,box("moov",movie));return f;
}
#include "stage78_avc.inc"
void test(){
    verify_predictions();
    auto cfg=config(),raw=sample(25,0);
    for(unsigned mode:{0,3,25}){
        auto frame=decode_avc_intra(cfg,sample(mode),16,16,256);
        for(const auto& p:frame.planes){
            check(p.samples.size()==p.width*p.height&&p.width,"AVC dimensions");
            for(auto v:p.samples)check(v==128,"AVC reconstruction");
        }
    }
    reject([&]{decode_avc_intra(cfg,raw,16,16,255);});
    reject([&]{decode_avc_intra(cfg,raw,14,16,256);});
    reject([&]{decode_avc_intra(config(true),raw,16,16,256);});
    for(unsigned i=0;i<cfg.size();++i)reject([&]{decode_avc_intra(std::span(cfg).first(i),raw,16,16,256);});
    for(unsigned i=0;i<raw.size();++i)reject([&]{decode_avc_intra(cfg,std::span(raw).first(i),16,16,256);});
    auto inter=raw;inter[4]=0x41;reject([&]{decode_avc_intra(cfg,inter,16,16,256);});
    auto twice=raw;add(twice,raw);reject([&]{decode_avc_intra(cfg,twice,16,16,256);});
    auto photo=still(sample(25,16)),animation=sequence();
    auto first=decode_image(photo);
    check(first.width==16&&first.height==16&&first.pixels[0]<5,"AVCI display");
    check(decode_image(animation).pixels==first.pixels,"AVCS poster");
    for(int edge:{32,64,96,128,256}){
        auto thumb=decode_thumbnail(photo,edge);
        check(thumb.bitmap.width==16&&thumb.bitmap.pixels==decode_thumbnail(animation,edge).bitmap.pixels,"AVC thumbnail");
    }
    HeifPlayback play(animation);
    check(play.index()==0&&play.delay_ms()==100&&play.image().pixels==first.pixels,"AVCS first sample");
    check(play.advance()&&play.index()==1&&play.delay_ms()==125&&play.image().pixels[0]>250,"AVCS second sample");
    photo[8]='m';photo[9]='p';photo[10]='4';photo[11]='2';
    reject([&]{decode_image(photo);});
    std::vector<unsigned> ids{7,5,7,9,5,7};
    GridJobs jobs(ids);
    check(jobs.first.size()==3&&jobs.next[0]==2&&jobs.next[2]==5&&jobs.next[1]==4,"Repeated grid tile order");
}
}
int main(){
    try{test();std::cout<<"Native AVCI and AVCS, grid mapping and rejection tests passed\n";}
    catch(std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
