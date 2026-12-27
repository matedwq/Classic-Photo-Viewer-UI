#include "jxl.hpp"
#include "decode_policy.hpp"
#include <fstream>
#include <iterator>
#include <iostream>

int main(int argc,char**argv){
    int result=0;
    for(int i=1;i<argc;i++)try{
        std::ifstream input(argv[i],std::ios::binary);
        std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(input),{}};
        cpv::JxlPlayback playback(bytes,false,true);
        const bool progressive=playback.count()==1&&!playback.finished();
        if(progressive&&(!playback.advance()||!playback.finished()))
            throw std::logic_error("missing final refinement");
        cpv::ScopedDecodePolicy serial({true});
        cpv::JxlPlayback reference(bytes);
        if(playback.count()!=reference.count())throw std::logic_error("frame count");
        for(std::size_t k=0;k<reference.count();k++){
            if(k&&(!reference.advance()||!playback.advance()))throw std::logic_error("ended early");
            const auto& a=playback.image();
            const auto& b=reference.image();
            if(a.width!=b.width||a.height!=b.height||a.pixels!=b.pixels||playback.delay_ms()!=reference.delay_ms())
                throw std::logic_error("refinement or animation mismatch");
        }
        std::cout<<argv[i]<<" PASS "<<reference.count()<<' '<<progressive<<std::endl;
    }catch(const std::exception& e){
        std::cout<<argv[i]<<" FAIL "<<e.what()<<std::endl;
        result=1;
    }
    return result;
}
