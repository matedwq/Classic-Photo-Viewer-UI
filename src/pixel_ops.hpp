#pragma once
#include <cstddef>
#include <cstdint>

namespace cpv::pixel_ops {
enum class Isa { scalar,ssse3,avx2,avx512 };
enum class Op { swap_rb,premultiply,white_canvas,black_canvas };
Isa best() noexcept;
// Straight BGRA input, except RGBA for swap_rb. In-place operation allowed.
// n counts pixels. Explicit dispatch is also used by the scalar parity test.
void convert(const std::uint8_t* src,std::uint8_t* dst,std::size_t n,Op op,Isa isa=best()) noexcept;
}
