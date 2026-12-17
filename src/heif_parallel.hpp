#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <exception>
#include <system_error>
#include <thread>

namespace cpv {
// Independent tiles or strips only. The caller participates and all helpers
// finish before an exception escapes or the borrowed input can be released.
template<class Function>
void heif_parallel_for(std::size_t first,std::size_t end,unsigned workers,Function task){
    constexpr unsigned limit=6;
    if(first>=end)return;
    if(workers>1)
        workers=std::min({workers,limit,static_cast<unsigned>(end-first),std::thread::hardware_concurrency()});
    if(workers<2){
        for(auto i=first;i<end;++i)task(i);
        return;
    }
    std::atomic_size_t next{first};
    std::array<std::exception_ptr,limit> errors{};
    auto run=[&](unsigned slot){
        try{
            for(;;){
                auto i=next.fetch_add(1,std::memory_order_relaxed);
                if(i>=end)break;
                task(i);
            }
        }catch(...){
            errors[slot]=std::current_exception();
            next.store(end,std::memory_order_relaxed);
        }
    };
    {
        std::array<std::jthread,limit-1> helpers;
        for(unsigned i=1;i<workers;++i){
            try{helpers[i-1]=std::jthread(run,i);}
            catch(const std::system_error&){break;} // Fewer threads are sufficient.
        }
        run(0);
    }
    for(const auto& error:errors)if(error)std::rethrow_exception(error);
}
}
