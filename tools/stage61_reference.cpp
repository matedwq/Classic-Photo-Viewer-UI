// Offline JPEG XT and gain-map regression. Files are provided by the caller.
#include "decode_policy.hpp"
#include "image_decode.hpp"
#include "professional.hpp"
#include "thumbnail_decode.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>

int main(int argc, char** argv) try {
    if (argc != 3) return 2;
    std::ifstream file(argv[1], std::ios::binary);
    std::vector<unsigned char> data((std::istreambuf_iterator<char>(file)), {});
    if (data.empty()) return 2;
    auto thumb = cpv::decode_thumbnail(data, 256);
    auto image = cpv::decode_image(data);
    if (!thumb.bitmap.width || !thumb.bitmap.height || std::max(thumb.bitmap.width, thumb.bitmap.height) > 256 ||
        !image.width || !image.height) return 3;
    for (float headroom : {0.f, 1.f, 1.25f, 2.f, 4.f, 8.f}) {
        std::vector<float> pixels, reference;
        cpv::Image a;
        try {
            a = cpv::decode_hdr(data, {0, 1, false, &pixels, headroom});
        } catch (const std::exception&) {
            if (headroom != 0) throw;
            std::cout << "SDR\n";
            return 0;
        }
        cpv::ScopedDecodePolicy policy({true, true});
        auto b = cpv::decode_hdr(data, {0, 1, false, &reference, headroom});
        if (a.width != image.width || a.height != image.height ||
            pixels.size() != 4ull * image.width * image.height || pixels.size() != reference.size() ||
            a.pixels != b.pixels || std::memcmp(pixels.data(), reference.data(), pixels.size()*sizeof(float)) ||
            !std::all_of(pixels.begin(), pixels.end(), [](float x){return std::isfinite(x);})) return 4;
        if (headroom == 0) {
            std::ofstream out(argv[2], std::ios::binary);
            out.write(reinterpret_cast<const char*>(pixels.data()), pixels.size()*sizeof(float));
            out.close();
            if (!out) return 5;
        }
    }
    std::cout << image.width << ' ' << image.height << '\n';
    return 0;
} catch(const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
