#pragma once
#include "extra_formats.hpp"
namespace cpv {
inline bool jxr_signature(std::span<const std::uint8_t> b) {
    return (b.size()>=4&&b[0]=='I'&&b[1]=='I'&&b[2]==0xbc&&b[3]==1)||
           (b.size()>=20&&b[0]=='W'&&b[1]=='M'&&b[2]=='P'&&b[3]=='H'&&
            b[4]=='O'&&b[5]=='T'&&b[6]=='O'&&!b[7]);
}
struct ProfessionalView;
bool jxr_hdr(std::span<const std::uint8_t>) noexcept;
Image decode_jxr_hdr(std::span<const std::uint8_t>, const ProfessionalView&);
ExtraImageInfo read_jxr(std::span<const std::uint8_t>, Image *, bool *preview = nullptr, unsigned edge = 0);
}
