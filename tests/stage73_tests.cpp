#include "animation_rows.hpp"
#include "artwork_test_zip.hpp"
#include "diagnostic.hpp"
#include "image_decode.hpp"
#include "scientific.hpp"
#include "thumbnail_decode.hpp"
#include "thumbnail_rows.hpp"
#include "tiff_fax.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace cpv;
namespace {
void require(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
template<class F> void reject(F fn){
    try{fn();}catch(const science::NoDicomPixels&){throw;}
    catch(const std::runtime_error&){return;}
    throw std::runtime_error("Expected rejection");
}
void medical(){
    Bytes b(128);add(b,bytes("DICM"));
    auto tag=[&](unsigned g,unsigned e,std::string_view vr,Bytes value){
        word(b,g,2);word(b,e,2);add(b,bytes(vr));word(b,unsigned(value.size()),2);add(b,value);
    };
    auto syntax=bytes("1.2.840.10008.1.2.4.70");
    tag(2,16,"UI",syntax);
    tag(8,22,"UI",bytes("1.2.3 "));
    tag(16,16,"PN",bytes("NOT_FOR_REPORT"));
    auto torn=b;torn.pop_back();
    reject([&]{parse_scene(torn);});
    bool absent=false;
    try{parse_scene(b);}catch(const science::NoDicomPixels&){absent=true;}
    require(absent,"Complete non-image DICOM dataset");
    auto path=std::filesystem::current_path()/"stage73-synthetic.dcm";
    {
        std::ofstream output(path,std::ios::binary);
        output.write(reinterpret_cast<const char*>(b.data()),std::streamsize(b.size()));
        require(output.good(),"Synthetic fixture");
    }
    diagnostic::Progress progress;
    auto report=diagnostic::scan({path},progress,diagnostic::Scope::all);
    std::filesystem::remove(path);
    require(report.no_pixels==1&&!report.failed&&!report.thumbnail_failures&&!report.opened&&!report.recovered&&
            report.text.contains("NO_PIXEL_DATA")&&report.text.contains("NOT_APPLICABLE")&&
            !report.text.contains("NOT_FOR_REPORT")&&!report.text.contains("stage73-synthetic"),"DICOM report");
    tag(40,2,"US",{3,0});tag(40,4,"CS",bytes("RGB "));tag(40,6,"US",{1,0});
    tag(40,16,"US",{1,0});tag(40,17,"US",{2,0});
    tag(40,256,"US",{8,0});tag(40,257,"US",{8,0});tag(40,258,"US",{7,0});
    add(b,{224,127,16,0,'O','B',0,0,255,255,255,255,254,255,0,224,0,0,0,0});
    Bytes jpg{255,216},dc(18);dc[1]=1;marker(jpg,196,dc);
    marker(jpg,195,Bytes{8,0,1,0,2,3,'R',17,0,'G',17,0,'B',17,0});
    marker(jpg,218,Bytes{3,'R',0,'G',0,'B',0,1,0,0});add(jpg,{3,255,217});
    if(jpg.size()%2)jpg.push_back(0);
    add(b,{254,255,0,224});word(b,unsigned(jpg.size()));add(b,jpg);
    auto im=decode_image(b);
    require(im.width==2&&im.height==1&&im.pixels==Bytes({128,128,128,255,128,128,128,255}),"RGB SOF3");
    require(decode_thumbnail(b,256).bitmap.pixels==im.pixels,"RGB poster");
    b.pop_back();reject([&]{decode_image(b);});
}
void astronomy(){
    const auto make=[](unsigned w){
        auto xml=bytes("<xisf version='1.0'><Image geometry='2:1:1' sampleFormat='' location='attachment:512:4'>"
            "<FITSKeyword name='BITPIX' value='16'/><FITSKeyword name='NAXIS' value='2'/>"
            "<FITSKeyword name='NAXIS1' value='"+std::to_string(w)+"'/><FITSKeyword name='NAXIS2' value='1'/>"
            "</Image></xisf>");
        auto b=bytes("XISF0100");word(b,unsigned(xml.size()));word(b,0);add(b,xml);b.resize(512);add(b,{0,0,255,255});
        return b;
    };
    auto a=make(2);
    require(decode_image(a).pixels==Bytes({0,0,0,255,255,255,255,255}),"Legacy FITS keywords");
    reject([&]{decode_image(make(3));});
    a.pop_back();reject([&]{decode_image(a);});
    Bytes fits;
    auto unit=[&](std::initializer_list<const char*> cards){
        for(auto c:cards){auto pos=fits.size();add(fits,bytes(c));fits.resize(pos+80,32);}
        fits.resize((fits.size()+2879)/2880*2880,32);
    };
    unit({"SIMPLE  = T","BITPIX  = 8","NAXIS   = 0","END"});
    unit({"XTENSION= 'BINTABLE'","BITPIX  = 8","NAXIS   = 2","NAXIS1  = 8","NAXIS2  = 4",
          "PCOUNT  = 16","GCOUNT  = 1","TTYPE1  = 'COMPRESSED_DATA'","TFORM1  = '1PB'",
          "ZIMAGE  = T","ZBITPIX = 16","ZNAXIS  = 4","ZNAXIS1 = 2","ZNAXIS2 = 1","ZNAXIS3 = 2",
          "ZNAXIS4 = 2","ZTILE4  = 1","ZCMPTYPE= 'RICE_1'","ZVAL2   = 2","END"});
    for(unsigned i=0;i<4;++i){be(fits,4);be(fits,4*i);}
    for(unsigned i=0;i<4;++i)add(fits,{0,uint8_t(2+i),0x18,4});
    auto volume=parse_scene(fits);
    require(volume.pages==4,"4D FITS count");
    for(unsigned i=0;i<4;++i)require(volume.draw(i,0).pixels==Bytes({0,0,0,255,255,255,255,255}),"FITS plane");
    fits.pop_back();reject([&]{parse_scene(fits).draw(3,0);});
}
void posters(){
    // Fractional bands cross both run and worker boundaries.
    constexpr unsigned w=1921,h=1081;
    Image flat{w,h,{}},compact{w,h,{}};
    AnimationRows rows;
    Bytes row(4*w);
    for(unsigned y=0;y<h;){
        unsigned n=std::min(h-y,y==0?371u:4+y%16);
        for(unsigned i=0;i<row.size();++i)row[i]=std::uint8_t((i+73)*37+y);
        require(rows.append_run(row,n,compact),"Compact run");
        for(unsigned i=0;i<n;++i)add(flat.pixels,row);
        y+=n;
    }
    for(bool flip:{false,true})for(unsigned edge:{1u,96u,128u,256u,512u,1024u}){
        ThumbnailRows target(w,h,edge,{},{},flip);
        target.poster(rows);
        auto im=target.finish();
        ScopedDecodePolicy scalar({true,true});
        ThumbnailRows ref(w,h,edge,{},{},flip);
        for(unsigned y=0;y<h;++y)ref.append<4,true>(std::span(flat.pixels).subspan(4*w*y,4*w));
        auto gold=ref.finish();
        require(im.width==gold.width&&im.height==gold.height&&im.has_alpha==gold.has_alpha&&im.pixels==gold.pixels,
                "Poster area weights");
    }
}
void fax(){
    // 8 white pixels and 6 return-to-control EOLs, preceded by long fill.
    std::string bits=std::string(40,'0')+"1"+"10011";
    for(unsigned i=0;i<6;++i)bits+="000000000001";
    Bytes data((bits.size()+7)/8);
    for(unsigned i=0;i<bits.size();++i)if(bits[i]=='1')data[i/8]|=128>>(i%8);
    require(decode_nitf_t4(data,8,1,false)==Bytes{0},"NITF fill");
    reject([&]{decode_tiff_fax(data,8,1,3,0,1);});
    data.pop_back();reject([&]{decode_nitf_t4(data,8,1,false);});
}
}
int main(){
    try{medical();astronomy();posters();fax();return 0;}
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
