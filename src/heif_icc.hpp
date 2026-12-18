#pragma once
#include "heif_typed.hpp"
#include "bmp.hpp"

namespace cpv {
// HEIF RGB matrix/TRC profiles with D50 XYZ connection space. Convert
// straight BGRA in place, leaving opacity untouched.
void heif_icc_to_srgb(Image& im,std::span<const std::uint8_t> bytes,const HeifColor* profile,unsigned workers=1,bool allow_matrix_fallback=false);
}
