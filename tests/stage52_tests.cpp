#include "artwork_test_zip.hpp"
#include "image_decode.hpp"
#include "layers.hpp"
#include "png.hpp"
#include "thumbnail_decode.hpp"
#include <iostream>
#include <stdexcept>

using namespace cpv;
namespace {
void expect(bool b, const char *name) {
  if (!b)
    throw std::runtime_error(name);
}
template <class F> void reject(F call, const char *name) {
  try {
    call();
  } catch (const std::runtime_error &) {
    return;
  }
  throw std::runtime_error(name);
}
void xwd() {
  for (bool little : {false, true}) {
    Bytes file;
    for (unsigned n :
         {100, 7,        2,      24,   2, 1,   0, 0, 32, 0, 32, 32, 8,
          4,   0xff0000, 0xff00, 0xff, 8, 256, 0, 2, 1,  0, 0,  0}) {
      if (little)
        word(file, n);
      else
        be(file, n);
    }
    add(file, {4, 31, 204, 1, 0, 23, 8, 127});
    auto im = decode_image(file);
    expect(im.width == 2 && im.height == 1 &&
               im.pixels == Bytes{4, 31, 204, 255, 0, 23, 8, 255},
           "XWD true colour");
    for (auto edge : {96, 128, 256, 512, 1024}) {
      auto thumb = decode_thumbnail(file, edge);
      expect(thumb.bitmap.pixels == im.pixels, "XWD thumbnail");
    }
    file.pop_back();
    reject([&] { decode_image(file); }, "truncated XWD");
  }
  Bytes file;
  for (unsigned n : {100, 7, 0, 1, 2, 1, 0, 0, 8, 1, 8, 1, 1,
                     0,   0, 0, 0, 1, 2, 0, 2, 1, 0, 0, 0})
    be(file, n);
  file.push_back(128);
  expect(decode_image(file).pixels == Bytes{255, 255, 255, 255, 0, 0, 0, 255},
         "MSB bitmap");
}
void xcf() {
  // One RGB pixel in an uncompressed v0 XCF, wrapped twice independently.
  const Bytes gzip{31,  139, 8,  0,   0,  0,   0,   0,   2,   3,   75,  207,
                   204, 45,  80, 168, 72, 78,  83,  72,  203, 204, 73,  101,
                   0,   2,   70, 40,  70, 6,   122, 72,  108, 108, 242, 32,
                   224, 135, 38, 207, 12, 196, 73,  104, 98,  69,  32,  78,
                   191, 151, 44, 0,   13, 18,  246, 104, 117, 0,   0,   0};
  const Bytes bzip{
      66,  90,  104, 57,  49,  65,  89,  38,  83,  89,  213, 108, 32,  181, 0,
      0,   38,  117, 192, 104, 136, 128, 2,   64,  1,   0,   17,  27,  166, 80,
      64,  0,   0,   160, 0,   64,  149, 50,  135, 168, 30,  80,  60,  136, 80,
      1,   136, 211, 77,  26,  69,  43,  195, 177, 154, 8,   150, 75,  26,  170,
      128, 27,  100, 40,  17,  221, 62,  58,  108, 94,  102, 120, 171, 152, 221,
      147, 241, 119, 36,  83,  133, 9,   13,  86,  194, 11,  80};
  for (auto b : {gzip, bzip}) {
    auto scene = parse_scene(b);
    expect(scene.info.format == "XCF" &&
               scene.draw(0, 0).pixels == Bytes{29, 74, 143, 255},
           "wrapped XCF");
    expect(decode_thumbnail(b, 128).bitmap.pixels == Bytes{29, 74, 143, 255},
           "XCF poster");
    b[b.size() / 2] ^= 8;
    reject([&] { decode_image(b); }, "damaged compressed stream");
  }
}
void artwork() {
  auto sketch = zip({{"document.json", bytes("{}")},
                     {"meta.json", bytes("{}")},
                     {"previews/preview.png", png()}});
  auto s = parse_scene(sketch);
  expect(s.info.format == "Sketch" && s.preview &&
             s.draw(0, 0).pixels == decode_image(png()).pixels,
         "Sketch preview");
  // Keyed archive for a generated 1 x 1 document with no composite.
  auto p = zip(
      {{"Document.archive",
        Bytes{98,  112, 108, 105, 115, 116, 48,  48,  210, 1,   2,   3,   23,
              88,  36,  111, 98,  106, 101, 99,  116, 115, 84,  36,  116, 111,
              112, 166, 4,   5,   12,  13,  17,  22,  85,  36,  110, 117, 108,
              108, 211, 6,   7,   8,   9,   10,  11,  95,  16,  16,  98,  97,
              99,  107, 103, 114, 111, 117, 110, 100, 72,  105, 100, 100, 101,
              110, 86,  108, 97,  121, 101, 114, 115, 84,  115, 105, 122, 101,
              9,   128, 3,   128, 2,   86,  123, 49,  44,  32,  49,  125, 209,
              14,  15,  90,  78,  83,  46,  111, 98,  106, 101, 99,  116, 115,
              161, 16,  128, 4,   210, 18,  19,  20,  21,  84,  85,  85,  73,
              68,  87,  111, 112, 97,  99,  105, 116, 121, 128, 5,   35,  63,
              240, 0,   0,   0,   0,   0,   0,   95,  16,  36,  97,  97,  97,
              97,  97,  97,  97,  97,  45,  97,  97,  97,  97,  45,  97,  97,
              97,  97,  45,  97,  97,  97,  97,  45,  97,  97,  97,  97,  97,
              97,  97,  97,  97,  97,  97,  97,  209, 24,  25,  84,  114, 111,
              111, 116, 128, 1,   8,   13,  22,  27,  34,  40,  47,  66,  73,
              78,  79,  81,  83,  90,  93,  104, 106, 108, 113, 118, 126, 128,
              137, 176, 179, 184, 0,   0,   0,   0,   0,   0,   1,   1,   0,
              0,   0,   0,   0,   0,   0,   26,  0,   0,   0,   0,   0,   0,
              0,   0,   0,   0,   0,   0,   0,   0,   0,   186}},
       {"aaaaaaaa-aaaa-aaaa-aaaa-aaaaaaaaaaaa/0~0.lz4",
        {0x40, 15, 8, 7, 255}}});
  ScenePlayback art(p);
  expect(art.image().pixels == Bytes{7, 8, 15, 255} && !art.saved_composite() &&
             !art.preview(),
         "Procreate layer");
}
void pixelmator() {
  // Both members have a directory, but the smaller one lacks a full strip.
  Bytes tiff = bytes("II");
  word(tiff, 42, 2);
  word(tiff, 8);
  word(tiff, 9, 2);
  auto field = [&](unsigned tag, unsigned value) {
    word(tiff, tag, 2);
    word(tiff, 4, 2);
    word(tiff, 1);
    word(tiff, value);
  };
  field(256, 2);
  field(257, 2);
  field(258, 8);
  field(259, 1);
  field(262, 1);
  field(273, 122);
  field(277, 1);
  field(278, 2);
  field(279, 4);
  word(tiff, 0);
  add(tiff, {12, 80, 60, 100});
  auto broken = tiff;
  broken.pop_back();
  auto doc = zip({{"metadata.info", Bytes(16)},
                  {"QuickLook/Icon.tiff", broken},
                  {"QuickLook/Thumbnail.tiff", tiff}});
  auto thumb = decode_thumbnail(doc, 96);
  expect(thumb.info.format == "PXD" &&
             thumb.bitmap.pixels == decode_image(tiff).pixels,
         "Pixelmator alternate TIFF");
}
void cdr() {
  auto chunk = [](const char *tag, Bytes data) {
    auto b = bytes(tag);
    word(b, unsigned(data.size()));
    add(b, data);
    if (data.size() & 1)
      b.push_back(0);
    return b;
  };
  auto list = [&](const char *type, Bytes data) {
    auto b = bytes(type);
    add(b, data);
    return chunk("LIST", b);
  };
  Bytes page;
  for (int x : {-12700, 12700, 12700, -12700})
    word(page, unsigned(x));
  auto json = bytes(
      R"({"fill":{"type":"1","primaryColor":"RGB255,USER,56,34,12,100,standard"},"outline":{"width":"0"},"transparency":{}})");
  Bytes ld;
  for (unsigned v : {0u, 1u, 20u, 28u, 1u, 32u, 40u + unsigned(json.size()),
                     201u, 1u, unsigned(json.size())})
    word(ld, v);
  add(ld, json);
  le(ld, 0, unsigned(ld.size()));
  add(page, ld);
  Bytes bbox(16), ref(16);
  le(bbox, 4, 16);
  le(ref, 4, unsigned(ld.size()));
  le(ref, 8, 16);
  auto obj = chunk("bbox", bbox);
  add(obj, list("lgob", chunk("loda", ref)));
  auto root = bytes("CDRN");
  add(root, list("page", {}));
  add(root, list("page", list("gobj", list("layr", list("obj ", obj)))));
  auto meta = bytes(
      "<cdrinfo:PageWidth>25400</cdrinfo:PageWidth><cdrinfo:PageHeight>25400</"
      "cdrinfo:PageHeight>"
      "<cdrinfo:ResolutionX>120</cdrinfo:ResolutionX><cdrinfo:ResolutionY>120</"
      "cdrinfo:ResolutionY>");
  auto doc = [&](const Bytes &preview) {
    return zip(
        {{"mimetype", bytes("application/x-vnd.corel.draw.document+zip")},
         {"metadata/thumbnails/page1.bmp", preview},
         {"content/root.dat", chunk("RIFF", root)},
         {"META-INF/metadata.xml", meta},
         {"content/dataFileList.dat", bytes("page1.dat")},
         {"content/data/page1.dat", page}});
  };
  auto bare = zip({{"mimetype", bytes("application/x-vnd.corel.draw.document+zip")},
                   {"content/root.dat", chunk("RIFF", root)},
                   {"META-INF/metadata.xml", meta},
                   {"content/dataFileList.dat", bytes("page1.dat")},
                   {"content/data/page1.dat", page}});
  ScenePlayback noPreview(bare);
  expect(!noPreview.preview() && noPreview.image().width == 12 &&
         noPreview.image().pixels.front() == 12 &&
         decode_thumbnail(bare, 96).bitmap.pixels == noPreview.image().pixels,
         "Corel page without preview");
  auto preview = bmp(4, 4);
  ScenePlayback c(doc(preview));
  expect(c.image().width == 12 && !c.preview() &&
             c.image().pixels.front() == 12,
         "Corel page layer");
  preview[54] ^= 127;
  ScenePlayback p(doc(preview));
  expect(p.image().width == 4 && p.preview(), "Corel mismatch fallback");
}
} // namespace
int main() try {
  xwd();
  xcf();
  artwork();
  pixelmator();
  cdr();
  std::cout
      << "Layer rendering, compressed projects, previews and X11 pixels PASS\n";
  return 0;
} catch (const std::exception &e) {
  std::cerr << e.what() << '\n';
  return 1;
}
