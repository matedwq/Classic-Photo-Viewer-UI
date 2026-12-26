#include "benchmark_encode.hpp"
#include "diagnostic.hpp"
#include "jpeg.hpp"
#include "photo_detail.hpp"
#include "heif_detail.hpp"
#include <iterator>
#include "raster_detail.hpp"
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
void zoom(){
    auto bytes=bench::encode::make(0);
    auto full=decode_jpeg_for_display(bytes).image;
    std::shared_ptr<const PhotoDetail> detail;
    auto reduced=open_jpeg_view(bytes,detail,2);
    require(detail&&detail->width==full.width&&detail->height==full.height&&
            reduced.image.width==full.width/2,"index dimensions");
    for(auto x:{0u,1777u,full.width-101})for(auto y:{0u,777u,full.height-59}){
        auto tile=detail->region(x,y,101,59);
        for(unsigned i=0;i<59;++i)
            require(std::equal(tile.pixels.begin()+i*404,tile.pixels.begin()+(i+1)*404,
                               full.pixels.begin()+4*((y+i)*full.width+x)),"JPEG region pixel mismatch");
    }
    bool stopped=false;
    std::stop_source stop;stop.request_stop();
    try{(void)detail->region(0,0,101,59,stop.get_token());}catch(const std::runtime_error&){stopped=true;}
    require(stopped,"JPEG zoom cancellation");
    full={};reduced={};
    // No full-size 800 MB display buffer should be needed for this frame.
    auto huge=thumbnail_fixture::jpeg(16000,12500);
    auto start=std::chrono::steady_clock::now();
    auto overview=open_jpeg_view(huge,detail);
    auto loaded=std::chrono::steady_clock::now();
    require(detail&&detail->width==16000&&detail->height==12500&&overview.reduction>1,"200 MP index");
    auto crop=detail->region(14973,11987,1027,513);
    auto done=std::chrono::steady_clock::now();
    require(crop.width==1027&&crop.height==513,"200 MP edge");
    for(std::size_t i=0;i<crop.pixels.size();++i)
        require(crop.pixels[i]==(i%4==3?255:128),"200 MP detail samples");
    using ms=std::chrono::duration<double,std::milli>;
    std::cout<<"200 MP synthetic overview ms "<<ms(loaded-start).count()
             <<" detail ms "<<ms(done-loaded).count()<<'\n';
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
// Optional real-file replay. The public HEIC is pinned by SHA-256 in the
// stage report. No external fixtures are needed for the standard suite.
int main(int argc,char** argv)try{
    if(argc==2){
        std::ifstream in(argv[1],std::ios::binary);
        Bytes bytes((std::istreambuf_iterator<char>(in)),{});
        bool base=false;
        const auto preview=decode_heif_image_primary(bytes,&base);
        auto grid=heif_overview_detail(bytes,preview);
        require(base&&grid&&grid->width==12240&&grid->height==16320,"200 MP HEIC grid");
        for(auto [x,y]:{std::pair{0u,0u},{11535u,15701u},{6121u,8145u},{476u,511u}}){
            const auto a=grid->region(x,y,705,619),b=grid->region(x,y,288,311);
            require(a.width==705&&a.height==619&&b.width==288&&b.height==311,"HEIC detail size");
            for(unsigned j=0;j<b.height;++j)
                require(std::equal(b.pixels.begin()+j*4*b.width,b.pixels.begin()+(j+1)*4*b.width,
                                   a.pixels.begin()+j*4*a.width),"HEIC detail seams");
        }
        std::cout<<"200 MP HEIC zoom PASS\n";
        return 0;
    }
    stills();png_rows_test();diagnostic_test();zoom();
    std::cout<<"Stage 36 display recovery, thumbnail parity and full diagnostic PASS\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
