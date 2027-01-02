// Modern CDR stores the RIFF hierarchy separately from the page data.
// Resolve only local records from this page. Embedded applications, fonts,
// links, scripts and other pages are never opened by the layer reader.
struct CorelPage {
  struct Shape {
    int x0{}, y1{}, x1{}, y0{};
    bool ellipse{}, box{}, style{};
    std::array<Byte, 4> bgra{},ink{};
    B curve;
    std::array<double,6> matrix{1,0,0,0,1,0};
    unsigned weight{};
    bool expanded{}, transformed{};
  };
  unsigned w{}, h{}, unitsX{}, unitsY{}, index{};
  Bytes page;
  std::vector<Shape> shapes;
  Size work = 16 << 20;
  unsigned records = 65536;
  bool vectorPage{},links{};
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
            (type == 1 || type == 2 || type == 3));
    shape.ellipse = type == 2;
    B description;
    for (unsigned i = 0; i < n; ++i) {
      auto tag=le(data, Size(tags) + 4 * (n - 1 - i));
      if (tag != 201 && !(type==3 && tag==30))
        continue;
      Size start = le(data, Size(offset) + 4 * i),
           end = le(data, Size(offset) + 4 * i + 4);
      auto block = part(data, start, end - start);
      if(tag==30){
        require(shape.curve.empty() && le(block,0)>=2 && le(block,0)<=16384 &&
                block.size()==4+9*le(block,0));
        shape.curve=block;
        continue;
      }
      require(le(block, 0) == 1 && description.empty());
      description = part(block, 8, le(block, 4));
    }
    require(type!=3||!shape.curve.empty());
    using K=json::Json::Kind;
    auto obj=json::Parser(text(description),65536).parse();
    auto& fill=json::member(obj,"fill",K::object);
    auto& line=json::member(obj,"outline",K::object);
    require(json::member(obj,"transparency",K::object).object.empty());
    if(!fill.object.empty()){
      require(json::member(fill,"type",K::string).text=="1");
      shape.bgra=colour(json::member(fill,"primaryColor",K::string).text);
    }
    shape.weight=integer(json::member(line,"width",K::string).text,1000000);
    if(shape.weight){
      require(!line.object.contains("dashArray")&&!line.object.contains("behindFill"));
      shape.ink=colour(json::member(line,"color",K::string).text);
    }
    require(shape.weight||shape.bgra[3]);
    shape.style = true;
  }
  static std::array<Byte,4> colour(Str fill){
    std::array<Byte,4> bgra{};
    auto component=[&](unsigned limit){
      auto comma=fill.find(',');
      require(comma!=Str::npos);
      auto value=integer(fill.substr(0,comma),limit);
      fill.remove_prefix(comma+1);
      return value;
    };
    if(fill.starts_with("CMYK255,USER,")){
      fill.remove_prefix(13);
      for(unsigned c=0;c<3;++c)bgra[2-c]=Byte(255-component(255));
      unsigned k=255-component(255);
      for(unsigned c=0;c<3;++c)bgra[c]=Byte(mul(bgra[c],k));
    }else if(fill.starts_with("CMYK,USER,")){
      fill.remove_prefix(10);
      for(unsigned c=0;c<3;++c)bgra[2-c]=Byte(100-component(100));
      unsigned keyInk=100-component(100);
      for(unsigned c=0;c<3;++c)bgra[c]=Byte((bgra[c]*keyInk*255+5000)/10000);
    }else if(fill.starts_with("GRAY,USER,")){
      fill.remove_prefix(10);
      bgra[0]=bgra[1]=bgra[2]=Byte(component(255));
    }else{
      require(fill.starts_with("RGB255,USER,"));
      fill.remove_prefix(12);
      for(unsigned c=0;c<3;++c)bgra[2-c]=Byte(component(255));
    }
    // A tint changes the ink strength over white, including over
    // other objects. It does not make the object translucent.
    auto tint=component(100);
    for(unsigned c=0;c<3;++c)bgra[c]=Byte(255-((255-bgra[c])*tint+50)/100);
    bgra[3]=255;
    return bgra;
  }
  // Transform only local numeric vertices. Path flags distinguish starts,
  // lines, cubic endpoints and pairs of handles. A dangling handle, a
  // foreign transform or unsupported path type rejects this reconstruction.
  Image vectors(unsigned width,unsigned height)const{
    using std::to_string;
    std::string xml="<svg width='"+to_string(width)+"' height='"+to_string(height)+
        "'><rect width='100%' height='100%' fill='#ffffff'/>";
    auto x=[&](double v){return (.5+v/unitsX)*width;};
    auto y=[&](double v){return (.5-v/unitsY)*height;};
    auto value=[](double v){
      require(std::isfinite(v)&&std::abs(v)<1.e7);
      return std::to_string(v);
    };
    auto paint=[](auto c){
      if(!c[3])return std::string("none");
      constexpr char hex[]="0123456789abcdef";
      std::string colour="#";
      for(int i=2;i>=0;--i){colour+=hex[c[i]>>4];colour+=hex[c[i]&15];}
      return colour;
    };
    for(auto it=shapes.rbegin();it!=shapes.rend();++it){
      auto& s=*it;
      if(s.curve.empty()){
        auto l=x(s.x0),t=y(s.y1),dx=x(s.x1)-l,dy=y(s.y0)-t;
        if(s.ellipse)xml+="<ellipse cx='"+value(l+dx/2)+"' cy='"+value(t+dy/2)+
            "' rx='"+value(dx/2)+"' ry='"+value(dy/2)+"'";
        else xml+="<rect x='"+value(l)+"' y='"+value(t)+"' width='"+value(dx)+"' height='"+value(dy)+"'";
      }else{
        unsigned n=le(s.curve,0),handles=0;
        bool open=false;
        xml+="<path d='";
        for(unsigned i=0;i<n;++i){
          auto flags=s.curve[4+n*8+i];
          switch(flags>>6){
          case 0: require(!handles);xml+='M';open=true;break;
          case 1: require(open&&!handles);xml+='L';break;
          case 2: require(open&&handles==2);handles=0;break;
          case 3: require(open&&handles<2);if(!handles++)xml+='C';break;
          }
          double u=std::bit_cast<std::int32_t>(le(s.curve,4+8*i)),
                 v=std::bit_cast<std::int32_t>(le(s.curve,8+8*i));
          auto& m=s.matrix;
          xml+=value(x(u*m[0]+v*m[1]+m[2]))+" "+value(y(u*m[3]+v*m[4]+m[5]))+" ";
          if((flags&8)&&(flags>>6)!=0){require(!handles);xml+='Z';open=false;}
          require(xml.size()<=(4u<<20));
        }
        require(!handles);
        xml+="'";
      }
      xml+=" fill='"+paint(s.bgra)+"'";
      if(s.weight)xml+=" stroke='"+paint(s.ink)+"' stroke-width='"+value(double(s.weight)*width/unitsX)+"'";
      xml+="/>";
    }
    xml+="</svg>";
    Image result;
    read_svg({reinterpret_cast<const Byte*>(xml.data()),xml.size()},&result,0);
    require(result.width==width&&result.height==height);
    return result;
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
          require(!s.expanded||s.weight);
          vectorPage|=!s.curve.empty()||s.weight;
          shapes.push_back(s);
        } else if (kind == "gobj" || kind == "layr" || kind == "lgob" ||
                   kind == "grp ")
          walk(record.subspan(4), depth + 1, layer || kind == "layr", object);
        else if(kind=="trfl"&&object)
          walk(record.subspan(4),depth+1,layer,object);
        else if(kind=="lnkg"&&layer&&!object)
          links=true; // linked effects cannot be painted independently
        else require(kind=="trfl");
        continue;
      }
      if (!object || (tag != "loda" && tag != "bbox" && tag != "obbx" && tag != "trfd"))
        continue;
      require(n == 16 && le(record, 0) == index && le(record, 12) == 0);
      auto data = part(page, le(record, 8), le(record, 4));
      require(data.size() <= work);
      work -= data.size();
      if (tag == "loda")
        style(*object, data);
      else if(tag=="trfd"){
        if(object->curve.empty())continue;
        require(data.size()==96&&le(data,0)==96&&le(data,4)==1&&le(data,32)==8&&!object->transformed);
        object->transformed=true;
        for(unsigned i=0;i<6;++i){
          auto bits=std::uint64_t(le(data,40+8*i))|(std::uint64_t(le(data,44+8*i))<<32);
          auto v=std::bit_cast<double>(bits);
          require(std::isfinite(v)&&std::abs(v)<=1.e9);
          object->matrix[i]=v;
        }
      }else if (tag == "bbox") {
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
          object->expanded|=le(data, 4 * i) != le(data, 16 + 4 * i);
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
    if(vectorPage)return vectors(width,height);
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
    require(!links);
    require(Size(stored.width) * stored.height <= (2u << 20) &&
            std::abs(double(stored.width) * h - double(stored.height) * w) <=
                2 * std::max(w, h));
    auto sample = render(stored.width, stored.height);
    // Never promote a stack with missing artwork over its saved page.
    require(sample.pixels == stored.pixels);
    return render(w, h);
  }
};
