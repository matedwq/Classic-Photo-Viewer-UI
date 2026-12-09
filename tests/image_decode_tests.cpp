#include "image_decode.hpp"
#include <stdexcept>
#include <iostream>
#include <vector>
int main(){try{
    std::vector<std::uint8_t> b(58,0);
    b[0]='B';b[1]='M';b[2]=58;b[10]=54;b[14]=40;b[18]=1;b[22]=1;b[26]=1;b[28]=24;b[54]=17;b[55]=23;b[56]=41;
    auto im=cpv::decode_image(b);
    if(im.width!=1||im.height!=1||im.pixels!=std::vector<std::uint8_t>{17,23,41,255})throw std::runtime_error("BMP dispatch");
    unsigned rejected=0;
    for(const auto& invalid:std::vector<std::vector<std::uint8_t>>{{},{'P','N','G'},{255,216,255,217},{'B','M'},{137,80,78,71,13,10,26,10}}){
        try{(void)cpv::decode_image(invalid);}catch(const std::runtime_error&){++rejected;}
    }
    if(rejected!=5)throw std::runtime_error("invalid dispatch");
    std::cout<<"Image dispatch BMP and invalid signatures PASS; valid JPEG dispatch covered by Windows integration probe\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
