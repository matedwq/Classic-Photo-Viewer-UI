#pragma once
#include "raw_info.hpp"

namespace cpv {
using DngBytes=std::span<const std::uint8_t>;
using DngInfo=RawInfo;
bool has_dng_signature(DngBytes bytes) noexcept;
DngInfo dng_info(DngBytes bytes);
Image reduced_dng(DngBytes b,unsigned edge);
struct TiffInput;
struct DngPreview { DngInfo info; unsigned offset,size; };
DngPreview dng_preview_index(TiffInput,DngBytes prefix);
Image gpr_stream_thumbnail(TiffInput,DngBytes prefix,unsigned edge);
Image strip_dng_thumbnail(TiffInput,DngBytes header,unsigned edge,DngInfo&);
Image decode_dng(DngBytes bytes);
}
