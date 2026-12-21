#pragma once
#include "scene.hpp"
#include "tiff.hpp"
namespace cpv::layers {
struct Archive;
}
namespace cpv::docs {
bool signature(SceneBytes) noexcept;
Scene parse(SceneBytes);
Scene thumbnail_scene(SceneBytes);
Scene rar(TiffInput);
Scene zip(std::shared_ptr<layers::Archive>);
} // namespace cpv::docs
