// Compile against either qualified archive with the same flags. Read a
// verified sequence once. Serial decoding makes process CPU time comparable
// under different host loads. Hashing and the file read are outside timing.
#include "decode_policy.hpp"
#include "heif_playback.hpp"
#include "thumbnail_decode.hpp"
#include "png.hpp"
#include <ctime>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>

int main(int argc,char** argv)try{
    if(argc!=2)return 2;
    using namespace cpv;
    std::ifstream f(argv[1],std::ios::binary);
    std::vector<std::uint8_t> bytes(std::istreambuf_iterator<char>(f),{});
    ScopedDecodePolicy scope({true,false,false});
    auto stamp=[](){return 1000.*std::clock()/CLOCKS_PER_SEC;};
    const double start=stamp();
    auto thumb=decode_thumbnail(bytes,256);
    auto ms=stamp()-start;
    std::cout<<"thumb "<<ms<<" "<<image_crc32(thumb.bitmap.pixels)<<std::endl;
    const double before=stamp();
    HeifPlayback player(bytes);
    const auto open=stamp()-before;
    double sum=0;
    unsigned n=1;
    std::cout<<"first "<<open<<" "<<image_crc32(player.image().pixels)<<std::endl;
    while(n<=1024){
        const double a=stamp();
        if(!player.advance()||player.completed_plays())break;
        auto elapsed=stamp()-a;
        sum+=elapsed;
        ++n;
        std::cout<<"next "<<elapsed<<" "<<image_crc32(player.image().pixels)<<"\n";
    }
    std::cout<<"total "<<sum+open<<" "<<n<<"\n";
    return n>1024?3:0;
}catch(const std::exception& e){
    std::cerr<<e.what()<<"\n";
    return 1;
}
