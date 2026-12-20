// Offline file and frame qualification. Pass file paths on stdin, one per line.
#include "image_decode.hpp"
#include "layers.hpp"
#include "thumbnail_decode.hpp"
#include <chrono>
#include <cstring>
#include <fstream>
#include <iostream>
#include <string>
namespace {
using namespace cpv;
struct Stream final : ThumbnailInputStream {
    SceneBytes b;
    std::size_t pos{}, bytes{};
    bool length(std::uint64_t &n) override {
        n = b.size();
        return true;
    }
    void rewind() override { pos = 0; }
    bool seek(std::uint64_t x) override {
        if (x > b.size())
            return false;
        pos = x;
        return true;
    }
    ThumbnailReadResult read(std::span<std::uint8_t> dst) override {
        auto n = std::min(b.size() - pos, dst.size());
        if (n)
            std::memcpy(dst.data(), b.data() + pos, n);
        pos += n;
        bytes += n;
        return {n, pos == b.size()};
    }
};
using Clock = std::chrono::steady_clock;
auto elapsed(Clock::time_point start) {
    return std::chrono::duration_cast<std::chrono::microseconds>(Clock::now() - start).count();
}
template <class T> auto hash(const T &image) {
    if (!image.width || !image.height || image.pixels.size() != std::size_t(image.width) * image.height * 4)
        throw std::runtime_error("geometry");
    std::uint64_t sum = 0;
    for (auto x : image.pixels)
        sum = sum * 131 + x;
    return sum;
}
} // namespace
int main(int argc, char **argv) {
    using namespace cpv;
    std::string path;
    while (std::getline(std::cin, path)) {
        std::ifstream f(path, std::ios::binary | std::ios::ate);
        if (!f || f.tellg() <= 0 || f.tellg() > 128 * 1024 * 1024)
            return 1;
        std::vector<std::uint8_t> bytes(static_cast<std::size_t>(f.tellg()));
        f.seekg(0);
        if (!f.read(reinterpret_cast<char *>(bytes.data()), bytes.size()))
            return 1;
        std::cout << path;
        Stream input;
        input.b = bytes;
        try {
            auto t = Clock::now();
            auto th = decode_thumbnail_stream(input, 256);
            auto us = elapsed(t);
            if (th.bitmap.width > 256 || th.bitmap.height > 256)
                throw std::runtime_error("thumbnail");
            auto sum = hash(th.bitmap);
            std::cout << " " << th.info.format << " " << us << " " << sum << " " << input.bytes;
        } catch (const std::exception &) {
            std::cout << " - 0 0 0";
        }
        try {
            auto t = Clock::now();
            Image image;
            bool preview = false;
            unsigned frames = 1;
            if (scene_signature(bytes)) {
                auto s = parse_scene(bytes);
                image = s.draw(0, 0);
                preview = s.preview;
                frames = s.frames;
                if (frames > 1) {
                    ScenePlayback player(bytes);
                    for (unsigned i = 1; i < frames; ++i) {
                        if (!player.delay_ms() || !player.advance() || player.index() != i)
                            throw std::runtime_error("frame");
                        (void)hash(player.image());
                    }
                }
            } else
                image = decode_image(bytes);
            auto us = elapsed(t);
            auto sum = hash(image);
            std::cout << " " << image.width << " " << image.height << " " << us << " " << sum << " " << frames
                      << " " << (preview ? "PREVIEW" : "PASS");
            if (argc > 1)
                std::ofstream(argv[1], std::ios::binary)
                    .write(reinterpret_cast<const char *>(image.pixels.data()), image.pixels.size());
        } catch (const std::exception &e) {
            std::cout << " FAIL " << e.what();
        }
        std::cout << std::endl;
    }
}
