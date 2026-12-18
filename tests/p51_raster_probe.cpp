// Test-only companion to p51_rasters.py. Read generated test cases from a local
// file, verify the public image and thumbnail entry points against known pixels.
#include "image_decode.hpp"
#include "thumbnail_decode.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>
int main(int argc, char** argv) {
    if (argc != 2) return 2;
    std::ifstream in(argv[1], std::ios::binary);
    if (!in) return 3;
    std::string label;
    unsigned count = 0;
    while (in >> label) try {
        unsigned w = 0, h = 0, n = 0;
        if (!(in >> w >> h >> n) || in.get() != '\n' || !w || !h || w > 256 || h > 256 || n > 1048576)
            return 4;
        cpv::Image want{w, h, std::vector<std::uint8_t>(4 * w * h)};
        std::vector<std::uint8_t> bytes(n);
        if (!in.read(reinterpret_cast<char*>(bytes.data()), n) ||
            !in.read(reinterpret_cast<char*>(want.pixels.data()), want.pixels.size())) return 5;
        auto got = cpv::decode_image(bytes);
        if (want.width != got.width || want.height != got.height || want.pixels != got.pixels)
            throw std::runtime_error("display pixel mismatch");
        for (auto edge : {13u, 256u}) {
            auto thumb = cpv::decode_thumbnail(bytes, edge).bitmap;
            auto ref = cpv::make_thumbnail(want, edge);
            if (thumb.width != ref.width || thumb.height != ref.height ||
                thumb.has_alpha != ref.has_alpha || thumb.pixels != ref.pixels)
                throw std::runtime_error("thumbnail mismatch");
        }
        ++count;
    } catch (const std::exception& e) {
        std::cerr << label << " " << e.what() << '\n';
        return 1;
    }
    std::cout << count << '\n';
    return in.eof() && count ? 0 : 6;
}
