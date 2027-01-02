// CLIP references ordinary tables by column name. Only copy fixed fields,
// never execute a query or read an external resource. Short rows may omit
// columns appended by newer versions of the application.
struct ClipStack {
  struct Field {
    Size type{};
    B bytes;
    int number() const {
      if (!type)
        return 0;
      if (type == 8 || type == 9)
        return int(type - 8);
      require(type <= 7 && !bytes.empty());
      std::uint64_t n =
          type != 7 && bytes.front() >= 128 ? ~std::uint64_t{} : 0;
      for (auto v : bytes)
        n = n * 256 + v;
      double x = type == 7 ? std::bit_cast<double>(n)
                           : double(std::bit_cast<std::int64_t>(n));
      require(x >= -1000000 && x <= 2147483647 && int(x) == x);
      return int(x);
    }
  };
  struct Row {
    std::vector<Field> cells;
    const std::vector<Str> &names;
    Size rowid{};
    Field operator()(Str key) const {
      auto i = Size(std::find(names.begin(), names.end(), key) - names.begin());
      return i < names.size() && i < cells.size() ? cells[i] : Field{};
    }
  };
  struct Layer {
    int kind, next, child, visible, mipmap, opacity, mode, x, y, clip, mask;
  };
  struct Plane {
    int layer;
    unsigned w, h, nx, ny, fill;
    std::string block;
    bool blank{};
  };
  unsigned w{}, h{};
  int root{};
  std::map<int, Layer> layers;
  std::map<int, int> maps, info;
  std::map<int, Plane> planes;
  std::map<std::string, Size> chunks;
  template<class Visitor> static void tables(B data, Visitor use) {
    Catalog db(data);
    std::map<std::string, std::pair<unsigned, std::string>> schema;
    db.visit = [&](Reader types, Reader values) {
      Field col[5];
      for (auto &f : col) {
        f.type = Catalog::var(types);
        f.bytes = values.take(Catalog::length(f.type));
      }
      if (text(col[0].bytes) != "table")
        return;
      require(schema.size() < 2048 && col[1].bytes.size() < 256 &&
              col[4].bytes.size() < 65536);
      schema.emplace(text(col[1].bytes),
                     std::make_pair(unsigned(col[3].number()),
                                    std::string(text(col[4].bytes))));
    };
    db.walk(1, false);
    auto table = [&](const char *key, auto consume) {
      auto pos = schema.find(key);
      require(pos != schema.end());
      auto &[page, sql] = pos->second;
      Str def = sql;
      auto begin = def.find('(');
      require(begin != Str::npos);
      def.remove_prefix(begin + 1);
      std::vector<Str> names;
      for (;;) {
        auto first = def.find_first_not_of(" \r\t\n\"[");
        require(first != Str::npos && names.size() < 512);
        def.remove_prefix(first);
        names.push_back(def.substr(0, def.find_first_of(" \r\t\n\"],)")));
        auto end = def.find(',');
        if (end == Str::npos)
          break;
        def.remove_prefix(end + 1);
      }
      unsigned count = 0;
      db.visit = [&](Reader types, Reader values) {
        require(++count <= 65536);
        Row row{{}, names, db.rowid};
        while (!types.data.empty()) {
          auto t = Catalog::var(types);
          require(row.cells.size() < 512);
          row.cells.push_back({t, values.take(Catalog::length(t))});
        }
        consume(row);
      };
      db.walk(page, false);
      db.visit = {};
    };
    use(table);
  }
  void load(B data) {
    tables(data,[&](auto &table){
    table("Canvas", [&](const Row &r) {
      require(!root);
      w = unsigned(r("CanvasWidth").number());
      h = unsigned(r("CanvasHeight").number());
      geometry(w, h);
      root = r("CanvasRootFolder").number();
      require(root > 0);
    });
    table("Layer", [&](const Row &r) {
      require(layers.size() < 8192);
      auto n = [&](Str k) { return r(k).number(); };
      auto offset = [&](Str a, Str b) {
        return coord(unsigned(n(a))) + coord(unsigned(n(b)));
      };
      Layer item{n("LayerType"),
                 n("LayerNextIndex"),
                 n("LayerFirstChildIndex"),
                 n("LayerVisibility"),
                 n("LayerRenderMipmap"),
                 n("LayerOpacity"),
                 n("LayerComposite"),
                 offset("LayerOffsetX", "LayerRenderOffscrOffsetX"),
                 offset("LayerOffsetY", "LayerRenderOffscrOffsetY"),
                 n("LayerClip"),
                 n("LayerLayerMaskMipmap")};
      require(layers.emplace(n("MainId"), item).second);
    });
    require(layers.contains(root));
    table("Mipmap", [&](const Row &r) {
      maps.emplace(r("MainId").number(), r("BaseMipmapInfo").number());
    });
    table("MipmapInfo", [&](const Row &r) {
      info.emplace(r("MainId").number(), r("Offscreen").number());
    });
    table("Offscreen", [&](const Row &r) {
      auto a = r("Attribute").bytes, block = r("BlockData").bytes;
      if (a.size() < 152 || block.size() != 40 || !match(block, "extrnlid") ||
          dword(a, 54) != 33 || dword(a, 58) != 1 || dword(a, 62) != 4 ||
          dword(a, 66) != 5)
        return;
      Plane p{r("LayerId").number(),
              dword(a, 38),
              dword(a, 42),
              dword(a, 46),
              dword(a, 50),
              dword(a, 148),
              std::string(text(block))};
      // Empty layers can omit their external stream. Confirm every
      // slot is the length of an empty begin/end block before accepting.
      Size tiles=Size(p.nx)*p.ny;
      if(tiles&&tiles<=(a.size()-152)/4){
        auto base=a.size()-4*tiles;
        p.blank=true;
        for(Size j=0;j<tiles;++j)if(dword(a,base+j*4)!=104){p.blank=false;break;}
      }
      planes.emplace(r("MainId").number(), std::move(p));
    });
    table("ExternalChunk", [&](const Row &r) {
      auto key = r("ExternalID").bytes;
      if (key.size() == 40)
        chunks.emplace(text(key), Size(r("Offset").number()));
    });
    });
  }
  template <class Map>
  static const auto &lookup(const Map &map, const typename Map::key_type &id) {
    auto it = map.find(id);
    require(it != map.end());
    return it->second;
  }
  static Blend blendMode(const Layer& layer,bool isRoot){
    // Composite codes at the start of the CLIP table are shared by paper
    // and paint planes. Do not guess later correction/effect modes.
    constexpr Blend modes[]{Blend::normal,Blend::darken,Blend::multiply,Blend::burn,
                            Blend::linearBurn,Blend::subtract,Blend::lighten,Blend::screen,
                            Blend::dodge,Blend::glow,Blend::add,Blend::add,Blend::overlay,
                            Blend::soft,Blend::hard};
    require(layer.mode>=0 && unsigned(layer.mode)<std::size(modes) &&
            layer.mode!=9 && layer.mode!=11 && (!isRoot || !layer.mode));
    return modes[layer.mode];
  }
  void paint(Canvas &canvas, B file, int id, Budget &work, ClipRun* run=nullptr) const {
    const auto &layer = lookup(layers, id);
    const auto &p = lookup(planes, lookup(info, lookup(maps, layer.mipmap)));
    require(p.layer == id && p.w && p.h && p.w <= 100000 && p.h <= 100000 &&
            p.nx == (p.w + 255) / 256 && p.ny == (p.h + 255) / 256);
    require(layer.opacity >= 0 && layer.opacity <= 256 && !layer.mask &&
            (!layer.clip||(run&&layer.clip==1)));
    auto mode=blendMode(layer,id==root);
    auto alpha = unsigned(layer.opacity * 255 + 128) / 256;
    if(run)run->begin(layer.clip!=0,layer.next&&lookup(layers,layer.next).clip,alpha,mode);
    work.use(p.w, p.h);
    if (id == root)
      require(p.w == w && p.h == h && !layer.x && !layer.y && alpha == 255);
    if (layer.kind == 1584) {
      require(p.fill == 0xffffffff && p.w >= w && p.h >= h && p.w-w<256 && p.h-h<256 && !layer.x && !layer.y);
      constexpr Byte white[]{255, 255, 255, 255};
      canvas.visit(0, 0, w, h, [&](Byte *d, unsigned, unsigned) {
        if(run)run->paint(d,white,alpha,mode,layer.clip!=0);
        else canvas.paint(d, white, alpha, mode);
      });
      return;
    }
    require(!p.fill);
    if(id!=root&&p.blank&&!chunks.contains(p.block))return;
    Size at = lookup(chunks, p.block);
    require(at <= file.size());
    Reader r{file.subspan(at)};
    require(match(r.take(8), "CHNKExta"));
    Reader chunk{r.take(r.u64())};
    require(chunk.u64() == 40 && text(chunk.take(40)) == p.block);
    Reader tiles{chunk.take(chunk.u64())};
    auto tag = [](B v, Str name) {
      require(dword(v, 0) == name.size());
      for (Size i = 0; i < name.size(); ++i)
        require(word(v, 4 + 2 * i) == unsigned(name[i]));
    };
    for (unsigned y = 0; y < p.h; y += 256)
      for (unsigned x = 0; x < p.w; x += 256) {
        auto tile = tiles.take(dword(tiles.data, 0));
        require(tile.size() >= 104 && tile.size() <= (1u << 20));
        tag(tile.subspan(4), "BlockDataBeginChunk");
        tag(tile.last(38), "BlockDataEndChunk");
        if (!dword(tile, 62)) {
          require(tile.size() == 104);
          continue;
        }
        require(dword(tile, 62) == 1 && tile.size() > 112 &&
                dword(tile, 66) == tile.size() - 108 &&
                le(tile, 70) == tile.size() - 112);
        work.use(256, 256);
        auto raw = deflate::inflate_zlib(tile.subspan(74, tile.size() - 112),
                                         5 * 65536);
        require(raw.size() == 5 * 65536);
        canvas.visit(layer.x + int(x), layer.y + int(y),
                     std::min(p.w - x, 256u), std::min(p.h - y, 256u),
                     [&](Byte *dst, unsigned u, unsigned v) {
                       auto i = v * 256 + u;
                       if (!raw[i])
                         return;
                       auto c = raw.data() + 65536 + 4 * i;
                       Byte color[]{c[0], c[1], c[2], raw[i]};
                       if(run)run->paint(dst,color,alpha,mode,layer.clip!=0);
                       else canvas.paint(dst, color, alpha, mode);
                     });
      }
  }
  Image draw(B file, unsigned edge, Scene::Projection &how) const {
    Budget work;
    // The root surface, when present, includes effects outside the
    // supported paint subset. Never substitute an incomplete stack.
    if (chunks.size()) {
      try {
        Canvas result(w, h, edge);
        paint(result, file, root, work);
        how = Scene::Projection::merged;
        return std::move(result.image);
      } catch (const std::runtime_error &) {
      }
    }
    Canvas canvas(w, h, edge);
    Size remaining=layers.size();
    bool any = false;
    auto sequence=[&](auto &self,Canvas &dst,int id,unsigned depth)->void {
      require(depth<=12);
      ClipRun run(dst);
      bool hidden=false;
      while(id){
        require(remaining-- != 0 && id!=root);
        const auto &l=lookup(layers,id);
        if(!l.clip){
          run.finish();
          hidden=!(l.visible&1)||!l.opacity;
        }
        if(!hidden&&(l.visible&1)&&l.opacity){
          if(l.child){
            auto mode=blendMode(l,false);
            require(!l.clip&&!l.mask&&!l.x&&!l.y&&l.opacity>0&&l.opacity<=256);
            require(Size(dst.image.width)*dst.image.height*(depth+2)<=(48u<<20));
            work.use(w,h);
            Canvas group(w,h,edge);
            self(self,group,l.child,depth+1);
            auto opacity=unsigned(l.opacity*255+128)/256;
            if(l.next&&lookup(layers,l.next).clip){
              run.strength=opacity;
              run.mode=mode;
              run.base.emplace(std::move(group));
            }else{
              for(Size i=0;i<dst.image.pixels.size();i+=4)
                dst.merge(dst.image.pixels.data()+i,group,i,opacity,mode);
            }
          }else{
            // Empty folders and rasterized type-zero objects also have a
            // render mipmap. Require a real plane before accepting either.
            require(l.kind==1||l.kind==1584||l.kind==0);
            paint(dst,file,id,work,&run);
            any=true;
          }
        }
        id=l.next;
      }
      run.finish();
    };
    sequence(sequence,canvas,lookup(layers,root).child,0);
    require(any);
    how = Scene::Projection::layers;
    return std::move(canvas.image);
  }
};
