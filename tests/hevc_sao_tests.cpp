#include "hevc_sao.hpp"
#include <iostream>
#include <stdexcept>
int main(){try{
    using namespace cpv;unsigned count=0,invalid=0;
    for(unsigned depth:{8u,10u}){
        int max=(1<<depth)-1,cap=(1<<(depth-5))-1;
        // Exhaustive sample values, every BO starting band, signed extrema.
        for(unsigned band=0;band<32;++band)for(int v=0;v<=max;++v){
            std::vector<std::uint16_t> p{static_cast<std::uint16_t>(v)};
            HevcSaoComponent s{1,band,0,{cap,-cap,1,-1}};
            int want=v;
            for(unsigned k=0;k<4;++k)if(unsigned(v>>(depth-5))==(band+k)%32)
                want+=s.offsets[k];
            if(want<0)want=0;if(want>max)want=max;
            if(hevc_sao_region(p,1,1,0,0,1,1,depth,s)[0]!=want)return 1;
            ++count;
        }
        // All five EO classes, both directions of each diagonal and picture borders.
        constexpr int dx[]{1,0,1,-1},dy[]{0,1,1,1};
        for(unsigned edge=0;edge<4;++edge)for(int a:{49,50,51})for(int b:{49,50,51}){
            std::vector<std::uint16_t> p(9,50);
            p[unsigned((1-dy[edge])*3+1-dx[edge])]=static_cast<std::uint16_t>(a);
            p[unsigned((1+dy[edge])*3+1+dx[edge])]=static_cast<std::uint16_t>(b);
            HevcSaoComponent s{2,0,edge,{4,2,-2,-4}};
            auto v=hevc_sao_region(p,3,3,0,0,3,3,depth,s);
            int cls=(50>a)-(50<a)+(50>b)-(50<b);
            constexpr int correction[]{4,2,0,-2,-4};
            if(v[4]!=50+correction[cls+2])return 1;
            for(int y=0;y<3;++y)for(int x=0;x<3;++x)
                if(x-dx[edge]<0||x-dx[edge]>2||x+dx[edge]<0||x+dx[edge]>2||
                   y-dy[edge]<0||y+dy[edge]>2)
                    if(v[y*3+x]!=p[y*3+x])return 1;
            if(hevc_sao_region(p,3,3,1,1,1,1,depth,s)[0]!=v[4])return 1;
            ++count;
        }
    }
    std::vector<std::uint16_t> p(16,100);HevcSaoComponent off{};
    if(hevc_sao_region(p,4,4,0,0,4,4,8,off)!=p)return 1;
    auto bad=[&](auto f){try{f();}catch(const std::runtime_error&){++invalid;}};
    bad([&]{hevc_sao_region(p,4,4,0,0,4,4,12,off);});
    bad([&]{hevc_sao_region(p,4,4,3,0,2,1,8,off);});
    bad([&]{hevc_sao_region(p,4,3,0,0,1,1,8,off);});
    bad([&]{hevc_sao_region(p,4,4,0,0,1,1,8,{3,0,0,{}});});
    bad([&]{hevc_sao_region(p,4,4,0,0,1,1,8,{1,32,0,{}});});
    bad([&]{hevc_sao_region(p,4,4,0,0,1,1,8,{2,0,4,{}});});
    bad([&]{hevc_sao_region(p,4,4,0,0,1,1,8,{1,0,0,{8,0,0,0}});});
    bad([&]{hevc_sao_region(p,4,4,0,0,1,1,8,{2,0,0,{-1,0,0,0}});});
    bad([&]{hevc_sao_region(p,4,4,0,0,1,1,8,{0,0,0,{1,0,0,0}});});
    bad([&]{p[0]=256;hevc_sao_region(p,4,4,0,0,1,1,8,off);});
    if(invalid!=10)return 1;
    std::cout<<"HEVC SAO "<<count<<" analytic cases; off identity; 10 invalid rejected PASS\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
