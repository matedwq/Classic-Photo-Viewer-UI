// Offline qualification only. Write straight linear RGBA before scRGB presentation.
#include "professional.hpp"
#include "thumbnail_decode.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
int main(int argc, char **argv) try {
    if (argc != 4)
        return 2;
    std::ifstream source(argv[1], std::ios::binary | std::ios::ate);
    if (!source || source.tellg() <= 0 || source.tellg() > 256 * 1024 * 1024)
        return 2;
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(source.tellg()));
    source.seekg(0);
    if (!source.read(reinterpret_cast<char *>(bytes.data()), bytes.size()))
        return 2;
    auto layer = static_cast<unsigned>(std::stoul(argv[2]));
    auto labels = cpv::exr_layers(bytes);
    std::vector<float> linear;
    auto image = cpv::decode_hdr(bytes, {layer, 1, false, &linear});
    auto thumb = cpv::decode_thumbnail(bytes, 256);
    if (linear.size() != 4ull * image.width * image.height || !thumb.bitmap.width || !thumb.bitmap.height ||
        thumb.bitmap.width > 256 || thumb.bitmap.height > 256)
        return 3;
    std::ofstream result(argv[3], std::ios::binary);
    result.write(reinterpret_cast<const char *>(linear.data()), linear.size() * sizeof(float));
    result.close();
    if (!result)
        return 4;
    std::cout << image.width << " " << image.height << " " << labels.size() << "\n";
} catch (const std::exception &e) {
    std::cerr << e.what() << "\n";
    return 1;
}
