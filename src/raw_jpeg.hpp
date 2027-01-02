#pragma once
#include <cstdint>
#include <span>
#include <vector>

namespace cpv::raw {
struct ScanEnd {
    bool standalone{};
    unsigned padding{};
};
// Lossless sequential Huffman JPEG (SOF3). Return samples in scanline order.
// Bayer DNG writers may group adjacent mosaic samples into JPEG components.
std::vector<std::uint16_t> lossless_jpeg(std::span<const std::uint8_t> src,
    unsigned samples_per_row,unsigned rows,unsigned depth,bool legacy16=false,unsigned expected_components=0,
    bool sony422=false,unsigned canonRows=0,bool leaf=false,bool reduceRgb=false,bool kodakPad=false,
    ScanEnd end={});
}
