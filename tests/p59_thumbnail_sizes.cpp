#include "thumbnail_decode.hpp"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
using namespace cpv;
int main() {
    std::string path;
    while (std::getline(std::cin, path)) {
        std::ifstream file(path, std::ios::binary);
        std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(file)), {});
        for (unsigned edge : {32u, 96u, 256u, 512u}) {
            std::cout << path << ' ' << edge;
            try {
                auto start = std::chrono::steady_clock::now();
                auto first = decode_thumbnail(bytes, edge).bitmap;
                auto elapsed = std::chrono::steady_clock::now() - start;
                auto second = decode_thumbnail(bytes, edge).bitmap;
                if (!first.width || !first.height || first.width > edge || first.height > edge ||
                    first.pixels.size() != 4ull * first.width * first.height)
                    throw std::runtime_error("dimensions");
                if (first.width != second.width || first.height != second.height ||
                    first.pixels != second.pixels || first.has_alpha != second.has_alpha)
                    throw std::runtime_error("repeat");
                bool visible = false;
                for (size_t k=0; k<first.pixels.size(); k+=4) {
                    auto p=first.pixels.data()+k;
                    if (std::max({p[0],p[1],p[2]})>p[3]) throw std::runtime_error("alpha");
                    visible |= p[3] != 0;
                }
                std::cout << " PASS " << visible << ' ' << std::chrono::duration_cast<std::chrono::microseconds>(elapsed).count();
            } catch (const std::exception &e) {
                std::cout << " FAIL " << e.what();
            }
            std::cout << '\n';
        }
    }
}
