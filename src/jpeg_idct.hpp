#pragma once
#include "build_architecture.hpp"
#include <array>
#include <cstdint>
namespace cpv::jpeg_idct {
using Block=std::array<int,64>;
using Samples=std::array<std::uint8_t,64>;
using Basis=std::array<std::array<double,8>,8>;
const Basis& basis();
bool avx2_available() noexcept;
Samples scalar(const Block& c);
Samples transform(const Block& c);
// Average each denominator-square group of the continuous 8x8 inverse DCT
// before sample clipping/rounding. Valid sizes: 1, 2, 4, 8. The first
// (8/denominator)^2 entries contain the reduced row-major block.
Samples reduced(const Block& c,unsigned denominator);
// Internal kernel, called only after CPUID/XGETBV verification.
// Input basis is transposed: [frequency][sample].
Samples avx512_kernel(const Block& c,const Basis& transposed);
#if defined(CPV_ARM64)
Samples neon_kernel(const Block& c,const Basis& transposed);
#else
Samples avx2_kernel(const Block& c,const Basis& transposed);
#endif
}
