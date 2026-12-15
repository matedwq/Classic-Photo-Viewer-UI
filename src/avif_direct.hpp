#pragma once
#include "avif_container.hpp"
#include "bmp.hpp"
namespace cpv {
// Nonlinear SDR code values, not color-managed sRGB. No ICC/gamut/transfer
// mapping. Unspecified CICP fields inherit the other declaration; conflicting
// specified fields or range are explicitly unsupported in this initial subset.
struct AvifDisplayColor {
    unsigned primaries{2},transfer{2},matrix{2},full_range{};
};
AvifDisplayColor resolve_avif_direct_color(const AvifPrimary&,const Av1Sequence&);
// Complete native direct av01 still-primary decode to owned opaque BGRA.
// No colr uses sequence CICP/range (explicit compatibility policy), with the
// av1_to_bgra unspecified matrix/chroma defaults. Dependencies, ICC/HDR,
// transforms, unknown color types and metadata OBUs are deferred, never
// silently discarded. Other unknown nonessential properties remain ignored.
// New direct admission uses AvifUnsupported for deferred features and
// runtime_error for malformed input. Shared HEIF parsing retains its existing
// exceptions for unsupported structural scope (external/protected items, etc.).
// This is a core API, not the production format-dispatch entry point.
Image decode_avif_direct_primary(std::span<const std::uint8_t> bytes);
}
