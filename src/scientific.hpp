#pragma once
#include "scene.hpp"
#include "tiff.hpp"
#include <stdexcept>
namespace cpv::science {
// Only a complete top-level dataset can signal this. Never include tag
// values in the exception, since it also reaches the diagnostic UI.
struct NoDicomPixels final : std::runtime_error {
    NoDicomPixels():std::runtime_error("This DICOM object contains no image pixels."){}
};
// Above the ordinary input cap require an XISF header or the matching
// header and trailing directory signature of a Nikon microscope stack.
inline constexpr std::size_t xisf_limit=400u<<20;
inline bool xisf_header(SceneBytes b) noexcept{
    return b.size()>=8&&std::string_view(reinterpret_cast<const char*>(b.data()),8)=="XISF0100";
}
inline bool nd_legacy_head(SceneBytes b) noexcept{
    return b.size()>=8&&std::string_view(reinterpret_cast<const char*>(b.data()),8)==std::string_view("\0\0\0\x0cjP  ",8);
}
inline bool nd_footer(SceneBytes b,bool legacy) noexcept{
    return b.size()>=40&&std::string_view(reinterpret_cast<const char*>(b.data()+b.size()-40),32)==
        (legacy?"LABORATORY IMAGING ND BOX MAP 00":"ND2 CHUNK MAP SIGNATURE 0000001!");
}
inline bool nd_stack(SceneBytes b) noexcept{
    return b.size()>=48&&((nd_legacy_head(b)&&nd_footer(b,true))||
        (b[0]==0xda&&b[1]==0xce&&b[2]==0xbe&&b[3]==10&&nd_footer(b,false)));
}
inline bool within_viewer_limit(SceneBytes b) noexcept{
    return b.size()<=(256u<<20)||(b.size()<=xisf_limit&&(xisf_header(b)||nd_stack(b)));
}
bool signature(SceneBytes) noexcept;
bool paired(SceneBytes) noexcept;
std::vector<std::uint8_t> join(std::vector<std::uint8_t>, std::vector<std::uint8_t>);
// Report a verified single, contiguous UInt16 XISF plane to the shell
// only after checking all byte ranges and the source pixel budget.
Scene parse(TiffInput,bool* flat16=nullptr);
} // namespace cpv::science
