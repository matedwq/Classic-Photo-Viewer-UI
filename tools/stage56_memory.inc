// Alternate Linux entry point for stage56_loops.cpp. See docs/STAGE_56.md.
#include <sys/resource.h>
#include <fstream>
int main(int argc,char** argv)try{
    cpv::ScopedDecodePolicy policy({true,false});
    if(argc!=3&&(argc!=4||std::string_view(argv[3])!="gen"))return 1;
    unsigned i=std::stoul(argv[1]);
    if(i>=3)return 2;
    if(argc==4){
        auto data=input(i);
        return !std::ofstream(argv[2],std::ios::binary).write((char*)data.data(),data.size());
    }
    auto peak=[](){
        rusage r{};
        if(getrusage(RUSAGE_SELF,&r))throw std::runtime_error("RSS");
        return r.ru_maxrss;
    };
    std::ifstream f(argv[2],std::ios::binary|std::ios::ate);
    if(!f||f.tellg()<=0)return 3;
    Bytes data(static_cast<std::size_t>(f.tellg()));
    if(!f.seekg(0).read((char*)data.data(),data.size()))return 4;
    auto player=open(i,std::move(data));
    auto ready=peak();
    std::uint64_t hash=0;
    unsigned frames=i==0?192:15;
    for(unsigned n=0;n<=2*frames;++n){
        if(n&&!player.advance())return 5;
        if(player.index()!=n%frames||player.completed_plays()!=n/frames)return 6;
        hash=(hash*131+cpv::image_crc32(player.image().pixels))*131+player.presentation_ns();
    }
    std::cout<<i<<' '<<hash<<' '<<ready<<' '<<peak()<<'\n';
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 7;}
