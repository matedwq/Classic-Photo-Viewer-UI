// Standalone scalar/SSE2 differential test. Compile this file by itself
// with the project's C++23 settings so internal kernels stay private.
#include "../src/jxr.cpp"
#include <iostream>
#include <random>

int main(){
    std::mt19937 random(17);
    for(unsigned i=0;i<250000;i++){
        cpv::Block q[4],ref[4];
        for(auto& b:q){
            for(int& v:b)v=int(random()%(2u<<20))-(1<<20);
            if(i%3==0)b.fill(0);
            b[0]=int(random()%(2u<<23))-(1<<23);
        }
        for(unsigned j=0;j<4;j++){
            auto original=q[j];
            ref[j]=q[j];
            cpv::core(ref[j]);
            cpv::transform(q[j]);
            if(q[j]!=ref[j])return 1;
            q[j]=original;
        }
        cpv::transformFour(q);
        if(!std::equal(q,q+4,ref))return 2;
    }
    cpv::Image slow{16,16,{}};
    slow.pixels.resize(1024);
    auto fast=slow;
    cpv::Tile tile{};
    for(unsigned i=0;i<4096;i++){
        for(auto& plane:tile)for(auto& b:plane)for(auto& v:b)
            v=int(random()%8192)-4096;
        for(bool scaled:{false,true}){
            cpv::block<false>(slow,0,0,tile,scaled,1,false,0,0,8,0,0,nullptr,false,{},nullptr,false);
            cpv::block<true>(fast,0,0,tile,scaled,1,false,0,0,8,0,0,nullptr,false,{},nullptr,false);
            if(slow.pixels!=fast.pixels)return 3;
        }
    }
    std::cout<<"1000000 blocks and 8192 BGRA tiles PASS\n";
}
