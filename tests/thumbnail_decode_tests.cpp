#include "thumbnail_decode.hpp"
#include "j2k.hpp"
#include "thumbnail_test_fixtures.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <iostream>
#include <stdexcept>
namespace {
unsigned checks=0;
void check(bool v,const char* text){++checks;if(!v)throw std::runtime_error(text);}
template<class F> void reject(F action){try{action();}catch(const std::exception&){++checks;return;}throw std::runtime_error("bad thumbnail accepted");}
template<class F> void reject_budget(F action){
    try{action();}catch(const cpv::ThumbnailError& e){check(e.reason()==cpv::ThumbnailFailure::budget,"decode remains within budget");return;}
    throw std::runtime_error("over-budget thumbnail accepted");
}
using Bytes=thumbnail_fixture::Bytes;
void put(Bytes& b,std::size_t p,std::uint64_t value,unsigned size,bool little){
    for(unsigned i=0;i<size;++i)b[p+(little?i:size-1-i)]=static_cast<std::uint8_t>(value>>(8*i));
}
std::uint64_t get(const Bytes& b,std::size_t p,unsigned size,bool little){
    std::uint64_t value=0;for(unsigned i=0;i<size;++i)value|=std::uint64_t(b[p+(little?i:size-1-i)])<<(8*i);return value;
}
// Authored uncompressed TIFFs: 8x8 primary, 4x4 reduced IFD. The quadrant
// alpha values are 0/128/64/255, and primary/preview encode the same image.
Bytes tiff_pair(unsigned main_alpha,unsigned preview_alpha,bool big=false,bool little=true){
    const unsigned field=big?8:4,count_bytes=big?8:2,entry_bytes=big?20:12,header=big?16:8;
    const unsigned counts[]{11u+(main_alpha!=0),11u+(preview_alpha!=0)};
    const auto aligned=[&](unsigned n){const unsigned a=big?8:2;return (n+a-1)/a*a;};
    const unsigned first=header,second=aligned(first+count_bytes+counts[0]*entry_bytes+field);
    Bytes b(aligned(second+count_bytes+counts[1]*entry_bytes+field));b[0]=b[1]=little?'I':'M';
    put(b,2,big?43:42,2,little);if(big){put(b,4,8,2,little);put(b,8,first,8,little);}else put(b,4,first,4,little);
    constexpr std::array<std::array<unsigned,4>,4> rgba{{{255,0,77,0},{255,0,0,128},{0,255,0,64},{255,255,255,255}}};
    for(unsigned layer=0;layer<2;++layer){
        const unsigned alpha=layer?preview_alpha:main_alpha,w=layer?4:8,spp=alpha?4:3,offset=layer?second:first;
        const auto pixels=static_cast<unsigned>(b.size());
        for(unsigned y=0;y<w;++y)for(unsigned x=0;x<w;++x){
            const auto& color=rgba[(y>=w/2?2:0)+(x>=w/2?1:0)];
            for(unsigned c=0;c<spp;++c)b.push_back(static_cast<std::uint8_t>(c<3&&alpha==1?(color[c]*color[3]+127)/255:color[c]));
        }
        struct Tag{unsigned id,type;std::vector<unsigned> values;};
        std::vector<Tag> tags{{254,4,{layer}},{256,4,{w}},{257,4,{w}},{258,3,std::vector<unsigned>(spp,8)},
            {259,3,{1}},{262,3,{2}},{273,4,{pixels}},{274,3,{1}},{277,3,{spp}},{278,4,{w}},{279,4,{w*w*spp}}};
        if(alpha)tags.push_back({338,3,{alpha}});
        put(b,offset,tags.size(),count_bytes,little);
        for(unsigned i=0;i<tags.size();++i){
            const auto& tag=tags[i];const unsigned p=offset+count_bytes+i*entry_bytes,size=tag.type==3?2:4;
            put(b,p,tag.id,2,little);put(b,p+2,tag.type,2,little);put(b,p+4,tag.values.size(),field,little);
            unsigned value=p+4+field;
            if(tag.values.size()*size>field){value=static_cast<unsigned>(b.size());put(b,p+4+field,value,field,little);b.resize(b.size()+tag.values.size()*size);}
            for(unsigned k=0;k<tag.values.size();++k)put(b,value+k*size,tag.values[k],size,little);
        }
        put(b,offset+count_bytes+tags.size()*entry_bytes,layer?0:second,field,little);
    }
    return b;
}
std::size_t tiff_tag(const Bytes& b,bool primary,unsigned tag){
    const bool little=b[0]=='I',big=get(b,2,2,little)==43;
    const unsigned field=big?8:4,count_bytes=big?8:2,entry_bytes=big?20:12;
    auto p=get(b,big?8:4,field,little);auto count=get(b,p,count_bytes,little);
    if(!primary){p=get(b,p+count_bytes+count*entry_bytes,field,little);count=get(b,p,count_bytes,little);}
    for(unsigned i=0;i<count;++i){const auto entry=p+count_bytes+i*entry_bytes;if(get(b,entry,2,little)==tag)return static_cast<std::size_t>(entry);}
    throw std::runtime_error("test TIFF tag unavailable");
}
Bytes tiff_reference(bool alpha=true){
    const std::array<std::array<unsigned,4>,4> bgra{{{alpha?0u:77u,0,alpha?0u:255u,alpha?0u:255u},
        {0,0,alpha?128u:255u,alpha?128u:255u},{0,alpha?64u:255u,0,alpha?64u:255u},{255,255,255,255}}};
    Bytes out;for(unsigned y=0;y<4;++y)for(unsigned x=0;x<4;++x)
        for(auto value:bgra[(y>=2?2:0)+(x>=2?1:0)])out.push_back(static_cast<std::uint8_t>(value));
    return out;
}
}
int main(){try{
    // Mirror the Explorer IStream contract on all build hosts. An oversized
    // BMP must stop after one signature read, including after the TIFF probe.
    struct Oversized final:cpv::ThumbnailInputStream {
        unsigned calls{};
        bool length(std::uint64_t& size)override{size=65ull*1024*1024;return true;}
        void rewind()override{}
        bool seek(std::uint64_t offset)override{return offset<=16;}
        cpv::ThumbnailReadResult read(std::span<std::uint8_t> out)override{
            ++calls;
            check(out.size()==16,"oversized stream reads a signature only");
            std::fill(out.begin(),out.end(),0);out[0]='B';out[1]='M';
            return {out.size(),false};
        }
    } oversized;
    reject_budget([&]{(void)cpv::decode_thumbnail_stream(oversized,256);});
    check(oversized.calls==1,"oversized stream signature reused");
    using namespace thumbnail_fixture;
    const auto input=bmp();const auto copy=input;
    auto result=cpv::decode_thumbnail(input,1024);
    check(result.bitmap.width==3&&result.bitmap.height==2,"BMP no upscale");
    check(result.info.path=="bmp-native"&&!result.bitmap.has_alpha,"BMP selected native");
    for(std::size_t p=0;p<result.bitmap.pixels.size();p+=4)
        check(result.bitmap.pixels[p]==12&&result.bitmap.pixels[p+1]==34&&result.bitmap.pixels[p+2]==56&&result.bitmap.pixels[p+3]==255,"BMP independent pixels");
    check(input==copy,"source remains immutable");
    const auto rgba=png();result=cpv::decode_thumbnail(rgba,3);
    const Bytes expected{0,0,255,255,0,0,0,0,0,128,0,128,128,128,128,128,0,0,0,255,64,64,0,64};
    check(result.bitmap.pixels==expected&&result.bitmap.has_alpha,"PNG premultiplication and hidden RGB");
    for(unsigned orientation=1;orientation<=8;++orientation){
        result=cpv::decode_thumbnail(jpeg_exif(jpeg(17,9),orientation),17);
        check(result.info.orientation==orientation,"JPEG Exif orientation metadata");
        check(result.bitmap.width==(orientation<5?17u:9u)&&result.bitmap.height==(orientation<5?9u:17u),"JPEG oriented geometry");
    }
    reject([&]{(void)cpv::decode_thumbnail(jpeg_exif(jpeg(17,9),9),17);});
    {
        const auto overview=jpeg(512,256);
        const auto pair=jpeg(2048,1024);
        Bytes withPreview{255,216};
        marker(withPreview,0xe2,Bytes(overview.begin(),overview.begin()+100));
        marker(withPreview,0xe2,Bytes(overview.begin()+100,overview.end()));
        withPreview.insert(withPreview.end(),pair.begin()+2,pair.end());
        auto pano=jpeg_exif(withPreview,1);
        constexpr std::string_view magic="8db42d694ccc418790edff439fe026bf";
        pano.insert(pano.end(),magic.begin(),magic.end());
        auto selected=cpv::decode_thumbnail(pano,512);
        check(selected.info.path=="jpeg-insp-preview"&&selected.info.source_width==2048&&
              selected.bitmap.width==512&&selected.bitmap.height==256,"INSP joined APP2 JPEG");
        check(cpv::decode_thumbnail(pano,1024).info.path=="jpeg-reduced-idct","INSP preview too small");
        pano.pop_back();
        check(cpv::decode_thumbnail(pano,512).info.path=="jpeg-reduced-idct","APP2 requires INSP trailer");
    }
    auto signedExif=jpeg_exif(jpeg(17,9),6);
    signedExif[24]=9; // SLONG instead of SHORT
    check(cpv::decode_thumbnail(signedExif,17).bitmap.width==9,"JPEG signed orientation");
    signedExif[16]=9;signedExif[5]++;signedExif.insert(signedExif.begin()+20,0);
    check(cpv::decode_thumbnail(signedExif,17).bitmap.width==9,"Exif odd directory offset");
    auto emptyExif=jpeg_exif(jpeg(17,9),1);
    // Valid TIFF header, zero entries and no next directory.
    std::fill_n(emptyExif.begin()+20,6,0);
    check(cpv::decode_thumbnail(emptyExif,17).bitmap.width==17,"empty optional JPEG metadata");
    // Grayscale, eight blocks (two bytes) per MCU row.
    auto cut=jpeg(64,64);
    cut.resize(cut.size()-2-9); // three full rows and a half
    for(const Bytes& tail:{Bytes{},Bytes{255},Bytes{255,216},Bytes{255,255,255,1}}){
        auto sample=cut;sample.insert(sample.end(),tail.begin(),tail.end());
        const auto saved=sample;
        auto thumb=cpv::decode_thumbnail(sample,16);
        check(thumb.info.path=="jpeg-partial"&&thumb.info.jpeg_denominator==4&&
              thumb.info.admitted_work_pixels==4096&&thumb.bitmap.width==16&&thumb.bitmap.height==6,
              "partial JPEG uses only complete rows with reduced IDCT");
        check(sample==saved&&thumb.bitmap.pixels==cpv::decode_thumbnail(jpeg(64,24),16).bitmap.pixels,
              "partial source immutable and pixels exact");
    }
    auto rotated=cpv::decode_thumbnail(jpeg_exif(cut,6),16);
    check(rotated.bitmap.width==6&&rotated.bitmap.height==16,"partial JPEG orientation");
    cpv::ThumbnailLimits limited;limited.decode_work_pixels=4095;
    reject_budget([&]{(void)cpv::decode_thumbnail(cut,16,limited);});
    auto noRow=cut;noRow.resize(cut.size()-6);
    reject([&]{(void)cpv::decode_thumbnail(noRow,16);});
    auto noEnd=jpeg(64,64);noEnd.resize(noEnd.size()-2);
    check(cpv::decode_thumbnail(noEnd,16).bitmap.pixels==cpv::decode_thumbnail(jpeg(64,64),16).bitmap.pixels,
          "missing EOI preserves decoded rows");
    auto brokenExif=jpeg_exif(jpeg(128,128),1,cut);
    check(cpv::decode_thumbnail(brokenExif,16).info.path=="jpeg-reduced-idct","incomplete embedded preview skipped");
    auto damaged=jpeg(40,30);
    damaged.insert(damaged.end()-2,{255,215});
    const auto fallback=jpeg_exif(jpeg(80,60),6,damaged,6);
    result=cpv::decode_thumbnail(fallback,32);
    check(result.info.path=="jpeg-reduced-idct"&&result.info.admitted_work_pixels==6000&&
        result.bitmap.height==32,"broken embedded JPEG falls back to oriented primary");
    cpv::ThumbnailLimits tight;tight.decode_work_pixels=5999;
    reject_budget([&]{(void)cpv::decode_thumbnail(fallback,32,tight);});
    {
        Bytes mono{255,216};
        marker(mono,0xc3,Bytes{8,0,2,0,4,1,1,17,0});
        Bytes table(18);table[1]=1;marker(mono,0xc4,table);
        marker(mono,0xda,Bytes{1,1,0,1,0,0});mono.insert(mono.end(),{0,255,217});
        const auto lossless=cpv::decode_thumbnail(mono,256);
        check(lossless.bitmap.width==4&&lossless.bitmap.height==2&&lossless.bitmap.pixels[0]==128,"SOF3 grayscale");
        auto padded=jpeg(3,2);padded.insert(padded.begin()+2,{255,254,0,0});
        check(cpv::decode_thumbnail(padded,256).bitmap.width==3,"empty COM before marker");
        auto os2=input;os2.erase(os2.begin()+30,os2.begin()+54);
        le(os2,2,unsigned(os2.size()));le(os2,10,30);le(os2,14,16);le(os2,22,2);
        check(cpv::decode_thumbnail(os2,256).bitmap.width==3,"OS/2 short header");
        for(unsigned encoding:{4u,5u}){
            auto bytes=input;bytes.resize(54);
            const auto payload=encoding==4?jpeg(3,2):rgba;
            bytes.insert(bytes.end(),payload.begin(),payload.end());
            le(bytes,2,unsigned(bytes.size()));le(bytes,22,2);le(bytes,28,0,2);
            le(bytes,30,encoding);le(bytes,34,unsigned(payload.size()));
            check(cpv::decode_thumbnail(bytes,256).bitmap.pixels==cpv::decode_thumbnail(payload,256).bitmap.pixels,
                  "embedded BMP pixels");
            le(bytes,18,4);
            reject([&]{(void)cpv::decode_thumbnail(bytes,256);});
        }
        for(auto [width,height]:{std::pair{12000,8333},std::pair{16000,12500}}){
            auto huge=cpv::decode_thumbnail(jpeg(width,height),256);
            check(huge.bitmap.width==256&&huge.bitmap.height==(width==16000?200u:178u)&&
                  huge.bitmap.pixels.front()==128,"bounded 100 and 200 MP JPEG");
        }
    }
    auto large=jpeg(8000,6000);const auto start=std::chrono::steady_clock::now();
    result=cpv::decode_thumbnail(large,256);
    const auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    check(result.info.path=="jpeg-reduced-idct"&&result.info.jpeg_denominator==8,"48 MP native reduced path");
    check(result.info.decoded_width==1000&&result.info.decoded_height==750,"48 MP avoids full raster");
    check(result.bitmap.width==256&&result.bitmap.height==192,"48 MP output aspect");
    for(std::size_t p=0;p<result.bitmap.pixels.size();p+=4)
        check(result.bitmap.pixels[p]==128&&result.bitmap.pixels[p+1]==128&&result.bitmap.pixels[p+2]==128&&result.bitmap.pixels[p+3]==255,"48 MP independently constant raster");
    const auto preview=jpeg(400,300);
    const auto preview_source=jpeg_exif(large,1,preview);
    result=cpv::decode_thumbnail(preview_source,256);
    check(result.info.path=="jpeg-exif-preview"&&result.info.admitted_work_pixels==120000,"validated suitable JPEG preview");
    result=cpv::decode_thumbnail(jpeg_exif(large,1,jpeg(400,200)),256);
    check(result.info.path=="jpeg-reduced-idct","cropped/aspect-mismatched preview not selected");
    result=cpv::decode_thumbnail(jpeg_exif(large,1,jpeg(40,30)),256);
    check(result.info.path=="jpeg-reduced-idct","undersized preview not selected");
    for(bool big:{false,true})for(bool little:{false,true}){
        for(unsigned alpha:{1u,2u}){
            const auto tiff=tiff_pair(2,alpha,big,little),original=tiff;
            const auto thumbnail=cpv::decode_thumbnail(tiff,4);
            check(thumbnail.info.path=="tiff-reduced-ifd"&&thumbnail.info.decoded_width==4&&thumbnail.info.admitted_work_pixels==16,"valid TIFF alpha preview selected");
            check(thumbnail.bitmap.has_alpha&&thumbnail.bitmap.pixels==tiff_reference(),"associated/unassociated TIFF semantic alpha");
            check(tiff==original,"TIFF selection does not rewrite source");
        }
        const auto opaque=tiff_pair(2,0,big,little);
        auto thumbnail=cpv::decode_thumbnail(opaque,4);
        check(thumbnail.info.path=="tiff-native"&&thumbnail.info.decoded_width==8&&thumbnail.info.admitted_work_pixels==64,"opaque TIFF preview cannot replace alpha primary");
        check(thumbnail.bitmap.has_alpha&&thumbnail.bitmap.pixels==tiff_reference(),"TIFF fallback preserves exact alpha");
        thumbnail=cpv::decode_thumbnail(tiff_pair(0,2,big,little),4);
        check(thumbnail.info.path=="tiff-native"&&!thumbnail.bitmap.has_alpha&&thumbnail.bitmap.pixels==tiff_reference(false),"alpha TIFF preview cannot invent primary transparency");
        auto cap=cpv::ThumbnailLimits{};cap.source_pixels=63;
        reject_budget([&]{(void)cpv::decode_thumbnail(opaque,4,cap);});
        thumbnail=cpv::decode_thumbnail(tiff_pair(2,2,big,little),4,cap);
        check(thumbnail.info.path=="tiff-reduced-ifd"&&thumbnail.bitmap.pixels==tiff_reference(),"compatible preview avoids over-budget primary");
        for(unsigned mutation=0;mutation<8;++mutation){
            auto broken=tiff_pair(2,2,big,little);const unsigned field=big?8:4;
            const auto extra=tiff_tag(broken,false,338);
            if(mutation==0)put(broken,extra+2,4,2,little); // ExtraSamples must be SHORT
            if(mutation==1)put(broken,extra+4,2,field,little); // exactly one alpha sample
            if(mutation==2)put(broken,extra+4+field,0,2,little); // unspecified extra is not alpha
            if(mutation==3)put(broken,extra+4+field,3,2,little); // reserved alpha interpretation
            if(mutation==4)put(broken,tiff_tag(broken,false,277)+4+field,3,2,little);
            if(mutation==5)put(broken,tiff_tag(broken,false,258)+4,3,field,little);
            if(mutation==6)put(broken,tiff_tag(broken,false,258)+2,13,2,little);
            if(mutation==7)put(broken,tiff_tag(broken,false,274),339,2,little); // bad SampleFormat count
            thumbnail=cpv::decode_thumbnail(broken,4);
            check(thumbnail.info.path=="tiff-native"&&thumbnail.bitmap.pixels==tiff_reference(),"malformed TIFF preview alpha falls back without loss");
            reject_budget([&]{(void)cpv::decode_thumbnail(broken,4,cap);});
        }
        auto broken=tiff_pair(2,2,big,little);
        put(broken,tiff_tag(broken,true,338)+4+(big?8:4),0,2,little);
        reject([&]{(void)cpv::decode_thumbnail(broken,4);});
    }
    // Independently encoded lossless grayscale ramp, 9 by 7, three resolutions.
    Bytes jp2{
        0,0,0,12,106,80,32,32,13,10,135,10,0,0,0,20,102,116,121,112,
        106,112,50,32,0,0,0,0,106,112,50,32,0,0,0,45,106,112,50,104,
        0,0,0,22,105,104,100,114,0,0,0,7,0,0,0,9,0,1,7,7,
        0,0,0,0,0,15,99,111,108,114,1,0,0,0,0,0,17,0,0,0,
        153,106,112,50,99,255,79,255,81,0,41,0,0,0,0,0,9,0,0,0,
        7,0,0,0,0,0,0,0,0,0,0,0,9,0,0,0,7,0,0,0,
        0,0,0,0,0,0,1,7,1,1,255,82,0,12,0,0,0,1,0,2,
        4,4,0,1,255,92,0,10,64,64,72,72,80,72,72,80,255,100,0,37,
        0,1,67,114,101,97,116,101,100,32,98,121,32,79,112,101,110,74,80,69,
        71,32,118,101,114,115,105,111,110,32,50,46,53,46,52,255,144,0,10,0,
        0,0,0,0,33,0,1,255,147,223,128,56,7,200,18,98,144,132,191,163,
        237,4,0,11,59,119,228,128,255,217
    };
    auto wavelet=cpv::decode_thumbnail(jp2,16);
    check(wavelet.info.path=="j2k-wavelet"&&wavelet.bitmap.width==9&&wavelet.bitmap.height==7,"JP2 thumbnail");
    for(unsigned i=0;i<63;++i)for(unsigned j=0;j<4;++j)
        check(wavelet.bitmap.pixels[4*i+j]==(j==3?255:i*4),"lossless JPEG 2000 ramp");
    for(unsigned progression:{3u,4u}){
        auto variant=jp2;
        auto cod=variant.begin()+130;
        check(cod!=variant.end()&&cod[0]==255&&cod[1]==82,"COD location");
        cod[5]=static_cast<std::uint8_t>(progression);
        check(cpv::decode_thumbnail(variant,16).bitmap.pixels==wavelet.bitmap.pixels,"JP2 PCRL/CPRL");
    }
    auto codestream=std::span(jp2).subspan(85);
    check(cpv::decode_thumbnail(codestream,16).bitmap.pixels==wavelet.bitmap.pixels,"J2K parity");
    check(cpv::decode_thumbnail(codestream,4).info.decoded_width==5,"J2K wavelet reduction");
    // Strict decoding requires the entire JP2. The final eleven cuts leave at
    // least one complete resolution inside the last, physically short jp2c.
    for(std::size_t n=0;n<jp2.size();++n){
        const auto prefix=std::span(jp2).first(n);
        reject([&]{(void)cpv::decode_j2k(prefix);});
        if(jp2.size()-n>11){
            reject([&]{(void)cpv::decode_thumbnail(prefix,16);});
            continue;
        }
        const auto recovered=cpv::decode_thumbnail(prefix,16);
        const auto& bitmap=recovered.bitmap;
        const auto intact=cpv::decode_j2k(jp2,bitmap.width);
        check(recovered.info.path=="j2k-partial"&&bitmap.width&&bitmap.height&&
              intact.width==bitmap.width&&intact.height==bitmap.height&&
              bitmap.pixels==intact.pixels,"JP2 complete resolution before EOF");
        check((bitmap.width==9)==(jp2.size()-n<=2),"JP2 full resolution only after last codeblock");
    }
    auto narrow=cpv::ThumbnailLimits{};narrow.jpeg_coded_pixels=100;
    reject([&]{(void)cpv::decode_thumbnail(large,256,narrow);});
    narrow={};narrow.decode_work_pixels=47'999'999;
    reject([&]{(void)cpv::decode_thumbnail(large,256,narrow);});
    reject([&]{(void)cpv::decode_thumbnail(Bytes{},256);});
    reject([&]{(void)cpv::decode_thumbnail(input,0);});
    auto partial=cpv::decode_thumbnail(std::span(rgba).first(rgba.size()-12),3);
    check(partial.info.path=="png-partial"&&partial.bitmap.pixels==expected,"missing IEND preview");
    // Without an IDAT payload there cannot be even one complete row.
    for(std::size_t n=0;n<=41;++n)
        reject([&]{(void)cpv::decode_thumbnail(std::span(rgba).first(n),3);});
    auto hostile=input;le(hostile,18,65535);le(hostile,22,65535);
    reject([&]{(void)cpv::decode_thumbnail(hostile,256);});
    bool cancelled=true;const cpv::ThumbnailCancellation cancel{[](void* p)noexcept{return *static_cast<bool*>(p);},&cancelled};
    reject([&]{(void)cpv::decode_thumbnail(input,3,{},cancel);});
    std::cout<<"Thumbnail decode: "<<checks<<" checks PASS; 48 MP constant sequential JPEG reduced extraction "<<ms<<" ms (local single measurement, not a performance gate)\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
