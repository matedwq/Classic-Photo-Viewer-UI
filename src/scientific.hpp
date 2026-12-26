#pragma once
#include "scene.hpp"
#include "tiff.hpp"
namespace cpv::science {
// Only a signature-checked XISF container can carry a 32 MP float RGB
// plane plus its monolithic header above the normal viewer input limit.
inline constexpr std::size_t xisf_limit=400u<<20;
inline bool xisf_header(SceneBytes b) noexcept{
    return b.size()>=8&&std::string_view(reinterpret_cast<const char*>(b.data()),8)=="XISF0100";
}
inline bool within_viewer_limit(SceneBytes b) noexcept{
    return b.size()<=(256u<<20)||(b.size()<=xisf_limit&&xisf_header(b));
}
bool signature(SceneBytes) noexcept;
bool paired(SceneBytes) noexcept;
std::vector<std::uint8_t> join(std::vector<std::uint8_t>, std::vector<std::uint8_t>);
// Report a verified single, contiguous UInt16 XISF plane to the shell
// only after checking all byte ranges and the source pixel budget.
Scene parse(TiffInput,bool* flat16=nullptr);
} // namespace cpv::science
