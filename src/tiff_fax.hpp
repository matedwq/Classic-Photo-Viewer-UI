#pragma once
#include <cstdint>
#include <span>
#include <vector>
namespace cpv {
// NITF C1 uses T.4 with long scan-line fill and an optional extra RTC tag.
std::vector<std::uint8_t> decode_nitf_t4(std::span<const std::uint8_t> data,
    unsigned width,unsigned rows,bool mixed);
void decode_sff_line(std::span<const std::uint8_t>,unsigned,std::span<std::uint8_t>);
// TIFF CCITT 2/3/4, packed output in MSB-first order irrespective of
// the compressed bit order. Zero/one samples are photometric-independent.
std::vector<std::uint8_t> decode_tiff_fax(std::span<const std::uint8_t> data,
    unsigned width,unsigned rows,unsigned compression,unsigned options,unsigned fill,bool pdf=false);
}
namespace cpv {
// A standalone T.4 page has no container dimensions.
std::vector<std::uint8_t> read_g3(std::span<const std::uint8_t>,unsigned&,unsigned&,bool);
}

namespace cpv {
std::vector<std::uint8_t> decode_pdf_t4(std::span<const std::uint8_t>,unsigned,unsigned,bool,bool,bool);
}

namespace cpv {
std::vector<std::uint8_t> recover_tiff_fax(std::span<const std::uint8_t> src,unsigned width,unsigned& rows,
                                               unsigned compression,unsigned options,unsigned fill,
                                               std::vector<unsigned>& missing);
}
