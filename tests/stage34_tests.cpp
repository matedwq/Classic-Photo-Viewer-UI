#include "gif_palette.hpp"
#include "gif_playback.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>

namespace {
using namespace cpv;
void check(bool ok){
    if(!ok)throw std::runtime_error("GIF playback mismatch");
}
void palettes(){
    for(unsigned colors:{2,3,8,15,16,17,63,256}){
        std::vector<gif_detail::Colour> table;
        for(unsigned i=0;i<colors;++i)
            table.push_back({std::uint8_t(i*3),std::uint8_t(i*7),std::uint8_t(255-i),std::uint8_t(i?255:0)});
        for(unsigned length:{1,7,8,11,16,63,64,65,79,127,256,1027}){
            std::vector<std::uint8_t> indices(length),actual(length*4+5,23),expected=actual;
            for(unsigned i=0;i<length;++i){
                indices[i]=std::uint8_t((i*73+31)%colors);
                const auto& entry=table[indices[i]];
                std::copy(entry.begin(),entry.end(),expected.begin()+1+i*4);
            }
            for(bool scalar:{false,true}){
                ScopedDecodePolicy policy({false,scalar});
                std::fill(actual.begin(),actual.end(),23);
                gif_detail::expand(indices.data(),actual.data()+1,length,table);
                check(actual==expected);
            }
            std::vector<std::uint8_t> b(length*4,255);
            check(gif_detail::opaque(b));
            for(unsigned i=3;i<b.size();i+=4){
                b[i]=254;
                check(!gif_detail::opaque(b));
                b[i]=255;
            }
        }
    }
}
Gif mixed(){
    Gif g;g.width=19;g.height=9;g.loop_count=1;
    for(unsigned i=0;i<6;++i){
        auto& f=g.frames.emplace_back();
        f.image.width=g.width;f.image.height=g.height;
        f.delay_cs=std::uint16_t(i);f.dispose=GifDispose(i%4);
        if(i%2){
            f.palette={{4,5,6,255},{7,8,std::uint8_t(i),255}};
            for(unsigned j=0;j<171;++j)f.indices.push_back((j+i)&1);
        }else{
            f.image.pixels.assign(171*4,255);
            for(unsigned j=0;j<171;++j)f.image.pixels[4*j]=std::uint8_t(j+i);
        }
    }
    return g;
}
void compare(const Gif& g,bool direct){
    GifCanvas reference(g);
    GifPlayback player(g);
    check(player.opaque_sequence()==direct);
    for(int pass=0;pass<2;++pass){
        reference.reset();
        for(std::size_t i=0;i<g.frames.size();++i){
            if(pass||i)check(player.advance());
            const auto& f=g.frames[i];
            check(player.retained_opaque()==(direct&&f.indices.empty()));
            check(player.index()==i&&player.completed_plays()==std::uint64_t(pass));
            check(player.delay_ms()==(f.delay_cs<2?100u:10u*f.delay_cs));
            check(reference.show(f).pixels==player.image().pixels);
        }
    }
    const auto last=player.image().pixels;
    check(!player.advance()&&player.finished()&&last==player.image().pixels);
}
void overlay(){
    for(unsigned w:{15,16,17,31,32,33,64,127,256})for(unsigned kind=0;kind<3;++kind){
        Gif g;g.width=w+3;g.height=7;
        for(unsigned frame=0;frame<9;++frame){
            auto& f=g.frames.emplace_back();
            f.x=1;f.y=frame%4;f.image.width=w;f.image.height=3;
            f.dispose=GifDispose(frame%4);
            if(kind){
                f.palette={{11,12,13,255},{53,99,47,0},{0,55,41,255},{9,9,9,std::uint8_t(kind==2?0:255)}};
            }
            for(unsigned j=0;j<w*3;++j){
                auto value=std::uint8_t(j<w?1:j<2*w?0:(j+frame)%4);
                if(kind)f.indices.push_back(value);
                else f.image.pixels.insert(f.image.pixels.end(),{8,29,77,std::uint8_t(value==1?0:255)});
            }
        }
        GifCanvas ref(g),native(g);
        for(const auto& frame:g.frames){
            {ScopedDecodePolicy scalar({false,true});ref.show(frame);}
            check(native.show(frame).pixels==ref.image().pixels);
        }
    }
}
void sequences(){
    auto g=mixed();
    compare(g,true);
    g.frames.back().palette.front()[3]=0;
    compare(g,false);
    g=mixed();
    g.frames[2].image.pixels.back()=0;
    compare(g,false);
    g=mixed();
    auto& f=g.frames[3];f.image.width=17;f.x=1;f.indices.resize(17*9);
    compare(g,false);
    for(auto bad:{0,1,2,3}){
        auto broken=mixed();
        auto& x=broken.frames[0];
        if(!bad)x.image.pixels.back()=1;
        if(bad==1)x.image.pixels.pop_back();
        if(bad==2)x.dispose=GifDispose(9);
        if(bad==3){x=broken.frames[1];x.indices.back()=255;}
        bool rejected=false;
        try{GifPlayback invalid(std::move(broken));}catch(const std::runtime_error&){rejected=true;}
        check(rejected);
    }
}
}
int main(){
    palettes();overlay();sequences();
    std::cout<<"Stage 34 GIF palettes, disposal, timing and loop equivalence PASS\n";
}
