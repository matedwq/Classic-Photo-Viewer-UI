// Three separable box passes approximate a Gaussian. Work per sample
// stays constant for wide, high-resolution masks. Include the declared
// outside value rather than repeating edge pixels into the canvas.
void soften(Bytes &data, unsigned width, unsigned height, double sigma,
            Byte outside, Budget &budget) {
  if (data.empty() || sigma < .3)
    return;
  require(std::isfinite(sigma) && sigma <= 4096 &&
          data.size() == Size(width) * height);
  auto span = std::sqrt(4 * sigma * sigma + 1);
  unsigned low = unsigned(span);
  if (!(low & 1))
    --low;
  auto small = unsigned(std::clamp(
      std::round(3 * ((low + 2.) * (low + 2.) - span * span) / (4 * low + 4)),
      0., 3.));
  Bytes stage(data.size());
  auto pass = [&](const Bytes &in, Bytes &out, unsigned n, unsigned lines,
                  Size step, Size pitch, unsigned radius) {
    auto size = 2 * radius + 1;
    for (unsigned y = 0; y < lines; ++y) {
      auto offset = y * pitch;
      auto at = [&](unsigned i) {
        return i < n ? int(in[offset + i * step]) : int(outside);
      };
      int sum = int(radius) * outside;
      for (unsigned k = 0; k <= radius; ++k)
        sum += at(k);
      for (unsigned x = 0; x < n; ++x) {
        out[offset + x * step] = Byte((sum + radius) / size);
        sum += at(x + radius + 1) - at(x - radius);
      }
    }
  };
  for (unsigned k = 0; k < 3; ++k) {
    auto r = low / 2 + (k >= small);
    if (!r)
      continue;
    budget.use(width, height);
    pass(data, stage, width, height, 1, width, r);
    pass(stage, data, height, width, width, 1, r);
  }
}

// Curves use output,input pairs in channel order, or a full 256-byte
// mapping. Preserve the per-channel adjustments before the master table.
using Table = std::array<Byte, 256>;
void curves(Layer &l, B data) {
  Reader r{data};
  auto mapped = r.byte();
  require(mapped <= 1 && r.u16() == 1);
  unsigned flags = r.u32();
  require(flags && !(flags & ~15u));
  std::array<Table, 4> tables;
  for (unsigned c = 0; c < 4; ++c) {
    auto &t = tables[c];
    for (unsigned x = 0; x < 256; ++x)
      t[x] = Byte(x);
    if (!(flags & (1u << c)))
      continue;
    if (mapped) {
      auto bytes = r.take(256);
      std::copy(bytes.begin(), bytes.end(), t.begin());
      continue;
    }
    auto count = r.u16();
    require(count >= 2 && count <= 256);
    std::array<double, 256> x{}, y{}, m{}, f{};
    for (unsigned i = 0; i < count; ++i) {
      y[i] = r.u16();
      x[i] = r.u16();
      require(x[i] <= 255 && y[i] <= 255 && (!i || x[i] > x[i - 1]));
    }
    // Natural cubic spline with zero second derivatives at the ends.
    for (unsigned i = 1; i + 1 < count; ++i) {
      double h = x[i] - x[i - 1], k = x[i + 1] - x[i];
      double pivot = 2 * (h + k) - h * f[i - 1];
      f[i] = k / pivot;
      m[i] =
          (6 * ((y[i + 1] - y[i]) / k - (y[i] - y[i - 1]) / h) - h * m[i - 1]) /
          pivot;
    }
    for (unsigned i = count - 1; i; --i)
      m[i - 1] -= f[i - 1] * m[i];
    unsigned j = 1;
    for (unsigned u = 0; u < 256; ++u) {
      while (j + 1 < count && x[j] < u)
        ++j;
      double h = x[j] - x[j - 1], v = std::clamp((u - x[j - 1]) / h, 0., 1.),
             a = 1 - v;
      auto value =
          a * y[j - 1] + v * y[j] +
          ((a * a * a - a) * m[j - 1] + (v * v * v - v) * m[j]) * h * h / 6;
      t[u] = Byte(std::clamp(std::round(value), 0., 255.));
    }
  }
  l.curve = tables[0];
  l.channels = std::make_unique<std::array<Table, 3>>();
  for (unsigned c = 0; c < 3; ++c)
    (*l.channels)[c] = tables[3 - c];
  l.adjustment = "curv";
}

// Read the typed descriptor, never look for effect tags inside opaque data.
// Commit only a complete single-effect descriptor with a local RGB colour.
struct PhotoshopStyle {
  struct Effect {
    bool enabled{}, global = true;
    Str blend;
    double opacity = 100, distance{}, angle = 120, blur{};
    std::array<int, 3> rgb{-1, -1, -1};
  };
  Effect shadow, fill;
  bool enabled = true;
  unsigned nodes{};
  Reader r;
  explicit PhotoshopStyle(B bytes) : r{bytes} {
    require(r.u32() == 0 && r.u32() == 16);
    descriptor(nullptr, 0);
  }
  Str key() {
    unsigned n = r.u32();
    return text(r.take(n ? n : 4));
  }
  void descriptor(Effect *e, unsigned depth) {
    require(depth < 12);
    r.take(2ull * r.u32());
    key();
    unsigned n = r.u32();
    require(n < 2048);
    while (n--) {
      require(++nodes <= 4096);
      auto name = key(), type = text(r.take(4));
      if (type == "Objc") {
        auto child = depth == 0       ? (name == "SoFi"   ? &fill
                                         : name == "DrSh" ? &shadow
                                                          : nullptr)
                     : name == "Clr " ? e
                                      : nullptr;
        descriptor(child, depth + 1);
      } else if (type == "bool") {
        auto on = r.byte() != 0;
        if (e && name == "enab")
          e->enabled = on;
        if (e && name == "uglg")
          e->global = on;
        if (!depth && name == "masterFXSwitch")
          enabled = on;
      } else if (type == "enum") {
        key();
        auto value = key();
        if (e && name == "Md  ")
          e->blend = value;
      } else if (type == "doub" || type == "UntF" || type == "long") {
        if (type == "UntF")
          r.take(4);
        double v = type == "long" ? double(coord(r.u32()))
                                  : std::bit_cast<double>(r.u64());
        require(std::isfinite(v) && std::abs(v) <= 1000000);
        if (!e)
          continue;
        if (name == "Opct")
          e->opacity = v;
        if (name == "lagl")
          e->angle = v;
        if (name == "Dstn")
          e->distance = v;
        if (name == "blur")
          e->blur = v;
        for (unsigned k = 0; k < 3; ++k)
          if (name == std::array<Str, 3>{"Bl  ", "Grn ", "Rd  "}[k] && v >= 0 &&
              v <= 255)
            e->rgb[k] = int(v + .5);
      } else if (type == "TEXT")
        r.take(2ull * r.u32());
      else if (type == "tdta")
        r.take(r.u32());
      else
        fail("Unsupported Photoshop style value");
    }
  }
  void apply(Layer &l) const {
    if (!enabled)
      return;
    for (auto *e : {&shadow, &fill}) {
      if (!e->enabled || e->opacity <= 0 || e->opacity > 100 || e->blur < 0 ||
          e->blur > 4096 || std::ranges::find(e->rgb, -1) != e->rgb.end())
        continue;
      auto mode = e->blend == "Nrml"   ? Blend::normal
                  : e->blend == "Mltp" ? Blend::multiply
                  : e->blend == "Scrn" ? Blend::screen
                                       : Blend::overlay;
      if (mode == Blend::overlay && e->blend != "Ovrl")
        continue;
      std::array<Byte, 4> color{Byte(e->rgb[0]), Byte(e->rgb[1]),
                                Byte(e->rgb[2]), Byte(e->opacity * 2.55 + .5)};
      if (e == &fill) {
        l.overlay = color;
        l.overlayMode = mode;
      } else if (!e->global) {
        l.shadow = color;
        l.shadowMode = mode;
        auto angle = e->angle * 3.141592653589793 / 180;
        l.dx = -int(std::round(e->distance * std::cos(angle)));
        l.dy = int(std::round(e->distance * std::sin(angle)));
        l.blur = e->blur;
      }
    }
  }
};
