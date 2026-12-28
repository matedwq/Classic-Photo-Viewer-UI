#include "av1_inter.hpp"
#include "avif_container.hpp"
#include "heif_parallel.hpp"
#include <atomic>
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
    bands();
}
