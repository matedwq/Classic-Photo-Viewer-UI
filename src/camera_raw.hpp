#pragma once
#include "raw.hpp"
#include "raw_info.hpp"
#include <string_view>

namespace cpv {
struct CameraInfo : RawInfo {
    std::string_view format,model;
    bool xtrans=false;
};
std::string_view camera_signature(std::span<const std::uint8_t>) noexcept;
CameraInfo camera_info(std::span<const std::uint8_t>);
Image decode_camera(std::span<const std::uint8_t>);
namespace raw {
Sensor unpack_camera(std::span<const std::uint8_t>);
}
}
