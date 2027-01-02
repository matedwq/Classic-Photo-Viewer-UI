#pragma once
#include "asset_pack.hpp"
#include <functional>
namespace cpv::deflate {
using pack::Bytes;using pack::View;
// RFC 1952 single member with a bounded, exact decoded length and CRC.
Bytes inflate_raw(View input,std::size_t expected);
// Recovery only. A caller must validate the complete rows in this prefix.
Bytes inflate_raw_prefix(View input,std::size_t limit);
// EIP uses a larger, independently capped camera budget. A prefix can
// provide a complete embedded thumbnail, never the developed original.
Bytes inflate_camera_member(View input,std::size_t expected,bool prefix=false);
Bytes inflate_gzip(View input,std::size_t limit);
// RFC 1950 zlib stream; exact output size, bounded by pack::limit.
Bytes inflate_zlib(View input,std::size_t expected);
// One complete zlib member, including Adler, before unrelated trailing data.
Bytes inflate_zlib_member(View input,std::size_t expected);
// Strict streaming sink for large static rasters. Each callback receives a
// complete row. The caller must discard the result on any error (including Adler).
void inflate_zlib_rows(View input,std::size_t stride,std::size_t rows,
                       const std::function<void(View)>& row,bool allowWorker=false,
                       bool* identicalToPrevious=nullptr,Bytes* workspace=nullptr,bool raw=false);
// Complete RFC 1950 stream of unknown size, with a strict output ceiling.
Bytes inflate_raw_bounded(View input,std::size_t limit);
// Return the end of the first complete RFC 1951 member. The caller
// validates the surrounding container and any trailing padding.
Bytes inflate_raw_member(View input,std::size_t limit,std::size_t& consumed);
Bytes inflate_medical(View input,std::size_t limit,std::size_t& consumed);
Bytes inflate_zlib_bounded(View input,std::size_t limit);
// PDF may include one EOL. Only ASCII85 can pad its last group with zeros.
Bytes inflate_pdf_stream(View input,std::size_t limit,bool ascii85=false);
// Display recovery only. May stop at the first broken code, without Adler validation.
Bytes inflate_zlib_prefix(View input,std::size_t limit);
// RFC 1951 encoder: independently selectable block types or smallest stream.
enum class BlockMode {stored,fixed,dynamic,adaptive};
Bytes encode_zlib(View input,unsigned search_depth=128,BlockMode mode=BlockMode::adaptive);
}
