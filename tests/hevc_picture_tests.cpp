#include "hevc_picture.hpp"
#include <iostream>
#include <stdexcept>
int main(){
    cpv::HeifItem i;i.type=cpv::fourcc('h','v','c','1');
    cpv::HevcConfig c;c.length_bytes=4;
    unsigned rejected=0;
    try{(void)cpv::parse_hevc_picture({},i,c);}catch(const std::runtime_error&){++rejected;}
    c.arrays.push_back({32,true,{{0,8}}});
    try{(void)cpv::parse_hevc_picture({},i,c);}catch(const std::runtime_error&){++rejected;}
    i.type=cpv::fourcc('a','v','0','1');
    try{(void)cpv::parse_hevc_picture({},i,c);}catch(const std::runtime_error&){++rejected;}
    if(rejected!=3)return 1;
    std::cout<<"HEVC picture: missing sets, invalid range and non-hvc1 rejected PASS\n";return 0;
}
