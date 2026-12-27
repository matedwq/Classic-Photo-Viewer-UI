#include "artwork_test_zip.hpp"
#include "bmff_track.hpp"
#include "camera_raw.hpp"
#include "image_decode.hpp"
#include "scene.hpp"
#include "thumbnail_decode.hpp"
#include "viewport.hpp"
#include <iostream>
#include <stdexcept>

namespace {
using namespace cpv;
void expect(bool ok,const char* reason){if(!ok)throw std::runtime_error(reason);}
template<class F>void reject(F fn){
    try{fn();}catch(const std::runtime_error&){return;}
    throw std::runtime_error("Invalid fixture accepted");
}
void flif(){
    // FLIF16, grayscale, 1x1, no transforms, single MANIAC leaf.
    // Two plays of a black and a mid-grey frame with unequal delays.
    Bytes b={'F','L','I','F','Q','1',0,0,0,0,4,0,84,0,214,120,94,249,205,40};
    Scene scene=parse_scene(b);
    expect(scene.frames==2 && scene.plays==2 && scene.delay(0)==40 && scene.delay(1)==100,"FLIF timing");
    expect(scene.draw(0,0).pixels==Bytes{0,0,0,255} &&
           scene.draw(1,0).pixels==Bytes{128,128,128,255},"FLIF scanline prediction");
    for(auto edge:{96,128,256,512,1024})
        expect(decode_thumbnail(b,edge).bitmap.pixels==scene.draw(0,0).pixels,"FLIF poster");
    // Independent FLIF16 stream of two generated ramps and a duplicate.
    // Frame 1 changes [3,116). Frame 2 refers to frame 0. CRC covers frame 0.
    Bytes shaped={
        70,76,73,70,81,49,19,7,1,0,0,0,84,0,150,0,214,221,229,166,
        134,157,244,157,255,138,253,43,130,225,223,5,12,218,82,120,98,229,75,138,
        14,10,188,165,39,238,35,71,172,17,11,164,107,144,215,146,137,42,147,139,
        119,113,140,115,134,1,210,22,31,199,18,239,38,169,236,183,199,136,147,9,
        255,110,225,116,5,86,133,54,129,9,167,111,100,195,116,60,165,84,249,131,
        26,134,97,208,189,76,119,0,171,119,203,43,202,16,208,48,78,152,245,34,
        205,28,1,53,149,24,111,170,129,139,241,18,165,157,52,181,101,70,133,133,
        120,143,107,150,110,207,22,43,19,159,139,211,254,128,95,
    };
    auto reuse=parse_scene(shaped);
    expect(reuse.frames==3 && reuse.delay(1)==70 && reuse.delay(2)==100,"FLIF frame count");
    for(unsigned f=0;f<3;++f){
        auto frame=reuse.draw(f,0);
        expect(frame.width==20 && frame.height==8,"FLIF frame geometry");
        for(unsigned i=0;i<160;++i){
            auto value=std::uint8_t(f==1 && i>=3 && i<116 ? 73+7*(i-3) : 17*i);
            for(unsigned c=0;c<4;++c)
                expect(frame.pixels[4*i+c]==(c==3?255:value),"FLIF changed and duplicate frames");
        }
    }
    expect(decode_thumbnail(shaped,128).bitmap.pixels==reuse.draw(0,0).pixels,"FLIF checksummed poster");
    b.resize(14);
    reject([&]{parse_scene(b);});
}
void pdf(){
    auto data=bytes(R"(%PDF-1.6
1 0 obj <</Type/Catalog/Pages 2 0 R>>endobj
2 0 obj <</Type/Pages/Kids[3 0 R]/MediaBox[0 0 64 64]>>endobj
3 0 obj <</Type/Page/Contents 4 0 R/Resources<</Shading<</S 5 0 R>>/ExtGState<</A <</ca 0.5>>>>>> >>endobj
4 0 obj <<>>stream
/A gs /S sh
endstream
endobj
5 0 obj <</ShadingType 3/Coords[32 32 0 32 32 30]/ColorSpace/DeviceGray/Extend[true true]
/Function<</FunctionType 3/Domain[0 1]/Bounds[.5]/Encode[0 1 1 0]/Functions[6 0 R 6 0 R]>>>>endobj
6 0 obj <</FunctionType 2/Domain[0 1]/C0[0]/C1[1]/N 2>>endobj
%%EOF)");
    auto scene=parse_scene(data);
    std::shared_ptr<SvgPage> page;
    auto im=scene.prepare(0,0,&page);
    auto level=[&](unsigned x){return unsigned(im.pixels.at(4*(64*128+2*x)));};
    expect(im.width==128 && level(32)>=125 && level(32)<135 && level(46)>235 &&
           level(62)<135 && level(39)<170,"Radial PDF shading and opacity");
    auto full=viewport::vector_region(*page,{128,128,0,0,128,128},{});
    auto tile=viewport::vector_region(*page,{128,128,27,31,53,59},{});
    for(unsigned y=0;y<tile.height;++y)
        expect(std::equal(tile.pixels.begin()+y*53*4,tile.pixels.begin()+(y+1)*53*4,
                          full.pixels.begin()+((y+31)*128+27)*4),"PDF detail seam");
}
void drawing(){
    auto dxf=bytes("0\nSECTION\n2\nENTITIES\n0\nHATCH\n70\n1\n91\n2\n"
        "92\n2\n72\n0\n73\n1\n93\n4\n10\n0\n20\n0\n10\n8\n20\n0\n10\n8\n20\n8\n10\n0\n20\n8\n"
        "92\n2\n72\n0\n73\n1\n93\n4\n10\n2\n20\n2\n10\n6\n20\n2\n10\n6\n20\n6\n10\n2\n20\n6\n"
        "75\n0\n0\nENDSEC\n0\nEOF\n");
    for(unsigned edge:{96,128,256,512,1024}){
        auto thumb=decode_thumbnail(dxf,edge).bitmap;
        auto row=thumb.pixels.data()+edge*edge*2;
        expect(thumb.width==edge && thumb.height==edge && row[edge/2]==0 && row[2*edge]==255,"DXF hatch island");
    }
    auto note=bytes("0\nSECTION\n2\nENTITIES\n0\nMTEXT\n10\n0\n20\n0\n40\n1\n1\nA\\PB\n0\nENDSEC\n0\nEOF\n");
    auto label=decode_thumbnail(note,128).bitmap;
    expect(std::ranges::count(label.pixels,0)>10,"MTEXT without line entities");
}
void timeline(){
    using namespace cpv::bmff_track;
    auto words=[](std::initializer_list<unsigned> v){Bytes b;for(auto x:v)be(b,x);return b;};
    auto box=[](std::string_view name,Bytes b){
        Bytes t;be(t,unsigned(b.size()+8));add(t,bytes(name));add(t,b);return t;
    };
    auto file=box("ftyp",words({0x6d736631,0,0x6d736631}));
    auto pos=unsigned(file.size()+8);
    add(file,box("mdat",{1,2,3}));
    add(file,box("moov",box("free",{})));
    MediaData data(file);
    auto stbl=box("stsd",words({0,1,8,0x68766331}));
    add(stbl,box("stsz",words({0,1,3})));
    add(stbl,box("stco",words({0,1,pos})));
    add(stbl,box("stsc",words({0,1,1,3,1})));
    add(stbl,box("stts",words({0,1,3,100})));
    auto track=[&](Bytes elst,unsigned duration){
        auto media=box("mdhd",words({0,0,0,1000,300}));
        add(media,box("minf",box("stbl",stbl)));
        auto trak=box("tkhd",words({0,0,0,1,0,duration}));
        add(trak,box("edts",box("elst",elst)));
        return read_track(trak,media,data,1000,true);
    };
    auto reflected=track(words({0,3,50,~0u,65536,300,0,65536,300,0,0xffff0000}),650);
    expect(reflected.order==std::vector<unsigned>{0,1,2,2,1,0} && reflected.delays[0]==150,"HEIF reverse");
    auto cut=track(words({1,1,300,0,65536}),425);
    expect(cut.order==std::vector<unsigned>{0,1,2,0,1} && cut.delays.back()==25 && cut.plays==1,"HEIF cut");
    add(stbl,box("ctts",words({1u<<24,2,1,0x80000000,2,0})));
    expect(track(words({0,1,200,100,65536}),200).order==std::vector<unsigned>{1,2},"Hidden HEVC dependency");
}
void camera(){
    // Two Epson R-D1 strips in reversed physical order with a file gap.
    constexpr unsigned stride=3040/10*16,half=stride*1012,offset=512;
    Bytes b(offset+2*half+16);
    b[0]=b[1]='I';le(b,2,42,2);le(b,4,8);
    auto entry=[&](unsigned i,unsigned tag,unsigned type,unsigned count,unsigned val){
        le(b,i,tag,2);le(b,i+2,type,2);le(b,i+4,count);le(b,i+8,val);
    };
    le(b,8,3,2);
    entry(10,271,2,18,64);entry(22,272,2,5,90);entry(34,330,4,1,128);
    auto make=bytes("SEIKO EPSON CORP."),model=bytes("R-D1");
    std::copy(make.begin(),make.end(),b.begin()+64);
    std::copy(model.begin(),model.end(),b.begin()+90);
    le(b,128,8,2);
    entry(130,256,4,1,3040);entry(142,257,4,1,2024);entry(154,258,3,1,12);
    entry(166,259,3,1,32769);entry(178,262,3,1,32803);entry(190,273,4,2,256);
    entry(202,278,4,1,1012);entry(214,279,4,2,264);
    le(b,256,offset+half+16);le(b,260,offset);le(b,264,half);le(b,268,half);
    b[offset+half+16]=0x41;b[offset]=0x83;
    auto sensor=raw::unpack_camera(b);
    expect(sensor.samples.size()==3040*2024 && sensor.samples[0]==0x410 &&
           sensor.samples[1012*3040]==0x830,"ERF logical strip order");
    le(b,260,offset+half);
    reject([&]{raw::unpack_camera(b);});
}
}
int main()try{
    flif();pdf();drawing();timeline();camera();
    std::cout<<"Stage 44 native tests passed\n";
    return 0;
}catch(const std::exception& ex){std::cerr<<ex.what()<<'\n';return 1;}
