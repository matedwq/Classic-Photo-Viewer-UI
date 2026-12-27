#pragma once
#include "heif_parallel.hpp"
#include <algorithm>
#include <array>
#include <exception>
#include <thread>
#include <system_error>

namespace cpv::raw {
// Independent row ranges. Each worker owns its predictor/line buffers.
// Fall back to the caller if a shell host cannot allocate a worker.
template<class F> void rows(unsigned height, unsigned width, F process){
    DecodeLanes lanes(std::min({4u,
        1u+unsigned(std::size_t(width)*height/1500000),height}));
    const auto count=lanes.count();
    if(count<2){process(0,height);return;}
    std::array<std::exception_ptr,4> errors{};
    auto run=[&,policy=decode_policy](unsigned i){
        ScopedDecodePolicy scope(policy);
        try{process(i*height/count,(i+1)*height/count);}
        catch(...){errors[i]=std::current_exception();}
    };
#ifdef __APPLE__
    dispatch_apply_f(count,DISPATCH_APPLY_AUTO,&run,[](void* context,std::size_t i){
        (*static_cast<decltype(run)*>(context))(unsigned(i));
    });
#else
    {
        std::array<std::jthread,3> pool;
        for(unsigned i=1;i<count;++i){
            try{pool[i-1]=std::jthread(run,i);}
            catch(const std::system_error&){run(i);}
        }
        run(0);
    }
#endif
    for(auto& e:errors)if(e)std::rethrow_exception(e);
}
}
