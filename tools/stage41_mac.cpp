// Qualification only. One process per file and version. Compare the raw
// output after stopping the timer, without involving Finder's cache.
#include "media.hpp"
#include <chrono>
#include <fstream>
#include <iostream>

using Clock = std::chrono::steady_clock;

static int report(const auto& image, Clock::time_point start) {
    const double ms = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
    if (!image.width || !image.height ||
        image.pixels.size() != std::size_t(image.width) * image.height * 4)
        return 2;
    std::ofstream out("pixels", std::ios::binary);
    out.write(reinterpret_cast<const char*>(image.pixels.data()), image.pixels.size());
    out.close();
    if (!out)
        return 3;
    std::cout << image.width << ' ' << image.height << ' ' << ms << '\n';
    return 0;
}

int main(int argc, char** argv) {
    if (argc != 2)
        return 1;
    const std::filesystem::path path(argv[1]);
    if (path.extension() == ".png") {
        auto start = Clock::now();
        return report(cpv::mac::thumbnail(path, 256), start);
    }
    auto start = Clock::now();
    cpv::mac::Media media{path};
    return report(media.frame(), start);
}
