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
inline constexpr std::array<RegisteredFormat,36> registered_formats{{
    {L".bmp",L"image/bmp",L"Bitmap image",true},
    {L".jpg",L"image/jpeg",L"JPEG image",true},
    {L".jpeg",L"image/jpeg",L"JPEG image",true},
    {L".png",L"image/png",L"PNG image",true},
    {L".apng",L"image/apng",L"Animated PNG image",true},
    {L".gif",L"image/gif",L"GIF image",true},
    {L".webp",L"image/webp",L"WebP image",true},
    {L".tif",L"image/tiff",L"TIFF image",true},
    {L".tiff",L"image/tiff",L"TIFF image",true},
    {L".btf",L"image/tiff",L"BigTIFF image",true},
    {L".tf8",L"image/tiff",L"BigTIFF image",true},
    {L".bigtiff",L"image/tiff",L"BigTIFF image",true},
    {L".heic",L"image/heic",L"HEIC image",true},
    {L".heif",L"image/heif",L"HEIF image",true},
    {L".avif",L"image/avif",L"AVIF image",true},
    {L".jxl",L"image/jxl",L"JPEG XL image",true},
    {L".dng",L"image/x-adobe-dng",L"Digital Negative (RAW)",true},
    {L".cr2",L"image/x-canon-cr2",L"Canon RAW (CR2)",true},
    {L".cr3",L"image/x-canon-cr3",L"Canon RAW (CR3)",true},
    {L".nef",L"image/x-nikon-nef",L"Nikon RAW (NEF)",true},
    {L".nrw",L"image/x-nikon-nrw",L"Nikon RAW (NRW)",true},
    {L".arw",L"image/x-sony-arw",L"Sony RAW (ARW)",true},
    {L".raf",L"image/x-fuji-raf",L"Fuji RAW (RAF)",true},
    {L".orf",L"image/x-olympus-orf",L"Olympus RAW (ORF)",true},
    {L".rw2",L"image/x-panasonic-rw2",L"Panasonic RAW (RW2)",true},
    {L".pef",L"image/x-pentax-pef",L"Pentax RAW (PEF)",true},
    {L".srw",L"image/x-samsung-srw",L"Samsung RAW (SRW)",true},
    {L".psd",L"image/vnd.adobe.photoshop",L"Photoshop document",true},
    {L".psb",L"image/vnd.adobe.photoshop",L"Photoshop large document",true},
    {L".exr",L"image/x-exr",L"OpenEXR image",true},
    {L".hdr",L"image/vnd.radiance",L"Radiance HDR image",true},
    {L".tga",L"image/x-tga",L"Targa image",true},
    {L".dpx",L"image/dpx",L"Digital Picture Exchange",true},
    {L".cin",L"image/x-cineon",L"Cineon image",true},
    {L".jp2",L"image/jp2",L"JPEG 2000 image",true},
    {L".j2k",L"image/j2c",L"JPEG 2000 codestream",true},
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
