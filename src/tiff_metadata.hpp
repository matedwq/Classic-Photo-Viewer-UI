#pragma once
#include "image_properties.hpp"
namespace cpv {
// TIFF-base offsets. For embedded EXIF pass only its TIFF payload and
// standalone=false: never let EXIF thumbnail/storage tags override the codec.
// No pixel decoding. Invalid optional entries are omitted, no exceptions
// for malformed directories. GPS/container extraction is a subsequent stage.
void inspect_tiff_metadata(ImageProperties& out,std::span<const std::uint8_t> bytes,
    bool standalone=false,unsigned display_width=0,unsigned display_height=0);
}
