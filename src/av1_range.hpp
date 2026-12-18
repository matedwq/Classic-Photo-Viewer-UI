#pragma once
#include <cstdint>
#include <cstddef>
#include <span>
#include <stdexcept>
namespace cpv {
struct Av1RangeState {
    unsigned range{},value{};
    std::int64_t remaining{};
    std::size_t input_bits{},symbols{};
};
// Forward Q15 cumulative probabilities, terminal 32768, then count 0..32.
class Av1RangeDecoder {
    std::span<const std::uint8_t> data_;
    Av1RangeState state_{};
    std::size_t budget_;
    bool adapt_,finished_{};
    void normalize(unsigned width,unsigned value);
    unsigned read_bits(unsigned n);
public:
    explicit Av1RangeDecoder(std::span<const std::uint8_t> data,bool adapt,std::size_t symbol_budget=16777216);
    unsigned symbol(std::span<std::uint16_t> cdf);
    unsigned boolean();
    std::uint32_t literal(unsigned n);
    void finish();
    [[nodiscard]] Av1RangeState state()const noexcept{return state_;}
};
}
