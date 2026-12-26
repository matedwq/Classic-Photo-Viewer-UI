#include "deflate.hpp"
#include "image_decode.hpp"
#include "image_properties.hpp"
#include "professional.hpp"
#include "thumbnail_decode.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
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
Bytes exr(bool custom=false) {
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
    if(custom){
        // DCI-P3 cinema white, distinct from D65 Display P3.
        Bytes xy;
        for(float v:{.68f,.32f,.265f,.69f,.15f,.06f,.314f,.351f})le32(xy,std::bit_cast<unsigned>(v));
        field("chromaticities","chromaticities",xy);
    }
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
void hdr_checks() {
    auto make = [](const std::vector<std::string> &names, unsigned codec, bool deep, const Bytes &samples) {
        Bytes b;
        le32(b, 20000630);
        le32(b, deep ? 2050 : 2);
        auto field = [&](const char *key, const char *type, const Bytes &data) {
            text(b, key);
            text(b, type);
            le32(b, unsigned(data.size()));
            b.insert(b.end(), data.begin(), data.end());
        };
        Bytes layout;
        for (const auto &key : names) {
            text(layout, key);
            for (auto v : {1u, 0u, 1u, 1u})
                le32(layout, v);
        }
        layout.push_back(0);
        field("channels", "chlist", layout);
        field("compression", "compression", {Byte(codec)});
        Bytes window(16);
        window[8] = 1;
        field("dataWindow", "box2i", window);
        if (deep) {
            std::string kind = "deepscanline";
            field("type", "string", Bytes(kind.begin(), kind.end()));
            field("chunkCount", "int", {1, 0, 0, 0});
        }
        b.push_back(0);
        le32(b, unsigned(b.size() + 8));
        le32(b, 0);
        le32(b, 0);
        if (deep) {
            for (auto v : {8u, unsigned(samples.size()), unsigned(samples.size())}) {
                le32(b, v);
                le32(b, 0);
            }
            le32(b, 2);
            le32(b, 2);
        } else
            le32(b, unsigned(samples.size()));
        b.insert(b.end(), samples.begin(), samples.end());
        return b;
    };
    // Flat 4x4 blocks clipped to a 2x1 data window.
    auto flat = make({"B", "G", "R"}, 7, false, {128, 0, 252, 128, 0, 252, 188, 0, 252});
    const Bytes red{0, 0, 255, 255, 0, 0, 255, 255};
    check(cpv::decode_image(flat).pixels == red);
    check(cpv::decode_thumbnail(flat, 256).bitmap.pixels == red);
    auto layers = make({"B", "G", "R", "light.B", "light.G", "light.R"}, 0, false,
                       {0, 0, 0, 0, 0, 0, 0, 0, 0, 60, 0, 60, 0, 64, 0, 64, 0, 0, 0, 0, 0, 0, 0, 0});
    auto names = cpv::exr_layers(layers);
    check(names.size() == 2 && names[1] == "light" && cpv::decode_image(layers).pixels == red);
    std::vector<float> linear;
    auto blue = cpv::decode_hdr(layers, {1, 1, true, &linear});
    check(linear.size() == 8 && linear[2] == 2.f && blue.pixels[0] < 255 && blue.pixels[0] > 230);
    // Half-transparent red in front of opaque blue, stored in reverse depth order.
    auto deep = make({"A", "B", "G", "R", "Z"}, 0, true,
                     {0, 60, 0, 56, 0, 60, 0, 0, 0, 0, 0, 0, 0, 0, 0, 56, 0, 64, 0, 60});
    const Bytes purple{188, 0, 188, 255, 0, 0, 0, 0};
    check(cpv::decode_image(deep).pixels == purple);
    check(cpv::decode_thumbnail(deep, 256).bitmap.pixels == purple);
    deep.pop_back();
    bool rejected = false;
    try {
        (void)cpv::decode_image(deep);
    } catch (const std::runtime_error &) {
        rejected = true;
    }
    check(rejected);
    auto yuv = film(false);
    yuv.resize(2048);
    yuv[800] = 100;
    yuv[802] = 6;
    yuv[803] = 8;
    yuv.insert(yuv.end(), {128, 16, 128, 235});
    check(cpv::decode_image(yuv).pixels == Bytes{0, 0, 0, 255, 255, 255, 255, 255});
    auto planes = film(true);
    planes.resize(2048);
    planes[680] = 2;
    for (auto value : {0xffc00000u, 0u, 0x003ff000u}) {
        planes.resize(planes.size() + 4);
        put(planes, planes.size() - 4, value);
    }
    check(cpv::decode_image(planes).pixels == Bytes{0, 0, 255, 255, 255, 0, 0, 255});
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
    hdr_checks();
    for (bool large : {false, true}) {
        auto plates = photoshop(large, 0);
        put(plates, 24, 7, 2);
        check_image(plates, large ? "PSB" : "PSD", {});
        put(plates, 12, 1, 2);
        put(plates, 24, 8, 2);
        plates.resize(plates.size() - 4);
        const Bytes gray{255, 255, 255, 255, 0, 0, 0, 255};
        check(cpv::decode_image(plates).pixels == gray);
        check(cpv::decode_thumbnail(plates, 256).bitmap.pixels == gray);
    }
    check_image(exr(), "EXR", output);
    {
        auto file=exr(true);
        check(cpv::professional_info(file).model=="Custom linear RGB");
        std::vector<float> linear;
        cpv::decode_hdr(file,{0,1,false,&linear});
        check(linear.size()==8&&linear[0]>1.1f&&linear[1]<0&&linear[2]<0&&linear[3]==1);
        // Half-float white should stay neutral after adaptation.
        for(auto pos:{file.size()-10,file.size()-6,file.size()-2})file[pos+1]=60;
        cpv::decode_hdr(file,{0,1,false,&linear});
        for(unsigned c=0;c<3;++c)check(std::abs(linear[4+c]-1)<1e-5f);
    }
    check_image(film(true), "CIN", output);
    for(bool le:{true,false}){
        auto frame=film(false,le);
        frame[801]=2;
        frame[803]=32;
        put(frame,804,0,2,le);
        frame.resize(2048+24);
        unsigned pos=2048;
        for(float f:{4.f,0.f,.25f,0.f,1.f,0.f}){
            put(frame,pos,std::bit_cast<unsigned>(f),4,le);
            pos+=4;
        }
        check(cpv::hdr_signature(frame));
        std::vector<float> linear;
        auto raster=cpv::decode_hdr(frame,{0,.5f,false,&linear});
        check(linear.size()==8&&linear[0]==2.f&&linear[2]==.125f&&linear[5]==.5f);
        check(raster.pixels[2]==255&&raster.pixels[3]==255);
        check(cpv::decode_thumbnail(frame,96).bitmap.pixels==cpv::decode_image(frame).pixels);
    }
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
