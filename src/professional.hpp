#pragma once
#include "bmp.hpp"
#include <string_view>
namespace cpv {
struct ProfessionalInfo {
    std::string_view format, compression, model;
    unsigned width{}, height{}, depth{}, channels{};
    std::span<const std::uint8_t> preview{};
};
using ProfessionalBytes = std::span<const std::uint8_t>;
// Call after strong signatures. Older Targa files have no magic number.
bool professional_signature(ProfessionalBytes b) noexcept;
ProfessionalInfo professional_info(ProfessionalBytes b);
Image decode_professional(ProfessionalBytes b, unsigned edge = 0);
// End of the Photoshop image resources section, without the layer data.
std::size_t photoshop_resources_end(ProfessionalBytes prefix);
} // namespace cpv
