// Modern CDR stores the RIFF hierarchy separately from the page data.
// Resolve only local records from this page. Embedded applications, fonts,
// links, scripts and other pages are never opened by the layer reader.
struct CorelPage {
  struct Shape {
    int x0{}, y1{}, x1{}, y0{};
    bool ellipse{}, box{}, style{};
    std::array<Byte, 4> bgra{};
  };
  unsigned w{}, h{}, unitsX{}, unitsY{}, index{};
  Bytes page;
  std::vector<Shape> shapes;
  Size work = 16 << 20;
  unsigned records = 65536;
  static unsigned integer(Str v, unsigned max) {
    require(!v.empty() && v.size() <= 9);
    unsigned n = 0;
    for (char c : v) {
      require(c >= '0' && c <= '9');
      n = n * 10 + unsigned(c - '0');
    }
    require(n <= max);
    return n;
  }
  static unsigned value(Str xml, Str name) {
    auto key = std::string("<cdrinfo:") + std::string(name) + ">";
    Size pos = xml.find(key);
    require(pos != Str::npos);
    xml.remove_prefix(pos + key.size());
    auto n = integer(xml.substr(0, xml.find('<')), 100000000);
    require(n);
    return n;
  }
  static void style(Shape &shape, B data) {
    auto n = le(data, 4), offset = le(data, 8), tags = le(data, 12),
         type = le(data, 16);
    require(!shape.style && le(data, 0) == data.size() && n && n <= 128 &&
            (type == 1 || type == 2));
    shape.ellipse = type == 2;
    B description;
    for (unsigned i = 0; i < n; ++i) {
      if (le(data, Size(tags) + 4 * (n - 1 - i)) != 201)
        continue;
      Size start = le(data, Size(offset) + 4 * i),
           end = le(data, Size(offset) + 4 * i + 4);
      auto block = part(data, start, end - start);
      require(le(block, 0) == 1 && description.empty());
      description = part(block, 8, le(block, 4));
    }
    Str json = text(description);
    require(json.starts_with("{\"fill\":{") &&
            json.find("\"transparency\":{}") != Str::npos);
    auto end = json.find("},\"outline\":{");
    require(end != Str::npos &&
            json.substr(end).find("\"width\":\"0\"") != Str::npos);
    Str fill = json.substr(0, end);
    require(fill.find("\"type\":\"1\"") != Str::npos);
    constexpr Str key = "\"primaryColor\":\"";
    auto at = fill.find(key);
    require(at != Str::npos);
    fill.remove_prefix(at + key.size());
    auto component=[&](unsigned limit){
      auto comma=fill.find(',');
      require(comma!=Str::npos);
      auto value=integer(fill.substr(0,comma),limit);
      fill.remove_prefix(comma+1);
      return value;
    };
    if(fill.starts_with("CMYK255,USER,")){
      fill.remove_prefix(13);
      for(unsigned c=0;c<3;++c)shape.bgra[2-c]=Byte(255-component(255));
      unsigned k=255-component(255);
      for(unsigned c=0;c<3;++c)shape.bgra[c]=Byte(mul(shape.bgra[c],k));
    }else if(fill.starts_with("CMYK,USER,")){
      fill.remove_prefix(10);
      for(unsigned c=0;c<3;++c)shape.bgra[2-c]=Byte(100-component(100));
      unsigned keyInk=100-component(100);
      for(unsigned c=0;c<3;++c)shape.bgra[c]=Byte((shape.bgra[c]*keyInk*255+5000)/10000);
    }else if(fill.starts_with("GRAY,USER,")){
      fill.remove_prefix(10);
      shape.bgra[0]=shape.bgra[1]=shape.bgra[2]=Byte(component(255));
    }else{
      require(fill.starts_with("RGB255,USER,"));
      fill.remove_prefix(12);
      for(unsigned c=0;c<3;++c)shape.bgra[2-c]=Byte(component(255));
    }
    // A tint changes the ink strength over white, including over
    // other objects. It does not make the object translucent.
    auto tint=component(100);
    for(unsigned c=0;c<3;++c)shape.bgra[c]=Byte(255-((255-shape.bgra[c])*tint+50)/100);
    shape.bgra[3]=255;
    shape.style = true;
  }
  void walk(B list, unsigned depth, bool layer, Shape *object = nullptr) {
    require(depth < 16);
    Reader r{list};
    while (!r.data.empty()) {
      require(records--);
      auto tag = text(r.take(4));
      auto n = r.u32(true);
      auto record = r.take(n);
      if (n & 1)
        r.take(1);
      if (tag == "LIST") {
        auto kind = text(part(record, 0, 4));
        if (kind == "obj ") {
          require(layer && !object && shapes.size() < 2048);
          Shape s;
          walk(record.subspan(4), depth + 1, true, &s);
          require(s.box && s.style);
          shapes.push_back(s);
        } else if (kind == "gobj" || kind == "layr" || kind == "lgob" ||
                   kind == "grp ")
          walk(record.subspan(4), depth + 1, layer || kind == "layr", object);
        else
          require(kind == "trfl");
        continue;
      }
      if (!object || (tag != "loda" && tag != "bbox" && tag != "obbx"))
        continue;
      require(n == 16 && le(record, 0) == index && le(record, 12) == 0);
      auto data = part(page, le(record, 8), le(record, 4));
      require(data.size() <= work);
      work -= data.size();
      if (tag == "loda")
        style(*object, data);
      else if (tag == "bbox") {
        require(!object->box && data.size() == 16);
        auto read = [&](unsigned i) {
          return std::bit_cast<std::int32_t>(le(data, i * 4));
        };
        object->x0 = read(0);
        object->y1 = read(1);
        object->x1 = read(2);
        object->y0 = read(3);
        require(object->x0 < object->x1 && object->y0 < object->y1);
        object->box = true;
      } else {
        require(data.size() == 32);
        for (unsigned i = 0; i < 4; ++i)
          require(le(data, 4 * i) == le(data, 16 + 4 * i));
      }
    }
  }
  explicit CorelPage(Archive &a, unsigned number) {
    auto meta = a.get("META-INF/metadata.xml", 1 << 20);
    unitsX = value(text(meta), "PageWidth");
    unitsY = value(text(meta), "PageHeight");
    auto dimension = [&](unsigned units, Str key) {
      unsigned dpi = value(text(meta), key);
      require(dpi <= 2400);
      return unsigned((Size(units) * dpi + 127000) / 254000);
    };
    w = dimension(unitsX, "ResolutionX");
    h = dimension(unitsY, "ResolutionY");
    geometry(w, h);
    require(Size(w) * h <= (32u << 20));
    auto name = "page" + std::to_string(number) + ".dat";
    auto names = a.get("content/dataFileList.dat", 1 << 16);
    Str lines = text(names);
    for (;;) {
      auto end = lines.find('\n');
      auto line = lines.substr(0, end);
      if (line.ends_with('\r'))
        line.remove_suffix(1);
      if (line == name)
        break;
      require(end != Str::npos && ++index < 4096);
      lines.remove_prefix(end + 1);
    }
    auto root = a.get("content/root.dat", 8 << 20);
    require(match(root, "RIFF") && le(root, 4) == root.size() - 8 &&
            match(part(root, 8, 4), "CDR"));
    Reader r{B(root).subspan(12)};
    unsigned count = 0;
    while (!r.data.empty()) {
      auto tag = text(r.take(4));
      auto size = r.u32(true);
      auto data = r.take(size);
      if (size & 1)
        r.take(1);
      // The first page is the master. A non-trivial master will
      // fail the comparison against the saved page representation.
      if (tag == "LIST" && match(data, "page") && count++ == number) {
        page = a.get("content/data/" + name, 32 << 20);
        walk(data.subspan(4), 0, false);
        require(!shapes.empty());
        return;
      }
    }
    fail("Missing CDR page");
  }
  Image render(unsigned width, unsigned height) const {
    geometry(width, height);
    Image im{width, height, Bytes(4 * Size(width) * height, 255)};
    Size budget = 128u << 20;
    for (auto it = shapes.rbegin(); it != shapes.rend(); ++it) {
      auto &s = *it;
      double l = (.5 + double(s.x0) / unitsX) * width,
             r = (.5 + double(s.x1) / unitsX) * width;
      double t = (.5 - double(s.y1) / unitsY) * height,
             b = (.5 - double(s.y0) / unitsY) * height;
      auto clip = [](double a, unsigned n) {
        return unsigned(std::clamp(a, 0., double(n)));
      };
      unsigned x0 = clip(l, width), x1 = clip(std::ceil(r), width),
               y0 = clip(t, height), y1 = clip(std::ceil(b), height);
      if(x1<=x0||y1<=y0)continue;
      Size area = Size(x1 - x0) * (y1 - y0);
      require(area <= budget);
      budget -= area;
      if(!s.ellipse&&l<=x0&&t<=y0&&r>=x1&&b>=y1){
        // Integral solid interiors need neither coverage nor blending.
        for(unsigned y=y0;y<y1;++y){
          auto dst=im.pixels.data()+4*(Size(y)*width+x0);
          for(unsigned x=x0;x<x1;++x,dst+=4)std::copy_n(s.bgra.data(),4,dst);
        }
        continue;
      }
      for (unsigned y = y0; y < y1; ++y)
        for (unsigned x = x0; x < x1; ++x) {
          double coverage = std::min(x + 1., r) - std::max(double(x), l);
          coverage *= std::min(y + 1., b) - std::max(double(y), t);
          if (s.ellipse) {
            auto test = [&](double u, double v) {
              double a = (2 * u - l - r) / (r - l),
                     c = (2 * v - t - b) / (b - t);
              return a * a + c * c <= 1;
            };
            if (!test(x + .5, y + .5) || coverage < 1 || !test(x, y) ||
                !test(x + 1, y + 1) || !test(x + 1, y) || !test(x, y + 1)) {
              unsigned samples = 0;
              for (unsigned i = 0; i < 4; ++i)
                for (unsigned j = 0; j < 4; ++j)
                  samples += test(x + (i + .5) / 4, y + (j + .5) / 4);
              coverage = samples / 16.;
            }
          }
          auto d = im.pixels.data() + 4 * (Size(y) * width + x);
          for (int k = 0; k < 3; ++k)
            d[k] = Byte(std::lround(d[k] + coverage * (s.bgra[k] - d[k])));
        }
    }
    return im;
  }
  Image checked(const Image &stored) const {
    require(Size(stored.width) * stored.height <= (2u << 20) &&
            std::abs(double(stored.width) * h - double(stored.height) * w) <=
                2 * std::max(w, h));
    auto sample = render(stored.width, stored.height);
    // Never promote a stack with missing artwork over its saved page.
    require(sample.pixels == stored.pixels);
    return render(w, h);
  }
};
