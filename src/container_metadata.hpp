#pragma once
#include "image_properties.hpp"
#include "heif_properties.hpp"
namespace cpv {
// Metadata only, independent of decoding. The HEIF overload accepts the
// checked item graph to keep fragmented-item extraction independently testable.
void inspect_container_metadata(ImageProperties& out,std::span<const std::uint8_t> bytes);
void inspect_heif_exif(ImageProperties& out,std::span<const std::uint8_t> bytes,const HeifProperties& graph);
}
