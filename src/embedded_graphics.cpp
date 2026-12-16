#include "embedded_graphics.hpp"
#include "deflate.hpp"
#include "packed_graphics.hpp"
#include <stdexcept>
#include <iterator>
namespace cpv {
namespace pg=packed_graphics;
static_assert(pg::method==5);
std::size_t embedded_graphics_count() noexcept{return std::size(pg::assets);}
std::span<const std::uint8_t> embedded_graphics_bytes(std::size_t index){
    if(index>=embedded_graphics_count())throw std::runtime_error("invalid embedded asset index");
    static const auto decoded=deflate::inflate_zlib(pg::data,pg::decoded_size);
    auto r=pg::assets[index];
    if(r.offset>decoded.size()||r.size>decoded.size()-r.offset)throw std::runtime_error("invalid embedded asset reference");
    return std::span<const std::uint8_t>(decoded).subspan(r.offset,r.size);
}
Image embedded_graphics_image(std::size_t index){return decode_png(embedded_graphics_bytes(index));}
}
