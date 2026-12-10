#include "hevc_tu.hpp"
#include <array>
#include <iostream>
#include <stdexcept>
int main(){try{
    using namespace cpv;
    std::array<std::uint8_t,8> z{};
    HevcCabac a(z);auto c=init_hevc_transform_contexts(22);
    HevcIntraCu cu;cu.log2_size=3;
    HevcQpDeltaState qp;unsigned leaves=0;
    if(!read_hevc_transform_tree(a,c,{2,5,0,0,8,false},cu,qp,[&](const HevcTu& t,HevcCabac&){
        ++leaves;return t.log2_size==3&&t.depth==0&&!t.chroma_log2&&!t.qp_read;
    })||leaves!=1)return 1;
    cu.nxn=true;leaves=0;HevcCabac b(z);c=init_hevc_transform_contexts(22);
    if(!read_hevc_transform_tree(b,c,{2,5,0,0,8,false},cu,qp,[&](const HevcTu& t,HevcCabac&){
        ++leaves;return t.log2_size==2&&t.depth==1;
    })||leaves!=4)return 1;
    try{(void)read_hevc_transform_tree(b,c,{1,5,0,0,8,false},cu,qp,[](auto&,auto&){return true;});return 1;}
    catch(const std::runtime_error&){}
    std::cout<<"HEVC TU forced split and geometry PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
