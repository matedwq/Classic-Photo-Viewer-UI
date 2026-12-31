#include "artwork_test_zip.hpp"
#include "image_decode.hpp"
#include "scene.hpp"
#include "svg.hpp"
#include "thumbnail_decode.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>

namespace {
using namespace cpv;
void expect(bool ok, const char *why) {
    if (!ok)
        throw std::runtime_error(why);
}
template <class Fn> void reject(Fn fn) {
    try {
        fn();
    } catch (const std::exception &) {
        return;
    }
    throw std::runtime_error("unexpected acceptance");
}
Bytes gzip(const Bytes &doc) {
    auto z = deflate::encode_zlib(doc);
    Bytes out{31, 139, 8, 0, 0, 0, 0, 0, 0, 255};
    out.insert(out.end(), z.begin() + 2, z.end() - 4);
    word(out, crc(doc));
    word(out, unsigned(doc.size()));
    return out;
}
void flif() {
    // Independent test encodings of generated ramps. Compare every pixel,
    // including the final odd-sized interlace refinement and 16-bit rounding.
    Bytes grey{70, 76,  73,  70,  65,  50,  18,  12,  0,   80, 0,   63,  74,  210, 123, 239, 72,  41,
               33, 29,  55,  144, 76,  222, 146, 242, 143, 75, 107, 232, 28,  42,  44,  210, 199, 77,
               65, 176, 212, 39,  245, 64,  169, 85,  161, 16, 18,  209, 255, 184, 127, 154};
    auto image = decode_image(grey);
    expect(image.width == 19 && image.height == 13, "FLIF dimensions");
    for (unsigned i = 0; i < 247; ++i) {
        unsigned v = (i % 19 * 3 + i / 19 * 5) * 15 + 2077;
        expect(image.pixels[4 * i] == (v * 255 + 32767) / 65535 && image.pixels[4 * i + 3] == 255, "FLIF16 samples");
    }
    Bytes indexed{70,  76,  73,  70,  100, 49,  18,  12,  1,   0,   128, 0,   42,  0,   75,  0,   107, 70,  129, 33,
                  129, 206, 36,  5,   78,  132, 219, 165, 88,  11,  121, 222, 158, 212, 133, 14,  109, 220, 70,  78,
                  39,  18,  66,  224, 53,  35,  169, 18,  139, 253, 185, 193, 157, 138, 251, 38,  110, 158, 142, 99,
                  172, 105, 203, 210, 147, 156, 59,  16,  127, 253, 77,  245, 8,   54,  14,  84,  67,  13,  241, 43,
                  250, 118, 153, 124, 136, 241, 252, 151, 140, 124, 206, 124, 130, 233, 12,  135, 99,  153, 90,  67,
                  154, 77,  101, 171, 190, 195, 126, 176, 153, 139, 8,   163, 248, 47,  136, 197, 53,  241, 81,  182,
                  5,   29,  139, 210, 191, 108, 173, 50,  243, 53,  173, 86,  252, 200, 40,  123, 215, 3,   67,  82,
                  160, 127, 67,  244, 115, 71,  152, 125, 209, 234, 224, 186, 55,  111, 147, 0,   85,  164, 154, 150,
                  51,  147, 234, 60,  237, 148, 246, 210, 136, 239, 219, 198, 235, 8,   45,  183, 199, 65,  190, 223,
                  175, 176, 238, 184, 33,  89,  143, 239, 176, 191, 194, 51,  232, 107, 29,  9,   161, 107, 155, 0,
                  40,  187, 228, 78,  72,  12,  96,  205, 241, 225, 99,  191, 216, 132, 113, 249, 61,  4,   30,  140,
                  179, 195, 189, 132, 105, 156, 175, 193, 109, 150, 230, 153, 179, 201, 63,  91,  1,   77,  123, 245,
                  18,  156, 19,  168, 65,  194, 226, 198, 178, 66,  68,  3,   168, 214, 3,   88,  161, 183, 152, 163};
    ScenePlayback movie(indexed);
    for (unsigned f = 0; f < 3; ++f) {
        expect(movie.delay_ms() == 40 + 30 * f, "palette delay");
        const auto &pixels = movie.image().pixels;
        for (unsigned i = 0; i < 247; ++i) {
            unsigned frame = f == 2 && i < 185 ? 0 : f;
            unsigned v = (i % 19 * 3 + i / 19 * 5 + 9 * frame) % 11;
            expect(pixels[4 * i] == v * 13 + 92 && pixels[4 * i + 1] == v * 7 + 21 && pixels[4 * i + 2] == v * 15 &&
                       pixels[4 * i + 3] == v * 19 + 34,
                   "FLIF RGBA palette");
        }
        if (f < 2)
            expect(movie.advance(), "palette step");
    }
    Bytes back{
        70,  76,  73,  70,  81,  49,  36,  7,   1,   0,   0,   0,   84,  0,   150, 0,   214, 231, 255, 255, 248, 194,
        155, 54,  216, 160, 59,  239, 72,  18,  143, 209, 242, 203, 184, 103, 187, 183, 251, 110, 69,  41,  45,  201,
        50,  58,  135, 60,  119, 13,  145, 105, 3,   145, 17,  197, 65,  237, 11,  179, 238, 181, 227, 59,  107, 203,
        167, 173, 237, 142, 114, 221, 229, 40,  71,  214, 169, 27,  98,  228, 6,   246, 78,  224, 148, 160, 16,  169,
        77,  54,  130, 254, 12,  249, 159, 217, 147, 90,  88,  44,  56,  21,  72,  21,  86,  145, 139, 186, 46,  189,
        4,   92,  155, 159, 242, 133, 251, 157, 250, 75,  226, 116, 142, 67,  75,  66,  34,  243, 55,  224, 203, 179,
        163, 127, 196, 167, 226, 150, 100, 184, 158, 254, 68,  223, 169, 69,  249, 78,  218, 52,  196, 36,  0,   41,
        229, 249, 12,  200, 198, 23,  186, 2,   249, 173, 254, 148, 126, 137, 38,  145, 102, 177, 33,  196, 236, 19,
        15,  250, 239, 177, 202, 188, 135, 164, 121, 50,  238, 83,  47,  151, 133, 223, 248, 219, 86,  248, 213, 161,
        47,  24,  223, 118, 129, 22,  158, 100, 87,  75,  172, 225, 82,  198, 254, 82,  30,  160, 191, 238, 100, 15,
        39,  89,  205, 230, 218, 60,  187, 170, 238, 72,  85,  228, 128, 123, 123, 139, 155, 48,  199, 239, 117, 127};
    auto film = parse_scene(back);
    expect(film.durationNS.size()==film.frames,"FLIF frame clock");
    for(unsigned i=0;i<film.frames;++i)
        expect(film.durationNS[i]==std::max(film.delay(i),1u)*1000000ull,"FLIF integral delay");
    for (unsigned f = 0; f < 3; ++f) {
        auto frame = film.draw(f, 0);
        for (unsigned i = 0; i < 296; ++i) {
            unsigned channel = f == 2 && i < 280 ? 0 : f;
            expect(frame.pixels[i * 4] == ((17 * i + 91 * channel) & 255), "frame lookback");
        }
    }
    for (unsigned edge : {96u, 128u, 256u, 512u, 1024u})
        expect(decode_thumbnail(back, edge).bitmap.pixels == film.draw(0, 0).pixels, "FLIF poster");
    back.resize(back.size() / 2);
    reject([&] { decode_image(back); });
}
void vectors() {
    auto drawing =
        bytes(R"SVG(<svg width="3" height="1"><style>:root{--ink:red} g.tint.fg > rect{fill:var(--ink)}</style>
      <defs><filter id="sharp"><feConvolveMatrix order="3 1" kernelMatrix="0 1 0" preserveAlpha="true"/></filter>
      <mask id="m"><rect width="2" height="1" fill="black"/></mask></defs>
      <g class="fg tint"><rect width="3" height="1" mask="url(#m) alpha" filter="url(#sharp)"/></g></svg>)SVG");
    auto a = decode_image(drawing);
    expect(a.pixels[2] == 255 && a.pixels[3] == 255 && a.pixels[7] == 255 && !a.pixels[11], "SVG CSS mask filter");
    expect(a.pixels == decode_image(gzip(drawing)).pixels, "SVGZ parity");
    auto moving = bytes(R"SVG(<svg width="5" height="1"><rect width="1" height="1">
      <animate attributeName="x" from="0" by="4" dur="00:00.16" repeatDur=".24s" fill="freeze"></animate>
      <set attributeName="fill" begin=".08s" to="red"/></rect></svg>)SVG");
    bool active = true;
    read_svg(moving, &a, 0, 240, &active);
    expect(!active && a.pixels[10] == 255 && a.pixels[11] == 255, "SMIL end phase");
    auto packed = gzip(moving);
    ScenePlayback smil(packed);
    for (unsigned i = 0; i <= 6; ++i) {
        Image reference;
        read_svg(moving, &reference, 0, i * 40);
        expect(reference.pixels == smil.image().pixels && smil.presentation_ns() == 40000000, "SMIL cadence");
        if (i < 6)
            expect(smil.advance(), "SMIL step");
    }
    expect(!smil.advance(), "SMIL terminal state");
    auto linked = bytes(R"SVG(<svg width="6" height="2"><g transform="scale(0)">
      <rect width="1" height="1"><animate id="tail" begin="lead.end-40ms"
        attributeName="x" dur="160ms" from="0" to="4" fill="freeze"/></rect>
      <animateTransform type="translate" attributeName="transform"
        values="0 0;0 0" dur="1s" repeatCount="indefinite"/></g>
      <rect y="1" width="1" height="1"><animate id="lead" begin="0;tail.end+40ms"
        attributeName="x" dur="160ms" from="0" to="4" fill="freeze"/></rect></svg>)SVG");
    // Forward and backward references, a delayed start, a negative offset
    // and a group transform following its last child. Period = 320 ms.
    for (auto &b : {linked, gzip(linked)}) {
        for (auto time : {200u, 520u, 3200200u}) {
            Image frame;
            read_svg(b, &frame, 0, time, &active);
            expect(active && frame.pixels[11] == 255 && frame.pixels[43] == 255, "SMIL syncbase");
        }
    }
    auto loop = bytes(R"SVG(<svg width="3" height="1"><rect width="1" height="1">
      <animate id="a" begin="b.end" attributeName="x" dur="1s" to="2"/>
      <animate id="b" begin="a.end" attributeName="x" dur="1s" to="2"/></rect></svg>)SVG");
    read_svg(loop, &a, 0, 100, &active);
    expect(!active && a.pixels[3] == 255, "SMIL cycle without a clock");
    auto markup = bytes("<svg width='80' height='22'><style>text.hot > .u{text-decoration:underline}</style>"
                        "<text y='16' class='hot two'><tspan class='u'>ABC</tspan></text></svg>");
    auto text = decode_image(markup);
    expect(text.pixels[(17 * 80 + 8) * 4 + 3] > 0, "tspan decoration");
    for (auto xml : {"<script/>", "<image href='https://example.org/x.png'/>", "<rect onclick='f()'/>"}) {
        auto bad = bytes(std::string("<svg width='3' height='1'>") + xml + "</svg>");
        reject([&] { decode_image(bad); });
        reject([&] { decode_image(gzip(bad)); });
    }
}
void lottie() {
    auto json = bytes(R"({"w":9,"h":2,"fr":25,"ip":0,"op":3,"layers":[{"ty":4,"ip":0,"op":3,"ks":{},
      "shapes":[{"ty":"rc","s":{"k":[2,2]},"p":{"k":[1,1]}},{"ty":"fl","c":{"k":[1,0,0]}},
      {"ty":"rp","c":{"k":3},"tr":{"p":{"k":[3,0]},"so":{"k":100},"eo":{"k":50}}}]}]})");
    auto pack = zip({{"manifest.json",
                      bytes(R"({"activeAnimationId":"two","animations":[{"id":"one"},{"id":"two","loop":false}]})")},
                     {"animations/one.json", bytes("{}")},
                     {"animations/two.json", json}},
                    true);
    for (auto &b : {json, gzip(json), pack}) {
        ScenePlayback movie(b);
        auto pixels = movie.image().pixels;
        expect(pixels[3] == 255 && !pixels[11] && pixels[15] == 191 && pixels[27] == 128, "repeater opacity");
        for (unsigned i = 0; i < 3; ++i) {
            expect(movie.presentation_ns() == 40000000 && movie.image().pixels == pixels, "Lottie holds");
            expect(movie.advance() == (i < 2 || b != pack), "Lottie wrap");
        }
    }
}
void containers() {
    auto layer = png();
    Bytes file{138, 77, 78, 71, 13, 10, 26, 10}, header;
    for (unsigned v : {2, 2, 60, 0, 0, 0, 1})
        be(header, v);
    chunk(file, "MHDR", header);
    chunk(file, "LOOP", {1, 0, 0, 0, 3});
    chunk(file, "DEFI", {0, 1, 0, 0, 255, 255, 255, 255, 0, 0, 0, 0});
    file.insert(file.end(), layer.begin() + 8, layer.end());
    chunk(file, "ENDL", {1});
    chunk(file, "MEND", {});
    ScenePlayback anim(file);
    for (unsigned i = 0; i < 3; ++i) {
        expect(anim.presentation_ns() == 16666667 && anim.image().pixels[3] == 0, "MNG clip and rational timing");
        expect(anim.image().pixels[7] == (i == 0 ? 128 : i == 1 ? 192 : 224), "MNG loop compositing");
        expect(anim.advance() == (i < 2), "MNG loop duration");
    }
    // Timing parser only. Simulated slice starts contain no image data.
    Bytes bpg{66,  80, 71, 251, 0,  9, 8,   8, 0, 5, 5, 3,   2, 1, 60, 0,  68, 1,   128, 0, 0, 1,  38, 1,
              128, 0,  0,  1,   78, 1, 255, 2, 2, 0, 3, 128, 0, 0, 1,  38, 1,  128, 0,   0, 1, 38, 1,  128};
    auto sequence = parse_scene(bpg);
    expect(sequence.frames == 3 && sequence.plays == 2 && sequence.delay(1) == 50 &&
               sequence.durationNS == std::vector<std::uint64_t>{16666667, 50000000, 16666667},
           "BPG duration SEI");
}
} // namespace
int main() try {
    flif();
    vectors();
    lottie();
    containers();
    std::cout << "Stage 51 image and timeline checks passed\n";
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
