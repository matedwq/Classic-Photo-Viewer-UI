// Offline corpus driver. Accept a newline-separated list of local sample paths.
// Use the same viewer and Explorer entry points on bytes from an immutable file.
#include "image_decode.hpp"
#include "scene.hpp"
#include "thumbnail_decode.hpp"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
using namespace cpv;
namespace {
void check(bool ok) {
    if (!ok)
        throw std::runtime_error("corpus invariant");
}
unsigned fingerprint(const Image &im) {
    check(im.width && im.height && im.pixels.size() == 4ull * im.width * im.height);
    unsigned v = 0;
    for (auto b : im.pixels)
        v = v * 31 + b;
    return v;
}
void qualify(const std::string &path, bool native) {
    std::ifstream file(path, std::ios::binary);
    check(bool(file));
    std::vector<uint8_t> b((std::istreambuf_iterator<char>(file)), {});
    auto time = []() { return std::chrono::steady_clock::now(); };
    auto us = [&](auto start) {
        return std::chrono::duration_cast<std::chrono::microseconds>(time() - start).count();
    };
    auto start = time();
    auto th = decode_thumbnail(b, 256);
    auto delay = us(start);
    auto &thumb = th.bitmap;
    check(thumb.width && thumb.width <= 256 && thumb.height && thumb.height <= 256 &&
          thumb.pixels.size() == thumb.width * thumb.height * 4);
    unsigned hash = 0;
    uint64_t alpha = 0;
    for (auto c : thumb.pixels)
        hash = hash * 31 + c;
    for (size_t j = 3; j < thumb.pixels.size(); j += 4)
        alpha += thumb.pixels[j];
    std::cout << " " << th.info.format << " " << delay << " " << hash << " " << alpha;
    start = time();
    auto first = decode_image(b);
    std::cout << " " << us(start) << " " << fingerprint(first);
    if (scene_signature(b) && th.info.format != "SVG") {
        auto scene = parse_scene(b);
        if (scene.frames > 1) {
            check(scene.frames <= 200000);
            size_t changes = 0;
            uint64_t duration = 0;
            if (native) {
                ScenePlayback player(b);
                check(first.pixels == player.image().pixels);
                for (unsigned i = 0; i < scene.frames; ++i) {
                    check(i == player.index() && player.delay_ms() == scene.delay(i) && player.delay_ms() > 0);
                    const auto &frame = player.image();
                    check(frame.width && frame.height && frame.pixels.size() == 4ull * frame.width * frame.height);
                    duration += player.delay_ms();
                    if (i > 0 && frame.pixels != first.pixels)
                        ++changes;
                    if (i + 1 < scene.frames)
                        check(player.advance());
                }
                bool next = player.advance();
                check(player.completed_plays() == 1);
                if (scene.plays == 1)
                    check(!next && player.finished());
                else
                    check(next && player.index() == 0 && player.image().pixels == first.pixels);
            } else {
                std::vector<uint8_t> last;
                for (unsigned i = 0; i < scene.frames; i++) {
                    auto im = scene.draw(i, 128);
                    check(im.width && im.height && im.pixels.size() == 4ull * im.width * im.height &&
                          scene.delay(i));
                    if (i && last != im.pixels)
                        ++changes;
                    last = std::move(im.pixels);
                    duration += scene.delay(i);
                }
            }
            std::cout << " " << scene.frames << " " << changes << " " << duration;
        }
    }
}
} // namespace
int main(int argc, char **argv) {
    std::string path;
    while (std::getline(std::cin, path)) {
        std::cout << path;
        try {
            qualify(path, argc == 2 && std::string_view(argv[1]) == "--native");
            std::cout << " PASS";
        } catch (const std::exception &e) {
            std::cout << " FAIL " << e.what();
        }
        std::cout << std::endl;
    }
}
