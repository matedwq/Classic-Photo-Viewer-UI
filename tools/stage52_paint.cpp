// Test-only entry point in a disposable macOS checkout. The normal AppKit
// UI, open worker and drawing code are compiled into the same translation unit.
#define main viewer_entry_point
#include "viewer.cpp"
#undef main
#include "benchmark_encode.hpp"
#include "benchmark_data.hpp"
#include <type_traits>
#include <cstdlib>

template<class Build> void launch(Build setup,std::filesystem::path path){
    if constexpr(std::is_invocable_v<Build,std::filesystem::path>){
        setup(std::move(path));
    }else{
        setup();
        cpv::mac::open_file(std::move(path));
    }
}

int main(int argc,char** argv)try{
    using namespace cpv::mac;
    const auto start=Clock::now();
    if(argc!=2)return 2;
    if(std::string_view(argv[1])=="--prepare"){
        for(unsigned i=0;i<cpv::bench::cases.size();++i){
            if(cpv::bench::cases[i].frames>1&&i!=13)continue;
            auto data=cpv::bench::encode::make(i);
            if(data.size()!=cpv::bench::sizes[i])return 3;
            std::ofstream out("sample-"+std::to_string(i),std::ios::binary);
            out.write(reinterpret_cast<const char*>(data.data()),data.size());
            out.close();
            if(!out)return 4;
        }
        return 0;
    }
    Pool pool;
    // Both real startup orders. A deferred open delivers the file after
    // launch. A command-line open supplies the path at program entry.
    bool early=std::getenv("CPV_CLI")!=nullptr;
    if(early)launch(&build,fs::absolute(argv[1]));
    else build();
    auto& s=ui();
    send(s.app,"finishLaunching");
    if(!early&&std::getenv("CPV_SETTLED")){
        auto ready=Clock::now()+350ms;
        while(Clock::now()<ready)CFRunLoopRunInMode(kCFRunLoopDefaultMode,.005,true);
    }
    const auto request=early?start:Clock::now();
    if(!early)open_file(fs::absolute(argv[1]));
    while(!s.front.image&&s.busy&&Clock::now()-start<30s)
        CFRunLoopRunInMode(kCFRunLoopDefaultMode,.001,true);
    if(!s.front.image||!s.front.width||!s.front.height)return 5;
    send(s.view,"display");
    const auto end=Clock::now();
    auto ms=[&](auto t){return std::chrono::duration<double,std::milli>(end-t).count();};
    std::cout<<"paint "<<argv[1]<<" "<<s.front.width<<" "<<s.front.height<<" "
             <<ms(start)<<" "<<ms(request)<<std::endl;
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 6;}
