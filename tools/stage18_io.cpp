// Developer-only companion to CPV-2. Compile the same file against both
// versions. File generation and validation are outside the timed sections.
#include "../ports/macos-arm64/detail.hpp"
#include <chrono>
#include <cstring>
#include <iostream>
#include <algorithm>
namespace fs=std::filesystem;
using namespace cpv;
using Clock=std::chrono::steady_clock;
using namespace cpv::mac;
static double elapsed(Clock::time_point t){
    return std::chrono::duration<double,std::milli>(Clock::now()-t).count();
}
static void report(std::string name,std::vector<double> x){
    if(x.empty())return;
    auto first=x.front();
    std::sort(x.begin(),x.end());
    std::cout<<name<<" first "<<first<<" median "<<x[x.size()/2]<<" p95 "<<x[(95*x.size()-1)/100]<<" ms\n";
}
static void verify(const Image& im,unsigned w,unsigned x,unsigned y){
    for(unsigned j=0;j<im.height;++j)for(unsigned i=0;i<im.width;++i){
        auto p=im.pixels.data()+4*(j*im.width+i);
        if(x+i>=w||p[0]!=std::uint8_t(x+i)||p[1]!=std::uint8_t(y+j)||p[2]!=std::uint8_t(3*(x+i)+7*(y+j))||p[3]!=255)
            throw std::runtime_error("File-backed region changed");
    }
}
static void scan(const fs::path& dir,unsigned w,unsigned h){
    auto file=dir/(std::to_string(w)+".bmp");
    {
        std::ofstream out(file,std::ios::binary);
        Bytes b(54);b[0]='B';b[1]='M';
        auto put=[&](unsigned pos,unsigned v){for(unsigned i=0;i<4;++i)b[pos+i]=std::uint8_t(v>>(8*i));};
        put(2,54+3*w*h);put(10,54);put(14,40);put(18,w);put(22,h);put(26,1+(24<<16));
        out.write(reinterpret_cast<const char*>(b.data()),b.size());
        b.resize(w*3);
        for(unsigned j=h;j--;){
            for(unsigned i=0;i<w;++i){b[3*i]=i;b[3*i+1]=j;b[3*i+2]=3*i+7*j;}
            out.write(reinterpret_cast<const char*>(b.data()),b.size());
        }
        if(!out)throw std::runtime_error("Disk write failed");
    }
    auto mp=std::to_string(w*h/1000000)+"MP ";
    std::vector<double> open,zoom,thumb[4];
    for(int run=0;run<11;++run){
        auto t=Clock::now();
        Media m(file);
        open.push_back(elapsed(t));
        if(m.still.width!=w||m.still.height!=h)throw std::runtime_error("Missing full-size image");
        unsigned x=w-1024-17*run,y=h-768-5*run;
        t=Clock::now();
        Image crop;
#ifdef CPV_STREAM_NEW
        if(m.flat){
            if(m.still.width>4096||m.still.height>4096)throw std::runtime_error("Unbounded overview");
            auto tile=regions({-int(x),-int(y),int(w-x),int(h-y)},1024,768,0).at(0);
            crop=detail_region(m,tile,{});
        }else
#endif
        {
            crop={1024,768,Bytes(1024*768*4)};
            for(unsigned j=0;j<768;++j)std::memcpy(crop.pixels.data()+4096*j,m.still.pixels.data()+4*((y+j)*w+x),4096);
        }
        zoom.push_back(elapsed(t));verify(crop,w,x,y);
        for(unsigned k=0;k<4;++k){
            const unsigned edge=std::array{96u,256u,512u,1024u}[k];
            t=Clock::now();
            try{
                auto b=thumbnail(file,edge);
                thumb[k].push_back(elapsed(t));
                if(b.width!=edge||b.height!=edge*3/4)throw std::logic_error("Wrong dimensions");
            }catch(const std::runtime_error&){
#ifndef CPV_STREAM_NEW
                if(w==8000)break;
#endif
                throw;
            }
        }
    }
    report(mp+"display",open);report(mp+"crop",zoom);
    for(unsigned k=0;k<4;++k)report(mp+std::to_string(std::array{96,256,512,1024}[k])+"px",thumb[k]);
    fs::remove(file);
}
int main(int argc,char** argv)try{
    auto dir=fs::temp_directory_path()/("cpv-io-"+std::to_string(Clock::now().time_since_epoch().count()));
    if(!fs::create_directory(dir))return 2;
    struct Guard{fs::path p;~Guard(){std::error_code ec;fs::remove_all(p,ec);}} guard{dir};
    scan(dir,4000,3000);
    if(argc==1)scan(dir,8000,6000);
#ifdef CPV_STREAM_NEW
    if(argc==1){
        auto file=dir/"large.pgm";
        {std::ofstream out(file,std::ios::binary);out<<"P5\n10000 10000\n255\n";
         Bytes row(10000);for(unsigned i=0;i<row.size();++i)row[i]=std::uint8_t(i);
         for(int j=0;j<10000;++j)out.write(reinterpret_cast<const char*>(row.data()),row.size());}
        auto start=Clock::now();
        Media m(file);
        if(!m.flat||m.still.width!=4096)throw std::runtime_error("Missing 100 MP overview");
        auto openTime=elapsed(start);
        start=Clock::now();
        auto tile=regions({-3563,-6401,6437,3599},1024,768,0).at(0);
        auto im=detail_region(m,tile,{});
        auto zoomTime=elapsed(start);
        for(unsigned j=0;j<im.height;++j)for(unsigned i=0;i<im.width;++i)
            if(im.pixels[4*(im.width*j+i)]!=std::uint8_t(3563+i))throw std::runtime_error("Bad file-backed pixel");
        std::cout<<"100MP PGM overview "<<openTime<<" ms crop "<<zoomTime<<" ms\n";
        m.source.reset();fs::remove(file);
    }
#endif
    for(auto name:{"A.jpg","B.bmp","C.png","D.jpg","E.png","other.ini"})std::ofstream(dir/name).put('x');
    if(adjacent(dir/"E.png",1)!=dir/"A.jpg"||adjacent(dir/"A.jpg",-1)!=dir/"E.png")
        throw std::runtime_error("Manual wraparound");
#ifdef CPV_STREAM_NEW
    fs::path next;
    if(adjacent(dir/"D.jpg",1,&next)!=dir/"E.png"||next!=dir/"A.jpg"||
       adjacent(dir/"B.bmp",-1,&next)!=dir/"A.jpg"||next!=dir/"E.png")
        throw std::runtime_error("Prefetch direction");
#endif
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
