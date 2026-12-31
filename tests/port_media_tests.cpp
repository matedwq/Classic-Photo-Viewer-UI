#include "../ports/macos-arm64/media.hpp"
#include "benchmark_encode.hpp"
#include "thumbnail_test_fixtures.hpp"
#include "benchmark_reference.hpp"
#include "benchmark_decode.hpp"
#include <iostream>
namespace fs=std::filesystem;
#include "../ports/macos-arm64/detail.hpp"
using Bytes=std::vector<std::uint8_t>;
Bytes fixture(bool little){
    Bytes b{static_cast<std::uint8_t>(little?'I':'M'),static_cast<std::uint8_t>(little?'I':'M')};
    auto put=[&](std::uint64_t v,unsigned n){
        for(unsigned i=0;i<n;++i)b.push_back(static_cast<std::uint8_t>(v>>(8*(little?i:n-1-i))));
    };
    put(43,2);put(8,2);put(0,2);put(16,8);put(9,8);
    auto field=[&](unsigned tag,unsigned type,std::uint64_t v){
        put(tag,2);put(type,2);put(1,8);
        auto n=type==3?2u:type==4?4u:8u;put(v,n);if(n<8)put(0,8-n);
    };
    field(256,4,17);field(257,4,12);field(258,3,8);field(259,3,1);
    field(262,3,1);field(273,16,216);field(277,3,1);field(278,4,12);field(279,16,204);
    put(0,8);while(b.size()<216)b.push_back(0);for(unsigned i=0;i<204;++i)b.push_back(i);return b;
}

void check_regions(){
    using namespace cpv;
    using namespace cpv::mac;
    auto tiles=regions({-15,-26,7000,5000},6016,3384,1);
    std::uint64_t total=0;
    for(const auto& tile:tiles)total+=std::uint64_t(tile.w)*tile.h;
    if(total!=6016ull*3384||tiles.size()!=6)throw std::runtime_error("Retina coverage");
    for(unsigned turns=0;turns<4;++turns){
        auto here=regions({-85,-32,7000,5000},4096,3000,turns,true);
        auto moved=regions({-121,-70,6964,4962},4096,3000,turns,true);
        std::uint64_t area=0;
        unsigned shared=0;
        for(auto t:here){
            area+=std::uint64_t(t.w)*t.h;
            shared+=std::find(moved.begin(),moved.end(),t)!=moved.end();
            if(t.x<85||t.y<32||t.x+t.w>4181||t.y+t.h>3032)
                throw std::runtime_error("Document tile outside visible region");
        }
        if(area!=4096ull*3000||!shared)throw std::runtime_error("Document pan reuse");
    }
    for(bool little:{false,true}){
        Media m;
        m.tiff=fixture(little);
        TiffInput input{std::span<const std::uint8_t>(m.tiff)};
        m.directories=tiff_pages(input);
        auto src=decode_tiff_region(input,m.directories.at(0).full.offset);
        for(unsigned turn=0;turn<4;++turn){
            auto expected=viewport::orient(src,turn);
            auto tile=regions({-2,-3,int(expected.width)-2,int(expected.height)-3},8,7,turn).at(0);
            auto actual=detail_region(m,tile,{});
            if(actual.width!=8||actual.height!=7)throw std::runtime_error("TIFF detail bounds");
            for(unsigned y=0;y<7;++y)
                if(!std::equal(actual.pixels.begin()+32*y,actual.pixels.begin()+32*(y+1),
                   expected.pixels.begin()+4*((y+3)*expected.width+2)))throw std::runtime_error("TIFF detail pixels");
            std::stop_source cancel;cancel.request_stop();
            try{(void)detail_region(m,tile,cancel.get_token());}
            catch(const std::runtime_error&){continue;}
            throw std::runtime_error("Cancelled tile returned");
        }
    }
    std::cout<<"Verified Retina coverage, rotated TIFF pixels and cancellation\n";
}
int main()try{
    check_regions();
    using namespace cpv::bench;
    const auto folder=fs::temp_directory_path()/("cpv-port-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    if(!fs::create_directory(folder))return 1;
    struct Guard{fs::path p;~Guard(){std::error_code ec;fs::remove_all(p,ec);}} guard{folder};
    {
        auto path=folder/"recent.jpg";
        auto replace=[&](unsigned w){
            auto bytes=thumbnail_fixture::jpeg(w,32);
            bytes.resize(65536);
            std::ofstream out(path,std::ios::binary);
            out.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());
            if(!out)throw std::runtime_error("Cache test file");
        };
        replace(64);
        auto stamp=fs::last_write_time(path);
        cpv::mac::Media first(path),again(path);
        if(!first.sharedStill||again.sharedStill!=first.sharedStill||first.frame().width!=64)return 11;
        replace(128);
        fs::last_write_time(path,stamp);
        cpv::mac::Media changed(path);
        if(changed.frame().width!=128||first.frame().width!=64||changed.sharedStill==first.sharedStill)return 12;
    }
    {
        auto path=folder/"saved.png";
        auto bytes=thumbnail_fixture::png();
        auto write=[&]{
            std::ofstream f(path,std::ios::binary);
            f.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());
            if(!f)throw std::runtime_error("PNG fixture");
        };
        write();
        auto stamp=fs::last_write_time(path);
        auto a=cpv::mac::thumbnail(path,96);
        auto before=a.pixels;
        a.pixels[0]^=255;
        if(cpv::mac::thumbnail(path,96).pixels!=before)return 13;
        if(cpv::mac::thumbnail(path,1).width!=1)return 14;
        if(cpv::mac::thumbnail(path,96).pixels!=before)return 15;
        // Same name, byte length and timestamp, new corrupt signature.
        bytes[0]=0;write();fs::last_write_time(path,stamp);
        bool rejected=false;
        try{(void)cpv::mac::thumbnail(path,96);}
        catch(const std::exception&){rejected=true;}
        if(!rejected)return 16;
        fs::remove(path);
    }
    unsigned checks=0;
    for(unsigned i=0;i<cases.size();++i){
        const auto& c=cases[i];
        std::cout<<c.name<<std::endl;
        auto bytes=encode::make(i);
        if(c.thumbnail){
            auto file=folder/"test.JPG";
            std::ofstream f(file,std::ios::binary);
            f.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());f.close();
            if(!f)return 2;
            if(i==15){
                cpv::mac::Stream input(file);
                const auto end=cpv::mac::poster_extent(input,bytes.size());
                if(end>=bytes.size()/2||end<8||std::memcmp(bytes.data()+end-4,"fcTL",4))return 31;
                // Equality includes every IDAT byte and the next chunk header.
                auto ref=cpv::decode_thumbnail(bytes,256).bitmap;
                if(cpv::mac::thumbnail(file,256).pixels!=ref.pixels)return 32;
                if(cpv::mac::thumbnail(file,256).pixels!=ref.pixels)return 33;
                std::fstream change(file,std::ios::binary|std::ios::in|std::ios::out);
                auto patch=[&](unsigned mask){
                    change.seekp(std::streamoff(end-9));
                    change.put(char(bytes[end-9]^mask));change.flush();
                    if(!change)throw std::runtime_error("Cannot update test file");
                };
                patch(1); // End of the IDAT CRC. An old cache entry is invalid.
                bool accepted=false;
                try{accepted=cpv::mac::thumbnail(file,256).pixels==ref.pixels;}
                catch(const std::runtime_error&){}
                patch(0);
                if(accepted||cpv::mac::thumbnail(file,256).pixels!=ref.pixels)return 34;
            }
            for(auto edge:{96u,256u,512u,1024u}){
                double start=detail::now();
                auto pixels=cpv::mac::thumbnail(file,edge);
                std::cout<<edge<<" px "<<detail::now()-start<<" ms\n";
                auto size=cpv::thumbnail_size(c.w,c.h,edge);
                if(pixels.width!=size.width||pixels.height!=size.height)return 3;
                if(bytes.size()<=(12u<<20)&&cpv::mac::thumbnail(file,edge).pixels!=pixels.pixels)return 17;
                if(edge==256){
                    detail::Digest digest;
                    digest.observe(pixels.pixels);
                    if(digest.value()!=detail::reference[i][1].digest)return 4;
                    ++checks;
                }
            }
            if(i==7||i==11||i==0||i==6||i==9){
                // Same name, length and timestamp, but no valid payload.
                // A path- or stat-only cache would return the last bitmap.
                auto stamp=std::filesystem::last_write_time(file);
                auto copy=bytes;
                std::fill(copy.begin()+16,copy.end(),0);
                std::ofstream bad(file,std::ios::binary);
                bad.write(reinterpret_cast<const char*>(copy.data()),copy.size());bad.close();
                if(!bad)return 18;
                std::filesystem::last_write_time(file,stamp);
                try{(void)cpv::mac::thumbnail(file,1024);return 19;}
                catch(const std::runtime_error&){}
            }
        }
        cpv::mac::Media m;
        m.decode(std::move(bytes));
        if(m.partial||m.preview)return 5;
        detail::Trial t;
        for(unsigned frame=0;frame<c.frames;++frame){
            if(frame&&(!m.animation||!m.animation->advance()||m.animation->index()!=frame))return 6;
            t.observe(c,m.frame());
        }
        if(t.pixels.value()!=detail::reference[i][0].digest)return 7;
        ++checks;
    }
    const auto first=folder/"a.png",last=folder/"z.AVIF";
    for(auto& p:{first,last,folder/"a.txt"})std::ofstream(p).put('x');
    if(cpv::mac::adjacent(first,-1)!=last||cpv::mac::adjacent(last,1)!=first)return 8;
    std::cout<<"Verified "<<checks<<" pinned display, playback and thumbnail outputs\n";
    return checks==28?0:9;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 10;}
