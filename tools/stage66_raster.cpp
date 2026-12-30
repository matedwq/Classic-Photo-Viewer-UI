// Paired Apple silicon measurements. Generate all inputs before timing.
// Compile this same file against both revisions. CPV-2 and CPV-3 are unchanged.
#include "media.hpp"
#include "gif.hpp"
#include "apng.hpp"
#include "deflate.hpp"
#include "../tests/thumbnail_test_fixtures.hpp"
#include <chrono>
#include <iostream>
#include <array>
#include <string>
namespace {
using namespace thumbnail_fixture;
using namespace cpv;
constexpr unsigned w=1280,h=720,frames=8;
Bytes gif(){
    Bytes b{'G','I','F','8','9','a',0,0,0,0,0xf3,0,0};
    le(b,6,w,2);le(b,8,h,2);
    for(unsigned j=0;j<16;++j)b.insert(b.end(),{std::uint8_t(j*17),std::uint8_t(j*15),std::uint8_t(255-13*j)});
    std::array<unsigned,4096*16> dict{};
    for(unsigned f=0;f<frames;++f){
        b.insert(b.end(),{33,249,4,4,5,0,0,0,44,0,0,0,0,0,0,0,0,0,4});
        le(b,b.size()-6,w,2);le(b,b.size()-4,h,2);
        Bytes payload;
        unsigned acc=0,n=0,width=5,next=18;
        auto emit=[&](unsigned v){
            acc|=v<<n;n+=width;
            while(n>=8){payload.push_back(std::uint8_t(acc));acc>>=8;n-=8;}
        };
        auto clear=[&]{emit(16);width=5;next=18;dict.fill(0);};
        clear();
        unsigned prev=4096;
        for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x){
            unsigned v=((x+11*f)/35+y/27+f)&15;
            if(prev==4096){prev=v;continue;}
            auto& code=dict[16*prev+v];
            if(code){prev=code;continue;}
            emit(prev);
            if(next==(1u<<width)&&width<12)++width;
            if(next<4096)code=next++;else clear();
            prev=v;
        }
        emit(prev);
        if(next==(1u<<width)&&width<12)++width;
        emit(17);if(n)payload.push_back(std::uint8_t(acc));
        for(std::size_t i=0;i<payload.size();){
            auto len=std::min<std::size_t>(255,payload.size()-i);
            b.push_back(std::uint8_t(len));b.insert(b.end(),payload.begin()+i,payload.begin()+i+len);i+=len;
        }
        b.push_back(0);
    }
    b.push_back(59);return b;
}
Bytes png(bool motion){
    Bytes b{137,80,78,71,13,10,26,10},header;
    be(header,w);be(header,h);header.insert(header.end(),{8,6,0,0,0});chunk(b,"IHDR",header);
    unsigned seq=0;
    if(motion){Bytes anim;be(anim,frames);be(anim,0);chunk(b,"acTL",anim);}
    Bytes row((4*w+1)*h);
    for(unsigned f=0;f<(motion?frames:1);++f){
        if(motion){
            Bytes control;be(control,seq++);be(control,w);be(control,h);
            be(control,0);be(control,0);control.insert(control.end(),{0,1,0,20,0,0});
            chunk(b,"fcTL",control);
        }
        for(unsigned y=0;y<h;++y){
            auto* p=row.data()+(4*w+1)*y;
            *p++=1;
            for(unsigned x=0;x<w;++x){
                *p++=std::uint8_t(x?0:32+y/30);
                *p++=std::uint8_t(x?0:120+f);
                *p++=std::uint8_t(x==83+f?127:0);
                *p++=std::uint8_t(x?0:255);
            }
        }
        auto z=deflate::encode_zlib(row,3,motion?deflate::BlockMode::dynamic:deflate::BlockMode::stored);
        if(!f)chunk(b,"IDAT",z);
        else{Bytes part;be(part,seq++);part.insert(part.end(),z.begin(),z.end());chunk(b,"fdAT",part);}
    }
    chunk(b,"IEND",{});return b;
}
struct Check {
    std::uint64_t value=0;
    void add(const Bytes& data){
        for(auto v:data)value=value*131+v;
    }
    void operator()(const ThumbnailBitmap& t){add(t.pixels);value+=t.width*13+t.height+t.has_alpha;}
    void operator()(const Gif& g){
        if(g.frames.size()!=frames)throw std::runtime_error("GIF frames");
        for(const auto& f:g.frames){
            add(f.image.pixels);add(f.indices);
            for(auto c:f.palette)for(auto v:c)value=value*131+v;
            value+=f.delay_cs;
        }
    }
    void operator()(const Apng& a){
        if(a.frames.size()!=frames)throw std::runtime_error("APNG frames");
        for(const auto& f:a.frames){add(f.image.pixels);value+=f.delay_num*1000+f.delay_den;}
    }
};
template<class F> void time_case(const char* name,F fn){
    using Clock=std::chrono::steady_clock;
    std::array<double,11> times{};
    std::uint64_t ref=0;
    for(unsigned i=0;i<=times.size();++i){
        auto start=Clock::now();
        auto result=fn();
        auto elapsed=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
        Check hash;hash(result);
        if(i==0)ref=hash.value;
        else{
            if(!ref||ref!=hash.value)throw std::runtime_error("Inconsistent output");
            times[i-1]=elapsed;
        }
    }
    std::sort(times.begin(),times.end());
    std::cout<<name<<' '<<ref<<' '<<times[5]<<'\n';
}
}
int main()try{
    auto a=png(true),g=gif(),photo=png(false);
    std::string path="stage66-cache-input.png";
    std::ofstream file(path,std::ios::binary);
    file.write(reinterpret_cast<const char*>(photo.data()),std::streamsize(photo.size()));file.close();
    if(!file)return 2;
    auto image=cpv::decode_png(photo);
    time_case("bands",[&]{return cpv::make_thumbnail(image,256);});
    time_case("warm",[&]{return cpv::mac::thumbnail(path,256);});
    time_case("gif",[&]{return cpv::decode_gif(g);});
    time_case("apng",[&]{return cpv::decode_apng(a);});
    std::filesystem::remove(path);
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
