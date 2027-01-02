#include "camera_raw.hpp"
#include "camera_codec.hpp"
#include "cr2.hpp"
#include "raw_jpeg.hpp"
#include "image_decode.hpp"
#include "image_properties.hpp"
#include "thumbnail_decode.hpp"
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

namespace {
using namespace cpv;
using Bytes=std::vector<std::uint8_t>;
void check(bool ok,const char* message){
    if(!ok)throw std::runtime_error(message);
}
template<class Test>void reject(Test test){
    try{test();}catch(const std::runtime_error&){return;}
    throw std::runtime_error("Invalid camera sample accepted");
}
void synthetic(){
    {
        constexpr unsigned w=2888,h=2136,pitch=w*10/8;
        Bytes b(pitch*h);
        check(camera_signature(b).empty(),"Flat RAW cannot be identified by length");
        for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x){
            unsigned sample=y<8?31:32+x/4+y%8;
            const unsigned at=x*10/8,word=sample<<(6-x*10%8);
            b[y*pitch+(at^1)]|=std::uint8_t(word>>8);
            b[y*pitch+((at+1)^1)]|=std::uint8_t(word);
        }
        auto s=raw::unpack_camera(b);
        check(s.samples.size()==w*h&&s.samples[8*w+44]==43&&s.samples.back()==760,"CHDK packed 10-bit words");
        check(s.x==44&&s.y==8&&s.w==2840&&s.h==2128,"CHDK active area");
        auto t=decode_thumbnail(b,96);
        check(t.bitmap.width==96&&t.info.path=="camera-bayer-reduced","CHDK reduced thumbnail");
        std::fill_n(b.data(),pitch*4,255);
        check(camera_signature(b).empty(),"Invalid optical black border");
        b.pop_back();
        check(camera_signature(b).empty(),"Truncated flat RAW");
    }
    {
        Bytes b(3370752);
        for(unsigned y=0;y<1368;++y)for(unsigned x=0;x<2464;x+=4){
            auto p=b.data()+2464*y+x;
            p[0]=std::uint8_t(16+y%120);p[2]=std::uint8_t(p[0]+1);
            p[1]=p[3]=128;
        }
        auto s=raw::unpack_camera(b);
        check(s.channels==3&&s.samples[3*1216*32]==4244&&s.samples[0]==1061,"C330 interleaved groups and linear toe");
        check(decode_thumbnail(b,64).bitmap.width==64,"C330 thumbnail");
    }
    {
        raw::Sensor s;
        s.width=s.w=s.right=6;s.height=s.h=s.bottom=6;
        s.channels=1;s.bayer=s.directional=true;s.black={0};s.white.fill(4095);
        s.pattern={0,1,1,2};s.samples.assign(36,4095);
        s.samples[2*6+1]=s.samples[2*6+3]=0;
        s.samples[6+2]=0;
        auto im=raw::render(s);
        check(im.pixels[4*(2*6+2)+1]==0&&im.pixels[4*(2*6+2)+2]==255,"Preserve saturated edge along CFA detail");
    }
    {
        raw::Sensor s;
        s.width=s.height=6;s.bayer=true;s.channels=1;s.black={64};s.white.fill(16383);
        s.pattern={0,1,1,2};
        std::array<std::vector<std::uint16_t>,4> f;
        for(auto& shot:f)for(unsigned i=0;i<36;++i)
            shot.push_back(std::uint16_t(300+100*s.pattern[i%2+2*(i/6%2)]));
        raw::combine_pentax(s,f);
        check(!s.bayer&&s.channels==3&&s.samples.size()==108,"Pentax four exposures");
        for(unsigned i=0;i<108;++i)check(s.samples[i]==300+100*(i%3),"Pentax RGB phase");
        s.channels=1;s.bayer=true;f[2].pop_back();
        reject([&]{raw::combine_pentax(s,f);});
    }
    {
        Bytes file(3160+2864*2152);
        auto put=[&](unsigned pos,unsigned value,unsigned n=2){
            for(unsigned j=0;j<n;++j)file[pos+j]=std::uint8_t(value>>(8*j));
        };
        std::copy_n("KodakCommonInfo Hebe",20,file.begin());
        std::copy_n("RGGB",4,file.begin()+92);std::copy_n("C603",4,file.begin()+728);
        put(84,3160);put(88,2864);put(90,2152);put(680,2864);put(682,2152);
        for(unsigned j=0;j<3;++j)put(100+4*j,65536,4);
        for(unsigned j=0;j<256;++j)put(168+2*j,j*1023/255);
        file[3160]=31;file.back()=255;
        auto s=raw::unpack_camera(file);
        check(s.samples.size()==2864*2152&&s.samples.front()==124&&s.samples.back()==1023,"C603 LUT");
        check(decode_thumbnail(file,96).bitmap.width==96,"C603 thumbnail");
        put(176,5000);reject([&]{raw::unpack_camera(file);});
        file[728]=0;check(camera_signature(file).empty(),"C603 model signature");
    }
    {
        Bytes mdc(512+1482*768);
        mdc[2]=0x21;mdc[3]=4;
        for(unsigned i=0;i<1482;++i)
            if(i<1476||!(i&1))std::fill_n(mdc.data()+512+i*768+1,767,std::uint8_t(50+i%100));
        check(camera_signature(mdc)=="MDC","RD 175 signature");
        auto x=raw::unpack_camera(mdc);
        check(x.width==1534 && x.height==986 && x.samples[0]==268 && x.samples[1]==264 &&
              x.samples[1534]==264 && x.samples[1535]==100 && x.samples.back()==260,"RD 175 CCD fields");
        check(decode_thumbnail(mdc,96).bitmap.width==96,"MDC thumbnail");
        mdc.back()=1;
        check(camera_signature(mdc).empty(),"MDC trailer");
        mdc.pop_back();
        reject([&]{raw::unpack_camera(mdc);});
    }
    {
        // Separate the logical end of the RAW from the bounded TIFF prefix.
        constexpr unsigned w=3088,h=2310,end=512+w*h*3/2;
        Bytes file(end);
        auto put=[&](unsigned pos,unsigned value,unsigned n=4){
            for(unsigned i=0;i<n;++i)file.at(pos+i)=std::uint8_t(value>>(8*i));
        };
        auto item=[&](unsigned pos,unsigned tag,unsigned value,unsigned type=4,unsigned n=1){
            put(pos,tag,2);put(pos+2,type,2);put(pos+4,n);put(pos+8,value);
        };
        auto ascii=[&](unsigned pos,unsigned tag,unsigned offset,std::string_view value){
            std::copy(value.begin(),value.end(),file.begin()+offset);
            item(pos,tag,offset,2,unsigned(value.size()+1));
        };
        put(0,0x002a4949);put(4,8);put(8,7,2);
        ascii(10,271,256,"EASTMAN KODAK COMPANY");
        ascii(22,272,300,"KODAK P712 ZOOM DIGITAL CAMERA");
        item(34,274,6,3);item(46,330,400);item(58,513,end);item(70,514,1000);
        item(82,0xfe00,128);put(128,2,2);
        item(130,0xfa13,w);item(142,0xfa14,h);
        file[512]=0x12;file[513]=0x34;file[514]=0x56;
        auto prefix=std::span(file).first(512);
        auto range=camera_preview_range(prefix,end+1000);
        check(range.format=="KDC"&&range.offset==end&&range.size==1000&&range.orientation==6,"Kodak preview index");
        check(!camera_preview_range(prefix,end+999).size,"Preview exceeds stream");
        item(70,514,0);
        ascii(10,271,256,"NIKON CORPORATION");
        ascii(22,272,300,"NIKON D2H");
        check(!camera_preview_range(prefix,end).pending_directory,"No extra read for a local NEF directory");
        item(46,330,294768);
        check(camera_preview_range(prefix,end).pending_directory==294768,"NEF directory beyond prefix");
        check(!camera_preview_range(prefix,294770).pending_directory,"No truncated NEF directory read");
        item(46,330,400);
        ascii(10,271,256,"EASTMAN KODAK COMPANY");
        ascii(22,272,300,"KODAK P712 ZOOM DIGITAL CAMERA");
        auto image=raw::unpack_camera(file);
        check(image.samples.size()==w*h&&image.samples[0]==0x123&&image.samples[1]==0x456,"Kodak packed RAW");
        file.pop_back();
        reject([&]{(void)raw::unpack_camera(file);});
        item(130,0xfa13,0xffffffff);
        reject([&]{(void)raw::unpack_camera(file);});
    }
    for(std::string_view header:{"IIRO","IIU","FUJIFILMCCD-RAW ","MM","II","0000ftypcrx "}){
        Bytes b(header.begin(),header.end());
        b.resize(128);
        for(auto n:{0u,3u,7u,15u,16u,32u,64u,128u})
            reject([&]{(void)camera_info(std::span(b).first(n));});
    }
    // Two SECI entries, followed by an SECd directory. The APP1 contains
    // IFD0, ExifIFD and a SIGMA MakerNote with TIFF-relative offsets.
    for(bool little:{false,true}){
        Bytes x3f(360);
        auto put=[&](unsigned pos,unsigned value,unsigned n=4,bool le=true){
            for(unsigned j=0;j<n;++j)x3f.at(pos+(le?j:n-1-j))=std::uint8_t(value>>(j*8));
        };
        put(0,0x62564f46);put(4,3<<16);
        put(64,0x69434553);put(72,1);put(76,30);put(80,64);put(84,48);
        put(96,0x69434553);put(104,2);put(108,18);put(112,640);put(116,480);
        put(124,0xffd8ffe1,4,false);put(128,116,2,false);put(130,0x45786966,4,false);
        auto field=[&](unsigned offset,unsigned value,unsigned n=4){put(136+offset,value,n,little);};
        field(0,little?0x4949:0x4d4d,2);field(2,42,2);field(4,8);
        auto entry=[&](unsigned pos,unsigned tag,unsigned value,unsigned type=4,unsigned count=1){
            field(pos,tag,2);field(pos+2,type,2);field(pos+4,count);field(pos+8,value);
        };
        field(8,1,2);entry(10,0x8769,26);
        field(26,1,2);entry(28,0x927c,44,7,40);
        put(180,0x5349474d,4,false);x3f[184]='A';x3f[189]=3;
        field(54,2,2);entry(56,0x1c,96);entry(68,0x1d,4);
        put(232,0xffd8ffd9,4,false);
        put(320,0x64434553);put(328,2);put(332,64);put(336,32);
        put(344,96);put(348,160);put(356,320);
        auto info=camera_info(x3f);
        check(info.sigma_preview.size()==4&&info.sigma_preview.data()==x3f.data()+232,"Sigma preview offset");
        field(64,0xfffffffe);
        check(camera_info(x3f).sigma_preview.empty(),"Sigma preview escapes APP1");
        reject([&]{(void)raw::unpack_camera(x3f);});
    }
    Bytes z2(5869568);
    check(camera_signature(z2).empty(),"Size alone cannot identify a headerless RAW");
    for(auto end:{2934784u,5869568u})
        for(unsigned i=end-424;i<end;++i)z2[i]=std::uint8_t(i%4);
    z2[3]=0x12;z2[2]=0x34;z2[1]=0x56;z2[2934784+3]=0xab;
    const auto z=raw::unpack_camera(z2);
    check(z.samples[0]==0x123&&z.samples[1]==0x456&&z.samples[2288]==0xab0,"MRW field order");
    z2.back()^=1;
    check(camera_signature(z2).empty(),"MRW mismatched field padding");
    Bytes tiff{'I','I',42,0,8,0,0,0,0,0,0,0,0,0};
    tiff.resize(256);
    check(camera_signature(tiff).empty(),"Wrong TIFF dispatch");
    using namespace raw::camera;
    raw::Sensor s;
    s.width=s.w=s.right=32;s.height=s.h=s.bottom=12;
    s.depth=12;s.channels=1;s.black={0};s.white.fill(4095);
    s.samples.resize(s.width*s.height);
    Payload p;
    Bytes blocks(s.samples.size());
    for(unsigned i=0;i<blocks.size();i+=16){
        blocks[i]=10;blocks[i+1]=8;blocks[i+3]=4;
    }
    p.stream=blocks;p.curve={8000,10400,12900,14100};
    sony(s,p);
    check(s.samples[0]==20&&s.samples[1]==20&&s.samples[2]==2,"Sony block");
    p.stream=p.stream.first(16);
    reject([&]{sony(s,p);});
    reject([&]{nikon(s,p);});
    reject([&]{olympus(s,p);});
    reject([&]{pentax(s,p);});
    reject([&]{panasonic(s,p);});
    reject([&]{samsung(s,p);});
    reject([&]{crx(s,p);});
    // DC category 0 for Y0,Y1,Cb,Cr in a single MCU.
    Bytes jpeg{255,216,255,195,0,17,16,0,1,0,2,3,1,33,0,2,17,0,3,17,0,
               255,196,0,20,0,1};
    jpeg.insert(jpeg.end(),16,0);
    jpeg.insert(jpeg.end(),{255,218,0,12,3,1,0,2,0,3,0,1,0,0,15,255,217});
    check(raw::lossless_jpeg(jpeg,4,1,16,false,3,true)==std::vector<std::uint16_t>(4,32768),"Sony 4:2:2");
    reject([&]{(void)raw::lossless_jpeg(jpeg,4,1,16);});
    jpeg.pop_back();
    reject([&]{(void)raw::lossless_jpeg(jpeg,4,1,16,false,3,true);});
    p.version=8;
    reject([&]{panasonic(s,p);});
    p.version=3;p.packing=0x40;p.tile_width=32;s.depth=14;
    reject([&]{crx(s,p);});
    s.bayer=s.half_pitch_x=true;s.pattern={0,1,1,2};
    std::fill(s.samples.begin(),s.samples.end(),4095);
    for(auto orientation:{1u,6u}){
        s.orientation=orientation;
        auto frame=raw::render(s);
        check(frame.width==(orientation==1?32u:24u)&&frame.height==(orientation==1?24u:32u)&&
              frame.pixels.size()==32*24*4&&std::all_of(frame.pixels.begin(),frame.pixels.end(),
              [](auto value){return value==255;}),"Rectangular sensor pixels");
    }
    s.orientation=1;s.half_pitch_x=false;
    s.bayer=s.xtrans=true;
    constexpr std::string_view phase="110112112110201021112110110112021201";
    for(unsigned i=0;i<36;++i)s.mosaic6[i]=phase[i]-'0';
    for(unsigned y=0;y<s.height;++y)for(unsigned x=0;x<s.width;++x)
        s.samples[y*s.width+x]=s.mosaic6[(y%6)*6+x%6]?0:4095;
    auto result=raw::render(s);
    for(unsigned i=0;i<result.pixels.size();i+=4)
        check(!result.pixels[i]&&!result.pixels[i+1]&&result.pixels[i+2]==255&&result.pixels[i+3]==255,"X-Trans phase");
    std::cout<<"Camera RAW signatures, entropy bounds and mosaic PASS\n";
}
using Clock=std::chrono::steady_clock;
long long elapsed(Clock::time_point start){
    return std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-start).count();
}
void probe(const std::filesystem::path& path,const std::string& mode){
    std::ifstream f(path,std::ios::binary|std::ios::ate);
    check(f&&f.tellg()>0&&f.tellg()<=256*1024*1024,"Input");
    Bytes b(static_cast<std::size_t>(f.tellg()));f.seekg(0);
    check(bool(f.read(reinterpret_cast<char*>(b.data()),b.size())),"Read");
    bool canon=has_cr2_signature(b);
    auto format=canon?std::string_view("CR2"):camera_signature(b);
    check(!format.empty(),"Unknown camera");
    auto start=Clock::now();
    RawInfo info=canon?cr2_info(b):static_cast<RawInfo>(camera_info(b));
    std::cout<<format<<' '<<info.width<<' '<<info.height<<' '<<info.preview_width<<' '<<info.preview_height<<' '<<info.orientation;
    if(mode=="meta"){std::cout<<'\n';return;}
    if(mode=="oversize"){
        try{(void)decode_thumbnail(b,256);}
        catch(const ThumbnailError& e){
            check(e.reason()==ThumbnailFailure::budget,"Expected thumbnail budget");
            std::cout<<" budget 0\n";return;
        }
        throw std::runtime_error("Shell budget bypassed");
    }
    if(mode=="thumb"){
        auto thumb=decode_thumbnail(b,256);
        check(thumb.bitmap.width&&thumb.bitmap.height&&thumb.info.format==format,"Thumbnail");
        std::cout<<' '<<thumb.info.path<<' '<<elapsed(start)<<'\n';
        return;
    }
    auto sensor=canon?raw::unpack_cr2(b):raw::unpack_camera(b);
    auto decode=elapsed(start);
    check(sensor.samples.size()==std::size_t(info.width)*info.height*sensor.channels,"Sensor");
    start=Clock::now();
    auto image=raw::render(sensor);
    auto render=elapsed(start);
    check(image.width==(info.orientation>=5?info.crop_height:info.crop_width)&&
          image.height==(info.orientation>=5?info.crop_width:info.crop_height),"Display");
    auto props=inspect_image_properties(b,{},image.width,image.height).copy_all();
    check(props.find(format)!=std::string::npos,"Properties");
    std::cout<<' '<<decode<<' '<<render<<' '<<image.width<<' '<<image.height<<' '<<sensor.x<<' '<<sensor.y<<' '<<sensor.w<<' '<<sensor.h<<'\n';
    if(mode!="render"){
        std::ofstream output(mode,std::ios::binary);
        output.write(reinterpret_cast<const char*>(sensor.samples.data()),sensor.samples.size()*2);
        output.close();check(bool(output),"Write");
    }
}
}
int main(int argc,char** argv)try{
    if(argc==1)synthetic();
    else if(argc==3)probe(argv[1],argv[2]);
    else return 2;
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
