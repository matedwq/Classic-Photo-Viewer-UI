#include "tiff_metadata.hpp"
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
int main(){try{
    unsigned cases=0;
    for(bool little:{false,true})for(bool big:{false,true}){
        Fixture f(little,big);
        auto exif=f.dir({f.number(34855,100),f.rat(33434,2,500),f.rat(33437,28,10),f.rat(37386,50,1),
            f.rat(37380,0xffffffffu,1,true),f.number(37385,0),f.number(41987,0),f.ascii(42036,"Lens 50"),
            f.ascii(42033,"Serial 1"),f.ascii(36867,"2026:12:11 14:30:00"),f.ascii(37521,"123"),f.ascii(36881,"+05:00"),
            f.ascii(36868,"2024:02:29 00:00:00"),f.rat(37379,0,1,true),f.rat(37382,1,0)});
        auto second=f.dir({f.ascii(271,"Not the primary camera")});
        auto root=f.dir({f.number(256,4000,big?16:4),f.number(257,3000,4),
            {258,3,3,f.nums({16,16,16},2)},f.number(277,3),f.number(259,5),f.number(262,2),
            f.number(274,6),f.rat(282,300,1),f.rat(283,300,1),f.number(296,2),
            f.ascii(271,"Camera Co"),f.ascii(272,"Model X"),f.ascii(305,"Software X"),
            f.ascii(306,"2026:12:11 12:00:00"),f.number(34665,exif,big?18:4)},second);
        f.root(root);
        ImageProperties p;inspect_tiff_metadata(p,f.b,true,3000,4000);
        require(value(p,F::source_resolution)=="4000 x 3000"&&value(p,F::bit_depth)=="16 bits per sample"&&value(p,F::codec)=="LZW"&&value(p,F::compression)=="Lossless","TIFF storage");
        require(value(p,F::page_count)=="2"&&value(p,F::alpha)=="None"&&value(p,F::orientation)=="Right-top"&&value(p,F::dpi)=="300 x 300","TIFF geometry");
        require(value(p,F::make)=="Camera Co"&&value(p,F::model)=="Model X"&&value(p,F::iso)=="100"&&value(p,F::exposure)=="1/250 s"&&value(p,F::aperture)=="f/2.8"&&value(p,F::focal_length)=="50 mm","camera fields");
        require(value(p,F::exposure_bias)=="-1 EV"&&value(p,F::brightness)=="0 APEX"&&value(p,F::flash)=="Did not fire"&&value(p,F::white_balance)=="Auto"&&value(p,F::subject_distance).empty(),"zero signed invalid");
        require(value(p,F::capture_date)=="2026-12-11 14:30:00.123 +05:00"&&value(p,F::digitized_date)=="2024-02-29 00:00:00"&&value(p,F::metadata_modified)=="2026-12-11 12:00:00","dates");
        auto q=inspect_image_properties(f.b,{"x.jpg","","","","",f.b.size()},3000,4000);
        require(value(q,F::format)==(big?"BigTIFF":"TIFF")&&value(q,F::make)=="Camera Co","dispatcher");
        ImageProperties embedded;embedded.add(F::codec,"JPEG");inspect_tiff_metadata(embedded,f.b);
        require(value(embedded,F::codec)=="JPEG"&&value(embedded,F::source_resolution).empty()&&value(embedded,F::bit_depth).empty()&&value(embedded,F::make)=="Camera Co","embedded precedence");
        ++cases;
        for(std::size_t n=0;n<f.b.size();++n){ImageProperties truncated;inspect_tiff_metadata(truncated,std::span<const std::uint8_t>(f.b).first(n),true);++cases;}
        // Cyclic page chain, must preserve first image fields but omit page count.
        f.put(second+f.cb+f.entry,root,f.field);
        ImageProperties cyclic;inspect_tiff_metadata(cyclic,f.b,true);
        require(value(cyclic,F::page_count).empty()&&value(cyclic,F::make)=="Camera Co","cycle");++cases;
        // Root points at itself as ExifIFD.
        f.put(root+f.cb+14*f.entry+4+f.field,root,f.field);
        ImageProperties self;inspect_tiff_metadata(self,f.b,true);
        require(value(self,F::iso).empty(),"Exif cycle");++cases;
        // Overflow/out-of-bounds root offset.
        f.root(big?~U(0):0xffffffffu);
        ImageProperties bad;inspect_tiff_metadata(bad,f.b,true);require(bad.sections().empty(),"bad offset");++cases;
    }
    Fixture d(true,false);
    auto root=d.dir({d.ascii(271,"A"),d.ascii(271,"B"),d.ascii(272,"Model"),d.rat(37380,1,0,true),d.ascii(305,"Non\nASCII")});
    d.root(root);ImageProperties p;inspect_tiff_metadata(p,d.b,true);
    require(value(p,F::make).empty()&&value(p,F::model)=="Model"&&value(p,F::exposure_bias).empty()&&value(p,F::software).empty(),"duplicate and malformed omitted");
    Fixture e(true,false);auto x=e.dir({e.ascii(36867,"2025:02:29 12:00:00"),e.ascii(36868,"2024:02:29 12:00:00"),e.ascii(36882,"+99:99")});e.root(e.dir({e.number(34665,x,4)}));
    ImageProperties dates;inspect_tiff_metadata(dates,e.b);
    require(value(dates,F::capture_date).empty()&&value(dates,F::digitized_date)=="2024-02-29 12:00:00","invalid date and zone");

    // Standard extended tags, both byte orders and classic/BigTIFF.
    for(bool little:{false,true})for(bool big:{false,true}){
        Fixture f(little,big);
        auto io=f.dir({f.ascii(1,"R98"),{2,7,4,{'0','1','0','0'}}});
        auto ex=f.dir({f.rat(37377,3,1,true),f.rat(37378,4,1),f.number(37385,95),
            f.rat(41483,0,1),f.rat(41493,200,1),f.rat(41486,6000,1),f.rat(41487,4000,1),f.number(41488,3),
            f.number(41996,1),f.number(41991,0),f.number(41985,0),
            {41728,7,1,{3}},{41729,7,1,{1}},f.number(40965,io,big?18:4),
            {37500,7,12,{'U','n','k','n','o','w','n',' ','n','o','t','e'}}});
        f.root(f.dir({f.ascii(271,"Fixture"),f.number(34665,ex,big?18:4)}));
        ImageProperties p;inspect_tiff_metadata(p,f.b);
        require(value(p,F::exposure)=="~0.125 s (APEX)"&&value(p,F::aperture)=="~f/4 (APEX)","APEX fallback");
        require(value(p,F::flash)=="Fired"&&value(p,F::flash_mode)=="Auto"&&value(p,F::flash_return)=="Detected"&&
            value(p,F::flash_function)=="Present"&&value(p,F::red_eye)=="Yes","flash flags");
        require(value(p,F::flash_energy)=="0 BCPS"&&value(p,F::exposure_index)=="200"&&value(p,F::focal_plane_resolution)=="6000 x 4000 pixels/cm","capture measurements");
        require(value(p,F::subject_distance_range)=="Macro"&&value(p,F::gain_control)=="None"&&value(p,F::custom_rendered)=="Normal process","zero enums");
        require(value(p,F::file_source)=="Digital still camera"&&value(p,F::scene_type)=="Directly photographed"&&
            value(p,F::interoperability_index)=="R98"&&value(p,F::interoperability_version)=="0100","interop");
        ++cases;
        for(std::size_t n=0;n<f.b.size();++n){ImageProperties truncated;inspect_tiff_metadata(truncated,std::span<const std::uint8_t>(f.b).first(n));++cases;}
        // The ExifIFD must never be reinterpreted as its own interop IFD.
        f.put(ex+f.cb+13*f.entry+4+f.field,ex,f.field);
        ImageProperties cyclic;inspect_tiff_metadata(cyclic,f.b);
        require(value(cyclic,F::interoperability_index).empty()&&value(cyclic,F::interoperability_version).empty()&&value(cyclic,F::exposure_index)=="200","interop cycle");
        ++cases;
    }
    Fixture bad(true,false);
    auto io=bad.dir({bad.ascii(1,"R98"),bad.ascii(1,"R03"),{2,7,4,{'0','x','0','0'}}});
    auto ex=bad.dir({bad.rat(33434,1,250),bad.rat(33437,28,10),bad.rat(37377,3,1,true),bad.rat(37378,4,1),
        bad.number(37385,127),bad.rat(41483,1,0),bad.rat(41493,0,1),bad.rat(41486,10,1),bad.rat(41487,10,1),bad.number(41488,1),
        bad.number(41996,0),bad.number(41991,0,4),bad.number(41985,99),{41728,1,1,{3}},{41729,7,2,{1,1}},bad.number(40965,io,4)});
    bad.root(bad.dir({bad.number(34665,ex,4)}));
    ImageProperties omitted;inspect_tiff_metadata(omitted,bad.b);
    require(value(omitted,F::exposure)=="1/250 s"&&value(omitted,F::aperture)=="f/2.8","direct values win");
    for(auto field:{F::flash_mode,F::flash_return,F::flash_function,F::red_eye,F::flash_energy,F::exposure_index,F::focal_plane_resolution,F::subject_distance_range,F::gain_control,F::custom_rendered,F::file_source,F::scene_type,F::interoperability_index,F::interoperability_version})
        require(value(omitted,field).empty(),"invalid extended value omitted");
    ++cases;

    // Canon note offsets are relative to the enclosing TIFF, not to note.
    // Independently construct entries and verify strict omission/precedence.
    for(bool little:{false,true}){
        Fixture f(little,false);
        auto note=f.dir({f.ascii(7,"Firmware Version 1.2.3"),f.ascii(9,"ABC"),
            f.ascii(0x95,"Fixture lens"),f.ascii(0x99,"Unknown")});
        const auto size=f.b.size()-note;
        std::vector<std::uint8_t> copy(f.b.begin()+note,f.b.end());
        auto ex=f.dir({{37500,7,size,copy},f.ascii(42036,"Standard lens")});
        // Point the ExifIFD to the original note; its offsets refer to it.
        f.put(ex+f.cb+4+f.field,note,f.field);
        auto root=f.dir({f.ascii(271,"Canon"),f.number(34665,ex,4)});
        f.root(root);
        auto check=[&]{ImageProperties p;inspect_tiff_metadata(p,f.b);return p;};
        auto valid=check();
        require(value(valid,F::firmware)=="Firmware Version 1.2.3"&&value(valid,F::owner)=="ABC"&&
            value(valid,F::lens_model)=="Standard lens","Canon note and standard precedence");
        ++cases;
        for(std::size_t n=0;n<f.b.size();++n){ImageProperties p;inspect_tiff_metadata(p,std::span<const std::uint8_t>(f.b).first(n));++cases;}
        auto original=f.b;
        auto fwptr=note+2+8;
        // Offset to bytes outside the note, into the table, or beyond TIFF.
        for(U off:{U(root),U(note+2),U(0xffffffffu)}){
            f.b=original;f.put(fwptr,off,4);
            auto p=check();require(value(p,F::firmware).empty()&&value(p,F::owner)=="ABC","Canon note bounds");++cases;
        }
        f.b=original;f.put(note+2+12,7,2);
        auto dup=check();require(value(dup,F::firmware).empty()&&value(dup,F::owner).empty(),"Canon duplicate");++cases;
        f.b=original;f.put(note+2+4*12,root,4);
        require(value(check(),F::firmware).empty(),"Canon next IFD omitted");++cases;
        f.b=original;f.put(note,513,2);
        require(value(check(),F::firmware).empty(),"Canon count bound");++cases;
        f.b=original;f.put(note+2+2,7,2);
        require(value(check(),F::firmware).empty(),"Canon wrong type");++cases;
        f.b=original;
        auto foreign=f.dir({f.ascii(271,"NIKON"),f.number(34665,ex,4)});f.root(foreign);
        require(value(check(),F::firmware).empty()&&value(check(),F::owner).empty(),"Canon make guard");++cases;
    }
    std::cout<<"Native TIFF/BigTIFF EXIF metadata "<<cases+2<<" bounded cases PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
