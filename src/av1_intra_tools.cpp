#include "av1_intra_tools.hpp"
#include <algorithm>
#include <bit>
namespace cpv {
namespace {
constexpr unsigned sizes_y[7][6]={{7952,13000,18149,21478,25527,29241},{7139,11421,16195,19544,23666,28073},{7788,12741,17325,20500,24315,28530},{8271,14064,18246,21564,25071,28533},{12725,19180,21863,24839,27535,30120},{9711,14888,16923,21052,25661,27875},{14940,20797,21678,24186,27033,28999}};
constexpr unsigned sizes_uv[7][6]={{8713,19979,27128,29609,31331,32272},{5839,15573,23581,26947,29848,31700},{4426,11260,17999,21483,25863,29430},{3228,9464,14993,18089,22523,27420},{3768,8886,13091,17852,22495,27207},{2464,8451,12861,21632,25525,28555},{1269,5435,10433,18963,21700,25865}};
constexpr unsigned dimensions[22][2]={{1,1},{1,2},{2,1},{2,2},{2,4},{4,2},{4,4},{4,8},{8,4},{8,8},{8,16},{16,8},{16,16},{16,32},{32,16},{32,32},{1,4},{4,1},{2,8},{8,2},{4,16},{16,4}};
constexpr unsigned y_mode_prob[]{31676,31912,31823,32030,32309,32265,32450};
constexpr unsigned filter_prob[]{4621,6743,5893,7866,12551,9394,12408,14301,12756,22343,16384,16384,16384,16384,16384,16384,12770,10368,20229,18101,16384,16384};

unsigned binary(Av1RangeDecoder& d,unsigned p){
    std::array<std::uint16_t,3> c{static_cast<std::uint16_t>(p),32768,0};return d.symbol(c);
}
unsigned size_symbol(Av1RangeDecoder& d,const unsigned (&row)[6]){
    std::array<std::uint16_t,8> c{};for(unsigned i=0;i<6;++i)c[i]=static_cast<std::uint16_t>(row[i]);
    c[6]=32768;return d.symbol(c)+2;
}
std::vector<unsigned> colors(Av1RangeDecoder& d,unsigned n,unsigned depth,bool y){
    const unsigned max=(1u<<depth)-1;
    std::vector<unsigned> out;out.reserve(n);out.push_back(d.literal(depth));
    unsigned bits=depth-3+d.literal(2);
    while(out.size()<n){
        out.push_back(std::min(max,out.back()+d.literal(bits)+unsigned(y)));
        const unsigned range=max-out.back()+unsigned(!y);
        bits=std::min(bits,range>1?static_cast<unsigned>(std::bit_width(range-1)):0u);
    }
    return out;
}
}
Av1IntraTools read_av1_intra_tools(Av1RangeDecoder& d,const Av1Sequence& s,const Av1FramePrefix& f,const Av1FirstBlock& b,const Av1IntraPrefix& m){
    unsigned idx=22;
    for(unsigned i=0;i<22;++i)if(dimensions[i][0]==b.mi_width&&dimensions[i][1]==b.mi_height){idx=i;break;}
    if(idx==22||(s.depth!=8&&s.depth!=10&&s.depth!=12)||s.filter_intra>1||f.screen_tools>1||m.has_chroma>1||m.use_intrabc>1)
        throw std::runtime_error("AV1 intra tools context");
    Av1IntraTools out;
    if(m.use_intrabc){out.deferred_intrabc=true;return out;}
    if(m.y_mode<0||m.y_mode>12||(m.has_chroma&&(m.uv_mode<0||m.uv_mode>13)))throw std::runtime_error("AV1 intra tools mode");
    if(f.screen_tools&&idx>=3&&std::max(b.mi_width,b.mi_height)<=16){
        const unsigned ctx=std::countr_zero(b.mi_width)+std::countr_zero(b.mi_height)-2;
        if(ctx>6)throw std::runtime_error("AV1 palette context");
        if(m.y_mode==0&&binary(d,y_mode_prob[ctx]))out.y=colors(d,size_symbol(d,sizes_y[ctx]),s.depth,true);
        if(m.has_chroma&&m.uv_mode==0&&binary(d,out.y.empty()?32461:21488)){
            const auto n=size_symbol(d,sizes_uv[ctx]);
            out.u=colors(d,n,s.depth,false);out.v.reserve(n);
            if(d.boolean()){
                const unsigned bits=s.depth-4+d.literal(2),mod=1u<<s.depth;
                out.v.push_back(d.literal(s.depth));
                for(unsigned i=1;i<n;++i){
                    const auto delta=d.literal(bits);const bool neg=delta&&d.boolean();
                    out.v.push_back((out.v.back()+mod+(neg?mod-delta:delta))%mod);
                }
            }else for(unsigned i=0;i<n;++i)out.v.push_back(d.literal(s.depth));
        }
    }
    if(s.filter_intra&&m.y_mode==0&&out.y.empty()&&std::max(b.mi_width,b.mi_height)<=8&&binary(d,filter_prob[idx])){
        std::array<std::uint16_t,6> c{8949,12776,17211,29558,32768,0};out.filter_mode=static_cast<int>(d.symbol(c));
    }
    return out;
}
}
