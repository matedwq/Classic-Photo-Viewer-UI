#pragma once
#include "bmp.hpp"
namespace cpv {
// P3.1b.1: complete single-group entropy decoding, no transforms yet.
// Input is a VP8L chunk payload, including its 5-byte image header.
// Unsupported valid profiles throw; not yet exposed via decode_image.
Image decode_webp_lossless(std::span<const std::uint8_t> payload);
}
