// Native file selection only. Use an empty scratch directory on a local volume.
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <vector>
#ifdef _WIN32
#define NOMINMAX
#include "windows_folder.hpp"
#else
#include "media.hpp"
#endif

int main(int argc,char** argv)try{
    namespace fs=std::filesystem;
    using Clock=std::chrono::steady_clock;
    if(argc!=2)return 2;
    auto dir=fs::absolute(argv[1]);
    if(!fs::create_directory(dir)&&!fs::is_directory(dir))return 3;
    auto file=[&](int n){return dir/(std::to_string(n+10000)+".jpg");};
    if(fs::is_empty(dir)){
        for(int i=0;i<10000;++i)if(!std::ofstream(file(i)).put('x'))return 4;
        if(!fs::create_directory(dir/"10000a.jpg")||!std::ofstream(dir/"10000a.txt"))return 5;
    }
    std::vector<double> first,repeat;
    for(int pass=0;pass<7;++pass){
#ifdef _WIN32
        cpv::folder::Index index;
#endif
        int origin=pass%2?0:9999;
        for(int step=0;step<11;++step){
            auto current=file(origin);
            const int delta=pass%2?-1:1;
            fs::path next,following;
            auto begin=Clock::now();
#ifdef _WIN32
            auto list=index.select(dir,current.filename().wstring(),delta);
            if(list.size()!=9999)return 6;
            next=dir/list[0];following=dir/list[1];
#else
            next=cpv::mac::adjacent(current,delta,&following);
#endif
            double ms=std::chrono::duration<double,std::milli>(Clock::now()-begin).count();
            origin=(origin+delta+10000)%10000;
            if(next!=file(origin)||following!=file((origin+delta+10000)%10000))return 7;
            (step?repeat:first).push_back(ms);
        }
    }
    auto median=[](auto& v){
        std::sort(v.begin(),v.end());
        return (v[(v.size()-1)/2]+v[v.size()/2])/2;
    };
    std::cout<<"folder 10000 first-ms "<<median(first)<<" step-ms "<<median(repeat)<<"\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 8;}
