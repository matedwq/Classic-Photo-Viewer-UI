#pragma once
#include "bmp.hpp"
#include <functional>

namespace cpv {
// A complete, unrotated opaque raster in display order. Each call lends
// consecutive BGRA rows until it returns. The second argument is the full
// height. A decoder that streams every row returns an empty Image.
using OpaqueBands = std::function<void(const Image&, unsigned)>;
}
