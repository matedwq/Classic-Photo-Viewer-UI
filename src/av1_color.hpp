#pragma once
#include "av1_prefilter_frame.hpp"
#include "bmp.hpp"
namespace cpv {
// Nonlinear SDR code-value conversion only. No ICC, gamut mapping, HDR
// tone mapping or geometric transforms. Unspecified matrix uses BT.601;
// unspecified chroma position uses centered samples (explicit policy).
Image av1_to_bgra(const Av1NativeRaster& raster,bool display=false);
}
