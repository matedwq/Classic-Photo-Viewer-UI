#include "av1_directional_prediction.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
namespace {
using cpv::av1_predict_directional;
using cpv::av1_predict_directional_filtered;
void check(bool ok){if(!ok)throw std::runtime_error("AV1 directional prediction check");}
template<class F>void reject(F f){try{f();}catch(const std::runtime_error&){return;}throw std::runtime_error("invalid directional input accepted");}
void self_test(){
    std::array<std::uint16_t,128> t{},l{};
    std::array<std::uint16_t,4097> out{};
    unsigned count=0;
    for(unsigned d:{8u,10u,12u})for(unsigned w:{4u,8u,16u,32u,64u})for(unsigned h:{4u,8u,16u,32u,64u}){
        if(std::max(w,h)>4*std::min(w,h))continue;
        auto top=std::span(t).first(w+std::min(w,h)),left=std::span(l).first(h+std::min(w,h)),dst=std::span(out).first(w*h);
        const auto max=static_cast<std::uint16_t>((1u<<d)-1);
        for(auto v:{std::uint16_t(0),std::uint16_t(max/2),max}){
            std::fill(top.begin(),top.end(),v);std::fill(left.begin(),left.end(),v);
            for(int base:{45,67,90,113,135,157,180,203})for(int delta=-3;delta<=3;++delta){
                out.fill(65535);
                av1_predict_directional(d,w,h,base+3*delta,top,left,v,dst);
                check(std::all_of(dst.begin(),dst.end(),[=](auto q){return q==v;}));
                check(out[w*h]==65535);++count;
            }
        }
        for(unsigned i=0;i<top.size();++i)top[i]=static_cast<std::uint16_t>(i*max/(top.size()-1));
        for(unsigned i=0;i<left.size();++i)left[i]=static_cast<std::uint16_t>(i*max/(left.size()-1));
        for(unsigned a:{45u,90u,135u,180u}){
            av1_predict_directional(d,w,h,a,top,left,max/2,dst);
            for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x){
                const auto v=a==45?top[std::min<std::size_t>(x+y+1,top.size()-1)]:
                    a==90?top[x]:a==180?left[y]:x==y?max/2:x>y?top[x-y-1]:left[y-x-1];
                check(dst[y*w+x]==v);
            }
            ++count;
        }
    }
    unsigned filtered=0;
    for(unsigned d:{8u,10u,12u})for(unsigned w:{4u,8u,16u,32u,64u})for(unsigned h:{4u,8u,16u,32u,64u}){
        if(std::max(w,h)>4*std::min(w,h))continue;
        auto top=std::span(t).first(w+std::min(w,h)),left=std::span(l).first(h+std::min(w,h)),dst=std::span(out).first(w*h);
        const auto max=static_cast<std::uint16_t>((1u<<d)-1);
        for(auto v:{std::uint16_t(0),std::uint16_t(max/2),max}){
            std::fill(top.begin(),top.end(),v);std::fill(left.begin(),left.end(),v);
            for(int base:{45,67,90,113,135,157,180,203})for(int delta=-3;delta<=3;++delta)
                for(bool smooth:{false,true}){
                    out.fill(65535);
                    av1_predict_directional_filtered(d,w,h,base+3*delta,top,left,v,smooth,
                        std::max(1u,w/2),std::max(1u,h/2),dst);
                    check(std::all_of(dst.begin(),dst.end(),[=](auto q){return q==v;}));
                    check(out[w*h]==65535);++filtered;
                }
        }
    }
    std::cout<<"AV1 filtered directional prediction: "<<filtered<<" constant blocks PASS\n";
    t.fill(0);l.fill(0);
    auto top=std::span(t).first(8),left=std::span(l).first(8),dst=std::span(out).first(16);
    reject([&]{av1_predict_directional(9,4,4,45,top,left,0,dst);});
    reject([&]{av1_predict_directional(8,4,4,44,top,left,0,dst);});
    reject([&]{av1_predict_directional(8,4,4,45,top.first(7),left,0,dst);});
    reject([&]{av1_predict_directional(8,4,4,45,top,left,256,dst);});
    reject([&]{av1_predict_directional(8,4,4,45,top,left,0,dst.first(15));});
    reject([&]{av1_predict_directional_filtered(8,4,4,45,top,left,0,false,0,4,dst);});
    reject([&]{av1_predict_directional_filtered(8,4,4,45,top,left,0,false,4,5,dst);});
    std::cout<<"AV1 directional prediction: "<<count<<" constant/diagonal/axis blocks and bounds PASS\n";
}
void external(const char* in,const char* out,bool filtered=false){
    std::ifstream src(std::filesystem::path(in),std::ios::binary);
    std::ofstream dst(std::filesystem::path(out),std::ios::binary|std::ios::trunc);
    check(bool(src)&&bool(dst));
    std::array<std::uint16_t,128> t{},l{};
    std::array<std::uint16_t,4096> o{};
    unsigned d,w,h,a,c,n=0;
    while(src>>d){
        check(bool(src>>w>>h>>a>>c)&&w>=4&&h>=4&&w<=64&&h<=64&&c<=65535);
        unsigned sm=0,mw=w,mh=h;
        if(filtered)check(bool(src>>sm>>mw>>mh)&&sm<=1);
        const unsigned ext=std::min(w,h);
        for(unsigned i=0;i<w+ext;++i){unsigned v;check(bool(src>>v)&&v<=65535);t[i]=static_cast<std::uint16_t>(v);}
        for(unsigned i=0;i<h+ext;++i){unsigned v;check(bool(src>>v)&&v<=65535);l[i]=static_cast<std::uint16_t>(v);}
        auto block=std::span(o).first(w*h);
        if(filtered)av1_predict_directional_filtered(d,w,h,a,std::span(t).first(w+ext),
            std::span(l).first(h+ext),static_cast<std::uint16_t>(c),sm!=0,mw,mh,block);
        else av1_predict_directional(d,w,h,a,std::span(t).first(w+ext),std::span(l).first(h+ext),static_cast<std::uint16_t>(c),block);
        dst<<(filtered?"F":"A");for(auto v:block)dst<<' '<<v;dst<<'\n';++n;
    }
    check(src.eof()&&n>0&&bool(dst));dst.close();check(bool(dst));
    std::cout<<"AV1 external directional prediction: "<<n<<" blocks\n";
}
}
int main(int argc,char** argv){
    try{if(argc==4&&std::string(argv[1])=="--external-vectors")external(argv[2],argv[3]);
        else if(argc==4&&std::string(argv[1])=="--filtered-vectors")external(argv[2],argv[3],true);
        else{check(argc==1);self_test();}return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
