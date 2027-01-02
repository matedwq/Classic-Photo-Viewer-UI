#include "photo_detail.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <vector>
#include <initializer_list>
using Bytes=std::vector<std::uint8_t>;
void check(bool ok,const char* name){if(!ok)throw std::runtime_error(name);}
void marker(Bytes& b,unsigned m,const Bytes& p){
    b.push_back(255);b.push_back(static_cast<std::uint8_t>(m));
    auto n=p.size()+2;b.push_back(static_cast<std::uint8_t>(n>>8));b.push_back(static_cast<std::uint8_t>(n));
    b.insert(b.end(),p.begin(),p.end());
}
struct Writer {
    Bytes& b;unsigned value=0,bits=0;
    void bit(unsigned v){value=(value<<1)|(v&1);if(++bits==8){b.push_back(static_cast<std::uint8_t>(value));if(value==255)b.push_back(0);value=bits=0;}}
    void put(unsigned v,unsigned n){while(n)bit(v>>--n);}
    void align(){while(bits)bit(1);}
};
// DC: code 0 -> category 0; code 10 -> category 4.
// AC: code 0 -> EOB; code 10 -> run0,size1; code 110 -> ZRL.
Bytes fixture(unsigned w,unsigned h,unsigned sampling=0x11,bool color=false,bool ac=false,unsigned restart=0,bool dc=false){
    Bytes b{255,216};
    Bytes q(65,8);q[0]=0;marker(b,0xdb,q);
    Bytes f{8,static_cast<std::uint8_t>(h>>8),static_cast<std::uint8_t>(h),static_cast<std::uint8_t>(w>>8),static_cast<std::uint8_t>(w),static_cast<std::uint8_t>(color?3:1),1,static_cast<std::uint8_t>(sampling),0};
    if(color)f.insert(f.end(),{2,0x11,0,3,0x11,0});
    marker(b,0xc0,f);
    Bytes tables{0,1,1};tables.resize(17,0);tables.insert(tables.end(),{0,4});
    Bytes at{0x10,1,1,1};at.resize(17,0);at.insert(at.end(),{0,1,0xf0});tables.insert(tables.end(),at.begin(),at.end());
    marker(b,0xc4,tables);
    if(restart)marker(b,0xdd,{0,static_cast<std::uint8_t>(restart)});
    Bytes scan{static_cast<std::uint8_t>(color?3:1),1,0};if(color)scan.insert(scan.end(),{2,0,3,0});scan.insert(scan.end(),{0,63,0});marker(b,0xda,scan);
    Writer out{b};unsigned sh=color?sampling>>4:1,sv=color?sampling&15:1;
    unsigned cols=(w+sh*8-1)/(sh*8),rows=(h+sv*8-1)/(sv*8),mcu=0,rst=0;
    for(unsigned y=0;y<rows;++y)for(unsigned x=0;x<cols;++x,++mcu){
        if(restart&&mcu&&mcu%restart==0){out.align();b.insert(b.end(),{255,static_cast<std::uint8_t>(0xd0+rst)});rst=(rst+1)&7;}
        for(unsigned j=0;j<sh*sv+(color?2:0);++j){
            bool nonzero=dc&&j==0&&(mcu==0||restart);
            if(nonzero){out.put(2,2);out.put(8,4);}else out.bit(0);
            if(ac&&j==0){out.put(2,2);out.bit(1);}
            out.bit(0);
        }
    }
    out.align();b.insert(b.end(),{255,217});return b;
}
void reject(const Bytes& b){try{(void)cpv::decode_jpeg(b);}catch(const std::runtime_error&){return;}throw std::runtime_error("accepted invalid JPEG");}
std::size_t findMarker(const Bytes& b,unsigned m){
    for(std::size_t i=0;i+1<b.size();++i)if(b[i]==255&&b[i+1]==m)return i;
    throw std::runtime_error("fixture marker missing");
}
int main(){
    try{
        unsigned valid=0,invalid=0;
        {
            auto b=fixture(8,32,0x11,false,false,1);
            auto image=cpv::decode_jpeg(b);
            b[findMarker(b,0xd1)+1]=0xd4;
            reject(b);
            auto view=cpv::decode_jpeg_for_display(b);
            check(view.partial&&view.image.pixels==image.pixels,"numbered restart display");
        }
        for(unsigned bits:{8u,12u,16u}){
            // One RGB predictor row. R rises by one quarter of the range,
            // B falls by the same amount. G and the second pixel use zero.
            Bytes b{255,216},table(17);
            table[1]=1;table[2]=1;table.push_back(0);table.push_back(std::uint8_t(bits-1));
            marker(b,0xc4,table);
            marker(b,0xc3,{std::uint8_t(bits),0,1,0,2,3,'R',17,0,'G',17,0,'B',17,0});
            marker(b,0xda,{3,'R',0,'G',0,'B',0,1,0,0});
            Writer writer{b};writer.put(2,2);writer.put(1u<<(bits-2),bits-1);writer.bit(0);
            writer.put(2,2);writer.put((1u<<(bits-2))-1,bits-1);writer.put(0,3);writer.align();
            b.insert(b.end(),{255,217});
            auto rgb=cpv::decode_jpeg_for_display(b);
            auto red=std::uint8_t(bits==8?192:191);
            check(!rgb.partial&&rgb.image.pixels==Bytes{64,128,red,255,64,128,red,255},"predictive RGB SOF3");
        }
        auto uniform=[&](Bytes b,unsigned w,unsigned h,unsigned v){
            auto im=cpv::decode_jpeg(b);check(im.width==w&&im.height==h&&im.pixels.size()==std::size_t(w)*h*4,"dimensions");
            for(std::size_t i=0;i<im.pixels.size();i+=4)check(im.pixels[i]==v&&im.pixels[i+1]==v&&im.pixels[i+2]==v&&im.pixels[i+3]==255,"uniform pixel");
            ++valid;
        };
        uniform(fixture(1,1),1,1,128);
        auto avi=fixture(8,8);
        const auto start=findMarker(avi,0xc4),stop=findMarker(avi,0xda);
        avi.erase(avi.begin()+start,avi.begin()+stop);
        avi[avi.size()-3]=0x2b; // standard DC zero, EOB and byte padding
        reject(avi);
        avi.insert(avi.begin()+2,{255,224,0,6,'A','V','I','1'});
        check(cpv::decode_jpeg_for_display(avi).image.pixels==cpv::decode_jpeg(fixture(8,8)).pixels,"AVI1 default DHT");
        auto paddedAvi=fixture(16,8,0x11,false,false,true);
        paddedAvi.insert(paddedAvi.begin()+2,{255,224,0,6,'A','V','I','1'});
        paddedAvi.insert(paddedAvi.begin()+findMarker(paddedAvi,0xd0),{255,0});
        check(!cpv::decode_jpeg_for_display(paddedAvi).partial,"AVI1 stuffed restart padding");
        auto fill=fixture(1,1);
        fill[fill.size()-3]&=0xfe;
        uniform(fill,1,1,128);
        check(!cpv::decode_jpeg_for_display(fill).partial,"complete final MCU");
        fill.insert(fill.end()-2,0);
        reject(fill);
        auto restartFill=fixture(8,16,0x11,false,false,true);
        restartFill[findMarker(restartFill,0xd0)-1]&=0xfe;
        reject(restartFill);
        auto displayReject=[](const Bytes& bytes){
            try{(void)cpv::decode_jpeg_for_display(bytes);}
            catch(const std::runtime_error&){return;}
            throw std::runtime_error("display accepted invalid JPEG");
        };
        auto finalRst=fixture(24,8,0x11,false,false,true);
        const auto normal=cpv::decode_jpeg(finalRst);
        finalRst.insert(finalRst.end()-2,{255,0xd2});
        reject(finalRst);
        auto camera=cpv::decode_jpeg_for_display(finalRst);
        check(!camera.partial&&camera.image.pixels==normal.pixels,"final camera restart before EOI");
        finalRst[finalRst.size()-3]=0xd3;
        displayReject(finalRst);
        finalRst.insert(finalRst.end()-4,{255,0xd2});
        displayReject(finalRst);
        auto noDri=fixture(24,8);
        noDri.insert(noDri.end()-2,{255,0xd0});
        displayReject(noDri);
        displayReject(restartFill); // mixed fill is still invalid
        const auto rst=findMarker(restartFill,0xd0);
        restartFill[rst-1]=0;
        reject(restartFill);
        auto zeroFill=cpv::decode_jpeg_for_display(restartFill);
        check(!zeroFill.partial&&zeroFill.image.pixels==cpv::decode_jpeg(fixture(8,16)).pixels,"zero-fill restart");
        restartFill[rst+1]=0xd1;displayReject(restartFill);
        // A complete progressive DC pass followed by a first AC scan
        // whose run exceeds its spectral band. Only display may recover.
        auto prog=fixture(8,8);
        prog[findMarker(prog,0xc0)+1]=0xc2;
        prog.resize(findMarker(prog,0xda));
        marker(prog,0xda,{1,1,0,0,0,0});prog.push_back(0x7f);
        marker(prog,0xda,{1,1,0,1,1,0});
        prog.insert(prog.end(),{0xdf,255,217}); // ZRL in a one-entry band
        reject(prog);
        auto dcOnly=cpv::decode_jpeg_for_display(prog,2);
        check(dcOnly.partial&&dcOnly.image.width==4&&dcOnly.image.height==4&&
              dcOnly.image.pixels==cpv::decode_jpeg(fixture(4,4)).pixels,"progressive DC recovery");
        prog.resize(findMarker(prog,0xda)+10);displayReject(prog);
        uniform(fixture(17,9),17,9,128);
        uniform(fixture(17,9,0x11,false,false,false,true),17,9,136);
        uniform(fixture(19,17,0x11,true),19,17,128);
        uniform(fixture(19,17,0x21,true),19,17,128);
        uniform(fixture(19,17,0x22,true),19,17,128);
        uniform(fixture(81,9,0x11,false,false,true,true),81,9,136);
        auto ac=cpv::decode_jpeg(fixture(8,8,0x11,false,true));
        // Analytical IDCT for F(1,0)=8: horizontal cosine, identical rows.
        constexpr unsigned row[]={129,129,129,128,128,127,127,127};
        for(unsigned y=0;y<8;++y)for(unsigned x=0;x<8;++x){
            auto i=(y*8+x)*4;check(ac.pixels[i]==row[x]&&ac.pixels[i+1]==row[x]&&ac.pixels[i+2]==row[x]&&ac.pixels[i+3]==255,"AC IDCT");
        }
        ++valid;
        // Non-neutral luma, neutral chroma; first luma block 136.
        auto col=cpv::decode_jpeg(fixture(16,16,0x22,true,false,false,true));
        check(col.pixels[0]==136&&col.pixels[1]==136&&col.pixels[2]==136,"color DC");++valid;
        auto b=fixture(17,9,0x22,true);
        for(std::size_t n=0;n<b.size();++n){reject(Bytes(b.begin(),b.begin()+n));++invalid;}
        auto bad=[&](Bytes v){reject(v);++invalid;};
        auto sof=findMarker(b,0xc0),dqt=findMarker(b,0xdb),dht=findMarker(b,0xc4),sos=findMarker(b,0xda);
        auto v=b;v[sof+1]=0xc2;bad(v);
        v=b;v[sof+4]=12;bad(v);
        v=b;v[sof+5]=v[sof+6]=0;bad(v);
        v=b;v[sof+5]=v[sof+6]=v[sof+7]=v[sof+8]=255;bad(v);
        v=b;v[sof+11]=0;bad(v);
        v=b;v[dqt+5]=0;bad(v);
        v=b;v[dht+5]=3;bad(v);
        v=b;v[sos+6]=0x44;bad(v);
        v=b;v[sos+4]=1;bad(v);
        v=b;v[v.size()-1]=0xd8;bad(v);
        v=fixture(17,9,0x11,false,false,true);v[findMarker(v,0xd0)+1]=0xd1;bad(v);
        {
            auto mobile=fixture(16,32,0x22,true,false,true);
            auto expected=cpv::decode_jpeg(mobile);
            mobile[findMarker(mobile,0xda)+12]=0;
            mobile.insert(mobile.begin()+findMarker(mobile,0xd0),{255,0});
            mobile.insert(mobile.end()-2,{255,0});
            check(cpv::decode_jpeg_reduced(mobile,1).pixels==expected.pixels,"DNG row restart padding");
            mobile[findMarker(mobile,0xd0)+1]=0xd3;bad(mobile);
        }
        {
            auto phone=fixture(2507,72,0x22,true,true,4,true);
            auto expected=cpv::decode_jpeg(phone);
            phone[findMarker(phone,0xda)+12]=0;
            reject(phone); // strict embedded decoder remains unchanged
            auto filled=phone;
            filled.insert(filled.begin()+findMarker(filled,0xd0),{255,0});
            auto decoded=cpv::decode_jpeg_for_display(filled);
            check(!decoded.partial&&decoded.image.pixels==expected.pixels,"Galaxy short restart");
            std::shared_ptr<const cpv::PhotoDetail> detail;
            cpv::open_jpeg_view(filled,detail,2);
            check(bool(detail),"restart index");
            auto crop=detail->region(2283,23,219,45);
            for(unsigned y=0;y<crop.height;++y)
                check(std::equal(crop.pixels.begin()+y*219*4,crop.pixels.begin()+(y+1)*219*4,
                      expected.pixels.begin()+((23+y)*2507+2283)*4),"restart detail");
            phone[findMarker(phone,0xda)+12]=1;
            bool refused=false;
            try{(void)cpv::decode_jpeg_for_display(phone);}catch(const std::runtime_error&){refused=true;}
            check(refused,"invalid spectral end");
        }
        for(unsigned extra:{0u,1u}){
            auto restarted=fixture(8,32,0x11,false,false,true);
            restarted.resize(findMarker(restarted,0xd1)+extra);
            reject(restarted);
            auto preview=cpv::decode_jpeg_for_display(restarted);
            check(preview.partial&&preview.image.height==16,"interrupted restart marker");
        }
        // Direct opening may display complete rows. Strict decoding still
        // rejects each prefix, including a missing EOI after all pixels.
        for(unsigned sampling:{0x11u,0x21u,0x22u}){
            const auto input=fixture(49,65,sampling,true,true,false,true);
            const auto original=cpv::decode_jpeg(input);
            auto whole=cpv::decode_jpeg_for_display(input);
            check(!whole.partial&&whole.image.pixels==original.pixels,"display parity");
            unsigned recovered=0;
            for(std::size_t cut=0;cut<input.size();++cut){
                Bytes prefix(input.begin(),input.begin()+cut);
                reject(prefix);
                cpv::JpegDisplay display;
                try{display=cpv::decode_jpeg_for_display(prefix);}
                catch(const std::runtime_error&){continue;}
                const auto& image=display.image;
                check(display.partial&&image.width==49&&image.height>0&&image.height<=65,"partial JPEG bounds");
                check(image.height==65||image.height%(8*(sampling&15))==0,"incomplete MCU row displayed");
                check(image.pixels.size()==49*image.height*4&&std::equal(image.pixels.begin(),image.pixels.end(),original.pixels.begin()),"partial JPEG data");
                if(cut>=input.size()-2)check(image.height==65,"truncated EOI lost rows");
                ++recovered;
            }
            check(recovered>2,"no complete rows recovered");
            auto damaged=input;
            const auto at=damaged.size()-5;damaged[at]=255;damaged[at+1]=217;
            reject(damaged);
            auto partial=cpv::decode_jpeg_for_display(damaged);
            check(partial.partial&&partial.image.height<65,"premature EOI");
            damaged[findMarker(input,0xdb)+5]=0;
            bool refused=false;
            try{(void)cpv::decode_jpeg_for_display(damaged);}catch(const std::runtime_error&){refused=true;}
            check(refused,"damaged quantization table accepted");
        }
        // Grayscale ramp 11 + 3*i encoded at quality 89 in 12-bit arithmetic
        // sequential and progressive modes by an independent test encoder.
        const Bytes sequential12{
            255,216,255,224,0,16,74,70,73,70,0,1,1,0,0,1,0,1,0,0,255,219,0,67,
            0,4,2,3,3,3,2,4,3,3,3,4,4,4,4,5,9,6,5,5,5,5,11,8,
            8,6,9,13,11,13,13,13,11,12,12,14,16,20,17,14,15,19,15,12,12,18,24,18,
            19,21,22,23,23,23,14,17,25,27,25,22,26,20,22,23,22,255,201,0,11,12,0,8,
            0,8,1,1,17,0,255,204,0,6,0,16,16,5,255,218,0,8,1,1,0,0,63,0,
            255,0,247,47,154,108,4,94,148,54,213,221,174,47,3,185,123,172,126,54,106,87,255,217};
        const Bytes progressive12{
            255,216,255,224,0,16,74,70,73,70,0,1,1,0,0,1,0,1,0,0,255,219,0,67,
            0,4,2,3,3,3,2,4,3,3,3,4,4,4,4,5,9,6,5,5,5,5,11,8,
            8,6,9,13,11,13,13,13,11,12,12,14,16,20,17,14,15,19,15,12,12,18,24,18,
            19,21,22,23,23,23,14,17,25,27,25,22,26,20,22,23,22,255,202,0,11,12,0,8,
            0,8,1,1,17,0,255,204,0,4,0,16,255,218,0,8,1,1,0,0,0,1,255,0,
            238,94,255,204,0,4,16,5,255,218,0,8,1,1,0,1,5,2,22,166,62,158,225,64,
            255,204,0,4,16,5,255,218,0,8,1,1,0,6,63,2,20,1,143,45,223,138,192,255,
            204,0,4,16,5,255,218,0,8,1,1,0,1,63,33,168,182,4,174,10,255,218,0,8,
            1,1,0,0,0,16,255,204,0,4,16,5,255,218,0,8,1,1,0,1,63,16,214,29,
            237,132,248,255,217};
        for(unsigned reduction:{1u,2u,4u,8u}){
            const auto expected=cpv::decode_jpeg_reduced(sequential12,reduction);
            check(expected.width==8/reduction&&expected.height==8/reduction,"JPEG arithmetic dimensions");
            check(cpv::decode_jpeg_reduced(progressive12,reduction).pixels==expected.pixels,"JPEG arithmetic refinement");
            if(reduction==1)for(unsigned i=0;i<64;++i)
                check(std::abs(int(expected.pixels[4*i])-11-3*int(i))<=2,"JPEG arithmetic gradient");
        }
        auto dac=sequential12;
        auto it=std::find(dac.begin(),dac.end(),0xcc);
        check(it!=dac.end()&&dac.end()-it>4,"DAC fixture");
        it[4]=0x0f;bad(dac);
        Bytes multi{255,216};marker(multi,0xe2,{'M','P','F',0});
        multi.insert(multi.end(),sequential12.begin()+2,sequential12.end());
        multi.insert(multi.end(),progressive12.begin(),progressive12.end());
        check(cpv::decode_jpeg_for_display(multi).image.pixels==cpv::decode_jpeg(sequential12).pixels,"MPO primary only");
        std::cout<<"Native JPEG baseline: "<<valid<<" synthetic pixel fixtures PASS; "<<invalid<<" malformed/truncated cases rejected\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
