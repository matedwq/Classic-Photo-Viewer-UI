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
inline constexpr std::array<RegisteredFormat,217> registered_formats{{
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
    {L".pcx",L"image/x-pcx",L"Paintbrush",true},
    {L".dcx",L"image/x-dcx",L"Multipage Paintbrush",true},
    {L".ico",L"image/x-icon",L"Windows icon",true},
    {L".cur",L"image/x-win-bitmap",L"Windows cursor",true},
    {L".icns",L"image/icns",L"Apple icon",true},
    {L".dds",L"image/vnd-ms.dds",L"DirectDraw Surface",true},
    {L".pbm",L"image/x-portable-bitmap",L"Portable bitmap",true},
    {L".pgm",L"image/x-portable-graymap",L"Portable graymap",true},
    {L".ppm",L"image/x-portable-pixmap",L"Portable pixmap",true},
    {L".pnm",L"image/x-portable-anymap",L"Portable anymap",true},
    {L".pam",L"image/x-portable-arbitrarymap",L"Portable arbitrary map",true},
    {L".pfm",L"image/x-portable-floatmap",L"Portable float map",true},
    {L".qoi",L"image/qoi",L"Quite OK Image",true},
    {L".ff",L"image/x-farbfeld",L"farbfeld",true},
    {L".ras",L"image/x-cmu-raster",L"Sun raster",true},
    {L".sgi",L"image/sgi",L"SGI image",true},
    {L".rgb",L"image/sgi",L"SGI RGB",true},
    {L".rgba",L"image/sgi",L"SGI RGBA",true},
    {L".bw",L"image/sgi",L"SGI grayscale",true},
    {L".dib",L"image/bmp",L"Device-independent bitmap",true},
    {L".jfif",L"image/jpeg",L"JPEG image",true},
    {L".jpe",L"image/jpeg",L"JPEG image",true},
    {L".j2c",L"image/j2c",L"JPEG 2000 codestream",true},
    {L".jpc",L"image/j2c",L"JPEG 2000 codestream",true},
    {L".avis",L"image/avif",L"AVIF sequence",true},
    {L".av1",L"video/av1",L"AV1 key frame",true},
    {L".obu",L"video/av1",L"AV1 low-overhead stream",true},
    {L".ivf",L"video/x-ivf",L"AV1 IVF key frame",true},
    {L".mrw",L"image/x-minolta-mrw",L"Minolta RAW (MRW)",true},
    {L".sr2",L"image/x-sony-sr2",L"Sony RAW (SR2)",true},
    {L".rwl",L"image/x-leica-rwl",L"Leica RAW (RWL)",true},
    {L".erf",L"image/x-epson-erf",L"Epson RAW (ERF)",true},
    {L".mef",L"image/x-mamiya-mef",L"Mamiya RAW (MEF)",true},
    {L".3fr",L"image/x-hasselblad-3fr",L"Hasselblad RAW (3FR)",true},
    {L".svg",L"image/svg+xml",L"Scalable Vector Graphics",true},
    {L".fits",L"image/fits",L"FITS image",true},
    {L".fit",L"image/fits",L"FITS image",true},
    {L".fts",L"image/fits",L"FITS image",true},
    {L".xbm",L"image/x-xbitmap",L"X bitmap",true},
    {L".jxr",L"image/jxr",L"JPEG XR",true},
    {L".wdp",L"image/jxr",L"JPEG XR",true},
    {L".hdp",L"image/jxr",L"JPEG XR",true},
    {L".crw",L"image/x-canon-crw",L"Canon RAW (CRW)",true},
    {L".xpm",L"image/x-xpixmap",L"X pixmap",true},
    {L".srf",L"image/x-sony-srf",L"Sony RAW (SRF)",true},
    {L".x3f",L"image/x-sigma-x3f",L"Foveon RAW (X3F)",true},
    {L".svgz",L"image/svg+xml",L"Compressed SVG",true},
    {L".jif",L"image/jpeg",L"JPEG image",true},
    {L".jfi",L"image/jpeg",L"JPEG image",true},
    {L".mpo",L"image/mpo",L"Multi-Picture JPEG",true},
    {L".hif",L"image/heif",L"HEIF image",true},
    {L".avifs",L"image/avif-sequence",L"AVIF sequence",true},
    {L".wmf",L"image/wmf",L"Windows metafile",true},
    {L".emf",L"image/emf",L"Enhanced metafile",true},
    {L".ani",L"application/x-navi-animation",L"Animated cursor",true},
    {L".mng",L"video/x-mng",L"Multiple-image Network Graphics",true},
    {L".jng",L"image/x-jng",L"JPEG Network Graphics",true},
    {L".lottie",L"application/zip+dotlottie",L"dotLottie animation",true},
    {L".tgs",L"application/x-tgsticker",L"Telegram animated sticker",true},
    {L".ori",L"image/x-olympus-orf",L"Olympus original RAW (ORI)",true},
    {L".raw",L"image/x-panasonic-raw",L"Panasonic and Leica RAW (RAW)",true},
    {L".kdc",L"image/x-kodak-kdc",L"Kodak EasyShare RAW (KDC)",true},
    {L".dcr",L"image/x-kodak-dcr",L"Kodak DCS RAW (DCR)",true},
    {L".fff",L"image/x-hasselblad-fff",L"Hasselblad RAW (FFF)",true},
    {L".mos",L"image/x-leaf-mos",L"Leaf RAW (MOS)",true},
    {L".iiq",L"image/x-phaseone-iiq",L"Phase One RAW (IIQ)",true},
    {L".xcf",L"image/x-xcf",L"GIMP (XCF)",true},
    {L".kra",L"image/x-kra",L"Krita (KRA)",true},
    {L".ora",L"image/x-ora",L"OpenRaster (ORA)",true},
    {L".clip",L"image/x-clip",L"Clip Studio Paint preview (CLIP)",true},
    {L".pspimage",L"image/x-pspimage",L"PaintShop Pro (PSPIMAGE)",true},
    {L".psp",L"image/x-psp",L"PaintShop Pro (PSP)",true},
    {L".aseprite",L"image/x-aseprite",L"Aseprite (ASEPRITE)",true},
    {L".ase",L"image/x-ase",L"Aseprite (ASE)",true},
    {L".afphoto",L"image/x-afphoto",L"Affinity Photo preview (AFPHOTO)",true},
    {L".pdn",L"image/x-pdn",L"Paint.NET (PDN)",true},
    {L".rgbe",L"image/vnd.radiance",L"Radiance RGBE",true},
    {L".xyze",L"image/vnd.radiance",L"Radiance XYZE",true},
    {L".aces",L"image/aces",L"ACES image container",true},
    {L".ktx",L"image/ktx",L"Khronos texture",true},
    {L".ktx2",L"image/ktx2",L"Khronos texture 2",true},
    {L".astc",L"image/x-astc",L"ASTC texture",true},
    {L".pvr",L"image/x-pvr",L"PowerVR texture",true},
    {L".pkm",L"image/x-pkm",L"Ericsson texture",true},
    {L".vtf",L"image/x-vtf",L"Valve texture",true},
    {L".blp",L"image/x-blp",L"Blizzard texture",true},
    {L".wal",L"image/x-wal",L"WAL texture",true},
    {L".wad",L"image/x-wad",L"WAD textures",true},
    {L".basis",L"image/x-basis",L"Basis Universal texture",true},
    {L".bpg",L"image/x-bpg",L"Better Portable Graphics",true},
    {L".flif",L"image/x-flif",L"FLIF image",true},
    {L".jls",L"image/x-jls",L"JPEG-LS",true},
    {L".jpx",L"image/x-jpx",L"JPEG 2000 extended",true},
    {L".jpf",L"image/x-jpf",L"JPEG 2000 extended",true},
    {L".jpm",L"image/x-jpm",L"JPEG 2000 compound",true},
    {L".mj2",L"image/x-mj2",L"Motion JPEG 2000",true},
    {L".mjp2",L"image/x-mjp2",L"Motion JPEG 2000",true},
    {L".jxs",L"image/x-jxs",L"JPEG XS",true},
    {L".wbmp",L"image/x-wbmp",L"Wireless bitmap",true},
    {L".wbm",L"image/x-wbm",L"Wireless bitmap",true},
    {L".pict",L"image/x-pict",L"QuickDraw picture",true},
    {L".pct",L"image/x-pct",L"QuickDraw picture",true},
    {L".iff",L"image/x-iff",L"IFF bitmap",true},
    {L".ilbm",L"image/x-ilbm",L"Amiga bitmap",true},
    {L".lbm",L"image/x-lbm",L"Amiga bitmap",true},
    {L".pcd",L"image/x-pcd",L"Photo CD",true},
    {L".fpx",L"image/x-fpx",L"FlashPix",true},
    {L".mac",L"image/x-mac",L"MacPaint",true},
    {L".macp",L"image/x-macp",L"MacPaint",true},
    {L".otb",L"image/x-otb",L"Nokia bitmap",true},
    {L".pdf",L"application/pdf",L"Portable Document Format",true},
    {L".djvu",L"image/vnd.djvu",L"DjVu document",true},
    {L".djv",L"image/vnd.djvu",L"DjVu document",true},
    {L".eps",L"application/postscript",L"Encapsulated PostScript",true},
    {L".epsf",L"application/postscript",L"Encapsulated PostScript",true},
    {L".ps",L"application/postscript",L"PostScript",true},
    {L".ai",L"application/postscript",L"Illustrator document",true},
    {L".xps",L"application/vnd.ms-xpsdocument",L"XML Paper Specification",true},
    {L".oxps",L"application/oxps",L"OpenXPS",true},
    {L".cbz",L"application/vnd.comicbook+zip",L"Comic book ZIP",true},
    {L".cbr",L"application/vnd.comicbook-rar",L"Comic book RAR",true},
    {L".dcm",L"application/dicom",L"DICOM",true},
    {L".dicom",L"application/dicom",L"DICOM",true},
    {L".ima",L"application/dicom",L"DICOM image",true},
    {L".nii",L"application/x-nifti",L"NIfTI",true},
    {L".img",L"application/x-analyze",L"Analyze or PDS image",true},
    {L".nrrd",L"application/x-nrrd",L"NRRD",true},
    {L".mrc",L"application/x-mrc",L"MRC volume",true},
    {L".mrcs",L"application/x-mrc",L"MRC stack",true},
    {L".map",L"application/x-mrc",L"MRC map",true},
    {L".czi",L"image/x-czi",L"Zeiss microscopy",true},
    {L".svs",L"image/tiff",L"Aperio slide",true},
    {L".lsm",L"image/tiff",L"Zeiss LSM",true},
    {L".geotiff",L"image/tiff",L"GeoTIFF",true},
    {L".geotif",L"image/tiff",L"GeoTIFF",true},
    {L".fb2",L"application/x-fictionbook+xml",L"FictionBook",true},
    {L".gpr",L"image/x-gopro-gpr",L"GoPro RAW",true},
    {L".mdc",L"image/x-minolta-mdc",L"Minolta RD 175 RAW",true},
    {L".jph",L"image/jph",L"High throughput JPEG 2000",true},
    {L".jhc",L"image/jphc",L"HTJ2K codestream",true},
    {L".wpg",L"image/x-wpg",L"WordPerfect Graphics",true},
    {L".cut",L"image/x-cut",L"Dr Halo bitmap",true},
    {L".viff",L"image/x-viff",L"Khoros VIFF",true},
    {L".xv",L"image/x-xv",L"XV thumbnail",true},
    {L".fax",L"image/g3fax",L"Group 3 fax",true},
    {L".g3",L"image/g3fax",L"Group 3 fax",true},
    {L".gbr",L"image/x-gbr",L"GIMP brush",true},
    {L".gih",L"image/x-gih",L"GIMP brush pipe",true},
    {L".pat",L"image/x-pat",L"GIMP pattern",true},
    {L".abr",L"image/x-abr",L"Photoshop brush",true},
    {L".jbg",L"image/jbig",L"JBIG",true},
    {L".jbig",L"image/jbig",L"JBIG",true},
    {L".jb2",L"image/jbig2",L"JBIG2",true},
    {L".jbig2",L"image/jbig2",L"JBIG2",true},
    {L".jps",L"image/jpeg",L"Stereo JPEG pair",true},
    {L".pns",L"image/png",L"Stereo PNG pair",true},
    {L".insp",L"image/jpeg",L"Insta360 JPEG photo",true},
    {L".thm",L"image/jpeg",L"Camera JPEG thumbnail",true},
    {L".tvg",L"image/tinyvg",L"TinyVG vector",true},
    {L".fli",L"image/x-fli",L"Autodesk Animator FLI",true},
    {L".flc",L"image/x-flc",L"Autodesk Animator FLC",true},
    {L".anim",L"image/x-iff-anim",L"Amiga IFF ANIM",true},
    {L".cpt",L"image/x-corelphotopaint",L"Corel PHOTO-PAINT",true},
    {L".cdr",L"application/vnd.corel-draw",L"CorelDRAW preview",true},
    {L".six",L"image/x-sixel",L"DEC SIXEL",true},
    {L".sixel",L"image/x-sixel",L"DEC SIXEL",true},
    {L".pic",L"image/x-pic",L"Softimage PIC or Radiance",true},
    {L".rla",L"image/x-rla",L"Wavefront RLA",true},
    {L".rpf",L"image/x-rpf",L"RPF color image",true},
    {L".vda",L"image/x-tga",L"Targa VDA",true},
    {L".icb",L"image/x-tga",L"Targa ICB",true},
    {L".vst",L"image/x-tga",L"Targa VST",true},
    {L".dcs",L"image/x-kodak-dcs",L"Kodak DCS RAW",true},
    {L".drf",L"image/x-kodak-drf",L"Kodak RAW (DRF)",true},
    {L".wmz",L"image/x-wmz",L"Compressed Windows Metafile",true},
    {L".emz",L"image/x-emz",L"Compressed Enhanced Metafile",true},
    {L".cgm",L"image/cgm",L"Computer Graphics Metafile",true},
    {L".afdesign",L"image/x-afdesign",L"Affinity Designer preview",true},
    {L".afpub",L"image/x-afpub",L"Affinity Publisher preview",true},
    {L".procreate",L"image/x-procreate",L"Procreate preview",true},
    {L".sai2",L"image/x-sai2",L"PaintTool SAI 2 preview",true},
}};
inline bool registered_extension(std::wstring_view extension) noexcept {
    constexpr auto bucket=[](std::wstring_view ext){
        unsigned key=0;
        for(auto c:ext)key=key*31+(c>=L'A'&&c<=L'Z'?c+32:c);
        return key&511;
    };
    static_assert(registered_formats.size()<512);
    static constexpr auto index=[bucket]{
        std::array<unsigned,512> table{};
        for(unsigned i=0;i<registered_formats.size();++i){
            auto pos=bucket(registered_formats[i].extension);
            while(table[pos])pos=(pos+1)&511;
            table[pos]=i+1;
        }
        return table;
    }();
    for(auto pos=bucket(extension);index[pos];pos=(pos+1)&511){
        auto ext=registered_formats[index[pos]-1].extension;
        if(ext.size()!=extension.size())continue;
        std::size_t i=0;
        for(;i<extension.size();++i){
            auto c=extension[i];
            if(c>=L'A'&&c<=L'Z')c+=L'a'-L'A';
            if(c!=ext[i])break;
        }
        if(i==extension.size())return true;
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
