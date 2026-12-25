// Isolate the area filter from decoding, file reads and the shell cache.
// Use the identical driver with each revision. Print times and output checks.
#include "thumbnail_core.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdint>

namespace {
void measure(const char* label, unsigned width, unsigned height, unsigned orientation, bool translucent) {
    cpv::Image image{width, height, {}};
    image.pixels.resize(std::size_t(width)*height*4);
    std::uint32_t state = 17;
    for (std::size_t i=0; i<image.pixels.size(); i+=4) {
        state = state*1664525u + 1013904223u;
        for (int c=0; c<3; ++c) image.pixels[i+c] = std::uint8_t(state >> (8*c));
        image.pixels[i+3] = translucent ? std::uint8_t(state >> 24) : 255;
    }
    auto reference = cpv::make_thumbnail(image,256,orientation);
    std::uint64_t digest = 14695981039346656037ULL;
    for (auto byte:reference.pixels) digest = (digest^byte)*1099511628211ULL;
    std::array<double,9> times{};
    using Clock = std::chrono::steady_clock;
    for (auto& elapsed:times) {
        auto start = Clock::now();
        auto result = cpv::make_thumbnail(image,256,orientation);
        elapsed = std::chrono::duration<double,std::milli>(Clock::now()-start).count();
        if (result.pixels!=reference.pixels || result.has_alpha!=reference.has_alpha)
            throw std::runtime_error("Non-repeatable area filter");
    }
    std::sort(times.begin(), times.end());
    std::printf("%s %ux%u %d %016llx %.6f\n",label,reference.width,reference.height,
        int(reference.has_alpha),static_cast<unsigned long long>(digest),times[times.size()/2]);
}
}
int main() {
    measure("opaque",4096,3072,1,false);
    measure("rotated",4031,3023,6,false);
    measure("alpha",2049,1537,1,true);
}
