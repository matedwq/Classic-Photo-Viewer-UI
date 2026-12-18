#pragma once
#include "raw.hpp"
#include "raw_info.hpp"
#include <string_view>

namespace cpv {
struct CameraInfo : RawInfo {
    std::string_view format,model;
    std::span<const std::uint8_t> small_preview;
    std::span<const std::uint8_t> sigma_preview;
    std::span<const std::uint8_t> rgb_preview;
    unsigned rgb_width{},rgb_height{},rgb_orientation{},rgb_stride{};
    unsigned reduced_width{},reduced_height{};
    bool xtrans=false,super_ccd=false;
};
std::string_view camera_signature(std::span<const std::uint8_t>) noexcept;
// End of a bounded JPEG extent referenced by a TIFF-family camera header.
std::uint64_t camera_preview_end(std::span<const std::uint8_t> header,std::uint64_t limit);
CameraInfo camera_info(std::span<const std::uint8_t>);
// Validated JPEG extent for display with an explicit preview label.
// Independent of the supported sensor profiles. Never used for RAW export.
CameraInfo embedded_camera_info(std::span<const std::uint8_t>);
Image decode_camera_preview(std::span<const std::uint8_t>,unsigned edge);
Image decode_camera(std::span<const std::uint8_t>);
namespace raw {
Sensor unpack_camera(std::span<const std::uint8_t>);
}
}
