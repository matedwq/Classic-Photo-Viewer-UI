#include "format_registry.hpp"
#include <iostream>
#include <set>
#include <stdexcept>

int main(){
    try{
        std::set<std::wstring_view> seen;
        for(const auto& item:cpv::registered_formats){
            if(item.extension.size()<2||item.extension.front()!=L'.'||
               item.mime_type.empty()||item.description.empty()||
               !seen.insert(item.extension).second)throw std::runtime_error("invalid/duplicate registration");
            auto upper=std::wstring(item.extension);
            for(auto& c:upper)if(c>=L'a'&&c<=L'z')c-=L'a'-L'A';
            if(!cpv::registered_extension(upper)||!cpv::registered_extension(item.extension))
                throw std::runtime_error("registration/navigation mismatch");
        }
        for(auto ext:{L"",L".",L"jpg",L".jpg.exe",L".avis",L".svg",L".jxl",L".raw",L".png ",L".png/"})
            if(cpv::registered_extension(ext))throw std::runtime_error("unsupported extension admitted");
        const auto patterns=cpv::registered_patterns();
        if(patterns!=L"*.bmp;*.jpg;*.jpeg;*.png;*.apng;*.gif;*.webp;*.tif;*.tiff;*.btf;*.tf8;*.bigtiff;*.heic;*.heif;*.avif")
            throw std::runtime_error("qualified file-picker scope changed");
        std::cout<<"Format registry: 15 unique qualified formats, mixed-case navigation and unsupported negatives PASS\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
