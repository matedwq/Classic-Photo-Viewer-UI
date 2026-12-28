#include "decode_policy.hpp"
#include "image_decode.hpp"
#include "zoom_model.hpp"
#include "viewport.hpp"
#include <cstdint>
#include <cstring>
#include <iterator>
#include <iostream>

int main() try {
    std::vector<std::uint8_t> input(std::istreambuf_iterator<char>(std::cin), {});
    const auto image = cpv::decode_image(input);
    cpv::ScopedDecodePolicy use_reference({true,true});
    const auto reference = cpv::decode_image(input);
    if(image.width != reference.width || image.height != reference.height || !image.width || !image.height ||
       image.pixels != reference.pixels) return 2;
    for (const auto scale : {4u, 8u, unsigned(cpv::zoom_model::maximum)}) {
        const unsigned width = scale * image.width, height = scale * image.height;
        const auto w = std::min(width, 513u), h = std::min(height, 259u);
        for (unsigned i = 0; i < 3; ++i) {
            const auto x = i * (width - w) / 2, y = i * (height - h) / 2;
            const auto target = cpv::viewport::raster_region(reference, {width,height,x,y,w,h}, {});
            const unsigned sx = w/2, sy = h/2;
            for(const auto a : {0u,sx}) for (const auto b : {0u,sy}) {
                const auto tw = a ? w-a : sx, th = b ? h-b : sy;
                const auto tile = cpv::viewport::raster_region(image, {width,height,x+a,y+b,tw,th}, {});
                for (unsigned j = 0; j < th; ++j)
                    if (std::memcmp(target.pixels.data() + 4 * ((j+b)*w+a),
                                    tile.pixels.data() + 4*j*tw,4*tw)) return 3;
            }
        }
    }
    std::cout<<image.width<<"x"<<image.height<<" PASS\n";
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
