// Standalone playback check for an SVG on stdin. Limit an open-ended
// timeline to ten seconds at the viewer's 40 ms cadence.
#include "svg.hpp"
#include "png.hpp"
#include <chrono>
#include <iostream>
#include <iterator>

int main() try {
    std::vector<std::uint8_t> bytes(std::istreambuf_iterator<char>(std::cin), {});
    cpv::Image first;
    bool active = false;
    cpv::read_svg(bytes, &first, 0, 0, &active);
    if (!active) {
        std::cout << "fixed";
        return 0;
    }
    cpv::SvgPlayback movie(bytes, std::move(first));
    const auto initial = cpv::image_crc32(movie.image().pixels);
    bool moved = false;
    unsigned late = 0;
    while (!movie.finished() && movie.index() < 250) {
        auto start = std::chrono::steady_clock::now();
        if (!movie.advance() || movie.image().pixels.empty())
            return 2;
        if (std::chrono::steady_clock::now() - start > std::chrono::milliseconds(40))
            ++late;
        moved |= initial != cpv::image_crc32(movie.image().pixels);
    }
    std::cout << (movie.finished() ? "end" : "bounded") << ' ' << movie.index() << ' ' << moved << ' ' << late;
} catch (const std::exception& e) {
    std::cerr << e.what();
    return 1;
}
