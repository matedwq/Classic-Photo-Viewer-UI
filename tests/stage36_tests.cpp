#include "benchmark_encode.hpp"
#include "diagnostic.hpp"
#include "jpeg.hpp"
#include "png.hpp"
#include "thumbnail_decode.hpp"
#include "thumbnail_test_fixtures.hpp"
#include "tiff.hpp"
#include "webp_container.hpp"
#include <chrono>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {
using namespace cpv;
using thumbnail_fixture::Bytes;
using thumbnail_fixture::le;
void require(bool ok,const char* why){
    if(!ok)throw std::runtime_error(why);
}
void same(const ThumbnailBitmap& a,const ThumbnailBitmap& b){
    require(a.width==b.width&&a.height==b.height&&a.has_alpha==b.has_alpha&&a.pixels==b.pixels,"thumbnail mismatch");
}
void stills(){
    const auto original=thumbnail_fixture::jpeg(1024,256);
    auto j=original;
    j.insert(j.begin()+2,{255,1});
    require(decode_jpeg_for_display(j).image.pixels==decode_jpeg(original).pixels,"TEM header");
    same(decode_thumbnail(j,128).bitmap,decode_thumbnail(original,128).bitmap);
    auto p=thumbnail_fixture::png();
    Bytes meta;
    thumbnail_fixture::chunk(meta,"tEXt",Bytes(70000,97));
    meta.back()^=1;
    auto damaged=p;
    damaged.insert(damaged.begin()+33,meta.begin(),meta.end());
    auto d=decode_png_for_display(damaged);
    require(d.partial&&d.image.pixels==decode_png(p).pixels,"text CRC recovery");
    same(decode_thumbnail(p,2).bitmap,decode_thumbnail(damaged,2).bitmap);

    auto webp=Bytes{'R','I','F','F',24,0,0,0,'W','E','B','P','V','P','8',' ',11,0,0,0,
                    0x30,0,0,0x9d,1,0x2a,17,0,19,0,0};
    for(unsigned length:{24,23}){
        webp[4]=static_cast<unsigned char>(length);
        auto w=parse_webp_for_display(webp,true);
        require(w.width==17&&w.height==19&&w.frames[0].image.size==11,"WebP odd payload");
        bool strict=false;
        try{(void)parse_webp(webp);}catch(const std::runtime_error&){strict=true;}
        require(strict,"strict RIFF validation");
    }

    // A whole 2 by 2 grayscale PackBits strip with no RowsPerStrip value.
    Bytes t(8+2+9*12+4,0);
    t[0]=t[1]='I';le(t,2,42,2);le(t,4,8);le(t,8,9,2);
    unsigned pos=10;
    auto tag=[&](unsigned id,unsigned val){
        le(t,pos,id,2);le(t,pos+2,4,2);le(t,pos+4,1);le(t,pos+8,val);pos+=12;
    };
    tag(256,2);tag(257,2);tag(258,8);tag(259,32773);tag(262,1);
    tag(273,unsigned(t.size()));tag(277,1);tag(278,0);tag(279,6);
    t.insert(t.end(),{1,0,255,1,255,0});
    auto fixed=t;le(fixed,10+7*12+8,2);
    require(decode_tiff(t).pixels==decode_tiff(fixed).pixels,"TIFF single strip");
    same(decode_thumbnail(t,2).bitmap,decode_thumbnail(fixed,2).bitmap);
}
void png_rows_test(){
    for(unsigned id:{3,4}){
        auto b=bench::encode::make(id);
        auto ref=decode_png(b);
        for(unsigned edge:{96,128,256,512,1024}){
            auto actual=decode_thumbnail(b,edge);
            same(actual.bitmap,make_thumbnail(ref,edge));
        }
    }
}
void diagnostic_test(){
    namespace fs=std::filesystem;
    auto name="PRIVATE_TEST_"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    fs::path file=fs::temp_directory_path()/(name+".gif");
    auto data=bench::encode::make(13);
    std::ofstream out(file,std::ios::binary);
    out.write(reinterpret_cast<const char*>(data.data()),data.size());out.close();
    require(bool(out),"test input");
    struct Cleanup { fs::path path;~Cleanup(){std::error_code e;fs::remove(path,e);} } cleanup{file};
    diagnostic::Progress progress;
    auto result=diagnostic::scan({file},progress,diagnostic::Scope::all);
    auto& s=result.text;
    require(result.opened==1&&result.thumbnail_failures==0&&s.contains("Full check: OK")&&
            s.contains("Unit: FRAME")&&s.contains("Checked: 12\r\n")&&!s.contains("PRIVATE"),"GIF full report");
}
}
int main()try{
    stills();png_rows_test();diagnostic_test();
    std::cout<<"Stage 36 display recovery, thumbnail parity and full diagnostic PASS\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
