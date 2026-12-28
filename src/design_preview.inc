// Extract only a document's named representation. PXM absolute offsets
// include the metadata preamble. Its uncompressed TIFF entries usually
// have zero CRC fields, unlike ordinary ZIP members.
Scene design_preview(Archive &a, Str format, unsigned edge, unsigned first = 0) {
  if (format == "Sketch") {
    auto bytes = a.get("previews/preview.png", 32u << 20);
    require(has_png_signature(bytes));
    unsigned w = dword(bytes, 16), h = dword(bytes, 20);
    geometry(w, h);
    Scene s{{format, w, h}};
    s.preview = true;
    s.draw = [data = std::move(bytes)](unsigned, unsigned requested) {
      return png(data, requested);
    };
    return s;
  }
  const bool pro = format == "PXD";
  if (pro && !first) {
    for (auto ext : {".heic", ".webp"}) {
      for (unsigned trial = 0; trial < 3; ++trial) {
        constexpr const char *names[]{"Preview", "Thumbnail", "Icon"};
        const unsigned slot = edge && edge <= 96 ? (trial == 0   ? 2u
                                                    : trial == 2 ? 0u
                                                                 : 1u)
                              : edge && edge <= 256 && trial < 2 ? 1 - trial
                                                                 : trial;
        auto name = std::string("QuickLook/") + names[slot] + ext;
        if (!a.entries.contains(name))
          continue;
        try {
          auto bytes = a.get(name, 16 << 20);
          Image result;
          if (has_webp_signature(bytes)) {
            auto info = parse_webp(bytes);
            require(!info.animated && info.frames.size() == 1 &&
                    Size(info.width) * info.height <= (32u << 20));
            result = decode_webp_frame(bytes, info.frames.front());
          } else
            result = decode_heif_image_primary(bytes);
          geometry(result.width, result.height);
          Scene s{{format, result.width, result.height}};
          s.preview = true;
          s.draw = [im = std::move(result)](unsigned, unsigned) { return im; };
          return s;
        } catch (const std::runtime_error &) {
        }
      }
    }
  }
  Size prefix = 0;
  if (!pro) {
    require(format == "PXM");
    auto head = a.read(0, 20);
    require(match(head, "PXMDMETA") && match(B(head).subspan(12), "bplist00"));
    auto meta = le(head, 8);
    require(meta >= 40 && meta <= (8u << 20) && meta + 12 < a.start &&
            a.entries.contains("document/info"));
    prefix = meta + 12;
  }
  for (unsigned trial = first; trial != 2; ++trial) {
    bool small = (trial == 0) == (edge && edge <= (pro ? 96u : 256u));
    auto name =
        pro ? (small ? "QuickLook/Icon.tiff" : "QuickLook/Thumbnail.tiff")
            : (small ? "QuickLook/Thumbnail.tiff" : "QuickLook/Preview.tiff");
    auto it = a.entries.find(name);
    if (it == a.entries.end())
      continue;
    try {
      const auto &e = it->second;
      require(e.offset >= prefix && e.size > 8 && e.size <= (32u << 20));
      Bytes data;
      if (pro || e.crc || e.method)
        data = a.get(name, 32u << 20);
      else {
        require(!(e.flags & 1) && e.size == e.packed);
        data = a.read(a.payload(name, e), e.size);
      }
      auto pages = tiff_pages(TiffInput(B(data)), true);
      require(!pages.empty());
      auto info = pages.front().full;
      if (info.orientation >= 5)
        std::swap(info.width, info.height);
      geometry(info.width, info.height);
      Scene s{{format, info.width, info.height}};
      s.preview = true;
      // A valid directory can describe a bad strip. Re-enter only once,
      // using the other TIFF member, and keep both stream and memory
      // thumbnails on the same path. No file is opened by name.
      s.draw = [bytes = std::move(data), input = a.input, format, trial,
                edge](unsigned, unsigned) {
        try {
          return decode_tiff(bytes);
        } catch (const std::runtime_error &) {
          if (trial)
            throw;
          Archive other(input);
          return design_preview(other, format, edge, 1).draw(0, edge);
        }
      };
      return s;
    } catch (const std::runtime_error &) {
    }
  }
  fail("No readable Pixelmator representation");
}
