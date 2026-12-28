#include "av1_inter.hpp"
#include "benchmark_encode.hpp"
#include "webp_alpha.hpp"
#include "j2k.hpp"
#include "jpeg.hpp"
#include "avif_container.hpp"
#include "heif_parallel.hpp"
#include "scene.hpp"
#include <string>
#include <atomic>
#include <algorithm>
#include <stdexcept>
#include <vector>

namespace {
using namespace cpv;
void check(bool ok){if(!ok)throw std::runtime_error("Stage 57 regression");}

void compound(){
    Av1VideoFrame frame;
    auto& f=frame.geometry;
    f.order_hint=32;
    f.mi_rows=f.mi_cols=2;
    frame.motion.resize(4);
    frame.neighbors.resize(4);
    frame.neighbors.back()=1;
    auto& block=frame.motion.back();
    block.second=2;
    block.mv={8,-7};
    block.mv2={3,-4};
    Av1Picture reference;
    reference.raster.frame=f;
    reference.hints[0]=31;
    reference.hints[1]=0;
    auto test=[&](int stored,int projected){
        frame.save_field(reference,7);
        check(reference.field.size()==1&&reference.field[0].denominator==stored);
        Av1VideoFrame current;
        current.geometry=f;
        current.geometry.order_hint=33;
        current.refs.fill(&reference);
        current.project_field(7);
        check(current.projected.size()==1&&current.projected[0].denominator==projected);
    };
    test(32,0); // A distant second reference replaces the first, then fails projection.
    reference.hints[1]=1;
    test(31,31);
    reference.hints[1]=33;
    test(1,1);
    reference.hints[1]=0;
    block.mv2.col=4096;
    test(1,1);
}
void boundaries(){
    // Low overhead sequence, frame header, two tile groups, padding,
    // second frame header and its first tile group.
    std::vector<std::uint8_t> b{10,1,0,26,1,1,34,1,2,34,1,3,122,1,0,26,1,4,34,1,5};
    auto units=parse_av1_obus(b);
    check(avif_split_boundary(units)==15);
    auto invalid=[&](auto copy){check(!avif_split_boundary(copy));};
    units.back().temporal_id=1;invalid(units);
    units.back().temporal_id=0;units.back().spatial_id=1;invalid(units);
    units.back().spatial_id=0;
    auto cut=units;
    cut.pop_back();invalid(cut);
    units.erase(units.begin()+4);invalid(units);
}
void damagedStills(){
    // Real entropy from the native generator. An incomplete coefficient
    // partition can yield leading rows only for a standalone display.
    const bench::encode::Source scene{320,256,bench::Scene::city,{}};
    auto bytes=bench::encode::webp(scene,true,1);
    const auto complete=parse_webp(bytes);
    auto frame=complete.frames.front();
    const auto im=decode_webp_frame(bytes,frame);
    const auto tag=bytes[20]+256u*bytes[21]+65536u*bytes[22];
    const auto start=30+(tag>>5);
    check(start+8<bytes.size());
    bytes.resize(start+(bytes.size()-start)*3/4);
    bool rejected=false;
    try{(void)parse_webp(bytes);}catch(const std::runtime_error&){rejected=true;}
    check(rejected);
    auto shortFile=parse_webp_for_display(bytes,true);
    bool partial=false;
    const auto prefix=decode_webp_still_for_display(bytes,shortFile.frames.front(),partial);
    check(partial&&prefix.width==im.width&&prefix.height&&prefix.height<im.height&&!(prefix.height%16));
    // Filtering of the bottom edge may need the next macroblock row.
    check(std::equal(prefix.pixels.begin(),prefix.pixels.end()-4*prefix.width*4,im.pixels.begin()));
    auto jpeg=bench::encode::jpeg(scene,false);
    check(jpeg.size()>=2&&jpeg[jpeg.size()-2]==255&&jpeg.back()==217);
    jpeg[jpeg.size()-2]=0;
    auto picture=decode_jpeg_for_display(jpeg);
    check(picture.partial&&picture.image.width==320&&picture.image.height==256);
}
void wavelet(){
    // Reversible 16 x 16, one component and one resolution step. The
    // component table overrides the default. Both packets are empty.
    std::vector<std::uint8_t> input{
        255,79,255,81,0,41,0,0,0,0,0,16,0,0,0,16,0,0,0,0,0,0,0,0,
        0,0,0,16,0,0,0,16,0,0,0,0,0,0,0,0,0,1,7,1,1,
        255,82,0,12,0,0,0,1,0,1,4,4,0,1,
        255,92,0,7,32,64,72,72,80,
        255,93,0,8,0,64,64,72,72,80,
        255,144,0,10,0,0,0,0,0,16,0,1,255,147,0,0,255,217};
    auto image=decode_j2k(input);
    check(image.width==16&&image.height==16&&image.pixels[0]==128);
    input.resize(input.size()-3);
    bool rejected=false;
    try{(void)decode_j2k(input);}catch(const std::runtime_error&){rejected=true;}
    check(rejected);
    bool partial=false;
    image=decode_j2k(input,0,&partial);
    check(partial&&image.width==8&&image.height==8&&image.pixels[0]==128);
}
void explicitMask(){
    // A sequential PDF JBIG2 stream. The MMR row has one white and
    // four black samples. The final, odd-width coverage cell is solid.
    using Bytes=std::vector<std::uint8_t>;
    Bytes stream;
    auto segment=[&](unsigned number,unsigned type,const Bytes& body){
        stream.insert(stream.end(),{0,0,0,std::uint8_t(number),std::uint8_t(type),0,1,
                                    0,0,0,std::uint8_t(body.size())});
        stream.insert(stream.end(),body.begin(),body.end());
    };
    Bytes page{0,0,0,5,0,0,0,1};
    page.resize(19);
    segment(0,48,page);
    page.resize(17);
    page.insert(page.end(),{1,0x23,0xb0,0x01,0x00,0x10});
    segment(1,38,page);
    segment(2,49,{});
    check(pdf_jbig2_mask(stream,5,1,1)==Bytes({0,255,255,255,255}));
    check(pdf_jbig2_mask(stream,5,1,2)==Bytes({128,255,255}));
    check(pdf_jbig2_mask(stream,5,1,8)==Bytes({204}));
    bool rejected=false;
    try{(void)pdf_jbig2_mask(stream,4,1,1);}catch(const std::runtime_error&){rejected=true;}
    check(rejected);
    for(bool inverse:{false,true}){
        std::string pdf=R"(%PDF-1.5
1 0 obj <</Type/Catalog/Pages 2 0 R>>endobj
2 0 obj <</Type/Pages/Kids[3 0 R]/MediaBox[0 0 10 2]>>endobj
3 0 obj <</Type/Page/Contents 4 0 R/Resources<</XObject<</Im 5 0 R>>>>>>endobj
4 0 obj <<>>stream
q 10 0 0 2 0 0 cm /Im Do Q
endstream
endobj
5 0 obj <</Subtype/Image/Width 5/Height 1/ColorSpace/DeviceGray/BitsPerComponent 8/Filter/ASCIIHexDecode/Mask 6 0 R>>stream
0000000000>
endstream
endobj
6 0 obj <</Subtype/Image/Width 5/Height 1/ImageMask true/Filter)";
        pdf+=inverse?"/JBIG2Decode/Decode[1 0]":"[/JBIG2Decode]";
        pdf+="/Length "+std::to_string(stream.size())+">>stream\n";
        pdf.append(reinterpret_cast<const char*>(stream.data()),stream.size());
        pdf+="\nendstream\nendobj\n%%EOF";
        ScenePlayback book(Bytes(pdf.begin(),pdf.end()));
        const auto& im=book.image();
        check(im.width>=5 && im.height && im.pixels[0]==(inverse?0:255));
        check(im.pixels[4*(im.width-1)]==(inverse?255:0));
    }
}
void bands(){
    std::vector<std::atomic<unsigned>> visits(4111);
    heif_parallel_for(3,4107,4,[&](std::size_t row){++visits.at(row);});
    for(unsigned i=0;i<visits.size();++i)check(visits[i]==unsigned(i>=3&&i<4107));
    bool caught=false;
    try{
        heif_parallel_for(0,4107,4,[](std::size_t row){
            if(row==2002)throw std::runtime_error("row");
        });
    }catch(const std::runtime_error&){caught=true;}
    check(caught);
}
}
int main(){
    compound();
    boundaries();
    damagedStills();
    wavelet();
    explicitMask();
    bands();
}
