#include "camera_codec.hpp"
#include <memory>

namespace cpv::raw::camera {
namespace {
constexpr unsigned codewords[3][268]{
#include "canon_codes.inc"
};
// A separate first-symbol alphabet carries the change in the first
// difference from the previous group of 64 sensor readings.
struct CanonTable {
    std::array<std::uint16_t, 65536> body{};
    std::array<std::uint16_t, 65536> first{};
    explicit CanonTable(unsigned index) {
        for (unsigned i = 0; i < 268; ++i) {
            auto code = codewords[index][i];
            if (!code)
                continue;
            unsigned length = std::bit_width(code) - 1;
            auto &table = i < 256 ? body : first;
            auto count = 1u << (16 - length);
            auto start = (code - (1u << length)) * count;
            std::fill_n(table.begin() + start, count, std::uint16_t((length << 8) | (i & 255)));
        }
    }
};
} // namespace
void canon_crw(Sensor &s, const Payload &p) {
    require(p.version < 3 && s.width % 2 == 0 && s.samples.size() % 64 == 0);
    auto n = s.samples.size();
    auto low = part(p.stream, 0, s.depth == 12 ? n / 4 : 0);
    require(p.stream.size() > 514 + low.size());
    Bytes src = p.stream.subspan(514 + low.size());
    // Entropy bytes use FF 00 stuffing. The low two bits are packed
    // separately, least-significant pair first, without stuffing.
    std::vector<std::uint8_t> coded;
    coded.reserve(src.size());
    for (size_t i = 0; i < src.size(); ++i) {
        coded.push_back(src[i]);
        if (src[i] == 255 && i + 1 < src.size() && src[i + 1] == 0)
            ++i;
    }
    Bits bits(coded);
    auto table = std::make_unique<CanonTable>(p.version);
    int carry = 0, predictor[2]{};
    unsigned col = 0;
    for (size_t offset = 0; offset < n; offset += 64) {
        int diff[64]{};
        for (unsigned j = 0; j < 64;) {
            unsigned v = (j ? table->body : table->first)[bits.peek(16)];
            require(v != 0);
            bits.skip(v >> 8);
            unsigned length = v & 15, run = (v >> 4) & 15;
            if (j && !length && !run)
                break;
            j += run;
            require(j < 64);
            if (length) {
                int u = int(bits.read(length));
                diff[j] = u < (1 << (length - 1)) ? u + 1 - (1 << length) : u;
            }
            ++j;
        }
        carry += diff[0];
        diff[0] = carry;
        for (unsigned j = 0; j < 64; ++j) {
            if (!col)
                predictor[0] = predictor[1] = 512;
            int high = predictor[j & 1] += diff[j];
            require(unsigned(high) < 1024);
            unsigned sample = unsigned(high);
            if (!low.empty()) {
                sample = sample * 4 + ((low[(offset + j) / 4] >> (2 * (j % 4))) & 3);
                if (s.width == 2672 && sample < 512)
                    sample += 2;
            }
            s.samples[offset + j] = std::uint16_t(sample);
            if (++col == s.width)
                col = 0;
        }
    }
    require(bits.remaining_whole_bytes() <= 4);
}
} // namespace cpv::raw::camera
