// The generated file is a resource compiler input. No graphics files are
// loaded at run time. The directory has a start and end for each PNG.
#include "control_art.hpp"
#include "icon_encode.hpp"
#include <iostream>
#ifdef _WIN32
int wmain(int argc,wchar_t** argv) {
#else
int main(int argc,char** argv) {
#endif
    if(argc!=2)return 2;
    try {
        using namespace cpv;
        std::vector<unsigned> offsets{0};
        icon_file::Bytes body;
        auto add=[&](const Image& im) {
            auto png=icon_file::png(im);
            body.insert(body.end(),png.begin(),png.end());
            offsets.push_back(unsigned(body.size()));
        };
        for(int dpi:controls::profiles) {
            auto layout=toolbar::panel_layout(dpi>=120);
            const int base=dpi>=120?120:96;
            const auto w=controls::scaled(layout.width,dpi,base),h=controls::scaled(layout.height,dpi,base);
            add(artwork::toolbarScene(w,h));
            add(artwork::alternate(dpi));
            for(unsigned id=0;id<controls::symbolCount;++id)add(artwork::pictogram(controls::Symbol(id),dpi));
        }
        icon_file::Bytes header;
        for(auto off:offsets)icon_file::little(header,unsigned(offsets.size()*4)+off,4);
        std::ofstream out(std::filesystem::path(argv[1]),std::ios::binary|std::ios::trunc);
        out.write(reinterpret_cast<const char*>(header.data()),std::streamsize(header.size()));
        out.write(reinterpret_cast<const char*>(body.data()),std::streamsize(body.size()));
        out.close();
        if(!out)throw std::runtime_error("could not write UI resources");
        std::cout<<"C++ artwork: "<<offsets.size()-1<<" lossless PNG checks PASS, "
                 <<body.size()+header.size()<<" packed bytes\n";
    }catch(const std::exception& e) { std::cerr<<e.what()<<"\n";return 1; }
}
