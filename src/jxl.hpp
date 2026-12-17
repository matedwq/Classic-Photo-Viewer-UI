#pragma once
#include "bmp.hpp"
namespace cpv {
struct JxlInfo {
    unsigned width{},height{},depth{8},alpha{},orientation{1};
    bool gray{},xyb{true},animated{},modular{},associated{};
    unsigned transfer{13},primaries{1},tps{100},den{1},loops{};
    bool timecodes{};
};
bool has_jxl_signature(std::span<const std::uint8_t>) noexcept;
JxlInfo jxl_info(std::span<const std::uint8_t>);
Image decode_jxl(std::span<const std::uint8_t>);
}
