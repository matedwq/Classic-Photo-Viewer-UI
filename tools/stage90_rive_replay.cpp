// Run on local copies of the RIVE 7 entries identified by SHA-256 in
// docs/stage90-research.csv. Input files are neither retained nor exported.
#include <source_location>
#include "decode_policy.hpp"
#include "scene.hpp"
#include "thumbnail_decode.hpp"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string_view>

namespace {
void check(bool v,std::source_location at=std::source_location::current()){if(!v)throw std::runtime_error("Rive replay mismatch at line "+std::to_string(at.line()));}
std::uint64_t hash(const cpv::Image& im){
    check(im.width&&im.height&&im.pixels.size()==std::uint64_t(im.width)*im.height*4);
    std::uint64_t value=0;
    for(auto p:im.pixels)value=value*131+p;
    return value;
}
void test(std::filesystem::path p,bool negative){
    std::ifstream f(p,std::ios::binary);
    std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(f),{}};
    check(bytes.size()>=8);
    if(negative){
        unsigned rejected=0;
        try{cpv::ScenePlayback play(bytes);}catch(const std::runtime_error&){++rejected;}
        for(unsigned edge:{96,128,256,512,1024})
            try{cpv::decode_thumbnail(bytes,edge);}catch(const std::runtime_error&){++rejected;}
        check(rejected==6);
        return;
    }
    auto s=cpv::parse_scene(bytes);
    cpv::ScenePlayback player(bytes);
    check(s.preview&&s.frames&&s.frames<=2000&&s.info.format=="Rive");
    std::uint64_t period=0,signature=0,first=hash(player.image());
    unsigned changes=0,holds=0,visible=0;
    for(unsigned edge:{96,128,256,512,1024}){
        auto thumb=cpv::decode_thumbnail(bytes,edge).bitmap;
        check(std::max(thumb.width,thumb.height)<=edge);
        cpv::ScopedDecodePolicy scalar({true,true});
        auto reference=cpv::decode_thumbnail(bytes,edge).bitmap;
        check(thumb.width==reference.width&&thumb.height==reference.height&&thumb.pixels==reference.pixels);
        for(std::size_t k=3;k<reference.pixels.size();k+=4)
            if(reference.pixels[k]){++visible;break;}
    }
    std::vector<std::uint64_t> frames;
    unsigned plays=s.plays||s.frames==1?1:2;
    for(unsigned n=0;n<plays;++n){
        for(unsigned i=0;i<s.frames;++i){
            check(player.index()==i);
            auto id=hash(player.image());
            if(!n){
                cpv::ScopedDecodePolicy scalar({true,true});
                auto direct=s.draw(i,0);
                check(player.image().pixels==direct.pixels);
                frames.push_back(id);
                signature=signature*131+id;
                if(i)changes+=id!=frames[i-1];
                if(s.frames>1){
                    check(player.presentation_ns()==s.durationNS.at(i));
                    period+=player.presentation_ns();
                }
            }else check(id==frames[i]);
            if((n||i)&&player.unchanged()){
                ++holds;
                check(id==frames[i?i-1:s.frames-1]);
            }
            check(player.advance()==(i+1<s.frames||plays==2));
        }
        if(plays==2)check(player.completed_plays()==n+1);
    }
    std::cout<<p.stem().string()<<','<<s.info.width<<','<<s.info.height<<','<<s.frames<<','<<plays<<','
             <<period<<','<<first<<','<<signature<<','<<changes<<','<<holds<<','<<visible<<'\n'<<std::flush;
}
}
int main(int n,char** paths){
    if(n<2)return 2;
    bool negative=std::string_view(paths[1])=="--reject";
    if(!negative)std::cout<<"sha256,width,height,frames,plays_checked,duration_ns,first_bgra131,frames_bgra131,changes,held_samples,visible_thumbnails\n";
    for(int i=negative?2:1;i<n;++i)try{test(paths[i],negative);}
    catch(const std::exception& e){std::cerr<<paths[i]<<' '<<e.what()<<'\n';return 1;}
}
