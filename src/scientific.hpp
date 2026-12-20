#pragma once
#include "scene.hpp"
#include "tiff.hpp"
namespace cpv::science {
bool signature(SceneBytes) noexcept;
bool paired(SceneBytes) noexcept;
std::vector<std::uint8_t> join(std::vector<std::uint8_t>, std::vector<std::uint8_t>);
Scene parse(TiffInput);
} // namespace cpv::science
