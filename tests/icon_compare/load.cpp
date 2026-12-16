#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "sizes.hpp"
#include <algorithm>
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
void check(bool ok) {if(!ok) throw std::runtime_error("bad icon resource");}
struct Entry {int n; int id;};
std::vector<Entry> group() {
    const auto h=GetModuleHandleW(nullptr);
    const auto res=FindResourceW(h,MAKEINTRESOURCEW(101),MAKEINTRESOURCEW(14));
    check(res!=nullptr);
    const auto bytes=SizeofResource(h,res);
    auto ptr=static_cast<const unsigned char*>(LockResource(LoadResource(h,res)));
    check(bytes>=6 && ptr);
    auto word=[&](int pos){return int(ptr[pos])+(int(ptr[pos+1])<<8);};
    check(word(0)==0 && word(2)==1 && bytes==6u+14u*word(4));
    std::vector<Entry> entries;
    for(int i=0;i<word(4);++i) {
        int k=6+14*i;
        int n=ptr[k]?int(ptr[k]):256;
        check(ptr[k]==ptr[k+1] && word(k+6)==32);
        entries.push_back({n,word(k+12)});
    }
    return entries;
}
void validate(HICON icon,int n) {
    ICONINFO info{};
    check(GetIconInfo(icon,&info)!=FALSE);
    BITMAP bm{};
    check(GetObjectW(info.hbmColor,sizeof(bm),&bm)==sizeof(bm));
    check(bm.bmWidth==n && bm.bmHeight==n && bm.bmBitsPixel==32);
    check(DeleteObject(info.hbmColor)!=FALSE);
    if(info.hbmMask) check(DeleteObject(info.hbmMask)!=FALSE);
}
}
int main(int argc,char** argv) {
    if(argc!=3) return 2;
    const int variant=std::stoi(argv[1]),count=std::stoi(argv[2]);
    auto expected=comparison::sizes(count==50);
    auto entries=group();
    check(entries.size()==expected.size() && int(entries.size())==count);
    for(auto e:entries) {
        const int n=e.n;
        check(expected.erase(n)==1 && e.id>0);
        auto load=[&] {
            return static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr),
                MAKEINTRESOURCEW(101),IMAGE_ICON,n,n,LR_DEFAULTCOLOR));
        };
        auto icon=load();
        check(icon!=nullptr);
        validate(icon,n);
        check(DestroyIcon(icon)!=FALSE);
        std::array<double,31> samples{};
        for(auto& t:samples) {
            auto start=std::chrono::steady_clock::now();
            auto h=load();
            t=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count();
            check(h && DestroyIcon(h));
        }
        std::sort(samples.begin(),samples.end());
        std::cout<<"LOAD "<<variant<<" "<<count<<" "<<n<<" "<<samples[15]<<" "<<samples[29]<<"\n";
    }
    check(expected.empty());
    std::cout<<"GROUP PASS "<<variant<<" "<<count<<" exact 32-bit sizes\n";
}
