#include "hevc_cabac.hpp"
#include <algorithm>
#include <limits>
#include <stdexcept>
namespace cpv {
namespace {
// Normative H.265 arithmetic probability and state transition tables.
constexpr unsigned char lps[64][4]={
{128,176,208,240},
{128,167,197,227},
{128,158,187,216},
{123,150,178,205},
{116,142,169,195},
{111,135,160,185},
{105,128,152,175},
{100,122,144,166},
{95,116,137,158},
{90,110,130,150},
{85,104,123,142},
{81,99,117,135},
{77,94,111,128},
{73,89,105,122},
{69,85,100,116},
{66,80,95,110},
{62,76,90,104},
{59,72,86,99},
{56,69,81,94},
{53,65,77,89},
{51,62,73,85},
{48,59,69,80},
{46,56,66,76},
{43,53,63,72},
{41,50,59,69},
{39,48,56,65},
{37,45,54,62},
{35,43,51,59},
{33,41,48,56},
{32,39,46,53},
{30,37,43,50},
{29,35,41,48},
{27,33,39,45},
{26,31,37,43},
{24,30,35,41},
{23,28,33,39},
{22,27,32,37},
{21,26,30,35},
{20,24,29,33},
{19,23,27,31},
{18,22,26,30},
{17,21,25,28},
{16,20,23,27},
{15,19,22,25},
{14,18,21,24},
{14,17,20,23},
{13,16,19,22},
{12,15,18,21},
{12,14,17,20},
{11,14,16,19},
{11,13,15,18},
{10,12,15,17},
{10,12,14,16},
{9,11,13,15},
{9,11,12,14},
{8,10,12,14},
{8,9,11,13},
{7,9,11,12},
{7,9,10,12},
{7,8,10,11},
{6,8,9,11},
{6,7,9,10},
{6,7,8,9},
{2,2,2,2}
};
constexpr unsigned char next_lps[64]={0,0,1,2,2,4,4,5,6,7,8,9,9,11,11,12,13,13,15,15,16,16,18,18,19,19,21,21,22,22,23,24,24,25,26,26,27,27,28,29,29,30,30,30,31,32,32,33,33,33,34,34,35,35,35,36,36,36,37,37,37,38,38,63};
}
HevcCabacContext init_hevc_cabac(unsigned v,int qp){
    if(v>255)throw std::runtime_error("HEVC CABAC init value");
    qp=std::clamp(qp,0,51);
    const int product=(int(v>>4)*5-45)*qp;
    const int slope=product>=0?product/16:-((-product+15)/16);
    const int pre=std::clamp(slope+int(v&15)*8-16,1,126);
    return {unsigned(pre>=64?pre-64:63-pre),pre>=64};
}
HevcCabac::HevcCabac(std::span<const std::uint8_t> data):data_(data){
    if(data.size()>std::numeric_limits<std::size_t>::max()/8)
        throw std::runtime_error("HEVC CABAC size");
    for(unsigned i=0;i<9;++i)offset_=offset_*2+bit();
    if(offset_>=range_)throw std::runtime_error("HEVC CABAC initial offset");
}
unsigned HevcCabac::bit(){
    if(bits_/8>=data_.size()){failed_=true;throw std::runtime_error("HEVC CABAC truncated");}
    const auto b=(data_[bits_/8]>>(7-bits_%8))&1u;++bits_;return b;
}
void HevcCabac::ready()const{
    if(finished_||failed_)throw std::runtime_error("HEVC CABAC inactive");
}
void HevcCabac::normalize(){
    while(range_<256){range_*=2;offset_=offset_*2+bit();}
}
bool HevcCabac::regular(HevcCabacContext& ctx){
    ready();
    if(ctx.state>63)throw std::runtime_error("HEVC CABAC state");
    const auto l=lps[ctx.state][(range_>>6)&3];
    range_-=l;auto next=ctx;bool bin=ctx.mps;
    if(offset_>=range_){
        offset_-=range_;range_=l;bin=!bin;
        if(!ctx.state)next.mps=!ctx.mps;
        next.state=next_lps[ctx.state];
    }else if(ctx.state<62)++next.state;
    normalize();ctx=next;return bin;
}
bool HevcCabac::bypass(){
    ready();offset_=offset_*2+bit();
    if(offset_>=range_){offset_-=range_;return true;}
    return false;
}
bool HevcCabac::terminate(){
    ready();range_-=2;
    if(offset_>=range_){finished_=true;return true;}
    normalize();return false;
}
}
