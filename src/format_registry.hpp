#pragma once
#include <array>
#include <string>
#include <string_view>

namespace cpv {
// One registry for viewer navigation, Open With/capabilities and optional shell
// integration. Thumbnail eligibility is enabled only by the qualified P7 build.
struct RegisteredFormat {
    std::wstring_view extension;
    std::wstring_view mime_type;
    std::wstring_view description;
    bool thumbnail_eligible;
};
inline constexpr std::array<RegisteredFormat,15> registered_formats{{
    {L".bmp",L"image/bmp",L"Bitmap image",false},
    {L".jpg",L"image/jpeg",L"JPEG image",false},
    {L".jpeg",L"image/jpeg",L"JPEG image",false},
    {L".png",L"image/png",L"PNG image",false},
    {L".apng",L"image/apng",L"Animated PNG image",false},
    {L".gif",L"image/gif",L"GIF image",false},
    {L".webp",L"image/webp",L"WebP image",false},
    {L".tif",L"image/tiff",L"TIFF image",false},
    {L".tiff",L"image/tiff",L"TIFF image",false},
    {L".btf",L"image/tiff",L"BigTIFF image",false},
    {L".tf8",L"image/tiff",L"BigTIFF image",false},
    {L".bigtiff",L"image/tiff",L"BigTIFF image",false},
    {L".heic",L"image/heic",L"HEIC image",false},
    {L".heif",L"image/heif",L"HEIF image",false},
    {L".avif",L"image/avif",L"AVIF image",false},
}};
inline bool registered_extension(std::wstring_view extension) noexcept {
    for(const auto& entry:registered_formats){
        if(extension.size()!=entry.extension.size())continue;
        bool equal=true;
        for(std::size_t i=0;i<extension.size();++i){
            auto c=extension[i];
            if(c>=L'A'&&c<=L'Z')c+=L'a'-L'A';
            if(c!=entry.extension[i]){equal=false;break;}
        }
        if(equal)return true;
    }
    return false;
}
inline std::wstring registered_patterns() {
    std::wstring result;
    for(const auto& entry:registered_formats){
        if(!result.empty())result+=L';';
        result+=L'*';result+=entry.extension;
    }
    return result;
}
}
