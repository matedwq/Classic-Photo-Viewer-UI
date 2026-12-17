#include "thumbnail_admission.hpp"
#include <atomic>
#include <chrono>
#include <future>
#include <iostream>
#include <thread>
#include <vector>

namespace {
using namespace std::chrono_literals;
unsigned checks=0;
void check(bool ok,const char* label){++checks;if(!ok)throw std::runtime_error(label);}
void wait_queued(const cpv::ThumbnailAdmission& gate,std::size_t n){
    const auto until=std::chrono::steady_clock::now()+2s;
    while(gate.stats().waiting<n&&std::chrono::steady_clock::now()<until)std::this_thread::yield();
    check(gate.stats().waiting==n,"bounded test rendezvous");
}
bool cancel(void* p) noexcept{return static_cast<std::atomic_bool*>(p)->load();}
}
int main(){try{
    cpv::ThumbnailAdmission gate(1,2);auto held=gate.acquire();
    std::vector<unsigned> order;std::mutex order_mutex;
    auto worker=[&](unsigned id){auto permit=gate.acquire(2s);std::lock_guard lock(order_mutex);order.push_back(id);};
    auto first=std::async(std::launch::async,worker,1u);wait_queued(gate,1);
    auto second=std::async(std::launch::async,worker,2u);wait_queued(gate,2);
    bool full=false;try{auto ignored=gate.acquire();}catch(const cpv::ThumbnailError& e){full=e.reason()==cpv::ThumbnailFailure::busy;}
    check(full,"only overflow is rejected as busy");held={};first.get();second.get();
    check(order==std::vector<unsigned>({1,2}),"waiting requests complete FIFO");
    check(gate.stats().active==0&&gate.stats().waiting==0&&gate.stats().peak_active==1,"all permits returned");
    held=gate.acquire();bool timed=false;
    const auto started=std::chrono::steady_clock::now();
    try{auto ignored=gate.acquire(40ms);}catch(const cpv::ThumbnailError& e){timed=e.reason()==cpv::ThumbnailFailure::timeout;}
    check(timed&&std::chrono::steady_clock::now()-started<1s,"queue wait has bounded timeout");
    check(gate.stats().waiting==0,"expired waiter removed");
    std::atomic_bool cancelled=false;
    auto pending=std::async(std::launch::async,[&]{try{auto ignored=gate.acquire(2s,{cancel,&cancelled});return false;}catch(const cpv::ThumbnailError& e){return e.reason()==cpv::ThumbnailFailure::cancelled;}});
    wait_queued(gate,1);cancelled=true;check(pending.get(),"queued request observes cancellation");
    check(gate.stats().waiting==0,"cancelled waiter removed");held={};
    cpv::ThumbnailAdmission two;auto a=two.acquire();auto b=two.try_acquire_spare();
    check(b&&!two.try_acquire_spare()&&two.stats().waiting==0,"helper uses only an idle slot");
    check(two.stats().active==2&&two.stats().peak_active==2,"two bounded active decoders");
    auto moved=std::move(a);check(two.stats().active==2,"permit move preserves ownership");
    moved={};b={};check(two.stats().active==0,"moved permits release once");
    std::cout<<"thumbnail admission: "<<checks<<" checks PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<"thumbnail admission FAIL: "<<e.what()<<'\n';return 1;}}
