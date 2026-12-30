// Isolate the Mac presentation step after a full-replacement APNG or
// lossless WebP frame has been decoded into runs. No player or screen timer.
#include "animation_rows.hpp"
#include "animation_buffers.hpp"
#include "pixel_ops.hpp"
#ifdef __APPLE__
#include "cocoa.hpp"
#endif
#include <chrono>
#include <deque>
#include <iomanip>
#include <iostream>
namespace {
using namespace cpv;
using namespace cpv::mac;
using Byte=std::uint8_t;
using Clock=std::chrono::steady_clock;
constexpr unsigned w=1280,h=720,count=24,bytes=w*h*4;
struct Sample {
    AnimationRows rows;
    std::vector<Byte> reference;
    Sample(unsigned kind,unsigned f):reference(bytes){
        Image tmp{w,h,{}};
        std::vector<Byte> line(4*w);
        for(unsigned y=0;y<h;y+=12){
            for(unsigned x=0;x<w;++x){
                // A small moving overlay, vertical wipe, or changing background.
                const unsigned left=31*f,top=12*f;
                const unsigned index=kind==0?(x>=left&&x<left+176&&y>=top&&y<top+144?f+1:0):
                                     kind==1?(x<54*f?29:0):f;
                for(unsigned c=0;c<4;++c)line[4*x+c]=Byte(c*13+x/24+17*index+7*y);
            }
            if(!rows.append_run(line,12,tmp))throw std::runtime_error("packing");
            for(unsigned i=0;i<12;++i)
                pixel_ops::convert(line.data(),reference.data()+4*w*(y+i),w,
                                   pixel_ops::Op::premultiply,pixel_ops::Isa::scalar);
        }
    }
};
void test(unsigned kind){
    std::vector<Sample> full;
    full.reserve(count);
    for(unsigned i=0;i<count;++i)full.emplace_back(kind,i);
    for(unsigned pass=0;pass<6;++pass){
        AnimationBuffers stream;
#ifdef __APPLE__
        std::deque<Picture> queue;
#else
        std::deque<std::pair<std::unique_ptr<AnimationBuffers::Frame>,const Byte*>> queue;
#endif
        auto verify=[&](unsigned i){
#ifdef __APPLE__
            auto data=CGDataProviderCopyData(CGImageGetDataProvider(queue.front().get()));
            const bool valid=data&&CFDataGetLength(data)==bytes&&
                !std::memcmp(CFDataGetBytePtr(data),full[i].reference.data(),bytes);
            if(data)CFRelease(data);
#else
            const bool valid=!std::memcmp(queue.front().second,full[i].reference.data(),bytes);
#endif
            if(!valid)throw std::runtime_error("frame mismatch");
        };
        double sum=0;
        for(unsigned i=0;i<count;++i){
            if(i>=4)verify(i-4);
            auto start=Clock::now();
            if(i>=4)queue.pop_front();
            auto frame=AnimationBuffers::acquire(&stream,bytes);
            auto convert=[](const Byte* src,Byte* dst,unsigned n){
                pixel_ops::convert(src,dst,n,pixel_ops::Op::premultiply);
            };
            auto& rows=full[i].rows;
#ifdef CPV_BASE_SURFACE
            auto p=frame->data();
            rows.render(0,h,p,convert);
#else
            auto p=frame->render(rows,[&](auto* dst,const auto& prev){
                rows.update(0,h,dst,convert,prev);
            });
#endif
#ifdef __APPLE__
            queue.emplace_back(make_picture(w,h,std::move(frame),p,bytes));
#else
            queue.emplace_back(std::move(frame),p);
#endif
            sum+=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
        }
        for(unsigned i=count-4;i<count;++i){verify(i);queue.pop_front();}
        std::cout<<kind<<" "<<pass<<" "<<sum<<"\n";
    }
}
}
int main()try{
    std::cout<<std::fixed<<std::setprecision(6);
    for(unsigned i=0;i<3;++i)test(i);
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
