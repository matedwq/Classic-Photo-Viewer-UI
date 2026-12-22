#pragma once
#include "scene.hpp"
#include <stdexcept>
#include "tiff.hpp"
namespace cpv::layers {
struct Archive;
}
namespace cpv::docs {
struct MissingSheet : std::runtime_error {
    MissingSheet() : std::runtime_error("Missing document page") {}
};
bool signature(SceneBytes) noexcept;
Scene parse(SceneBytes);
Scene thumbnail_scene(SceneBytes);
Scene rar(TiffInput);
Scene zip(std::shared_ptr<layers::Archive>);
} // namespace cpv::docs
