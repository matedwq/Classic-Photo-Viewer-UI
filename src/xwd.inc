// X11 xwdfile.h, version 7. Header byte order, pixel byte order and the
// direction of bits in a bitmap unit are three independent properties.
namespace {
bool window_dump(B b) noexcept {
  if (b.size() < 100)
    return false;
  bool little = b[4] == 7;
  return dword(b, 4, little) == 7 && dword(b, 0, little) >= 100 &&
         dword(b, 0, little) <= 65536 && dword(b, 8, little) <= 2 &&
         dword(b, 12, little) > 0 && dword(b, 12, little) <= 32;
}
struct XWindow {
  unsigned w, h, stride, offset, planes, unitBits, bits, depth, visual;
  bool msb, bitMsb;
  struct Component {
    unsigned mask{}, shift{}, max{};
    std::vector<int> lut;
    Byte value(unsigned pixel) const {
      auto n = (pixel & mask) >> shift;
      if (n < lut.size() && lut[n] >= 0)
        return Byte(lut[n]);
      return Byte((std::uint64_t(n) * 255 + max / 2) / max);
    }
  };
  std::array<Component, 3> rgb;
  std::vector<std::array<Byte, 4>> palette;
  B rows;
  explicit XWindow(B b) {
    const bool little = b[4] == 7;
    auto field = [&](unsigned i) { return dword(b, 4 * i, little); };
    auto header = field(0), format = field(2);
    depth = field(3);
    w = field(4);
    h = field(5);
    geometry(w, h);
    offset = field(6);
    unitBits = field(8);
    bits = field(11);
    stride = field(12);
    visual = field(13);
    auto unit = [](unsigned n) { return n == 8 || n == 16 || n == 32; };
    require(field(7) <= 1 && field(9) <= 1 && unit(unitBits) &&
            unit(field(10)) && visual <= 5 && offset < 32 &&
            (format != 0 || depth == 1));
    msb = field(7) != 0;
    bitMsb = field(9) != 0;
    planes = format == 1 ? depth : 1;
    if (format != 2)
      require(bits == 1);
    else
      require((depth <= bits) && (bits == 1 || bits == 2 || bits == 4 ||
                                  unit(bits) || bits == 24));
    // Some workstation dumps declare depth and bpp as 24 but write
    // one four-byte pixel per column. Only accept an unambiguous pitch.
    if (bits == 24 && stride == 4 * w && w > 4 && !offset)
      bits = 32;
    require(stride >= ((w + offset) * bits + 7) / 8 &&
            stride <= 4ull * w + 4096);
    if (bits < 8 && msb != bitMsb)
      require(stride % (unitBits / 8) == 0);
    auto colors = field(19);
    require(colors <= 65536);
    auto table = part(b, header, 12ull * colors);
    rows = part(b, header + table.size(), Size(h) * stride * planes);
    if (visual >= 4) {
      unsigned used = 0;
      for (unsigned k = 0; k < 3; ++k) {
        auto &c = rgb[k];
        c.mask = field(14 + k);
        require(c.mask && !(used & c.mask) &&
                (bits == 32 || planes == 32 ||
                 !(c.mask >> std::max(bits, planes))));
        used |= c.mask;
        c.shift = std::countr_zero(c.mask);
        c.max = c.mask >> c.shift;
        require(!(c.max & (c.max + 1)));
        if (visual == 5 && colors && c.max < 65536)
          c.lut.assign(c.max + 1, -1);
      }
    } else {
      require(depth <= 16);
      palette.resize(1u << depth);
      if (!colors) {
        require(visual <= 1 || depth == 1);
        for (unsigned i = 0; i < palette.size(); ++i) {
          auto v = Byte(i * 255 / (palette.size() - 1));
          palette[i] = {v, v, v, 255};
        }
      }
    }
    for (unsigned i = 0; i < colors; ++i) {
      // Early X10-compatible monochrome writers put the padding
      // byte before each pixel number instead of after the flags.
      bool pad = depth == 1 && colors == 2 && table[11] == 7 &&
                 table[23] == 7 && !dword(table, 0, little) &&
                 !dword(table, 12, little) && !dword(table, 1, little) &&
                 dword(table, 13, little) == 1;
      auto record = table.subspan(12 * i + pad, 12 - pad);
      auto id = dword(record, 0, little);
      std::array<Byte, 4> c{0, 0, 0, 255};
      for (unsigned k = 0; k < 3; ++k) {
        auto value = Byte((word(record, 4 + 2 * k, little) + 128) / 257);
        c[2 - k] = value;
        auto &part = rgb[k];
        if (!part.lut.empty() && (!record[10] || (record[10] & (1u << k))))
          part.lut[(id & part.mask) >> part.shift] = value;
      }
      if (visual < 4) {
        require(id < palette.size());
        palette[id] = c;
      }
    }
  }
  unsigned sample(unsigned x, unsigned y) const {
    x += offset;
    const auto *p = rows.data() + Size(stride) * y;
    if (bits < 8) {
      unsigned pos = x * bits, byte = pos / 8;
      if (msb != bitMsb)
        byte ^= unitBits / 8 - 1;
      auto shift = bitMsb ? 8 - bits - pos % 8 : pos % 8;
      unsigned v = 0;
      for (unsigned plane = 0; plane < planes; ++plane)
        v = (v << bits) | ((p[byte + Size(plane) * stride * h] >> shift) &
                           ((1u << bits) - 1));
      return v;
    }
    if (bits == 8)
      return p[x];
    p += Size(x) * (bits / 8);
    unsigned value = 0;
    for (unsigned i = 0; i < bits / 8; ++i)
      value = value * 256 + p[msb ? i : bits / 8 - 1 - i];
    return value;
  }
  Image draw(unsigned edge) const {
    Grid dst(w, h, edge);
    for (unsigned y = 0; y < dst.image.height; ++y) {
      auto row = dst.y(y);
      for (unsigned x = 0; x < dst.image.width; ++x) {
        auto v = sample(dst.x(x), row);
        auto *out = dst.at(x, y);
        if (visual < 4) {
          v &= unsigned(palette.size() - 1);
          require(palette[v][3] != 0);
          std::memcpy(out, palette[v].data(), 4);
        } else {
          for (unsigned c = 0; c < 3; ++c)
            out[2 - c] = rgb[c].value(v);
          out[3] = 255;
        }
      }
    }
    return std::move(dst.image);
  }
};
Scene xwd(B b) {
  XWindow window(b);
  Scene s{{"XWD", window.w, window.h}};
  s.draw = [window = std::move(window)](unsigned, unsigned edge) {
    return window.draw(edge);
  };
  return s;
}
} // namespace
