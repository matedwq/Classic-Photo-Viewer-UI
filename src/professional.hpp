#pragma once
#include "bmp.hpp"
#include <string>
#include <string_view>
namespace cpv {
struct ProfessionalInfo {
    std::string_view format, compression, model;
    unsigned width{}, height{}, depth{}, channels{};
    std::span<const std::uint8_t> preview{};
};
using ProfessionalBytes = std::span<const std::uint8_t>;
// Only the optional scRGB surface requests a linear copy. Thumbnails
// and normal SDR viewing keep just the output raster.
struct ProfessionalView {
    unsigned layer{};
    float exposure = 1;
    bool shoulder{};
    std::vector<float> *linear = nullptr;
    // Zero keeps the full alternate rendition for export and numeric probes.
    float headroom = 0;
};
std::vector<std::string> exr_layers(ProfessionalBytes);
Image decode_hdr(ProfessionalBytes, const ProfessionalView &);
bool hdr_signature(ProfessionalBytes) noexcept;
// Call after strong signatures. Older Targa files have no magic number.
bool professional_signature(ProfessionalBytes b) noexcept;
ProfessionalInfo professional_info(ProfessionalBytes b);
inline bool saved_photoshop_composite(ProfessionalBytes b) {
    return b.size()>=6&&b[0]=='8'&&b[1]=='B'&&b[2]=='P'&&b[3]=='S'&&
           professional_info(b).compression!="Layer composite";
}
Image decode_professional(ProfessionalBytes b, unsigned edge = 0);
// End of the Photoshop image resources section, without the layer data.
std::size_t photoshop_resources_end(ProfessionalBytes prefix);
} // namespace cpv
