// Check the route selected by the viewer, outside the playback timer.
// Binary stdin on Linux. Link against cpv_codec.
#include "webp_animation.hpp"
#include "webp_container.hpp"
#include <cstdint>
#include <iostream>
#include <iterator>
#include <utility>
#include <vector>

int main() {
    std::vector<std::uint8_t> data(std::istreambuf_iterator<char>(std::cin), {});
    const auto layout = cpv::parse_webp_for_display(data, true);
    std::uint64_t bytes = 0;
    for (const auto& frame : layout.frames)
        bytes += std::uint64_t(frame.width) * frame.height * 4;

    const auto animation = cpv::prepare_webp_viewer(std::move(data));
    if (animation.partial || animation.frames.size() != layout.frames.size()) return 1;
    std::cout << animation.frames.size() << ' ' << bytes << ' '
              << (animation.source ? "streamed" : "predecoded") << '\n';
}
