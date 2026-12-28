// Test-only entry point in a disposable macOS checkout. The normal AppKit
// UI, open worker and drawing code are compiled into the same translation unit.
#define main viewer_entry_point
#include "viewer.cpp"
#undef main
#include "benchmark_encode.hpp"
#include "benchmark_data.hpp"
#include "png.hpp"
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
    if(argc==2&&std::string_view(argv[1])=="--prepare"){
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
    // AppKit interprets a bare argv[1] as an open-document event. In
    // deferred tests it must have no access to the file before the clock.
    const char* name=early&&argc==2?argv[1]:std::getenv("CPV_PHOTO");
    if(!name||argc!=(early?2:1))return 2;
    if(early)launch(&build,fs::absolute(name));
    else build();
    auto& s=ui();
    send(s.app,"finishLaunching");
    if(!early&&std::getenv("CPV_SETTLED")){
        auto ready=Clock::now()+350ms;
        while(Clock::now()<ready)CFRunLoopRunInMode(kCFRunLoopDefaultMode,.005,true);
    }
    if(!early&&(s.busy||s.front.image||s.request.load()))return 7;
    const auto request=early?start:Clock::now();
    if(!early)open_file(fs::absolute(name));
    while(s.busy&&Clock::now()-start<30s)
        CFRunLoopRunInMode(kCFRunLoopDefaultMode,.001,true);
    if(!s.front.image||!s.front.width||!s.front.height)return 5;
    send(s.view,"display");
    const auto end=Clock::now();
    auto ms=[&](auto t){return std::chrono::duration<double,std::milli>(end-t).count();};
    if(s.busy||(!early&&s.request.load()!=1))return 8;
    // Compare all source pixels after stopping the display timer.
    auto data=CGDataProviderCopyData(CGImageGetDataProvider(s.front.image.get()));
    if(!data)return 9;
    auto crc=cpv::image_crc32({CFDataGetBytePtr(data),std::size_t(CFDataGetLength(data))});
    CFRelease(data);
    std::cout<<"paint "<<name<<" "<<s.front.width<<" "<<s.front.height<<" "
             <<ms(start)<<" "<<ms(request)<<" "<<s.request.load()<<" "<<crc<<std::endl;
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 6;}
