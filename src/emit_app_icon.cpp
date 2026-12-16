// Build-time executable only. Neither the viewer nor Setup links this tool.
#include "app_icon.hpp"
#include "icon_encode.hpp"
#include <iostream>

#ifdef _WIN32
int wmain(int argc,wchar_t** argv) {
#else
int main(int argc,char** argv) {
#endif
    if(argc!=2) return 2;
    try {
        namespace icon=cpv::app_icon;
        namespace file=cpv::icon_file;
        std::map<int,file::Bytes> frames;
        for(int n:icon::sizes) {
            const auto image=icon::render(n);
            file::require(image.width==unsigned(n) && image.height==unsigned(n));
            file::require(frames.emplace(n,file::png(image)).second);
        }
        file::require(frames.size()==50);
        const auto size=file::writeIco(std::filesystem::path(argv[1]),frames);
        std::cout<<"Vector icon 3: "<<frames.size()<<" verified RGBA frames, "<<size<<" bytes\n";
        return 0;
    } catch(const std::exception& e) {
        std::cerr<<e.what()<<"\n";
        return 1;
    }
}
