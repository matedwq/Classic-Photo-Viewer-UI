#include "image_properties.hpp"
#include <iostream>
#include <stdexcept>
#include <limits>
#include <algorithm>
using namespace cpv;using F=PropertyField;
void require(bool b,const char* m){if(!b)throw std::runtime_error(m);}
std::string value(const ImageProperties& p,F f){
    for(auto& s:p.sections())for(auto& r:s.rows)if(r.field==f)return r.value;
    return {};
}
int main(){try{
    require(format_iec_size(0)=="0 B"&&format_iec_size(1023)=="1023 B"&&format_iec_size(1024)=="1 KiB"&&
        format_iec_size(1048575)=="1023.99 KiB"&&format_iec_size(1048576)=="1 MiB"&&
        format_iec_size(4294967296ull)=="4 GiB"&&format_iec_size(std::numeric_limits<std::uint64_t>::max())=="15.99 EiB","IEC boundaries");
    ImageProperties p;
    require(p.sections().empty()&&p.copy_all().empty(),"empty sections");
    require(!p.add(F::model," \t")&&!p.add(F::make,"a\nb"),"empty/control row");
    p.add(F::capture_date,"2026:12:11 10:00:00");p.add(F::flash,"No");p.add(F::exposure_bias,"-1 EV");p.add(F::iso,"0");
    p.add(F::make,"Camera");require(!p.add(F::make,"Duplicate"),"duplicate");
    p.add(F::resolution,"2 x 3");p.add(F::file_name,"test.jpg");p.add(F::format,"PNG");
    auto groups=p.sections();
    require(groups.size()==3&&groups[0].group==PropertyGroup::file&&groups[1].group==PropertyGroup::image&&groups[2].group==PropertyGroup::camera,"group order");
    require(groups[2].rows.front().field==F::make&&groups[2].rows.back().field==F::capture_date,"camera order");
    require(p.copy_all()=="File information\r\nFile name: test.jpg\r\nFormat: PNG\r\n\r\nImage information\r\nResolution: 2 x 3\r\n\r\nCamera information\r\nManufacturer: Camera\r\nISO: 0\r\nExposure compensation: -1 EV\r\nFlash: No\r\nCapture date: 2026:12:11 10:00:00\r\n","Copy All");
    std::vector<std::uint8_t> bmp(54);bmp[0]='B';bmp[1]='M';bmp[14]=40;bmp[18]=3;bmp[22]=2;bmp[26]=1;bmp[28]=32;
    PropertyFile f{"wrong.jpg","C:\\wrong.jpg",".jpg","Created","Modified",bmp.size()};
    auto q=inspect_image_properties(bmp,f,3,2);
    require(value(q,F::format)=="BMP"&&value(q,F::codec)=="BI_RGB"&&value(q,F::stored_bits)=="32"&&value(q,F::bit_depth)=="8 bits per color sample"&&value(q,F::aspect_ratio)=="3:2"&&q.sections().size()==2,"BMP signature/depth");
    require(q.sections()[1].rows.back().field==F::file_modified,"dates last");
    std::vector<std::uint8_t> png{137,80,78,71,13,10,26,10,0,0,0,13,'I','H','D','R',0,0,0,3,0,0,0,2,16,6,0,0,1,0,0,0,0};
    q=inspect_image_properties(png,f,2,3);
    require(value(q,F::format)=="PNG"&&value(q,F::bit_depth)=="16 bits per sample"&&value(q,F::source_resolution)=="3 x 2"&&value(q,F::alpha)=="Alpha channel","PNG source/display");
    std::vector<std::uint8_t> jpeg{255,216,255,194,0,11,8,0,2,0,3,1,1,17,0,255,217};
    q=inspect_image_properties(jpeg,f,3,2);
    require(value(q,F::format)=="JPEG"&&value(q,F::scan)=="Progressive"&&value(q,F::channels)=="1","JPEG SOF");
    std::vector<std::uint8_t> gif{'G','I','F','8','9','a',3,0,2,0,0,0,0};
    q=inspect_image_properties(gif,f,3,2);
    require(value(q,F::format)=="GIF"&&value(q,F::bit_depth).empty(),"GIF no guessed depth");
    for(auto t:std::vector<std::vector<std::uint8_t>>{{'I','I',42,0},{'M','M',0,42},{'I','I',43,0},{'M','M',0,43}}){
        q=inspect_image_properties(t,f,3,2);require(value(q,F::format)==(t[2]==43||t[3]==43?"BigTIFF":"TIFF"),"TIFF signature");
        require(value(q,F::codec).empty(),"TIFF codec deferred");
    }
    for(const auto& b:std::vector<std::vector<std::uint8_t>>{bmp,png,jpeg,gif})
        for(std::size_t n=0;n<b.size();++n)(void)inspect_image_properties(std::span<const std::uint8_t>(b).first(n),f,3,2);
    std::cout<<"Native properties model ordering, omission, IEC, signature and bounded header cases PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
