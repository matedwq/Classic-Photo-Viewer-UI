#pragma once
#include "heif_typed.hpp"
#include "bmp.hpp"

#include <array>
#include <memory>
namespace cpv {
// Normalized source samples to linear sRGB for higher precision decoders.
struct RgbLut;
struct MatrixIcc {
    std::shared_ptr<const RgbLut> lut;
    std::array<double,3> lookup(std::array<double,3> rgb)const;
    std::array<std::array<double,3>,3> columns{};
    std::array<std::array<double,4097>,3> curves{};
};
void read_matrix_icc(MatrixIcc& dst,std::span<const std::uint8_t> profile,bool gray);
// HEIF RGB matrix/TRC profiles with D50 XYZ connection space. Convert
// straight BGRA in place, leaving opacity untouched.
void heif_icc_to_srgb(Image& im,std::span<const std::uint8_t> bytes,const HeifColor* profile,unsigned workers=1,bool allow_matrix_fallback=false);
}
