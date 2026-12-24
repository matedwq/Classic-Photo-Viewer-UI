// Offline qualification only. No reference codec is linked into this probe.
#include "image_decode.hpp"
#include "professional.hpp"
#include "thumbnail_decode.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>

int main(int argc, char **argv) try {
    if (argc != 3 && argc != 4) return 2;
    std::ifstream file(argv[1], std::ios::binary);
    std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(file)), {});
    if (bytes.empty()) return 2;
    auto thumb = cpv::decode_thumbnail(bytes, 256);
    if (!thumb.bitmap.width || !thumb.bitmap.height || thumb.bitmap.width > 256 || thumb.bitmap.height > 256)
        return 3;
    std::ofstream output(argv[2], std::ios::binary);
    if (argc == 3) {
        const auto image = cpv::decode_image(bytes);
        output.write(reinterpret_cast<const char *>(image.pixels.data()), image.pixels.size());
    } else {
        std::vector<float> rgba;
        const auto image = cpv::decode_hdr(bytes, {0, 1, false, &rgba, std::stof(argv[3])});
        if (rgba.size() != 4ull * image.width * image.height) return 4;
        output.write(reinterpret_cast<const char *>(rgba.data()), rgba.size() * sizeof(float));
    }
    output.close();
    return output ? 0 : 5;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
