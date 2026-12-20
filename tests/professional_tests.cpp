#include "deflate.hpp"
#include "image_decode.hpp"
#include "image_properties.hpp"
#include "professional.hpp"
#include "thumbnail_decode.hpp"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
using Byte = std::uint8_t;
using Bytes = std::vector<Byte>;
void check(bool ok) {
    if (!ok)
        throw std::runtime_error("Professional image test failed");
}
void put(Bytes &b, std::size_t p, unsigned value, unsigned count = 4, bool le = false) {
    for (unsigned i = 0; i < count; ++i)
        b.at(p + (le ? i : count - i - 1)) = Byte(value >> (8 * i));
}
void le32(Bytes &b, unsigned n) {
    b.resize(b.size() + 4);
    put(b, b.size() - 4, n, 4, true);
}
void text(Bytes &b, std::string_view s) {
    b.insert(b.end(), s.begin(), s.end());
    b.push_back(0);
}
Bytes photoshop(bool large, unsigned compression) {
    Bytes b(large ? 44 : 40);
    put(b, 0, 0x38425053);
    put(b, 4, large ? 2 : 1, 2);
    put(b, 12, 3, 2);
    put(b, 14, 1);
    put(b, 18, 2);
    put(b, 22, 8, 2);
    put(b, 24, 3, 2);
    put(b, b.size() - 2, compression, 2);
    if (!compression)
        b.insert(b.end(), {255, 0, 0, 0, 0, 255});
    else if (compression == 1) {
        for (unsigned i = 0; i < 3; ++i) {
            if (large)
                b.insert(b.end(), {0, 0});
            b.insert(b.end(), {0, 3});
        }
        b.insert(b.end(), {1, 255, 0, 1, 0, 0, 1, 0, 255});
    } else {
        auto stream = cpv::deflate::encode_zlib(Bytes{255, Byte(compression == 3), 0, 0, 0, 255});
        b.insert(b.end(), stream.begin(), stream.end());
    }
    return b;
}
Bytes layer_only(bool large) {
    auto b = photoshop(large, 0);
    b.resize(34);
    auto append = [&](unsigned v, unsigned n = 4) {
        if (n == 8) { b.resize(b.size() + 4); n = 4; }
        b.resize(b.size() + n);
        put(b, b.size() - n, v, n);
    };
    unsigned size = large ? 8 : 4;
    append(0, size);
    append(0, size);
    append(1, 2);
    for (auto v : {0, 0, 1, 2}) append(v);
    append(3, 2);
    for (unsigned k = 0; k < 3; ++k) {
        append(k, 2);
        append(4, size);
    }
    append(0x3842494d);
    append(0x6e6f726d);
    append(0xff000000);
    append(12);
    b.resize(b.size() + 12);
    for (auto v : {0xff00, 0, 0xff}) append(v);
    put(b, 34 + size - 4, unsigned(b.size()) - 34 - size);
    put(b, 34 + 2 * size - 4, unsigned(b.size()) - 34 - 2 * size);
    return b;
}
Bytes exr() {
    Bytes b;
    le32(b, 20000630);
    le32(b, 2);
    auto field = [&](const char *key, const char *type, const Bytes &data) {
        text(b, key);
        text(b, type);
        le32(b, unsigned(data.size()));
        b.insert(b.end(), data.begin(), data.end());
    };
    Bytes layout;
    for (auto key : {"B", "G", "R"}) {
        text(layout, key);
        for (unsigned i : {1, 0, 1, 1})
            le32(layout, i);
    }
    layout.push_back(0);
    field("channels", "chlist", layout);
    field("compression", "compression", {0});
    Bytes window(16);
    window[8] = 1;
    field("dataWindow", "box2i", window);
    field("displayWindow", "box2i", window);
    field("lineOrder", "lineOrder", {0});
    field("pixelAspectRatio", "float", {0, 0, 128, 63});
    field("screenWindowCenter", "v2f", Bytes(8));
    field("screenWindowWidth", "float", {0, 0, 128, 63});
    b.push_back(0);
    le32(b, unsigned(b.size() + 8));
    le32(b, 0);
    le32(b, 0);
    le32(b, 12);
    b.insert(b.end(), {0, 0, 0, 60, 0, 0, 0, 0, 0, 60, 0, 0});
    return b;
}
Bytes film(bool cin, bool little = false) {
    Bytes b(2048);
    if (cin) {
        put(b, 0, 0x802a5fd7);
        put(b, 4, 2048);
        b[193] = 3;
        b[681] = 5;
        for (unsigned i = 0; i < 3; ++i) {
            b[198 + 28 * i] = 10;
            put(b, 200 + 28 * i, 2);
            put(b, 204 + 28 * i, 1);
        }
    } else {
        put(b, 0, 0x53445058, 4, little);
        put(b, 4, 2048, 4, little);
        put(b, 770, 1, 2, little);
        put(b, 772, 2, 4, little);
        put(b, 776, 1, 4, little);
        b[800] = 50;
        b[803] = 10;
        put(b, 804, 1, 2, little);
    }
    b.resize(2056);
    put(b, 2048, 1023u << 22, 4, little);
    put(b, 2052, 1023u << 2, 4, little);
    return b;
}
void check_image(const Bytes &bytes, const std::string &type, const std::filesystem::path &output) {
    const Bytes pixels{0, 0, 255, 255, 255, 0, 0, 255};
    bool preview = true;
    auto image = cpv::decode_for_viewer(bytes, preview);
    check(!preview && image.width == 2 && image.height == 1 && image.pixels == pixels);
    auto props = cpv::inspect_image_properties(bytes, {}, 2, 1);
    check(props.copy_all().find(type) != std::string::npos);
    auto thumb = cpv::decode_thumbnail(bytes, 256);
    check(thumb.info.format == type && thumb.bitmap.pixels == pixels);
    auto small = cpv::decode_thumbnail(bytes, 1);
    check(small.bitmap.pixels == Bytes{128, 0, 128, 255});
    auto cut = std::span(bytes).first(bytes.size() - 1);
    bool rejected = false;
    try {
        (void)cpv::decode_image(cut);
    } catch (const std::runtime_error &) {
        rejected = true;
    }
    check(rejected);
    if (!output.empty()) {
        std::ofstream stream(output / ("test." + type), std::ios::binary);
        stream.write(reinterpret_cast<const char *>(bytes.data()), bytes.size());
        check(stream.good());
    }
}
} // namespace
int main(int argc, char **argv) try {
    std::filesystem::path output;
    if (argc == 2) {
        output = argv[1];
        std::filesystem::create_directories(output);
    }
    for (unsigned mode = 0; mode <= 3; ++mode) {
        check_image(photoshop(false, mode), "PSD", output);
        check_image(photoshop(true, mode), "PSB", output);
    }
    for (bool large : {false, true}) {
        auto doc = layer_only(large);
        check_image(doc, large ? "PSB" : "PSD", {});
        doc.insert(doc.end(), {0,0,0,0,255,255,0,0});
        check(cpv::decode_image(doc).pixels == Bytes{0,255,0,255,0,255,0,255});
    }
    check_image(exr(), "EXR", output);
    check_image(film(true), "CIN", output);
    for (bool le : {false, true})
        check_image(film(false, le), "DPX", output);
    for (unsigned orientation : {5u, 6u}) {
        auto frame = film(false);
        put(frame, 768, orientation, 2);
        auto im = cpv::decode_image(frame);
        check(im.width == 1 && im.height == 2 && im.pixels[2] == (orientation == 5 ? 255 : 0));
        check(cpv::decode_thumbnail(frame, 96).bitmap.pixels == im.pixels);
    }
    Bytes tga(18);
    tga[2] = 10;
    tga[12] = 2;
    tga[14] = 1;
    tga[16] = 24;
    tga[17] = 48;
    tga.insert(tga.end(), {1, 255, 0, 0, 0, 0, 255});
    check_image(tga, "TGA", output);
    std::string hdr = "#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 1 +X 2\n";
    Bytes rgbe(hdr.begin(), hdr.end());
    rgbe.insert(rgbe.end(), {128, 0, 0, 129, 0, 0, 128, 129});
    check_image(rgbe, "HDR", output);
    std::cout
        << "Seven professional formats: viewer, properties, BGRA, thumbnails and truncated inputs PASS\n";
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
