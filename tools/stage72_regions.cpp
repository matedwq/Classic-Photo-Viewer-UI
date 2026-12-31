// Replay four off-centre tiles with and without the page's culling index.
// Feed one document on stdin. Timings are microseconds for the same work.
#include "scene.hpp"
#include "viewport.hpp"
#include <algorithm>
#include <chrono>
#include <iostream>
#include <iterator>

int main()try {
    using namespace cpv;
    using Clock=std::chrono::steady_clock;
    std::cin.sync_with_stdio(false);
    std::vector<std::uint8_t> data{std::istreambuf_iterator<char>(std::cin),{}};
    auto s=parse_scene(data);
    if(!s.prepare)return 2;
    std::shared_ptr<SvgPage> page;
    auto initial=s.prepare(0,0,&page);
    if(!page||page->text.empty())return 2;
    auto w=initial.width*2,h=initial.height*2;
    auto width=std::min(397u,w),height=std::min(251u,h);
    double times[2]{};
    for(unsigned k=0;k<4;++k){
        SvgViewport tile{w,h,(w-width)*k/3,(h-height)*((k*3+1)%4)/3,width,height};
        Image image[2];
        for(unsigned i=0;i<2;++i){
            unsigned indexed=(k+i)&1;
            std::vector<SvgPage::TextRun> saved;
            if(!indexed)page->text.swap(saved);
            auto start=Clock::now();
            image[indexed]=viewport::vector_region(*page,tile,{});
            times[indexed]+=std::chrono::duration<double,std::micro>(Clock::now()-start).count();
            if(!indexed)page->text.swap(saved);
        }
        if(image[0].pixels!=image[1].pixels||image[0].width!=width||image[0].height!=height||
           image[1].width!=width||image[1].height!=height)return 1;
    }
    std::cout<<page->text.size()<<" "<<times[0]<<" "<<times[1]<<"\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 3;}
