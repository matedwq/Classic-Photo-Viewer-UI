#include "decode_policy.hpp"
#include "deflate.hpp"
#include "flat_raster.hpp"
#include "thumbnail_rows.hpp"
#include "webp_playback.hpp"
#include "yuv_pairs.hpp"
#include <iostream>
#include <random>
#include <stdexcept>

namespace {
using namespace cpv;
using Bytes=std::vector<std::uint8_t>;
void require(bool ok){if(!ok)throw std::runtime_error("Stage 33 parity");}
std::mt19937 rng(124);

void yuv_rows(){
    struct Plane {std::size_t width;std::vector<std::uint16_t> samples;};
    // Test clipped values, every luma code, both ranges, both matrices,
    // odd tails, both horizontal phases and all vertical phases.
    for(unsigned depth:{8u,10u,12u})for(unsigned w:{31,32,33,39,47,67,1009,4096}){
        const unsigned mask=(1u<<depth)-1;
        const unsigned c=(w+1)/2;
        std::array<Plane,3> p{};
        p[0].width=w;p[1].width=p[2].width=c;
        for(auto& plane:p)plane.samples.resize(plane.width*2);
        Bytes reference(4*w),fast(4*w);
        for(unsigned test=0;test<12;++test){
            for(auto& plane:p)for(auto& x:plane.samples)x=std::uint16_t(rng()&mask);
            if(!test)for(unsigned i=0;i<w;++i)p[0].samples[i]=i&mask;
            for(unsigned vert=0;vert<=4;++vert)for(unsigned mode=0;mode<8;++mode){
                auto run=[&](bool scalar,Bytes& out){
                    ScopedDecodePolicy policy({false,scalar,false});
                    yuv::subsampled(p,w,0,0,1,vert,mode&1,depth,mode&2,mode&4,out.data());
                };
                run(true,reference);run(false,fast);
                require(reference==fast);
            }
        }
    }
}

void rasters(){
    for(unsigned w:{57,208,4093,8192})for(unsigned step:{3,4}){
        unsigned h=31;
        FlatRaster f{w,h,step,0,w*step,false,false};
        Bytes b(w*h*step);for(auto& v:b)v=std::uint8_t(rng());
        TiffInput input{std::span<const std::uint8_t>(b)};
        auto crop=flat_region(input,f,{0,2,w,23});
        for(unsigned i=0;i<w*23;++i){
            for(unsigned k=0;k<3;++k)require(crop.pixels[i*4+k]==b[(2*w+i)*step+k]);
            require(crop.pixels[i*4+3]==255);
        }
        for(unsigned edge:{32,96,256,512,1024}){
            auto run=[&](bool scalar){
                ScopedDecodePolicy policy({false,scalar,false});
                ThumbnailRows rows(w,h,edge,{},{});
                for(unsigned y=0;y<h;++y){
                    auto row=std::span(b).subspan(w*y*step,w*step);
                    if(step==3)rows.append<3,false>(row);else rows.append<4,true>(row);
                }
                return rows.finish();
            };
            auto slow=run(true),fast=run(false);
            require(slow.pixels==fast.pixels&&slow.has_alpha==fast.has_alpha);
            auto region=f.overview(edge);
            auto opt=flat_region(input,f,region);
            ScopedDecodePolicy policy({true,true,false});
            require(flat_region(input,f,region).pixels==opt.pixels);
        }
    }
}

void png_rows(){
    for(unsigned step:{1,2,3,4,6,8}){
        Bytes src(16003),expected(src.size()),out(src.size());
        for(auto& c:src)c=std::uint8_t(rng());
        for(unsigned i=0;i<src.size();++i)
            expected[i]=std::uint8_t(src[i]+(i<step?0:expected[i-step]));
        pixel_ops::sub_filter(src.data(),out.data(),src.size(),step);
        require(out==expected);
    }
    for(unsigned stride:{7u,511u,4097u,16001u}){
        const unsigned rows=330000/stride;
        Bytes src(stride*rows);
        for(unsigned i=0;i<src.size();++i)
            src[i]=std::uint8_t(i%257<244?i%4:rng());
        for(auto mode:{deflate::BlockMode::fixed,deflate::BlockMode::dynamic,deflate::BlockMode::stored}){
            auto stream=deflate::encode_zlib(src,8,mode);
            require(deflate::inflate_zlib(stream,src.size())==src);
            std::size_t offset=0;
            deflate::inflate_zlib_rows(stream,stride,rows,[&](auto line){
                require(line.size()==stride&&std::equal(line.begin(),line.end(),src.begin()+offset));
                offset+=stride;
            });
            require(offset==src.size());
            stream.back()^=1;
            bool rejected=false;
            try{deflate::inflate_zlib_rows(stream,stride,rows,[](auto){});}
            catch(const std::runtime_error&){rejected=true;}
            require(rejected);
        }
    }
}
void frames(){
    WebpAnimation a{};
    a.width=2;a.height=1;a.loop_count=2;
    for(unsigned i=0;i<3;++i){
        WebpAnimationFrame f{};
        f.image={2,1,Bytes{std::uint8_t(i),2,3,0,4,5,6,177}};
        f.no_blend=true;f.dispose_background=i==1;f.alpha_hint=true;
        f.duration_ms=11+i;
        a.frames.push_back(std::move(f));
    }
    WebpPlayback player(a);
    for(unsigned i=0;i<6;++i){
        if(i)require(player.advance());
        require(player.image().pixels==a.frames[i%3].image.pixels&&player.delay_ms()==11+i%3);
    }
    require(!player.advance()&&player.finished()&&player.index()==2);
    a.frames[1].no_blend=false;
    WebpPlayback blended(a);
    WebpCanvas reference(2,1);
    for(unsigned i=0;i<3;++i){
        if(i)require(blended.advance());
        require(reference.show(a.frames[i]).pixels==blended.image().pixels);
    }
}
}
int main(){
    yuv_rows();rasters();png_rows();frames();
    std::cout<<"Stage 33 parity passed\n";
}
