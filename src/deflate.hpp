#pragma once
#include "asset_pack.hpp"
namespace cpv::deflate {
using pack::Bytes;using pack::View;
// RFC 1950 zlib stream; exact output size, bounded by pack::limit.
Bytes inflate_zlib(View input,std::size_t expected);
// RFC 1951 fixed-Huffman encoder, with stored-block fallback.
Bytes encode_zlib(View input,unsigned search_depth=128);
}
