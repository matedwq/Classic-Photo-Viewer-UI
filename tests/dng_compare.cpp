#include "raw.hpp"
#include "dng.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
using namespace cpv;
int main(){
    unsigned failed=0;
    for(std::string name:{"colorchart.dng","canon_eos_6d.dng","iphone12pro.dng"}){
        try{
            std::ifstream input(name,std::ios::binary);
            std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(input),{}};
            auto s=raw::unpack_dng(bytes);
            std::ifstream oracle(name+".u16",std::ios::binary);
            unsigned step=s.channels==1?1:4;
            std::vector<std::uint16_t> ref(std::size_t(s.width)*s.height*step);
            if(!oracle.read(reinterpret_cast<char*>(ref.data()),ref.size()*2)||oracle.peek()!=EOF)
                throw std::runtime_error("Reference length");
            if(name=="canon_eos_6d.dng"){
                std::ifstream tiles(name+".rgb",std::ios::binary);
                unsigned peak=0;double total=0;
                for(auto v:s.samples){
                    int sample=tiles.get();
                    if(sample==EOF)throw std::runtime_error("JPEG oracle length");
                    auto d=unsigned(std::abs(int(v)-sample));peak=std::max(peak,d);total+=d;
                }
                std::cout<<"JPEG before curve: peak "<<peak<<" mean "<<total/s.samples.size()<<std::endl;
                if(peak>3||total/s.samples.size()>0.15||tiles.peek()!=EOF)++failed;
            }
            double sum=0;unsigned maxerr=0,changed=0;
            for(std::size_t i=0;i<s.samples.size();++i){
                const auto v=s.samples[i];
                auto actual=s.curves[i%3].empty()?int(v):int(std::lround(s.curves[i%3][v*257]*65535));
                int b=ref[i/s.channels*step+i%s.channels];
                unsigned diff=unsigned(std::abs(actual-b));sum+=diff;changed+=diff!=0;
                maxerr=std::max(maxerr,diff);
                if(i<6)std::cout<<actual<<"/"<<b<<" ";
            }
            std::cout<<name<<" samples "<<s.samples.size()<<" changed "<<changed<<" max "<<maxerr<<" mean "<<sum/s.samples.size()<<std::endl;
            if(name!="canon_eos_6d.dng"?maxerr!=0:(maxerr>3*3*257||sum/s.samples.size()>3))++failed;
            auto image=raw::render(s);
            std::cout<<"Rendered "<<name<<" "<<image.width<<"x"<<image.height<<std::endl;
            if(name=="colorchart.dng"&&(image.width!=1734||image.height!=1156))++failed;
            if(name=="canon_eos_6d.dng"&&(image.width!=1224||image.height!=816))++failed;
            if(name=="iphone12pro.dng"&&(image.width!=3024||image.height!=4032))++failed;
            std::ofstream output(name+".bgra",std::ios::binary);
            output.write(reinterpret_cast<const char*>(image.pixels.data()),image.pixels.size());
        }catch(const std::exception& e){std::cerr<<name<<" failed: "<<e.what()<<std::endl;++failed;}
    }
    return failed?1:0;
}
