// Offline test companion for p51_animation.py, linked only against cpv_codec.
#include "avif_playback.hpp"
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
int main(int argc, char** argv) try {
    if (argc != 3) return 2;
    std::ifstream in(argv[1], std::ios::binary);
    std::vector<std::uint8_t> data{std::istreambuf_iterator<char>(in), {}};
    cpv::AvifPlayback playback(data);
    std::ofstream out(argv[2], std::ios::binary);
    do {
        const auto& image = playback.image();
        out.write(reinterpret_cast<const char*>(image.pixels.data()), image.pixels.size());
        std::cout << playback.delay_ms() << ' ';
        if (!playback.advance()) break;
    } while (playback.completed_plays() == 0);
    out.close();
    return !out || playback.completed_plays() != 1;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
