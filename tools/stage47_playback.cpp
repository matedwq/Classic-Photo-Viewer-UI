#include "jxl.hpp"
#include "avif_playback.hpp"
#include "decode_policy.hpp"
#include <fstream>
#include <iterator>
#include <iostream>

// Compare the actual delivery policies. Only the reference runs under a
// serial override, including every subsequent advance() call.
static void compare(const cpv::Image& a,const cpv::Image& b){
    if(a.width!=b.width||a.height!=b.height||a.pixels!=b.pixels)
        throw std::logic_error("refinement or animation mismatch");
}
static unsigned verifyAvif(const std::vector<std::uint8_t>& bytes){
    cpv::AvifPlayback playback(bytes);
    auto reference=[&]{cpv::ScopedDecodePolicy serial({true,true});return cpv::AvifPlayback(bytes);}();
    for(unsigned i=1;i<=2048;++i){
        compare(playback.image(),reference.image());
        if(playback.index()!=reference.index()||playback.delay_ms()!=reference.delay_ms())
            throw std::logic_error("AVIF timing mismatch");
        auto advanced=playback.advance();
        cpv::ScopedDecodePolicy serial({true,true});
        if(advanced!=reference.advance()||playback.completed_plays()!=reference.completed_plays())
            throw std::logic_error("AVIF loop mismatch");
        if(!advanced||playback.completed_plays())return i;
    }
    throw std::logic_error("AVIF presentation limit");
}
int main(int argc,char**argv){
    int result=0;
    for(int i=1;i<argc;i++)try{
        std::ifstream input(argv[i],std::ios::binary);
        std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(input),{}};
        if(cpv::avif_kind(bytes)==cpv::AvifKind::sequence){
            const auto n=verifyAvif(bytes);
            std::cout<<argv[i]<<" PASS "<<n<<" 0"<<std::endl;
            continue;
        }
        auto inputCopy=bytes;
        cpv::JxlPlayback playback(std::move(inputCopy),false,true);
        const bool progressive=playback.count()==1&&!playback.finished();
        if(progressive&&(!playback.advance()||!playback.finished()))
            throw std::logic_error("missing final refinement");
        auto reference=[&]{cpv::ScopedDecodePolicy serial({true,true});return cpv::JxlPlayback(bytes);}();
        if(playback.count()!=reference.count())throw std::logic_error("frame count");
        for(std::size_t k=0;k<reference.count();k++){
            if(k&&!playback.advance())throw std::logic_error("ended early");
            cpv::ScopedDecodePolicy serial({true,true});
            if(k&&!reference.advance())throw std::logic_error("reference ended early");
            compare(playback.image(),reference.image());
            if(playback.delay_ms()!=reference.delay_ms())throw std::logic_error("JPEG XL timing mismatch");
        }
        std::cout<<argv[i]<<" PASS "<<reference.count()<<' '<<progressive<<std::endl;
    }catch(const std::exception& e){
        std::cout<<argv[i]<<" FAIL "<<e.what()<<std::endl;
        result=1;
    }
    return result;
}
