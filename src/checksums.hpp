#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
namespace cpv {
// Binary SHA-2 output for the PDF Standard security handler.
std::size_t sha2_bytes(std::span<const std::uint8_t> input, unsigned bits,
                       std::span<std::uint8_t,64> output);
struct FileChecksums {
    std::uint64_t bytes{};
    std::string crc32,md5,sha1,sha256,sha512;
};
// Fixed-size streaming state; digest is non-destructive, hex lowercase.
class ChecksumStream {
public:
    ChecksumStream()=default;
    void update(std::span<const std::uint8_t> bytes);
    FileChecksums digest() const;
    std::uint64_t size() const noexcept{return bytes_;}
private:
    std::uint64_t bytes_{};
    std::size_t used_{};
    std::array<std::uint8_t,128> tail_{};
    std::uint32_t crc_=0xffffffffu;
    std::array<std::uint32_t,4> md5_{0x67452301u,0xefcdab89u,0x98badcfeu,0x10325476u};
    std::array<std::uint32_t,5> sha1_{0x67452301u,0xefcdab89u,0x98badcfeu,0x10325476u,0xc3d2e1f0u};
    std::array<std::uint32_t,8> sha256_{0x6a09e667u,0xbb67ae85u,0x3c6ef372u,0xa54ff53au,0x510e527fu,0x9b05688cu,0x1f83d9abu,0x5be0cd19u};
    std::array<std::uint64_t,8> sha512_{0x6a09e667f3bcc908ull,0xbb67ae8584caa73bull,0x3c6ef372fe94f82bull,0xa54ff53a5f1d36f1ull,0x510e527fade682d1ull,0x9b05688c2b3e6c1full,0x1f83d9abfb41bd6bull,0x5be0cd19137e2179ull};
    void block64(const std::uint8_t* p);
    void block128(const std::uint8_t* p);
};
}
