// BZip2-wrapped XCF. Decode one non-randomised stream with block and
// stream CRCs. Never dispatch an arbitrary decompressed item as a document.
namespace {
struct BzipBits {
  B src;
  std::uint64_t bits{};
  unsigned available{};
  unsigned get(unsigned n) {
    while (available < n) {
      require(!src.empty(), "Short XCF compressed data");
      bits = (bits << 8) | src.front();
      src = src.subspan(1);
      available += 8;
    }
    available -= n;
    return unsigned(bits >> available) & unsigned((1ull << n) - 1);
  }
};
struct BzipCode {
  std::array<unsigned, 21> first{}, end{}, index{};
  std::array<unsigned, 258> symbol{};
  void init(BzipBits &r, unsigned n) {
    std::array<unsigned, 258> lengths{};
    int value = int(r.get(5));
    for (unsigned i = 0; i < n; ++i) {
      while (r.get(1)) {
        value += r.get(1) ? -1 : 1;
        require(value > 0 && value <= 20);
      }
      require(value > 0 && value <= 20);
      lengths[i] = unsigned(value);
    }
    unsigned off = 0;
    for (unsigned len = 1; len <= 20; ++len) {
      index[len] = off;
      unsigned code = first[len] = end[len - 1] * 2;
      for (unsigned i = 0; i < n; ++i)
        if (lengths[i] == len) {
          symbol[off++] = i;
          ++code;
        }
      require(code <= 1u << len);
      end[len] = code;
    }
  }
  unsigned read(BzipBits &r) const {
    unsigned code = 0;
    for (unsigned i = 1; i <= 20; ++i) {
      code = code * 2 + r.get(1);
      if (code < end[i])
        return symbol[index[i] + code - first[i]];
    }
    fail("Invalid XCF Huffman code");
  }
};
Bytes bzip_xcf(B src) {
  require(match(src, "BZh") && src.size() > 14 && src[3] >= '1' &&
          src[3] <= '9');
  const Size cap = 100000 * (src[3] - '0'), limit = 64u << 20;
  BzipBits r{src.subspan(4)};
  unsigned combined = 0;
  static constexpr auto crcTable = [] {
    std::array<unsigned, 256> a{};
    for (unsigned i = 0; i < 256; ++i) {
      unsigned v = i << 24;
      for (int j = 0; j < 8; ++j)
        v = (v << 1) ^ ((v >> 31) * 0x04c11db7u);
      a[i] = v;
    }
    return a;
  }();
  Bytes output;
  std::vector<unsigned> column;
  for (unsigned block = 0; block <= 1024; ++block) {
    auto marker = r.get(24);
    auto tail = r.get(24);
    if (marker == 0x177245 && tail == 0x385090) {
      require(r.get(32) == combined && r.src.empty() && !r.get(r.available));
      require(match(output, "gimp xcf "));
      return output;
    }
    require(marker == 0x314159 && tail == 0x265359);
    auto expected = r.get(32);
    require(!r.get(1), "Randomised XCF block");
    auto start = r.get(24), map = r.get(16);
    std::array<Byte, 256> mtf{};
    unsigned n = 0;
    for (unsigned k = 0; k < 16; ++k)
      if (map & (0x8000 >> k))
        for (unsigned i = 0; i < 16; ++i)
          if (r.get(1))
            mtf[n++] = Byte(16 * k + i);
    auto groups = r.get(3), count = r.get(15);
    require(n && groups >= 2 && groups <= 6 && count && count <= 18002);
    Bytes selectors(count);
    std::array<Byte, 6> order{0, 1, 2, 3, 4, 5};
    for (auto &s : selectors) {
      unsigned i = 0;
      while (r.get(1)) {
        ++i;
        require(i < groups);
      }
      s = order[i];
      for (; i; --i)
        order[i] = order[i - 1];
      order[0] = s;
    }
    std::array<BzipCode, 6> books;
    for (unsigned i = 0; i < groups; ++i)
      books[i].init(r, n + 2);
    column.clear();
    unsigned repeat = 0, weight = 1;
    for (Size i = 0;; ++i) {
      require(i / 50 < selectors.size());
      auto code = books[selectors[i / 50]].read(r);
      if (code < 2) {
        repeat += weight * (code + 1);
        weight *= 2;
        require(repeat <= cap - column.size());
        continue;
      }
      if (repeat)
        column.insert(column.end(), repeat, mtf.front());
      repeat = 0;
      weight = 1;
      if (code == n + 1)
        break;
      auto index = code - 1;
      auto c = mtf[index];
      std::memmove(mtf.data() + 1, mtf.data(), index);
      mtf[0] = c;
      require(column.size() < cap);
      column.push_back(c);
    }
    require(start < column.size());
    std::array<unsigned, 257> prefix{};
    for (unsigned c : column)
      ++prefix[c + 1];
    for (unsigned i = 1; i <= 256; ++i)
      prefix[i] += prefix[i - 1];
    // Store LF permutation links and last-column bytes together.
    for (unsigned i = 0; i < column.size(); ++i)
      column[prefix[column[i] & 255]++] |= i << 8;
    unsigned p = start, crc = ~0u, prev = 256, same = 0;
    for (Size i = 0; i < column.size(); ++i) {
      p = column[p] >> 8;
      unsigned value = column[p] & 255, c = value, run = 1;
      if (same == 4) {
        run = value;
        c = prev;
        same = 0;
        prev = 256;
      } else {
        same = value == prev ? same + 1 : 1;
        prev = value;
      }
      require(run <= limit - output.size());
      for (unsigned k = 0; k < run; ++k) {
        output.push_back(Byte(c));
        crc = (crc << 8) ^ crcTable[(crc >> 24) ^ c];
      }
    }
    require(same != 4 && ~crc == expected && match(output, "gimp xcf "),
            "Bad compressed XCF block");
    combined = std::rotl(combined, 1) ^ expected;
  }
  fail("XCF block count exceeds budget");
}
} // namespace
