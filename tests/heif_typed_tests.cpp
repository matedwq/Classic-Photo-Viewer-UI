#include "heif_typed.hpp"
#include <iostream>
#include <stdexcept>
namespace{
using B=std::vector<std::uint8_t>;
void check(bool b){if(!b)throw std::runtime_error("HEIF typed assertion");}
cpv::HeifValue parse(cpv::FourCC t,const B& b){cpv::BmffBox x;x.type=t;x.payload_size=b.size();return cpv::parse_heif_property(b,x);}
}
int main(){try{
    using cpv::fourcc;
    const auto s=std::get<cpv::HeifSpatial>(parse(fourcc('i','s','p','e'),{0,0,0,0,0,0,0,31,0,0,0,19}));
    check(s.width==31&&s.height==19);
    check(std::get<cpv::HeifPixelInfo>(parse(fourcc('p','i','x','i'),{0,0,0,0,3,10,10,10})).depths==B({10,10,10}));
    check(std::get<cpv::HeifRotation>(parse(fourcc('i','r','o','t'),{3})).quarter_turns_ccw==3);
    check(std::get<cpv::HeifMirror>(parse(fourcc('i','m','i','r'),{1})).axis==1);
    check(std::holds_alternative<std::monostate>(parse(fourcc('z','z','z','z'),{1,2})));
    unsigned rejected=0;
    for(unsigned v:{4u,255u})try{(void)parse(fourcc('i','r','o','t'),{static_cast<std::uint8_t>(v)});}catch(const std::runtime_error&){++rejected;}
    try{(void)parse(fourcc('p','i','x','i'),{0,0,0,0,1,0});}catch(const std::runtime_error&){++rejected;}
    try{(void)parse(fourcc('h','v','c','C'),{1});}catch(const std::runtime_error&){++rejected;}
    check(rejected==4);std::cout<<"HEIF typed properties: dimensions, depth, orientation, unknown and 4 invalid PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
