#include "layers.hpp"
#include "deflate.hpp"
#include "image_decode.hpp"
#include "scene.hpp"
#include "svg.hpp"
#include "thumbnail_decode.hpp"
#include "thumbnail_test_fixtures.hpp"
#include <iostream>
#include <stdexcept>
#include <string>
using namespace thumbnail_fixture;
using namespace cpv;
namespace {
void expect(bool ok, const char *why) {
    if (!ok)
        throw std::runtime_error(why);
}
Bytes bytes(std::string_view s) {
    return {s.begin(), s.end()};
}
void add(Bytes &dest, const Bytes &src) {
    dest.insert(dest.end(), src.begin(), src.end());
}
void word(Bytes &dest, unsigned x, unsigned n = 4) {
    auto i = dest.size();
    dest.resize(i + n);
    le(dest, i, x, n);
}
void rejected(const Bytes &b) {
    try {
        (void)decode_image(b);
    } catch (const std::runtime_error &) {
        return;
    }
    throw std::runtime_error("invalid document accepted");
}
Bytes gzip(const Bytes &doc) {
    auto z = deflate::encode_zlib(doc);
    Bytes out{31, 139, 8, 0, 0, 0, 0, 0, 0, 255};
    out.insert(out.end(), z.begin() + 2, z.end() - 4);
    word(out, crc(doc));
    word(out, unsigned(doc.size()));
    return out;
}
Bytes zip(const Bytes &doc, bool krita = false, bool grouped = false) {
    unsigned count = 0;
    Bytes b, central;
    auto file = [&](std::string path, const Bytes &payload) {
        ++count;
        auto offset = b.size();
        Bytes h(26);
        le(h, 0, 20, 2);
        le(h, 10, crc(payload));
        le(h, 14, unsigned(payload.size()));
        le(h, 18, unsigned(payload.size()));
        le(h, 22, unsigned(path.size()), 2);
        word(b, 0x04034b50);
        add(b, h);
        add(b, bytes(path));
        add(b, payload);
        word(central, 0x02014b50);
        word(central, 20, 2);
        add(central, h);
        central.resize(central.size() + 10);
        word(central, unsigned(offset));
        add(central, bytes(path));
    };
    if (grouped) {
        file("maindoc.xml", bytes("<IMAGE width='1' height='1'><layer layertype='grouplayer' opacity='128'>"
             "<LAYERS><layer layertype='adjustmentlayer' filename='i' filtername='invert'/>"
             "<layer layertype='paintlayer' filename='x' hasmask='1'/></LAYERS></layer></IMAGE>"));
        auto legacy = [&](std::string name, Bytes data) {
            auto body = bytes("1\n0,0,64,64\n");
            add(body, data);
            file("test/layers/" + name, body);
        };
        legacy("x", doc);
        Bytes mask(8192, 255);
        mask[0] = 128;
        legacy("x.mask", mask);
        legacy("i.selection", Bytes(4096, 255));
    } else if (krita) {
        file("maindoc.xml", bytes("<IMAGE width='1' height='1'><layer filename='x' nodetype='paintlayer'/></IMAGE>"));
        auto tile = bytes("VERSION 2\nTILEWIDTH 64\nTILEHEIGHT 64\nPIXELSIZE 4\nDATA 1\n0,0,LZF,16385\n");
        add(tile, doc);
        file("test/layers/x", tile);
    } else {
    file("manifest.json", bytes(R"({"animations":[{"id":"square"}]})"));
    file("a/square.json", doc);
    }
    unsigned pos = unsigned(b.size());
    add(b, central);
    word(b, 0x06054b50);
    word(b, 0);
    word(b, count * 65537);
    word(b, unsigned(central.size()));
    word(b, pos);
    word(b, 0, 2);
    return b;
}
void vector_animation() {
    auto tilted=bytes(
        R"({"v":"5.8","w":16,"h":8,"fr":60,"ip":0,"op":2,"layers":[{"ty":4,"ip":0,"op":2,"ks":{"p":{"k":[8,0]},"sk":{"k":[{"t":0,"s":[0]},{"t":1,"s":[45]}]},"sa":{"k":0}},"shapes":[{"ty":"rc","s":{"k":[4,8]},"p":{"k":[2,4]}},{"ty":"fl","c":{"k":[1,0,0,1]}}]}]})");
    for(auto& data:{tilted,gzip(tilted),zip(tilted)}){
        ScenePlayback p(data);
        expect(p.image().pixels==decode_thumbnail(data,16).bitmap.pixels,"skew poster");
        expect(p.image().pixels[4*(16*6+3)+3]==0&&p.advance()&&
               p.image().pixels[4*(16*6+3)+3]==255,"animated skew");
        expect(p.advance()&&p.completed_plays()==1,"skew loop");
    }
    auto origin=bytes("<svg width='16' height='8'><style>.turn {transform-origin: center; transform: rotate(.5turn);}</style>"
                      "<rect class='turn' width='4' height='8' fill='red'/></svg>");
    auto ref=decode_image(bytes("<svg width='16' height='8'><rect x='12' width='4' height='8' fill='red'/></svg>"));
    for(auto& data:{origin,gzip(origin)}){
        expect(decode_image(data).pixels==ref.pixels,"SVGZ rotation");
        expect(decode_thumbnail(data,16).bitmap.pixels==ref.pixels,"SVGZ poster");
    }
    auto json = bytes(
        R"({"v":"5.8","w":8,"h":4,"ip":0,"op":2,"fr":25,"layers":[{"ty":4,"ip":0,"op":2,"ks":{"p":{"k":[{"t":0,"s":[0,0]},{"t":1,"s":[4,0]}]}},"shapes":[{"ty":"rc","s":{"k":[4,4]},"p":{"k":[2,2]}},{"ty":"fl","c":{"k":[1,0,0,1]}}]}]})");
    for (auto &data : {json, gzip(json), zip(json)}) {
        ScenePlayback p(data);
        expect(!p.finished() && p.image().width == 8 && p.image().pixels[2] == 255 && p.image().pixels[19] == 0,
               "initial square");
        expect(p.delay_ms() == 40 && p.advance() && p.index() == 1 && p.image().pixels[3] == 0 &&
                   p.image().pixels[18] == 255,
               "keyframe move");
        expect(p.advance() && p.index() == 0 && p.completed_plays() == 1, "loop");
        auto th = decode_thumbnail(data, 4);
        expect(th.bitmap.width == 4 && th.bitmap.height == 2 && th.bitmap.pixels[2] == 255,
               "direct vector thumbnail");
    }
    auto bad = zip(json);
    bad[47] ^= 4;
    rejected(bad);
    bad = gzip(json);
    bad.back() ^= 1;
    rejected(bad);
    rejected(bytes(R"({"type":"application-settings"})"));
    rejected(bytes(std::string(1024, '[')));
}
void riff(Bytes &b, const char *tag, const Bytes &p) {
    add(b, bytes(tag));
    word(b, unsigned(p.size()));
    add(b, p);
    if (p.size() % 2)
        b.push_back(0);
}
Bytes icon(unsigned color) {
    Bytes b(22 + 40 + 8);
    b[2] = 2;
    b[4] = 1;
    b[6] = b[7] = 1;
    le(b, 14, 48);
    le(b, 18, 22);
    le(b, 22, 40);
    le(b, 26, 1);
    le(b, 30, 2);
    le(b, 34, 1, 2);
    le(b, 36, 32, 2);
    le(b, 62, color);
    return b;
}
void ani() {
    Bytes b = bytes("RIFF");
    word(b, 0);
    add(b, bytes("ACON"));
    Bytes h(36);
    le(h, 0, 36);
    le(h, 4, 2);
    le(h, 8, 2);
    le(h, 32, 3);
    riff(b, "anih", h);
    riff(b, "rate", {3, 0, 0, 0, 6, 0, 0, 0});
    riff(b, "seq ", {1, 0, 0, 0, 0, 0, 0, 0});
    Bytes frames = bytes("fram");
    riff(frames, "icon", icon(0xff0000ff));
    riff(frames, "icon", icon(0xffff0000));
    riff(b, "LIST", frames);
    le(b, 4, unsigned(b.size() - 8));
    ScenePlayback p(b);
    expect(p.image().pixels[2] == 255 && p.delay_ms() == 50, "ANI sequence");
    expect(p.advance() && p.delay_ms() == 100 && p.image().pixels[0] == 255, "ANI jiffies");
    expect(decode_thumbnail(b, 256).info.format == "ANI", "ANI thumbnail");
    b.pop_back();
    rejected(b);
}
void network_graphics() {
    Bytes j{139, 74, 78, 71, 13, 10, 26, 10}, h;
    be(h, 1);
    be(h, 1);
    add(h, {12, 8, 8, 0, 8, 0, 0, 0});
    chunk(j, "JHDR", h);
    chunk(j, "JDAT", jpeg(1, 1));
    chunk(j, "IDAT", deflate::encode_zlib(Bytes{0, 87}));
    chunk(j, "IEND", {});
    expect(decode_image(j).pixels == Bytes{128, 128, 128, 87}, "JNG alpha");
    expect(decode_thumbnail(j, 256).bitmap.pixels[3] == 87, "JNG thumbnail");
    j.back() ^= 1;
    rejected(j);
    Bytes m{138, 77, 78, 71, 13, 10, 26, 10}, hdr;
    be(hdr, 1);
    be(hdr, 1);
    be(hdr, 20);
    hdr.resize(28);
    chunk(m, "MHDR", hdr);
    chunk(m,"FRAM",{1,0,1,0,0,0,0,0,0,2});
    for (auto c : {Bytes{0, 255, 0, 0}, Bytes{0, 0, 0, 255}}) {
        chunk(m, "IHDR", {0, 0, 0, 1, 0, 0, 0, 1, 8, 2, 0, 0, 0});
        chunk(m, "IDAT", deflate::encode_zlib(c));
        chunk(m, "IEND", {});
    }
    chunk(m, "MEND", {});
    ScenePlayback p(m);
    expect(p.delay_ms() == 100 && p.image().pixels[2] == 255, "MNG first frame");
    expect(p.advance() && p.delay_ms()==50 && p.image().pixels[0] == 255 && !p.advance() && p.finished(), "MNG sequence");
    expect(decode_thumbnail(m, 256).bitmap.pixels[2] == 255, "MNG thumbnail");
    Bytes grouped{138,77,78,71,13,10,26,10};
    chunk(grouped,"MHDR",hdr);
    chunk(grouped,"FRAM",{2});
    for(auto color:{Bytes{0,255,0,0,255},Bytes{0,0,0,255,0}}){
        chunk(grouped,"IHDR",{0,0,0,1,0,0,0,1,8,6,0,0,0});
        chunk(grouped,"IDAT",deflate::encode_zlib(color));
        chunk(grouped,"IEND",{});
    }
    chunk(grouped,"MEND",{});
    expect(parse_scene(grouped).frames==1&&decode_image(grouped).pixels[2]==255&&
           decode_thumbnail(grouped,16).bitmap.pixels[2]==255,"MNG grouped presentation");
    m[20] ^= 1;
    rejected(m);
}
void metafiles() {
    Bytes w(18);
    le(w, 0, 0x90001);
    le(w, 4, 0x300, 2);
    auto wm = [&](unsigned op, Bytes p) {
        word(w, 3 + unsigned(p.size() / 2));
        word(w, op, 2);
        add(w, p);
    };
    wm(0x20c, {8, 0, 8, 0});
    wm(0x2fc, {0, 0, 255, 0, 0, 0, 0, 0});
    wm(0x12d, {0, 0});
    wm(0x41b, {8, 0, 8, 0, 0, 0, 0, 0});
    wm(0, {});
    le(w, 6, unsigned(w.size() / 2));
    expect(decode_image(w).pixels[4 * 36 + 2] == 255 && decode_thumbnail(w, 4).bitmap.width == 4,
           "WMF object and rectangle");
    expect(decode_image(gzip(w)).pixels==decode_image(w).pixels &&
           decode_thumbnail(gzip(w),4).bitmap.pixels==decode_thumbnail(w,4).bitmap.pixels,"WMZ image and thumbnail");
    for (bool plus : {true, false}) {
        Bytes e(88);
        le(e, 0, 1);
        le(e, 4, 88);
        le(e, 16, 7);
        le(e, 20, 7);
        le(e, 40, 0x464d4520);
        if (plus) {
            word(e, 70);
            word(e, 52);
            word(e, 40);
            word(e, 0x2b464d45);
            word(e, 0x8000400a);
            word(e, 36);
            word(e, 24);
            word(e, 0xff00ff00);
            word(e, 1);
            word(e, 0);
            word(e, 0);
            word(e, 0x41000000);
            word(e, 0x41000000);
        } else {
            word(e, 39);
            word(e, 24);
            word(e, 1);
            word(e, 0);
            word(e, 0xff00);
            word(e, 0);
            word(e, 37);
            word(e, 12);
            word(e, 1);
            word(e, 43);
            word(e, 24);
            word(e, 0);
            word(e, 0);
            word(e, 8);
            word(e, 8);
        }
        word(e, 14);
        word(e, 20);
        word(e, 0);
        word(e, 0);
        word(e, 20);
        le(e, 48, unsigned(e.size()));
        auto pixel = decode_thumbnail(e, 4).bitmap.pixels;
        expect(decode_thumbnail(gzip(e),4).bitmap.pixels==pixel&&
               decode_image(gzip(e)).pixels==decode_image(e).pixels,"EMZ image and thumbnail");
        expect(pixel[40] == 0 && pixel[41] == 255 && pixel[42] == 0 && pixel[43] == 255, "EMF green rectangle");
        e.pop_back();
        rejected(e);
    }
}
void stage11() {
    Bytes tvg{0x72, 0x56, 1, 64, 4, 3, 1, 255, 0, 0, 255, 2, 0, 0, 0, 0, 4, 3, 0};
    expect(decode_image(tvg).pixels.at(2) == 255 && decode_thumbnail(tvg, 2).bitmap.width == 2, "TinyVG fill");
    auto vector = parse_scene(tvg);
    std::shared_ptr<SvgPage> page;
    vector.prepare(0, 0, &page);
    SvgViewport view{40, 30, 17, 8, 2, 3};
    expect(page && page->draw(0, &view).pixels.at(2) == 255, "TinyVG zoom");
    tvg.pop_back();
    rejected(tvg);
    Bytes flc(128);
    le(flc, 4, 0xaf12, 2);
    le(flc, 6, 2, 2);
    le(flc, 8, 2, 2);
    le(flc, 10, 1, 2);
    le(flc, 12, 8, 2);
    le(flc, 16, 40);
    for (unsigned i = 0; i < 2; i++) {
        Bytes frame(16);
        le(frame, 4, 0xf1fa, 2);
        le(frame, 6, i ? 1 : 2, 2);
        if (!i) {
            word(frame, 16);
            word(frame, 4, 2);
            add(frame, {1, 0, 0, 2, 255, 0, 0, 0, 0, 255});
        }
        word(frame, 8);
        word(frame, 16, 2);
        add(frame, i ? Bytes{1, 0} : Bytes{0, 1});
        le(frame, 0, unsigned(frame.size()));
        add(flc, frame);
    }
    le(flc, 0, unsigned(flc.size()));
    for (unsigned magic : {17u, 18u}) {
        flc[4] = uint8_t(magic);
        ScenePlayback movie(flc);
        expect(movie.image().pixels.at(2) == 255 && movie.advance() && movie.image().pixels.at(0) == 255,
               "Flic frames");
        expect(movie.advance() && movie.image().pixels.at(2) == 255, "Flic rewind");
    }
    flc.pop_back();
    rejected(flc);
    auto iff = [](Bytes &b, std::string_view name, Bytes payload) {
        add(b, bytes(name));
        be(b, unsigned(payload.size()));
        add(b, payload);
        if (payload.size() % 2)
            b.push_back(0);
    };
    Bytes anim = bytes("ANIM"), ilbm = bytes("ILBM"), header(20);
    header[1] = 8;
    header[3] = 1;
    header[8] = 1;
    iff(ilbm, "BMHD", header);
    iff(ilbm, "CMAP", {255, 0, 0, 0, 0, 255});
    iff(ilbm, "BODY", {0, 0});
    iff(anim, "FORM", ilbm);
    Bytes changes = bytes("ILBM"), control(40), delta(32);
    control[0] = 5;
    control[17] = 3;
    delta[3] = 32;
    add(delta, {1, 129, 128, 0});
    iff(changes, "ANHD", control);
    iff(changes, "DLTA", delta);
    iff(anim, "FORM", changes);
    Bytes file;
    iff(file, "FORM", anim);
    ScenePlayback amiga(file);
    expect(amiga.image().pixels.at(2) == 255 && amiga.advance() && amiga.image().pixels.at(0) == 255 &&
               amiga.image().pixels.at(6) == 255 && amiga.delay_ms() == 50,
           "ANIM byte delta");
    auto smil = bytes("<svg width='1' height='1'><rect width='1' height='1'><animate attributeName='fill' "
                      "dur='100ms' values='red;blue' calcMode='discrete'/></rect></svg>");
    Image result;
    read_svg(smil, &result, 0, 50);
    expect(result.pixels[0] == 255, "Discrete SMIL boundary");
    auto curve = bytes("<svg width='1' height='1'><rect width='1' height='1'><animate attributeName='fill' "
                       "dur='100ms' values='red;blue' calcMode='spline' keySplines='0.5 0 1 0.5'/></rect></svg>");
    read_svg(curve, &result, 0, 50);
    expect(result.pixels[0] < 100 && result.pixels[0] > 0, "SMIL spline");
    auto fx = bytes("<svg width='5' height='1'><filter id='m' filterUnits='userSpaceOnUse' x='0' y='0' width='5' "
                    "height='1'><feMorphology operator='dilate' radius='1 0'/>"
                    "<feComposite operator='xor' in2='SourceGraphic'/></filter><rect x='2' width='1' height='1' "
                    "filter='url(#m)' fill='blue'/></svg>");
    auto pixels = decode_image(gzip(fx)).pixels;
    expect(pixels[4] == 255 && pixels[11] == 0 && pixels[12] == 255, "SVGZ dilation and xor");
    auto json = bytes(
        R"({"v":"5.8","w":40,"h":40,"ip":0,"op":2,"fr":25,"layers":[{"ty":5,"ip":0,"op":2,"ks":{"p":{"k":[0,14]}},"t":{"d":{"k":[{"t":0,"s":{"t":"A&B\r<C>","s":12,"fc":[1,0,0]}},{"t":1,"s":{"t":"B","s":12,"fc":[0,0,1]}}]}}}]})");
    for (auto &data : {json, zip(json), gzip(json)}) {
        ScenePlayback p(data);
        auto first = p.image().pixels;
        expect(p.advance() && p.image().pixels != first, "Sticker text keyframes");
    }
}

void svg() {
    auto tile = bytes(
        "<svg width='4' height='1'><defs><pattern id='t' patternUnits='userSpaceOnUse' width='2' height='1'><rect "
        "fill='red' width='1' height='1'/></pattern></defs><rect width='4' height='1' fill='url(#t)'/></svg>");
    for (auto &doc : {tile, gzip(tile)})
        expect(decode_image(doc).pixels == Bytes{0, 0, 255, 255, 0, 0, 0, 0, 0, 0, 255, 255, 0, 0, 0, 0},
               "SVG repeat tile");
    auto collapsed =
        bytes("<svg width='1' height='1'><linearGradient id='g'><stop stop-color='red'/></linearGradient>"
              "<rect transform='scale(0 1)' width='1' height='1' fill='url(#g)'/>"
              "<rect width='1' height='1' fill='blue'/></svg>");
    expect(decode_image(collapsed).pixels == Bytes{255, 0, 0, 255}, "collapsed layer must not stop playback");
    auto marker = bytes("<svg width='8' height='4'><defs><marker id='a' orient='auto'><rect width='2' height='2' "
                        "fill='red'/></marker></defs><path marker-end='url(#a)' d='M0 1L4 1'/></svg>");
    expect(decode_image(marker).pixels[50] == 255, "SVG marker");
    auto gradient =
        bytes("<svg width='1' height='1'><defs><linearGradient id='a'><stop "
              "stop-color='red'/></linearGradient><linearGradient id='b' href='#a'/></defs><style>.outer > "
              "rect{fill:url(#b)}</style><g class='outer'><rect width='1' height='1'/></g></svg>");
    expect(decode_image(gradient).pixels == Bytes{0, 0, 255, 255}, "CSS child and gradient inheritance");
    auto text = bytes(
        "<svg width='64' height='28'><text font-size='24' y='24'><tspan font-weight='bold'>Я</tspan></text></svg>");
    auto pixels = decode_image(text).pixels;
    expect(std::count(pixels.begin(), pixels.end(), 255) > 8, "Cyrillic span");
    auto smil = bytes("<svg width='1' height='1'><rect width='1' height='1'><animate attributeName='fill' "
                      "begin='20ms' dur='100ms' values='red;lime;blue' keyTimes='0;0.25;1'/></rect></svg>");
    Image out;
    read_svg(smil, &out, 0, 45);
    expect(out.pixels == Bytes{0, 255, 0, 255}, "SMIL timing");
    auto fx =
        bytes("<svg width='1' height='1'><filter id='x'><feComponentTransfer><feFuncA type='linear' "
              "slope='.5'/></feComponentTransfer></filter><rect width='1' height='1' filter='url(#x)'/></svg>");
    expect(decode_image(fx).pixels[3] == 128, "component transfer");
    rejected(bytes("<svg><linearGradient href='https://example.org' id='bad'/></svg>"));
    rejected(bytes("<svg><script>bad()</script></svg>"));
}
} // namespace
int main() try {
    Bytes cpt=bytes("CPT9FILE");
    cpt.resize(176);
    le(cpt,40,1);le(cpt,52,60);le(cpt,60,80);
    for(auto i:{80,84,88,92,104})le(cpt,i,1);
    le(cpt,96,24);le(cpt,140,160);le(cpt,144,16);le(cpt,160,4);
    cpt[172]=17;cpt[173]=31;cpt[174]=91;
    expect(decode_image(cpt).pixels==Bytes{17,31,91,255},"CPT solid tile");
    expect(decode_thumbnail(cpt,64).bitmap.pixels==Bytes{17,31,91,255},"CPT thumbnail");
    cpt.pop_back();
    rejected(cpt);
    for(auto mode:{"lbrn","lLit","pLit","vLit","hMix"}){
        std::uint8_t dst[]={150,150,150,255},src[]={0,0,0,255};
        layers::pixel(dst,src,255,layers::blend(mode));
        expect(!dst[0]&&dst[3]==255,"layer black blend");
    }
    stage11();
    svg();
    ani();
    network_graphics();
    metafiles();
    vector_animation();
    Bytes tile(16385);
    tile[2] = 155;
    tile[4] = 255;
    auto project = zip(tile, true);
    auto im = decode_image(project);
    expect(im.pixels == Bytes{0,155,0,255}, "Krita BGRA tile");
    expect(decode_thumbnail(project, 256).bitmap.pixels == im.pixels, "Krita thumbnail");
    Bytes old(16384);
    old[1] = 155;
    old[3] = 255;
    auto layered = zip(old, true, true);
    // Half mask followed by half group opacity, inverted inside the group.
    const Bytes expected{255,100,255,64};
    expect(decode_image(layered).pixels == expected, "Krita grouped mask");
    expect(decode_thumbnail(layered, 256).bitmap.pixels == Bytes{64,25,64,64}, "Krita grouped thumbnail");
    tile.pop_back();
    rejected(zip(tile, true));
    std::cout << "Vector, animation and thumbnail checks PASS\n";
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
