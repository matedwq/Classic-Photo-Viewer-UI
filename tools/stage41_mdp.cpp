#include "layers.hpp"
#include "thumbnail_decode.hpp"
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <vector>

using Clock = std::chrono::steady_clock;

static auto micros(Clock::time_point from) {
    return std::chrono::duration_cast<std::chrono::microseconds>(Clock::now() - from).count();
}

static std::uint64_t fingerprint(const auto& im) {
    std::uint64_t v = 0;
    for (auto b : im.pixels)
        v = v * 131 + b;
    return v;
}

int main(int argc, char** argv) try {
    if (argc != 2)
        return 2;
    std::ifstream f(argv[1], std::ios::binary);
    if (!f)
        return 3;
    std::vector<std::uint8_t> data((std::istreambuf_iterator<char>(f)), {});
    auto start = Clock::now();
    auto scene = cpv::parse_scene(data);
    auto im = scene.poster(0);
    auto time = micros(start);
    if (!scene.projection || *scene.projection != cpv::Scene::Projection::layers)
        throw std::runtime_error("missing layers");
    std::cout << "LAYERS " << im.width << " " << im.height << " " << fingerprint(im) << " " << time;
    for (unsigned edge : {96u, 128u, 256u, 512u, 1024u}) {
        auto t = Clock::now();
        auto th = cpv::decode_thumbnail(data, edge);
        auto dt = micros(t);
        auto& b = th.bitmap;
        if (!b.width || !b.height || std::max(b.width, b.height) > edge)
            throw std::runtime_error("bad size");
        std::cout << " " << fingerprint(b) << " " << dt;
    }
    std::cout << "\n";
} catch (const std::exception& e) {
    std::cerr << e.what() << "\n";
    return 1;
}
