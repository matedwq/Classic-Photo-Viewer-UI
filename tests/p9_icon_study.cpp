#include "p9_toolbar_study.hpp"
#include "icon_compare/hybrid.hpp"
using namespace cpv::hybrid_study;
int main(int argc,char** argv) {
    static_assert(std::size(cpv::study::shapes)==26 && std::size(cpv::study::gradients)==7);
    const bool save=argc==2 && std::string_view(argv[1])=="--export";
    if(argc!=1 && !save) return 2;
    const auto frames=originals();
    for(unsigned n:{16,20,24,28,32,36,40,48,56,64,72,80,96,112,128,144,160,192,256}) {
        const auto im=render(frames,n);
        check(im.width==n && im.height==n && im.pixels.size()==4*n*n);
        check(im.pixels[3]==0 && im.pixels[(n*n/2+n/2)*4+3]==255);
        if(frames.contains(n)) check(im.pixels==frames.at(n).pixels);
        if(save) {
            std::ofstream file("icon-"+std::to_string(n)+".bgra",std::ios::binary);
            file.write(reinterpret_cast<const char*>(im.pixels.data()),std::streamsize(im.pixels.size()));
            file.close(); check(bool(file));
        }
    }
    std::cout<<"Icon study: 6 original frames, 13 additional sizes PASS\n";
}
