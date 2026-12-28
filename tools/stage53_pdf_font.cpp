// Exercise PDF differences and paint modes with a caller-supplied test font.
// The font is used only in an in-memory fixture.
#include "scene.hpp"
#include "viewport.hpp"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <iterator>
#include <string>
#include <vector>
int main(int argc,char** argv)try{
    if(argc!=2)return 2;
    std::ifstream input(argv[1],std::ios::binary);
    std::string font(std::istreambuf_iterator<char>(input),{});
    if(font.empty())return 2;
    auto render=[&](std::string names,unsigned mode,std::string alpha){
        std::string source=R"(%PDF-1.6
1 0 obj <</Type/Catalog/Pages 2 0 R>>endobj
2 0 obj <</Type/Pages/Kids[3 0 R]/Count 1/MediaBox[0 0 245 48]>>endobj
3 0 obj <</Type/Page/Contents 4 0 R/Resources<</Font<</F 5 0 R>>/ExtGState<</A <</ca )"+alpha+R"(/CA 0.25>>>>>> >>endobj
4 0 obj <<>>stream
0 0 0 rg 1 0 0 RG 1 w /A gs BT /F 28 Tf 10 11 Td )"+std::to_string(mode)+R"( Tr (ABCDEFGH) Tj ET
endstream
endobj
5 0 obj <</Type/Font/Subtype/TrueType/BaseFont/DejaVuSans/FontDescriptor 6 0 R
/Encoding <</Type/Encoding/BaseEncoding/WinAnsiEncoding/Differences[65 )"+names+R"(]>>>>endobj
6 0 obj <</Type/FontDescriptor/FontName/DejaVuSans/Flags 32/FontFile2 7 0 R>>endobj
7 0 obj <</Length )"+std::to_string(font.size())+">>stream\n"+font+"\nendstream\nendobj\n%%EOF";
        std::vector<std::uint8_t> data(source.begin(),source.end());
        auto scene=cpv::parse_scene(data);
        std::shared_ptr<cpv::SvgPage> page;
        auto im=scene.prepare(0,0,&page);
        if(!page||page->assets.outlines.size()!=8||im.width!=490||im.height!=96)
            throw std::runtime_error("Expected eight embedded glyphs");
        return im.pixels;
    };
    std::string names="/afii10053 /afii10103 /Yicyrillic /gheupturncyrillic /alpha /Theta /f_f_i /Scaron";
    std::string uni="/uni0404 /uni0456 /uni0407 /uni0491 /uni03B1 /uni0398 /uniFB03 /uni0160";
    auto full=render(names,0,"1"),half=render(names,0,"0.5"),line=render(names,1,"0.5");
    auto both=render(names,2,"0.5");
    if(full!=render(uni,0,"1")||full==render("/A /B /C /D /E /F /G /H",0,"1"))
        throw std::runtime_error("PDF differences");
    if(*std::min_element(full.begin(),full.end())!=0||
       *std::min_element(half.begin(),half.end())<126||
       *std::min_element(half.begin(),half.end())>129||
       *std::min_element(line.begin(),line.end())<189||
       *std::min_element(line.begin(),line.end())>193||
       both==half||both==line)
        throw std::runtime_error("PDF fill and stroke opacity");
    std::cout<<"PDF mappings and paint modes passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
