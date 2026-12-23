#include "viewport.hpp"
#include "deflate.hpp"
#include <atomic>
#include <chrono>
#include <algorithm>
#include "extra_formats.hpp"
#include "image_decode.hpp"
#include "svg.hpp"
#include "scene.hpp"
#include "scientific.hpp"
#include "thumbnail_decode.hpp"
#include <iostream>
#include <stdexcept>
#include <string>
namespace {
using V = std::vector<std::uint8_t>;
V text(const std::string &s) { return V(s.begin(), s.end()); }
void put(V &b, unsigned i, unsigned v) {
    for (unsigned j = 0; j < 4; ++j)
        b.at(i + j) = std::uint8_t(v >> (8 * j));
}
void expect(const V &b, const V &pixels) {
    auto im = cpv::decode_image(b);
    auto t = cpv::decode_thumbnail(b, 128);
    if (im.pixels != pixels || t.bitmap.width != im.width || t.bitmap.height != im.height)
        throw std::runtime_error("Native raster mismatch");
}
V package(const std::vector<std::pair<std::string, V>> &files) {
    V b, dir;
    for (auto &[name, data] : files) {
        unsigned i = unsigned(b.size()), j = unsigned(dir.size());
        b.resize(i + 30);
        dir.resize(j + 46);
        put(b, i, 0x04034b50);
        put(b, i + 4, 20);
        put(b, i + 14, cpv::scene::crc(data));
        put(b, i + 18, unsigned(data.size()));
        put(b, i + 22, unsigned(data.size()));
        put(b, i + 26, unsigned(name.size()));
        put(dir, j, 0x02014b50);
        put(dir, j + 4, 20);
        std::copy_n(b.begin() + i + 4, 26, dir.begin() + j + 6);
        put(dir, j + 42, i);
        b.insert(b.end(), name.begin(), name.end());
        b.insert(b.end(), data.begin(), data.end());
        dir.insert(dir.end(), name.begin(), name.end());
    }
    unsigned start = unsigned(b.size());
    b.insert(b.end(), dir.begin(), dir.end());
    unsigned end = unsigned(b.size());
    b.resize(end + 22);
    put(b, end, 0x06054b50);
    put(b, end + 8, unsigned(files.size()) * 65537);
    put(b, end + 12, unsigned(dir.size()));
    put(b, end + 16, start);
    return b;
}
void stage14_checks() {
    const V bw{0,0,0,255,255,255,255,255};
    const V red{0,0,255,255,0,0,255,255};
    expect(text("\033Pq\"1;1;2;1#4;2;100;0;0!2@\033\\"),red);
    expect(text("\033P0;1q\"1;1;2;1#1;1;120;50;100@$?#1@\033\\"),red);
    // Raster extents include blank columns, repetitions and the
    // highest set bit anywhere in a literal run, even before a '$'.
    expect(text("\033Pq#2;2;100;0;0!1@@$??\033\\"),red);
    auto bands=cpv::decode_image(text("\033Pq!2?~?@-??A?\033\\"));
    if(bands.width!=5||bands.height!=8)throw std::runtime_error("SIXEL run geometry");
    for(auto run:{"\033Pq!65536@?","\033Pq!65535?@@"}){
        bool rejected=false;
        try{(void)cpv::decode_image(text(run));}catch(const std::runtime_error&){rejected=true;}
        if(!rejected)throw std::runtime_error("SIXEL run exceeded row bound");
    }
    V pic(104);
    put(pic,0,0x34f68053);
    put(pic,88,0x54434950);
    pic[93]=2;pic[95]=1;
    pic.insert(pic.end(),{1,8,2,224,0,8,1,16,128,0,2,255,0,0,2,255});
    expect(pic,red);
    V rla(744);
    rla[3]=rla[11]=1;rla[21]=3;rla[26]=255;rla[27]=254;rla[659]=8;
    rla[742]=2;rla[743]=232;
    rla.insert(rla.end(),{0,2,1,255,0,2,1,0,0,2,1,0});
    expect(rla,red);
    rla[400]='R';rla[401]='P';rla[402]='F';
    expect(rla,red);
    pic.pop_back();rla.pop_back();
    for (auto &bad:{pic,rla,text("\033Pq!65537~\033\\")}) {
        try {(void)cpv::decode_image(bad);}
        catch(const std::runtime_error&){continue;}
        throw std::runtime_error("Malformed scan accepted");
    }
    V wpg{255,87,80,67,16,0,0,0,1,22,1,0,0,0,0,0,15,6,1,0,2,0,1,0,
           14,7,1,0,2,0,255,0,0,1,2,1,1,2,4,0,0,1,0,7,8,0,0,0,0,2,0,1,0,16,0};
    expect(wpg,red);
    V sheet(5*2048+2*192*128*3/2);
    auto sig=text("PCD_OPA");
    std::copy(sig.begin(),sig.end(),sheet.begin());
    sheet[11]=2;sheet[5*2048+192*128*3/2]=255;
    auto contact=cpv::parse_scene(sheet);
    if (contact.pages!=2 || contact.draw(0,0).pixels==contact.draw(1,0).pixels)
        throw std::runtime_error("Photo CD index");
    // Two 2x1 scalar slices followed by a one-pixel mip.
    V dds(128);
    put(dds,0,0x20534444);put(dds,4,124);put(dds,12,1);put(dds,16,2);
    put(dds,24,2);put(dds,28,2);put(dds,76,32);put(dds,80,0x20000);put(dds,92,255);put(dds,88,8);
    dds.insert(dds.end(),{0,255,64,128,191});
    expect(dds,bw);
    auto stack=cpv::parse_scene(dds);
    if (stack.pages!=3 || stack.draw(1,0).pixels[0]!=64 || stack.draw(2,0).pixels[0]!=191)
        throw std::runtime_error("DDS depth levels");
    V astc{19,171,161,92,3,3,3,2,0,0,1,0,0,4,0,0};
    for (int i=0;i<2;i++) {
        astc.insert(astc.end(),{252,253,255,255,255,255,255,255,255,255,0,0,0,0,255,255});
        if (i) astc[astc.size()-7]=0;
    }
    expect(astc,red);
    auto volume=cpv::parse_scene(astc);
    if (volume.pages!=4 || volume.draw(2,0).pixels!=red || volume.draw(3,0).pixels[2])
        throw std::runtime_error("ASTC slab");
    auto nrrd=text("NRRD0005\ntype: uchar\ndimension: 3\nsizes: 2 1 3\nkinds: domain domain RGB-color\nencoding: raw\n\n");
    nrrd.insert(nrrd.end(),{255,255,0,0,0,0});
    expect(nrrd,red);
    expect(text("NRRD0005\ntype: uint64\ndimension: 2\nsizes: 2 1\nencoding: ascii\n\n0 18446744073709551615"),bw);
    expect(text("NRRD0005\ntype: short\ndimension: 3\nsizes: 2 2 1\nkinds: complex domain domain\nencoding: ascii\n\n0 0 3 4"),bw);
    // Signed extrema must straddle zero in numeric order, even on
    // big-endian scanners. Zero is the mid-tone after calibration.
    const V ramp{0,0,0,255,128,128,128,255,255,255,255,255};
    auto signed8=text("NRRD0005\ntype: int8\ndimension: 2\nsizes: 3 1\nencoding: raw\n\n");
    signed8.insert(signed8.end(),{128,0,127});
    expect(signed8,ramp);
    auto signed16=text("NRRD0005\ntype: short\ndimension: 2\nsizes: 3 1\nendian: big\nencoding: raw\n\n");
    signed16.insert(signed16.end(),{128,0,0,0,127,255});
    expect(signed16,ramp);
    V mrc(1024);
    put(mrc,0,1);put(mrc,4,2);put(mrc,8,1);put(mrc,64,2);put(mrc,68,1);put(mrc,72,3);
    put(mrc,152,0x444f4d49);put(mrc,208,0x2050414d);
    mrc.insert(mrc.end(),{0,255});
    expect(mrc,bw);
}

void specialist_checks() {
    const V bw{0,0,0,255,255,255,255,255};
    V xv=text("P7 332\n#END_OF_COMMENTS\n2 1 255\n");
    xv.insert(xv.end(),{0,255});
    expect(xv,bw);
    V cut{2,0,1,0,0,0,4,0,2,0,255,0};
    expect(cut,bw);
    cut[8]=3;
    bool rejected=false;
    try { (void)cpv::decode_image(cut); } catch(const std::exception&){rejected=true;}
    if(!rejected)throw std::runtime_error("CUT run exceeds row");
    V pat{0,0,0,26,0,0,0,1,0,0,0,2,0,0,0,1,0,0,0,1,'G','P','A','T','a',0,0,255};
    expect(pat,bw);
    V pipe=text("brush\n2 ncells:2\n");
    for(auto c:{255,0}) {
        V tip{0,0,0,30,0,0,0,2,0,0,0,1,0,0,0,1,0,0,0,1,'G','I','M','P',0,0,0,1,'a',0};
        pipe.insert(pipe.end(),tip.begin(),tip.end());
        pipe.push_back(std::uint8_t(c));
    }
    auto brush=cpv::parse_scene(pipe);
    if(brush.pages!=2 || brush.draw(1,64).pixels[0]!=255 || brush.draw(0,0).pixels[0]!=0)
        throw std::runtime_error("GIH tip selection");
    auto nrrd=[](std::string encoding){
        return text("NRRD0005\ntype: uchar\ndimension: 2\nsizes: 2 1\nencoding: "+encoding+"\n\n");
    };
    expect(nrrd("hex\n\n00 ff"),bw);
    auto compressed=nrrd("bzip2");
    compressed.insert(compressed.end(),{66,90,104,57,49,65,89,38,83,89,78,191,219,54,0,0,0,64,0,192,
        0,0,0,160,0,33,0,130,177,119,36,83,133,9,4,235,253,179,96});
    expect(compressed,bw);
    V mrc(1025);
    put(mrc,0,2);put(mrc,4,1);put(mrc,8,1);put(mrc,12,101);
    put(mrc,208,0x2050414d);mrc[1024]=240;
    expect(mrc,bw);
}
void scientific_checks() {
    for (auto kind : {"domain domain", "RGBA-color domain domain"}) {
        bool rgba = kind[0] == 'R';
        auto raster = text(std::string("NRRD0005\ntype: uchar\ndimension: ") + (rgba ? "3\nsizes: 4 " : "2\nsizes: ") +
                           "37 29\nkinds: " + kind + "\nencoding: raw\n\n");
        for (unsigned i = 0; i < 37 * 29 * (rgba ? 4u : 1u); ++i)
            raster.push_back(std::uint8_t(37 * i + i / 19));
        auto full = cpv::decode_image(raster);
        for (unsigned edge : {1u, 7u, 16u, 31u}) {
            auto direct = cpv::decode_thumbnail(raster, edge).bitmap;
            auto reference = cpv::make_thumbnail(full, edge);
            if (direct.width != reference.width || direct.height != reference.height ||
                direct.pixels != reference.pixels)
                throw std::runtime_error("Scientific thumbnail differs from full-resolution area integration");
        }
    }
    const V bw{0, 0, 0, 255, 255, 255, 255, 255};
    V header(348);
    put(header, 0, 348);
    header[40] = 3;
    header[42] = 2;
    header[44] = 1;
    header[46] = 2;
    header[70] = 2;
    header[72] = 8;
    const V planes{0, 255, 255, 0};
    auto analyze = cpv::science::join(header, planes);
    expect(analyze, bw);
    header[344] = 'n';
    header[345] = 'i';
    header[346] = '1';
    auto nii = cpv::science::join(header, planes);
    expect(nii, bw);
    cpv::ScenePlayback stack(std::move(nii));
    if (!stack.finished() || stack.pages() != 2 || stack.page(1).pixels != V{255, 255, 255, 255, 0, 0, 0, 255})
        throw std::runtime_error("NIfTI plane order");
    analyze.pop_back();
    bool failed = false;
    try {
        (void)cpv::decode_image(analyze);
    } catch (const std::runtime_error &) {
        failed = true;
    }
    if (!failed)
        throw std::runtime_error("Accepted an incomplete volume");
    expect(text("NRRD0004\ntype: short\ndimension: 2\nsizes: 2 1\nencoding: ASCII\n\n-21 3\n"), bw);
    V mrc(1024);
    put(mrc, 0, 2);
    put(mrc, 4, 1);
    put(mrc, 8, 1);
    put(mrc, 12, 1);
    put(mrc, 208, 0x2050414d);
    mrc[212] = 0x44;
    mrc.insert(mrc.end(), {0, 128, 255, 127});
    expect(mrc, bw);
    auto pds = text("PDS_VERSION_ID = PDS3\nRECORD_BYTES = 256\n^IMAGE = 2\nOBJECT = IMAGE\n"
                    "LINES = 1\nLINE_SAMPLES = 2\nSAMPLE_TYPE = BYTE\nSAMPLE_BITS = 8\nEND_OBJECT = IMAGE\nEND\n");
    pds.resize(256, 32);
    pds.insert(pds.end(), {0, 255});
    expect(pds, bw);
    V dicom(128);
    dicom.insert(dicom.end(), {'D', 'I', 'C', 'M'});
    auto element = [&](unsigned group, unsigned tag, V value) {
        unsigned n = unsigned(dicom.size());
        dicom.resize(n + 8);
        put(dicom, n, group | (tag << 16));
        put(dicom, n + 4, unsigned(value.size()));
        dicom.insert(dicom.end(), value.begin(), value.end());
    };
    element(40, 4, text("MONOCHROME1 "));
    element(40, 16, {1, 0});
    element(40, 17, {2, 0});
    element(40, 256, {16, 0});
    element(40, 257, {12, 0});
    element(40, 259, {1, 0});
    element(40, 0x1050, text("0 "));
    element(40, 0x1051, text("10"));
    element(0x7fe0, 0x10, {6, 0, 250, 15});
    expect(dicom, bw);
    // Encapsulated uncompressed frames, empty BOT and 64-bit extended offsets.
    dicom.resize(132);
    auto vr=[&](unsigned group,unsigned tag,const char *kind,V data,bool wide=false){
        unsigned at=unsigned(dicom.size());
        element(group,tag,{});
        dicom[at+4]=std::uint8_t(kind[0]);dicom[at+5]=std::uint8_t(kind[1]);
        if (wide) {
            dicom.resize(at+12);
            put(dicom,at+8,unsigned(data.size()));
        } else dicom[at+6]=std::uint8_t(data.size());
        dicom.insert(dicom.end(),data.begin(),data.end());
    };
    auto uid=text("1.2.840.10008.1.2.1.98");
    if (uid.size()&1) uid.push_back(0);
    vr(2,16,"UI",uid);
    vr(40,4,"CS",text("MONOCHROME2 "));
    vr(40,8,"IS",text("2 "));
    vr(40,16,"US",{1,0});vr(40,17,"US",{2,0});vr(40,256,"US",{8,0});
    V offsets(16);put(offsets,8,10);
    vr(0x7fe0,1,"OV",offsets,true);
    vr(0x7fe0,16,"OB",{},true);
    put(dicom,unsigned(dicom.size()-4),0xffffffff);
    element(65534,0xe000,{});element(65534,0xe000,{0,255});element(65534,0xe000,{255,0});
    element(65534,0xe0dd,{});
    expect(dicom,bw);
    auto frames=cpv::parse_scene(dicom);
    if(frames.pages!=2 || frames.draw(1,0).pixels[0]!=255)throw std::runtime_error("DICOM extended offsets");
    V fits;
    auto unit = [&](std::initializer_list<const char *> cards) {
        for (auto c : cards) {
            auto b = text(c);
            b.resize(80, 32);
            fits.insert(fits.end(), b.begin(), b.end());
        }
        fits.resize((fits.size() + 2879) / 2880 * 2880, 32);
    };
    unit({"SIMPLE  = T", "BITPIX  = 8", "NAXIS   = 0", "END"});
    unit({"XTENSION= 'IMAGE   '", "BITPIX  = 8", "NAXIS   = 2", "NAXIS1  = 2", "NAXIS2  = 1", "END"});
    fits.insert(fits.end(), {2, 6});
    expect(fits, bw);
    fits.clear();
    unit({"SIMPLE  = T", "BITPIX  = 8", "NAXIS   = 0", "END"});
    unit({"XTENSION= 'BINTABLE'", "BITPIX  = 8", "NAXIS   = 2", "NAXIS1  = 8", "NAXIS2  = 1",
          "PCOUNT  = 4", "GCOUNT  = 1", "TTYPE1  = 'COMPRESSED_DATA'", "TFORM1  = '1PB'",
          "ZIMAGE  = T", "ZBITPIX = 16", "ZNAXIS  = 2", "ZNAXIS1 = 2", "ZNAXIS2 = 1",
          "ZCMPTYPE= 'RICE_1'", "ZVAL2   = 2", "END"});
    // One heap descriptor and a Rice tile with seed 2 and deltas 0, +4.
    fits.insert(fits.end(), {0, 0, 0, 4, 0, 0, 0, 0, 0, 2, 0x18, 0x04});
    expect(fits, bw);
    V alpha(128);
    put(alpha, 0, 0x20534444);
    put(alpha, 4, 124);
    put(alpha, 12, 1);
    put(alpha, 16, 2);
    put(alpha, 76, 32);
    put(alpha, 80, 2);
    put(alpha, 88, 8);
    put(alpha, 104, 255);
    alpha.insert(alpha.end(), {0, 255});
    expect(alpha, bw);
}

void viewport_checks() {
    using namespace cpv::viewport;
    using namespace std::chrono_literals;
    auto require = [](bool ok) {
        if (!ok)
            throw std::runtime_error("Viewport check failed");
    };
    cpv::SvgPage source{R"SVG(<svg width="128" height="96" viewBox="0 0 128 96"><defs>
<clipPath id="k"><rect x="4" y="4" width="101" height="82"/></clipPath>
<linearGradient id="g"><stop offset="0" stop-color="red"/><stop offset="1" stop-color="blue"/></linearGradient></defs>
<rect width="128" height="96" fill="white"/><g clip-path="url(#k)" opacity="0.8">
<path d="M0 13H127V94H0Z" fill="url(#g)"/><path d="M0 47.75H127V48H0Z" fill="black"/>
<circle cx="64" cy="48" r="26" fill="green"/></g></svg>)SVG"};
    auto full = source.draw();
    for (unsigned turn = 0; turn < 4; ++turn) {
        cpv::SvgViewport view{512, 384, 0, 0, 512, 384};
        auto expected = orient(source.draw(0, &view), turn);
        auto bitmap = orient(raster_region(full, view, {}), turn);
        auto check = [&](const cpv::Image &image, const cpv::Image &ref, Tile t) {
            require(image.width == t.w && image.height == t.h);
            for (U y = 0; y < t.h; y++)
                for (U j = 0; j < 4 * t.w; j++) {
                    auto diff =
                        int(image.pixels[y * 4 * t.w + j]) - int(ref.pixels[((y + t.y) * ref.width + t.x) * 4 + j]);
                    if (std::abs(diff) > 1)
                        throw std::runtime_error("Visible crop disagrees with full page");
                }
        };
        View key{1, 0, turn, 144, expected.width, expected.height, false};
        auto tiles = visible(key, 0, 0, key.width, key.height, 5, 6, 107);
        require(!tiles.empty() && tiles.front().x == 0 && tiles.front().y == 0);
        for (auto t : tiles) {
            check(orient(vector_region(source, t.region(), {}), turn), expected, t);
            check(orient(raster_region(full, t.region(), {}), turn), bitmap, t);
        }
    }
    // An enormous virtual page must still fit into one small region.
    auto small = vector_region(source, {65536, 49152, 32512, 24576, 128, 128}, {});
    require(small.pixels.size() == 65536);
    std::atomic<bool> started{}, done{};
    std::atomic<int> notices{};
    Queue queue;
    auto until = [&](auto condition) {
        auto end = std::chrono::steady_clock::now() + 5s;
        while (!condition() && std::chrono::steady_clock::now() < end)
            std::this_thread::sleep_for(1ms);
        require(condition());
    };
    Tile key{{1, 0, 0, 96, 128, 96, false}, 0, 0, 128, 96};
    auto notify = [&] { ++notices; };
    auto render = [&](Tile t, std::stop_token stop) {
        if (t.view.source == 1) {
            started = true;
            while (!stop.stop_requested())
                std::this_thread::sleep_for(1ms);
        } else
            done = true;
        return full;
    };
    require(queue.request({key}, render, notify).empty());
    until([&] { return started.load(); });
    key.view.source++;
    require(queue.request({key}, render, notify).empty());
    until([&] { return done.load() && notices.load() == 1; });
    auto ready = queue.request({key}, render, notify);
    require(ready.size() == 1 && ready[0].key == key && ready[0].image->pixels == full.pixels);
    require(queue.request({key}, render, notify).at(0).image == ready[0].image);
    queue.suspend();
    require(queue.request({key},render,notify).at(0).image==ready[0].image);
    queue.clear();
    PageHistory history;
    auto page=std::make_shared<cpv::SvgPage>();
    auto expected=full.pixels.data();
    history.remember({1,std::move(full),page});
    require(!history.take(0).bytes);
    auto hit=history.take(1);
    require(hit.page==page && hit.overview.pixels.data()==expected && !history.take(1).bytes);
    for(unsigned i=0;i<4;++i) history.remember({i,hit.overview});
    require(!history.take(0).bytes && history.take(1).bytes);
    page->assets.bytes=64u<<20;
    history.remember({5,hit.overview,page});
    require(!history.take(5).bytes);
}
void ht_checks() {
    // Independently encoded HTJ2K 5x5 ramp, including odd-edge quads.
    V ht{
        255,79,255,81,0,41,64,0,0,0,0,5,0,0,0,5,0,0,
        0,0,0,0,0,0,0,0,0,5,0,0,0,5,0,0,0,0,
        0,0,0,0,0,1,7,1,1,255,80,0,8,0,2,0,0,0,
        1,255,82,0,12,0,2,0,1,0,1,4,4,64,1,255,92,0,
        7,32,72,72,72,72,255,100,0,23,0,1,79,112,101,110,74,80,
        72,32,86,101,114,32,48,46,51,51,46,48,46,255,144,0,10,0,
        0,0,0,0,35,0,1,255,147,192,45,16,237,92,178,82,98,224,
        113,128,0,65,11,204,0,1,120,185,0,0,255,217,
    };
    V ramp;
    for(unsigned i=1;i<=25;++i){
        auto v=std::uint8_t(9*i);
        ramp.insert(ramp.end(),{v,v,v,255});
    }
    expect(ht,ramp);
    auto boxed=V{0,0,0,12,106,80,32,32,13,10,135,10,0,0,0,20,102,116,121,112,
                 106,112,104,32,0,0,0,0,106,112,104,32,0,0,0,0,106,112,50,99};
    boxed.insert(boxed.end(),ht.begin(),ht.end());
    expect(boxed,ramp);
}
void document_checks() {

    {
        auto book=text("\xEF\xBB\xBF<?xml version='1.0'?><FictionBook><body><section><title><p>"
                       "\xD0\xA2\xD0\xB5\xD1\x81\xD1\x82</p></title><p>ABC 123</p>"
                       "<image xlink:href='https://invalid.example/ignored'/></section></body></FictionBook>");
        auto thumb=cpv::decode_thumbnail(book,64);
        cpv::ScenePlayback player(book);
        if(thumb.info.format!="FB2"||thumb.bitmap.height!=64||player.pages()!=1||
           player.image().width!=900||std::ranges::all_of(player.image().pixels,[](auto c){return c==255;}))
            throw std::runtime_error("FictionBook preview");
    }
    // A constant grayscale IW44 background at half resolution, rotated clockwise.
    auto page = text("AT&TFORM");
    page.insert(page.end(),
                {0,  0, 0,  40, 'D', 'J', 'V', 'U', 'I', 'N', 'F', 'O', 0, 0,  0,   10, 0, 16, 0, 10, 24, 0,
                 44, 1, 22, 5,  'B', 'G', '4', '4', 0,   0,   0,   10,  0, 10, 129, 2,  0, 8,  0, 5,  0,  255});
    auto scan = cpv::decode_image(page);
    auto icon = cpv::decode_thumbnail(page, 8).bitmap;
    if (scan.width != 10 || scan.height != 16 || icon.width != 5 || icon.height != 8 || scan.pixels[0] != 127 ||
        scan.pixels[3] != 255 || icon.pixels[0] != 127)
        throw std::runtime_error("DjVu page orientation or background");
    auto pdf = text(R"(%PDF-1.5
1 0 obj <</Type/Catalog/Pages 2 0 R>>endobj
2 0 obj <</Type/Pages/Kids[3 0 R 4 0 R]/MediaBox[0 0 8 5]>>endobj
3 0 obj <</Type/Page/Contents 5 0 R>>endobj
4 0 obj <</Type/Page/Contents 6 0 R>>endobj
5 0 obj <</Filter /ASCIIHexDecode>>stream
312030203020726720302030203820352072652066>
endstream
endobj
6 0 obj <<>>stream
0 0 1 rg 0 0 8 5 re f
endstream
endobj
%%EOF)");
    auto verify = [](const auto &im, unsigned w, unsigned h, unsigned channel) {
        if (im.width != w || im.height != h || im.pixels.at((w * (h / 2) + w / 2) * 4 + channel) != 255 ||
            im.pixels.at((w * (h / 2) + w / 2) * 4 + 1) != 0)
            throw std::runtime_error("Page dimensions or fill");
    };
    verify(cpv::decode_thumbnail(pdf, 8).bitmap, 8, 5, 2);
    cpv::ScenePlayback p(std::move(pdf));
    if (!p.finished() || !p.preview() || p.pages() != 2 || p.advance())
        throw std::runtime_error("Document playback");
    verify(p.image(), 16, 10, 2);
    verify(p.page(1), 16, 10, 0);
    // A final LF inside Flate is not part of the grayscale scan.
    for(auto end:{"","\n","\r","\r\n","!"}){
        auto data=cpv::deflate::encode_zlib(text(std::string("\x58")+end));
        auto scan=text("%PDF-1.6\n1 0 obj <</Type/Catalog/Pages 2 0 R>>endobj\n"
                       "2 0 obj <</Type/Pages/Kids[3 0 R]/MediaBox[0 0 8 5]>>endobj\n"
                       "3 0 obj <</Type/Page/Contents 4 0 R/Resources<</XObject<</Im 5 0 R>>>>>>endobj\n"
                       "4 0 obj <<>>stream\n8 0 0 5 0 0 cm /Im Do\nendstream\nendobj\n"
                       "5 0 obj <</Type/XObject/Subtype/Image/ColorSpace/DeviceGray/Width 1/Height 1"
                       "/BitsPerComponent 8/Filter/FlateDecode/Length "+std::to_string(data.size())+">>stream\n");
        scan.insert(scan.end(),data.begin(),data.end());
        auto tail=text("\nendstream\nendobj\n%%EOF");
        scan.insert(scan.end(),tail.begin(),tail.end());
        V pixels;
        try{pixels=cpv::decode_image(scan).pixels;}catch(const std::runtime_error&){}
        if(*end=='!'?!pixels.empty():pixels.size()!=640||pixels[352]!=88)
            throw std::runtime_error("Grayscale Flate sample count");
    }
    // Some print drivers count the final EOL as part of a stream.
    auto payload = cpv::deflate::encode_zlib(text("0 0 1 rg 0 0 8 5 re f"));
    auto padded = text("%PDF-1.6\n1 0 obj <</Type/Catalog/Pages 2 0 R>>endobj\n"
                       "2 0 obj <</Type/Pages/Kids[3 0 R 4 0 R 5 0 R]/MediaBox[0 0 8 5]>>endobj\n"
                       "3 0 obj <</Type/Page/Contents 6 0 R>>endobj\n"
                       "4 0 obj <</Type/Page>>endobj\n"
                       "5 0 obj <</Type/Page/Contents 6 0 R>>endobj\n"
                       "6 0 obj <</Filter/FlateDecode/Length "+std::to_string(payload.size()+2)+">>stream\n");
    padded.insert(padded.end(),payload.begin(),payload.end());
    auto tail=text("\r\nendstream\nendobj\n%%EOF");
    padded.insert(padded.end(),tail.begin(),tail.end());
    cpv::ScenePlayback paddedBook(padded);
    verify(paddedBook.image(),16,10,0);
    if(paddedBook.pages()!=3 || paddedBook.page(1).pixels.at(1)!=255)throw std::runtime_error("Blank page navigation");
    verify(paddedBook.page(2),16,10,0);
    verify(cpv::decode_thumbnail(padded,8).bitmap,8,5,0);
    for(auto offset:{0u,2u}){
        auto broken=padded;
        broken[broken.size()-tail.size()-offset]^=1;
        try{cpv::ScenePlayback invalid(broken);}
        catch(const std::runtime_error&){continue;}
        throw std::runtime_error("PDF invalid EOL or checksum accepted");
    }
    auto comment = text(R"(%PDF-1.5
1 0 obj <</Type/Catalog/Pages 2 0 R>>endobj
2 0 obj <</Type/Pages/Kids[3 0 R]/MediaBox[0 0 8 5]>>endobj
3 0 obj <</Type/Page/Annots[5 0 R 6 0 R]/Contents 4 0 R>>endobj
4 0 obj <<>>stream
q 0 0 8 5 re W n Q
endstream
endobj
5 0 obj <</Type/Annot/Rect[2 1 6 4]/AP<</N 7 0 R>>>>endobj
6 0 obj <</Type/Annot/Rect[0 0 8 5]/F 2/AP<</N 7 0 R>>>>endobj
7 0 obj <</Subtype/Form/BBox[20 10 22 13]/Matrix[1 0 0 1 -20 -10]>>stream
1 0 0 rg 20 10 2 3 re f
endstream
endobj
%%EOF)");
    auto annotation = cpv::decode_image(comment);
    verify(annotation, 16, 10, 2);
    if (annotation.pixels.at(1) != 255)
        throw std::runtime_error("Hidden annotation rendered");
    verify(cpv::decode_thumbnail(comment, 8).bitmap, 8, 5, 2);
    verify(cpv::decode_image(text("%!PS-Adobe-3.0 EPSF-3.0\n%%BoundingBox: 0 0 8 5\n0 0 moveto "
                                  "(outline) false charpath clip newpath 1 0 0 setrgbcolor 0 0 8 5 rectfill\n")),
           16, 10, 2);
    // Two glyphs, sparse CID 300 -> GID 1, FDSelect format 0, 500-unit square.
    auto cid = text(R"(%PDF-1.6
1 0 obj <</Type/Catalog/Pages 2 0 R>>endobj
2 0 obj <</Type/Pages/Kids[3 0 R]/MediaBox[0 0 20 10]>>endobj
3 0 obj <</Type/Page/Contents 4 0 R/Resources<</Font<</F 5 0 R>>>>/Annots[9 0 R]>>endobj
4 0 obj <<>>stream
BT /F 10 Tf 1 0 0 rg <012C012C> Tj ET
endstream
endobj
5 0 obj <</Subtype/Type0/Encoding/Identity#2DH/DescendantFonts[6 0 R]>>endobj
6 0 obj <</Subtype/CIDFontType0/FontDescriptor<</FontFile3 7 0 R>>/W[300[800]]>>endobj
7 0 obj <</Subtype/CIDFontType0C/Filter/ASCIIHexDecode>>stream
0100040100010101024100010101108b8b8b0c1ead0fb011c50c25c80c240000000000012c0002010102100e8b8b15f8888b8bf888fc888b050e0000000001010101>
endstream
endobj
8 0 obj <</Subtype/Form/BBox[0 0 1 1]/Length 0/Filter/FlateDecode>>stream
endstream
endobj
9 0 obj <</Rect[0 0 1 1]/AP<</N 8 0 R>>>>endobj
%%EOF)");
    auto checkCid = [](const auto &im) {
        auto sample = [&](unsigned x) { return im.pixels.at((im.width*(im.height*3/4)+x*im.width/20)*4+1); };
        if (sample(2) || sample(10) || sample(6)!=255 || sample(16)!=255)
            throw std::runtime_error("CID charset or PDF width");
    };
    checkCid(cpv::decode_image(cid));
    checkCid(cpv::decode_thumbnail(cid,20).bitmap);
    std::string custom(cid.begin(),cid.end());
    custom.replace(custom.find("Identity#2DH")-1,13," 10 0 R");
    custom.replace(custom.find("012C012C"),8,"228022");
    custom.insert(custom.find("%%EOF"),R"(10 0 obj <<>>stream
2 begincodespacerange <00> <7f> <8000> <ffff> endcodespacerange
1 begincidchar <22> 300 endcidchar
1 begincidrange <8022> <8023> 300 endcidrange
endstream
endobj
)");
    checkCid(cpv::decode_image(text(custom)));
    checkCid(cpv::decode_thumbnail(text(custom),20).bitmap);
    auto recover=text(R"(%PDF-1.6
1 0 obj <</Type/Catalog/Pages 2 0 R>>endobj
2 0 obj <</Type/Pages/Kids[3 0 R 20 0 R 7 0 R 2 0 R]/MediaBox[0 0 100 20]>>endobj
3 0 obj <</Type/Page/Contents[19 0 R 4 0 R]/Resources<</Font<</F 5 0 R>>>>>>endobj
4 0 obj <<>>stream
BT /F 10 Tf <01020304> Tj ET
endstream
endobj
5 0 obj <</Subtype/TrueType/ToUnicode 6 0 R>>endobj
6 0 obj <<>>stream
1 beginbfchar <01> <0416> endbfchar
2 beginbfrange <02> <03> [<00660069> <D83DDE00>] <04> <05> <0410> endbfrange
endstream
endobj
7 0 obj <</Type/Page/Contents 8 0 R/Resources<</XObject<</I 9 0 R>>>>>>endobj
8 0 obj <<>>stream
100 0 0 20 0 0 cm /I Do
endstream
endobj
9 0 obj <</Subtype/Image/Width 2/Height 1/ColorSpace/DeviceRGB/BitsPerComponent 16/Filter/ASCIIHexDecode/SMask 10 0 R>>stream
ffff000000000000ffff0000>
endstream
endobj
10 0 obj <</Subtype/Image/Width 2/Height 1/ColorSpace/DeviceGray/BitsPerComponent 4/Filter/ASCIIHexDecode>>stream
f0>
endstream
endobj
%%EOF)");
    std::string lostCover(recover.begin(),recover.end());
    lostCover.replace(lostCover.find("3 0 R 20 0 R"),12,"20 0 R 3 0 R");
    cpv::ScenePlayback skip(text(lostCover));
    if(skip.index()!=1 || skip.pages()!=3 || !cpv::decode_thumbnail(text(lostCover),32).bitmap.width)
        throw std::runtime_error("Cover recovery changed page numbers");
    cpv::ScenePlayback damaged(std::move(recover));
    auto recoveredPage=damaged.take_page();
    if (damaged.pages()!=3 || !recoveredPage ||
        recoveredPage->markup.find("\xd0\x96" "fi" "\xf0\x9f\x98\x80\xd0\x90")==std::string::npos)
        throw std::runtime_error("CMap Unicode or partial page");
    bool missing=false;
    try { (void)damaged.page(1); } catch(const std::runtime_error &) { missing=true; }
    auto last=damaged.page(2,&recoveredPage);
    if (!missing || last.pixels[1]!=0 || last.pixels[2]!=255 || last.pixels[4*(last.width-1)+1]!=255 ||
        damaged.page(0).pixels!=damaged.image().pixels)
        throw std::runtime_error("PDF packed soft mask or recovery");
    auto multi=package({{"[Content_Types].xml",text("<Types/>")},
        {"book.fdseq",text("<FixedDocumentSequence><DocumentReference Source='b.fdoc'/><DocumentReference Source='a.fdoc'/></FixedDocumentSequence>")},
        {"a.fdoc",text("<FixedDocument><PageContent Source='1.fpage'/></FixedDocument>")},
        {"b.fdoc",text("<FixedDocument><PageContent Source='2.fpage'/></FixedDocument>")},
        {"1.fpage",text("<FixedPage Width='5' Height='5'><Path Fill='#ff0000' Data='M0 0H5V5H0Z'/></FixedPage>")},
        {"2.fpage/[0].piece",text("<FixedPage Width='8' Height='5'><Path Fill='#ff0000' ")},
        {"2.fpage/[1].last.piece",text("Data='M0 0H8V5H0Z'/></FixedPage>")}});
    cpv::ScenePlayback ordered(multi);
    if (ordered.pages()!=2 || ordered.image().width!=8 || ordered.page(1).width!=5)
        throw std::runtime_error("XPS document sequence or fragment order");
    auto group = cpv::decode_image(text("<svg width='4' height='2'><g opacity='0.5'>"
        "<rect width='3' height='2'/><rect x='1' width='3' height='2'/></g></svg>"));
    if (group.pixels[3]!=128 || group.pixels[7]!=128)
        throw std::runtime_error("SVG group alpha applied twice");
    auto eps = cpv::decode_image(text("%!PS-Adobe-3.0 EPSF-3.0\n%%BoundingBox: 0 0 8 5\n"
        "0 0 4 5 rectclip 0.5 .setopacityalpha 1 0 0 setrgbcolor 0 0 8 5 rectfill\n"));
    if (eps.pixels[0]<125 || eps.pixels[0]>130 || eps.pixels[4*14]!=255)
        throw std::runtime_error("EPS opacity or rectangular clip");
    cpv::ScenePlayback stamps(text(R"(%PDF-1.5
1 0 obj <</Type/Catalog/Pages 2 0 R>>endobj
2 0 obj <</Type/Pages/Kids[3 0 R]/MediaBox[0 0 8 4]>>endobj
3 0 obj <</Type/Page/Contents 4 0 R/Resources<</XObject<</Im 5 0 R>>>>>>endobj
4 0 obj <<>>stream
q 1 0 0 rg 4 0 0 4 0 0 cm /Im Do Q
q 0 0 1 rg 4 0 0 4 4 0 cm /Im Do Q
endstream
endobj
5 0 obj <</Subtype/Image/Width 1/Height 1/ImageMask true/Filter[/ASCIIHexDecode]>>stream
00>
endstream
endobj
%%EOF)"));
    auto const& stamp = stamps.image();
    if (stamp.pixels[2]!=255 || stamp.pixels[0]!=0 || stamp.pixels[60]!=255 ||
        stamp.pixels[62]!=0 || stamps.take_page()->assets.decoded.size()!=1)
        throw std::runtime_error("Shared stencil tint");
    // Deliberately small RFC 1950 window. PDF still requires an exact
    // checksum and valid in-buffer history.
    V historyInput(1024);
    for (unsigned i=0;i<512;i++) historyInput[i]=historyInput[512+i]=std::uint8_t((i*31)^(i>>2));
    auto compressed = cpv::deflate::encode_zlib(historyInput);
    compressed[0]=8;
    compressed[1]=29;
    if (cpv::deflate::inflate_pdf_stream(compressed,historyInput.size())!=historyInput)
        throw std::runtime_error("PDF zlib window");
    compressed.back() ^= 1;
    bool rejected=false;
    try {(void)cpv::deflate::inflate_pdf_stream(compressed,historyInput.size());}
    catch (const std::runtime_error&) {rejected=true;}
    if (!rejected) throw std::runtime_error("PDF checksum");
    auto softMask = text(R"(%PDF-1.6
1 0 obj <</Type/Catalog/Pages 2 0 R>>endobj
2 0 obj <</Type/Pages/Kids[3 0 R]/MediaBox[0 0 8 4]>>endobj
3 0 obj <</Type/Page/Contents 4 0 R/Resources<</XObject<</Im 5 0 R>>>>>>endobj
4 0 obj <<>>stream
8 0 0 4 0 0 cm /Im Do
endstream
endobj
5 0 obj <</Subtype/Image/Width 4/Height 1/ColorSpace/DeviceGray/BitsPerComponent 8/SMask 6 0 R/Filter/ASCIIHexDecode>>stream
00000000>
endstream
endobj
6 0 obj <</Subtype/Image/Width 2/Height 1/ColorSpace/DeviceGray/BitsPerComponent 8/Filter/ASCIIHexDecode
/DecodeParms<</Predictor 15/Columns 2>>>>stream
0100FF>
endstream
endobj
%%EOF)");
    auto masked = cpv::decode_image(softMask);
    if (masked.pixels[0]!=255 || masked.pixels[60]!=0) throw std::runtime_error("PDF predictor soft mask");
    auto axial = cpv::decode_image(text(R"(%PDF-1.6
1 0 obj <</Type/Catalog/Pages 2 0 R>>endobj
2 0 obj <</Type/Pages/Kids[3 0 R]/MediaBox[0 0 8 4]>>endobj
3 0 obj <</Type/Page/Contents 4 0 R/Resources<</Shading<</S 5 0 R>>>>>>endobj
4 0 obj <<>>stream
0 0 8 4 re W n /S sh
endstream
endobj
5 0 obj <</ShadingType 2/Coords[0 0 8 0]/ColorSpace/DeviceRGB/Extend[true true]
/Function<</FunctionType 2/Domain[0 1]/C0[1 0 0]/C1[0 0 1]/N 1>>>>endobj
%%EOF)"));
    if (axial.pixels[2]<230 || axial.pixels[60]<230 || axial.pixels[1])
        throw std::runtime_error("PDF axial shading");
    auto display = p.take_page();
    if (!display)
        throw std::runtime_error("Missing PDF display list");
    verify(cpv::viewport::vector_region(*display, {160, 100, 23, 48, 17, 19}, {}), 17, 19, 2);
    (void)p.page(1, &display);
    verify(cpv::viewport::vector_region(*display, {160, 100, 23, 48, 17, 19}, {}), 17, 19, 0);
    cpv::ScenePlayback layers(text(R"(%PDF-1.5
1 0 obj <</Type/Catalog/Pages 2 0 R>>endobj
2 0 obj <</Type/Pages/Kids[3 0 R]/MediaBox[0 0 8 4]>>endobj
3 0 obj <</Type/Page/Contents 4 0 R/Resources<</XObject<</Im 5 0 R>>/ExtGState<</Half<</ca 0.5>>>>>>>>endobj
4 0 obj <<>>stream
q 8 0 0 4 0 0 cm /Im Do Q
q 4 0 2 4 re W n /Half gs 1 0 0 rg 0 0 8 4 re f Q
endstream
endobj
5 0 obj <</Type/XObject/Subtype/Image/Width 8/Height 4/ColorSpace/DeviceGray/BitsPerComponent 1/Filter /ASCIIHexDecode>>stream
0F0F0F0F>
endstream
endobj
%%EOF)"));
    auto pixels = layers.take_page();
    if (!pixels || pixels->assets.decoded.size() != 1)
        throw std::runtime_error("Missing bilevel scan");
    auto detail = cpv::viewport::vector_region(*pixels, {256, 128, 0, 0, 256, 128}, {});
    auto green = [&](unsigned x) { return detail.pixels[(64 * 256 + x) * 4 + 1]; };
    if (green(16) != 0 || green(235) != 255 || green(163) < 125 || green(163) > 130)
        throw std::runtime_error("Scan, clipping or transparency mismatch");
    auto fixed =
        package({{"[Content_Types].xml", text("<Types/>")}, {"a.fpage", text(R"(<FixedPage Width="16" Height="8">
<Canvas Clip="M0 0 H8 V8 H0Z" Opacity="0.5"><Path Fill="#ff0000" Data="M0 0 H16 V8 H0Z"/></Canvas></FixedPage>)")}});
    auto fixedPage = cpv::decode_image(fixed);
    if (fixedPage.pixels[4 * 3] < 125 || fixedPage.pixels[4 * 3] > 130 || fixedPage.pixels[4 * 12] != 255)
        throw std::runtime_error("XPS clipping or opacity");
    verify(cpv::decode_image(text("%!PS-Adobe-3.0 EPSF-3.0\n%%BoundingBox: 0 0 8 5\n/box {rectfill} bind "
                                  "def\n%%EndProlog\n1 0 0 setrgbcolor 0 0 8 5 box\n")),
           16, 10, 2);
    auto x = package(
        {{"[Content_Types].xml", text("<Types/>")},
         {"a.fpage",
          text(R"(<FixedPage Width="8" Height="5"><Path Fill="#ff0000" Data="M0 0 L8 0 8 5 0 5Z"/></FixedPage>)")}});
    verify(cpv::decode_image(x), 8, 5, 2);
    V a(58);
    a[0] = 'B';
    a[1] = 'M';
    put(a, 2, 58);
    put(a, 10, 54);
    put(a, 14, 40);
    put(a, 18, 1);
    put(a, 22, 1);
    put(a, 26, 1 + (24 << 16));
    a[56] = 255;
    V b = a;
    std::swap(b[54], b[56]);
    auto cbz = package({{"10.bmp", b}, {"2.bmp", a}});
    cpv::ScenePlayback book(cbz);
    if (book.pages() != 2 || book.preview())
        throw std::runtime_error("Comic pages");
    verify(book.image(), 1, 1, 2);
    verify(book.page(1), 1, 1, 0);
    cbz.resize(cbz.size() - 12);
    try {
        (void)cpv::decode_image(cbz);
    } catch (const std::runtime_error &) {
        return;
    }
    throw std::runtime_error("Truncated comic accepted");
}
void texture_checks() {
    const V red{0, 0, 255, 255};
    auto reject = [](const V &v) {
        try {
            (void)cpv::decode_extra(v);
        } catch (const std::runtime_error &) {
            return;
        }
        throw std::runtime_error("Bad texture accepted");
    };
    V astc{19,  171, 161, 92,  4,   4,   1,   1,   0,   0,   1, 0, 0, 1, 0,   0,
           252, 253, 255, 255, 255, 255, 255, 255, 255, 255, 0, 0, 0, 0, 255, 255};
    expect(astc, red);
    astc.pop_back();
    reject(astc);
    V pkm = text("PKM 10");
    pkm.insert(pkm.end(), {0, 0, 0, 4, 0, 4, 0, 1, 0, 1, 0xff, 0, 0, 0, 0xff, 0xff, 0, 0});
    expect(pkm, {0, 0, 253, 255});
    // ETC2 planar and H modes, with distinct blue high bits.
    pkm[4] = '2';
    pkm[7] = 1;
    put(pkm, 16, 0x9ef94bda);
    put(pkm, 20, 0x374ebE5a);
    expect(pkm, {239, 74, 182, 255});
    put(pkm, 16, 0x833bfa03);
    put(pkm, 20, 0x30aeb4e5);
    expect(pkm, {215, 130, 11, 255});
    V pvr(56);
    put(pvr, 0, 0x03525650);
    put(pvr, 8, 0x61626772);
    put(pvr, 12, 0x08080808);
    for (auto i : {24, 28, 32, 36, 40, 44})
        put(pvr, i, 1);
    put(pvr, 52, 0xff0000ff);
    expect(pvr, red);
    V vtf(68);
    put(vtf, 0, 0x465456);
    put(vtf, 4, 7);
    put(vtf, 8, 1);
    put(vtf, 12, 64);
    put(vtf, 16, 65537);
    put(vtf, 24, 1);
    vtf[56] = 1;
    put(vtf, 64, 0xff0000ff);
    expect(vtf, red);
    V blp(152);
    put(blp, 0, 0x32504c42);
    put(blp, 4, 1);
    put(blp, 8, 3);
    put(blp, 12, 1);
    put(blp, 16, 1);
    put(blp, 20, 148);
    put(blp, 84, 4);
    put(blp, 148, 0xffff0000);
    expect(blp, red);
    put(blp, 20, 0xfffffff0);
    reject(blp);
    V ktx{171, 75, 84, 88, 32, 49, 49, 187, 13, 10, 26, 10};
    ktx.resize(72);
    put(ktx, 12, 0x04030201);
    put(ktx, 16, 0x1401);
    put(ktx, 20, 1);
    put(ktx, 24, 6408);
    put(ktx, 28, 0x8058);
    put(ktx, 32, 6408);
    for (auto i : {36, 40, 52, 56})
        put(ktx, i, 1);
    put(ktx, 64, 4);
    put(ktx, 68, 0xff0000ff);
    expect(ktx, red);
    V k2{171, 75, 84, 88, 32, 50, 48, 187, 13, 10, 26, 10};
    k2.resize(196);
    put(k2, 12, 37);
    put(k2, 16, 1);
    put(k2, 20, 16);
    put(k2, 24, 16);
    put(k2, 36, 1);
    put(k2, 40, 1);
    put(k2, 44, 2);
    put(k2, 48, 104);
    put(k2, 52, 92);
    put(k2, 80, 196);
    put(k2, 88, 25);
    put(k2, 96, 1024);
    k2[116] = 1;
    k2.insert(k2.end(), {40, 181, 47, 253, 100, 0,   3,  93, 0,  0,   32,  255, 0,
                         0,  255, 1,  0,   249, 175, 28, 17, 58, 133, 111, 26});
    V plane;
    for (int i = 0; i < 256; i++)
        plane.insert(plane.end(), red.begin(), red.end());
    expect(k2, plane);
    k2.back() ^= 1;
    reject(k2);
    put(k2, 96, 0xffffffffu);
    reject(k2);
    V basis(116);
    put(basis, 0, 0x00134273);
    put(basis, 4, 77);
    put(basis, 8, 39);
    put(basis, 14, 1);
    basis[17] = 1;
    basis[20] = 1;
    put(basis, 65, 77);
    put(basis, 82, 65537);
    put(basis, 86, 65537);
    put(basis, 90, 100);
    put(basis, 94, 16);
    put(basis, 100, 23 + (255 << 5));
    basis[103] = 224;
    basis[104] = 31;
    expect(basis, red);
    basis[20] = 19;
    astc.push_back(255);
    std::copy_n(astc.begin() + 16, 16, basis.begin() + 100);
    expect(basis, red);
    put(basis, 86, 0);
    reject(basis);
    V wal(185);
    wal[0] = 't';
    put(wal, 32, 8);
    put(wal, 36, 8);
    put(wal, 40, 100);
    put(wal, 44, 164);
    put(wal, 48, 180);
    put(wal, 52, 184);
    V black(256);
    for (unsigned i = 3; i < black.size(); i += 4)
        black[i] = 255;
    expect(wal, black);
    V wad(48 + 40 + 85);
    put(wad, 0, 0x32444157);
    put(wad, 4, 1);
    put(wad, 8, 12);
    put(wad, 12, 48);
    put(wad, 16, 125);
    put(wad, 20, 125);
    wad[24] = 68;
    put(wad, 64, 8);
    put(wad, 68, 8);
    put(wad, 72, 40);
    put(wad, 76, 104);
    put(wad, 80, 120);
    put(wad, 84, 124);
    expect(wad, black);
    put(wad, 4, 0xffffffffu);
    reject(wad);
    // Explicit mip colors verify that only the requested surface is fetched.
    V dds(128 + 524288 + 131072 + 32768);
    put(dds, 0, 0x20534444);
    put(dds, 4, 124);
    put(dds, 8, 0x20000);
    put(dds, 12, 1024);
    put(dds, 16, 1024);
    put(dds, 28, 3);
    put(dds, 76, 32);
    put(dds, 80, 4);
    put(dds, 84, 0x31545844);
    for (unsigned i = 128 + 524288 + 131072; i < dds.size(); i += 8)
        put(dds, i, 0xf800);
    struct Input {
        const V &data;
        size_t bytes = 0;
    };
    Input stream{dds};
    auto read = [](void *c, std::uint64_t at, std::span<std::uint8_t> dst) {
        auto &s = *static_cast<Input *>(c);
        if (at > s.data.size() || dst.size() > s.data.size() - at)
            throw std::runtime_error("Unexpected read");
        s.bytes += dst.size();
        std::copy_n(s.data.begin() + at, dst.size(), dst.begin());
    };
    cpv::Image im;
    auto info = cpv::texture_thumbnail({dds.size(), &stream, read}, 256, im);
    if (info.width != 1024 || im.width != 256 || im.height != 256 || im.pixels[2] != 255 ||
        stream.bytes > 36864 || cpv::decode_image(dds).pixels[2] != 0)
        throw std::runtime_error("DDS mip selection");
    // Some writers leave a stale DX10 tag in a plain luminance texture.
    V mono(dds.begin(),dds.begin()+128);
    put(mono,8,0x100f);put(mono,12,1);put(mono,16,2);put(mono,20,2);
    put(mono,28,1);put(mono,80,0x20000);put(mono,84,0x30315844);
    put(mono,88,8);put(mono,92,255);
    mono.insert(mono.end(),{0,255});
    expect(mono,{0,0,0,255,255,255,255,255});
    auto levels=cpv::parse_scene(dds);
    if(levels.pages!=3 || levels.textureLevels!=3 || levels.draw(2,0).pixels!=im.pixels ||
       levels.draw(1,0).width!=512)
        throw std::runtime_error("DDS level navigation");
    V cube(dds.begin(),dds.begin()+128);
    put(cube,12,4);put(cube,16,4);put(cube,28,1);put(cube,112,0xfe00);
    cube.resize(128+6*8);
    put(cube,128+5*8,0xf800);
    auto faces=cpv::parse_scene(cube);
    if(faces.pages!=6 || faces.draw(5,0).pixels[2]!=255 || faces.draw(0,0).pixels[2])
        throw std::runtime_error("DDS cube face navigation");

    // Independent signed and unsigned BC6H vectors for every legal block layout.
    struct BcCase {
        unsigned format, header;
        std::uint64_t hash;
    };
    constexpr BcCase cases[] = {{95, 168, 2548994186273181586ull},  {95, 169, 4920366510873898900ull},
                                {95, 162, 7689888740530196864ull},  {95, 166, 7689888740530196864ull},
                                {95, 170, 7689888740530196864ull},  {95, 174, 8458089314198997388ull},
                                {95, 178, 1899697512659304109ull},  {95, 182, 1899697512659304109ull},
                                {95, 186, 1899697512659304109ull},  {95, 190, 1601799132286953767ull},
                                {95, 163, 10929877957184882073ull}, {95, 167, 7971075087806987736ull},
                                {95, 171, 7689888740530196864ull},  {95, 175, 7689888740530196864ull},
                                {96, 168, 6837944179790941248ull},  {96, 169, 6623143674665029367ull},
                                {96, 162, 11231099557747796592ull}, {96, 166, 11231099557747796592ull},
                                {96, 170, 11231099557747796592ull}, {96, 174, 16548527950289827936ull},
                                {96, 178, 3509933894111415103ull},  {96, 182, 3509933894111415103ull},
                                {96, 186, 3509933894111415103ull},  {96, 190, 1240704099698467514ull},
                                {96, 163, 7674495979810548190ull},  {96, 167, 6765615725945020864ull},
                                {96, 171, 11231099557747796592ull}, {96, 175, 11231099557747796592ull}};
    dds.resize(148);
    put(dds, 8, 0);
    put(dds, 12, 4);
    put(dds, 16, 4);
    put(dds, 28, 1);
    put(dds, 84, 0x30315844);
    put(dds, 132, 3);
    put(dds, 140, 1);
    dds.insert(dds.end(),
               {0, 0x6e, 0x4c, 0x53, 0xdb, 0x4f, 0x7f, 0x98, 0xe5, 0x05, 0xaa, 0x56, 0x4f, 0xef, 0x5c, 0xde});
    for (auto entry : cases) {
        put(dds, 128, entry.format);
        dds[148] = std::uint8_t(entry.header);
        auto image = cpv::decode_image(dds);
        std::uint64_t hash = 0;
        for (auto v : image.pixels)
            hash = hash * 131 + v;
        if (hash != entry.hash || cpv::decode_thumbnail(dds, 2).bitmap.width != 2)
            throw std::runtime_error("BC6H mode mismatch");
    }
}
} // namespace
int main() {
    stage14_checks();
    specialist_checks();
    scientific_checks();
    viewport_checks();
    ht_checks();
    document_checks();
    texture_checks();
    // WBMP pads each row. OTB packs across row boundaries with inverted polarity.
    const V bw{0,0,0,255,255,255,255,255,255,255,255,255,0,0,0,255};
    expect({0,0,2,2,64,128},bw);
    expect({0,2,2,1,144},bw);
    V gray;
    for (unsigned i=0;i<16;i++) {
        auto v=std::uint8_t(17*(i%4)+79*(i/4));
        gray.insert(gray.end(),{v,v,v,255});
    }
    expect({70,76,73,70,49,49,3,3,0,83,8,116,183,40,172,87,4,187,252,193,27,185,123,2,230,175,253,16,53},gray);
    V mac(512);
    for(int i=0;i<720;i++)mac.insert(mac.end(),{185,255});
    auto black=cpv::decode_image(mac);
    if(black.width!=576||black.height!=720||black.pixels[0]||black.pixels.back()!=255)
        throw std::runtime_error("MacPaint PackBits");
    V disc(96*2048+768*512*3/2,0xff);
    std::copy_n("PCD_IPI",7,disc.begin()+2048);
    disc[0xe02]=1;
    auto photo=cpv::decode_image(disc);
    disc.resize(4*2048+192*128*3/2);
    auto discThumb=cpv::decode_thumbnail(disc,128);
    if(photo.width!=512||photo.height!=768||discThumb.bitmap.width!=85||discThumb.bitmap.height!=128)
        throw std::runtime_error("Photo CD rotation or level selection");
    V red{0, 0, 255, 255}, white{255, 255, 255, 255};
    expect(text("! XPM2\n1 1 1 2\naa c #f00\naa\n"), red);
    expect(text(R"(/* XPM */
static char *pic[] = {
"2 1 2 1",
"  c None",
". c blue",
" ."};)"),
           V{0, 0, 0, 0, 255, 0, 0, 255});
    expect(text(R"(<svg viewBox='0 0 1 1'><rect width='1' height='1' fill='red'/></svg>)"), red);
    expect(text(R"svg(<svg viewBox="0 0 2 1"><g transform="translate(1 0)" style="fill:#ff0000">
               <path d="M0,0 h1v1H0Z"/></g></svg>)svg"),
           {0, 0, 0, 0, 0, 0, 255, 255});
    expect(text("<svg width='1' height='1'><image width='1' height='1' href='data:image/png;base64,"
                "iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAIAAACQd1PeAAAADElEQVR4nGP4z8AAAAMBAQDJ/"
                "pLvAAAAAElFTkSuQmCC'/></svg>"),
           red);
    expect(text("<svg width='2' height='1'><defs><mask id='m'><rect width='2' height='1' fill='white'/>"
                "<rect width='1' height='1'/></mask></defs><g mask='url(#m)'><rect width='2' height='1' fill='red'/></g></svg>"),
           {0,0,0,0,0,0,255,255});
    expect(text("<svg width='2' height='1'><mask id='z' mask-type='alpha'><rect width='1' height='1' opacity='.5'/></mask>"
                "<rect width='2' height='1' mask='url(#z)' fill='red'/></svg>"),{0,0,255,128,0,0,0,0});
    expect(text("<svg width='2' height='1'><filter id='f' width='200%'><feOffset dx='1' result='r'/><feMerge>"
                "<feMergeNode in='SourceGraphic'/><feMergeNode in='r'/></feMerge></filter>"
                "<rect width='1' height='1' filter='url(#f)' fill='red'/></svg>"),{0,0,255,255,0,0,255,255});
    expect(text("<svg width='1' height='1'><filter id='f'><feColorMatrix type='saturate' values='0'/></filter>"
                "<rect width='1' height='1' filter='url(#f)' fill='red'/></svg>"),{54,54,54,255});
    expect(text("<svg width='4' height='1'><mask id='m' maskContentUnits='objectBoundingBox' x='0%' width='50%'>"
                "<rect fill='white' width='100%' height='100%'/></mask><rect x='1' width='2' height='1' mask='url(#m)' fill='red'/></svg>"),
           {0,0,0,0,0,0,255,255,0,0,0,0,0,0,0,0});
    auto blurred=text("<svg width='128' height='64'><filter id='f'><feGaussianBlur stdDeviation='4'/></filter>"
                      "<rect x='32' width='64' height='64' filter='url(#f)' fill='red'/></svg>");
    for(unsigned width:{128u,32u}){
        auto im=cpv::decode_extra(blurred,width);
        auto i=4*(width/4*width+width/4);
        if(im.width!=width||im.pixels[i+2]!=255||!im.pixels[i+3]||im.pixels[i+3]==255)
            throw std::runtime_error("SVG premultiplied blur");
    }
    V svgz{31,139,8,0,0,0,0,0,2,3,179,41,46,75,87,40,203,76,45,119,202,175,176,85,55,80,48,80,48,84,48,84,183,179,41,74,77,46,81,40,207,76,41,201,176,85,55,84,87,200,72,205,76,207,40,1,51,211,50,115,114,108,213,139,82,83,212,245,237,108,244,129,218,237,0,217,107,14,136,68,0,0,0};
    expect(svgz,red);
    svgz[svgz.size()-8]^=1;
    bool bad_crc=false;
    try { (void)cpv::decode_image(svgz); } catch(const std::exception&) { bad_crc=true; }
    if(!bad_crc) throw std::runtime_error("SVGZ checksum ignored");
    expect(text("<svg width='2' height='1'><defs><linearGradient id='paint'>"
                "<stop stop-color='red'/><stop offset='100%' style='stop-color:blue'/>"
                "</linearGradient></defs><rect width='100%' height='100%' fill='url(#paint)'/></svg>"),
           V{64,0,191,255,191,0,64,255});
    expect(text("<svg width='1' height='1'><radialGradient id='center'>"
                "<stop stop-color='red'/><stop offset='1' stop-color='blue'/>"
                "</radialGradient><rect width='1' height='1' fill='url(#center)'/></svg>"),red);
    expect(text("<svg width='2' height='1'><defs><g id='dot'><rect width='1' height='1'/></g>"
                "</defs><use x='1' fill='red' xlink:href='#dot'/></svg>"),V{0,0,0,0,0,0,255,255});
    expect(text("<svg width='2' height='1'><defs><clipPath id='half'><rect x='1' width='1' height='1'/>"
                "</clipPath></defs><g clip-path='url(#half)'><rect width='2' height='1' fill='red'/></g></svg>"),
           V{0,0,0,0,0,0,255,255});
    expect(text("<svg width='1' height='1'><style>.a{fill:blue} rect.a.b,#red{fill:red} rect{fill:lime}</style>"
                "<rect class='b a' width='1' height='1' fill='yellow'/></svg>"),red);
    expect(text("<svg width='1' height='1'><rect fill='rgba(100%,0%,0%,0.5)' width='1' height='1'/></svg>"),
           V{0,0,255,128});
    expect(text("<svg width='2' height='1' viewBox='0 0 1 1' preserveAspectRatio='xMaxYMin meet'>"
                "<rect width='1' height='1' fill='red'/></svg>"),V{0,0,0,0,0,0,255,255});
    expect(text("<svg width='2' height='1'><radialGradient id='p' fx='25%' fy='50%' spreadMethod='reflect'>"
                "<stop stop-color='red'/><stop offset='1' stop-color='blue'/></radialGradient>"
                "<rect width='2' height='1' fill='url(#p)'/></svg>"),V{0,0,255,255,170,0,85,255});
    auto motion=text("<svg width='2' height='1'><rect width='1' height='1' fill='red'>"
                     "<animateMotion path='M0 0L2 0' dur='80ms' repeatCount='indefinite'/></rect></svg>");
    cpv::SvgPlayback playback(motion,cpv::decode_image(motion));
    auto start=playback.image().pixels;
    if(!playback.advance()||playback.image().pixels!=V{0,0,0,0,0,0,255,255}||
       !playback.advance()||playback.image().pixels!=start)
        throw std::runtime_error("SVG motion timing");
    auto shape=text("<svg width='512' height='256'><path fill='#ff000080' d='M0,0H512V256H0Z'/></svg>");
    auto small=cpv::decode_extra(shape,32);
    if(small.width!=32||small.height!=16||small.pixels[2]!=255||small.pixels[3]!=128)
        throw std::runtime_error("SVG direct thumbnail");
    for(const auto& invalid:{"<svg><rect filter='url(http://invalid)'/></svg>",
                             "<svg><mask id='m'><g mask='url(#m)'/></mask><g mask='url(#m)'/></svg>","<svg><script/></svg>","<svg><use id='a' href='#a'/></svg>",
                             "<svg><use href='remote.svg#id'/></svg>","<svg><g clip-path='url(#missing)'/></svg>","<svg><g></svg>","<svg><image href='local'/></svg>",
                             "<svg><path d='M0 0L'/></svg>","<svg><path d='Z'/></svg>"}){
        try{(void)cpv::decode_image(text(invalid));}catch(const std::runtime_error&){continue;}
        throw std::runtime_error("Invalid SVG accepted");
    }
    expect(text("#define a_width 2\n#define a_height 1\nstatic unsigned char a_bits[]={0x01};"),
           {0,0,0,255,255,255,255,255});
    V fits;
    for(auto card:{"SIMPLE  = T","BITPIX  = 16","NAXIS   = 2","NAXIS1  = 1","NAXIS2  = 2","END"}){
        auto bytes=text(card);bytes.resize(80,32);fits.insert(fits.end(),bytes.begin(),bytes.end());
    }
    fits.resize(2880,32);
    fits.insert(fits.end(),{0xff,0xff,0,1});
    expect(fits,{255,255,255,255,0,0,0,255});
    expect(text("P1\n2 1\n0 1"), {255, 255, 255, 255, 0, 0, 0, 255});
    expect(text("P2\n# comment\n1 1\n65535\n65535"), white);
    expect(text("P3 1 1 31 31 0 0"), red);
    expect(text("P4\n1 1\n\x03"), white);
    expect(text("P5\n1 1\n255\n\x20"), {32, 32, 32, 255});
    auto ppm = text("P6\n1 1\n65535\n");
    ppm.insert(ppm.end(), {255, 255, 0, 0, 0, 0});
    expect(ppm, red);
    auto pam = text("P7\nWIDTH 1\nHEIGHT 1\nDEPTH 2\nMAXVAL 255\nTUPLTYPE GRAYSCALE_ALPHA\nENDHDR\n");
    pam.insert(pam.end(), {111, 77});
    expect(pam, {111, 111, 111, 77});
    auto pf = text("Pf\n1 1\n-1.0\n");
    pf.insert(pf.end(), {0, 0, 128, 63});
    expect(pf, white);
    V pcx(128);
    pcx[0] = 10;
    pcx[1] = 5;
    pcx[2] = 1;
    pcx[3] = 8;
    pcx[65] = 3;
    pcx[66] = 2;
    pcx.insert(pcx.end(), {194, 255, 196, 0});
    expect(pcx, red);
    V dcx(4100);
    put(dcx, 0, 0x3ade68b1);
    put(dcx, 4, 4100);
    dcx.insert(dcx.end(), pcx.begin(), pcx.end());
    expect(dcx, red);
    V dib(44);
    put(dib, 0, 40);
    put(dib, 4, 1);
    put(dib, 8, 1);
    put(dib, 12, 0x180001);
    dib[42] = 255;
    expect(dib, red);
    V icon(22);
    icon[2] = 1;
    icon[4] = 1;
    icon[6] = icon[7] = 1;
    icon[14] = 48;
    icon[18] = 22;
    dib[8] = 2;
    icon.insert(icon.end(), dib.begin(), dib.end());
    icon.resize(70);
    expect(icon, red);
    icon[2] = 2;
    expect(icon, red);
    V dds(136);
    put(dds, 0, 0x20534444);
    put(dds, 4, 124);
    put(dds, 12, 1);
    put(dds, 16, 1);
    put(dds, 76, 32);
    put(dds, 80, 4);
    put(dds, 84, 0x31545844);
    put(dds, 128, 0xf800);
    expect(dds, red);
    // Deterministic BC7 vectors, one per mode. Independent BGRA oracle from Pillow.
    const V blocks[]{
        {235, 32, 229, 240, 129, 127, 226, 5, 137, 25, 46, 233, 34, 142, 228, 202},
        {226, 121, 12, 255, 88, 66, 159, 116, 105, 96, 129, 12, 161, 184, 144, 224},
        {196, 24, 233, 12, 25, 75, 143, 191, 73, 67, 125, 241, 128, 86, 108, 160},
        {24, 195, 66, 209, 16, 211, 91, 134, 207, 88, 213, 247, 162, 243, 210, 192},
        {208, 40, 30, 149, 181, 20, 75, 134, 17, 166, 231, 85, 117, 123, 157, 129},
        {224, 156, 143, 123, 35, 14, 173, 2, 15, 108, 246, 254, 79, 95, 232, 51},
        {192, 11, 22, 175, 220, 144, 143, 51, 146, 180, 121, 180, 68, 121, 203, 166},
        {128, 44, 55, 41, 249, 37, 114, 85, 132, 114, 147, 159, 169, 132, 150, 186},
    };
    const std::uint64_t hashes[]{
        11511602169497655039ull,
        12550815705973395971ull,
        4103506467967477241ull,
        17778922986933732710ull,
        1722410486527891501ull,
        17810335723304560447ull,
        3764627771231890614ull,
        14483894739286574929ull
    };
    auto texture = dds;
    put(texture, 12, 4);
    put(texture, 16, 4);
    put(texture, 84, 0x30315844);
    texture.resize(148);
    put(texture, 128, 99);
    put(texture, 132, 3);
    put(texture, 140, 1);
    for (unsigned i = 0; i < 8; ++i) {
        texture.resize(148);
        texture.insert(texture.end(), blocks[i].begin(), blocks[i].end());
        auto image = cpv::decode_image(texture);
        auto thumb = cpv::decode_thumbnail(texture, 2);
        std::uint64_t hash = 14695981039346656037ull;
        for (auto x : image.pixels) hash = (hash ^ x) * 1099511628211ull;
        if (hash != hashes[i] || thumb.bitmap.width != 2 || thumb.bitmap.height != 2)
            throw std::runtime_error("BC7 mode mismatch");
    }
    auto q = text("qoif");
    q.insert(q.end(), {0, 0, 0, 1, 0, 0, 0, 1, 3, 0, 254, 255, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1});
    expect(q, red);
    // Synthetic RGB ramp encoded with DC only, no overlap, 16x16.
    V jxr{
        73,73,188,1,32,0,0,0,36,195,221,111,3,78,254,75,
        177,133,61,119,118,141,201,12,0,0,0,0,0,0,0,0,
        8,0,1,188,1,0,16,0,0,0,8,0,0,0,2,188,
        4,0,1,0,0,0,0,0,0,0,128,188,4,0,1,0,
        0,0,16,0,0,0,129,188,4,0,1,0,0,0,16,0,
        0,0,130,188,11,0,1,0,0,0,0,0,192,66,131,188,
        11,0,1,0,0,0,0,0,192,66,192,188,4,0,1,0,
        0,0,134,0,0,0,193,188,4,0,1,0,0,0,37,0,
        0,0,0,0,0,0,87,77,80,72,79,84,79,0,17,68,
        192,113,0,15,0,15,115,0,192,0,0,0,0,1,0,0,
        255,0,0,1,1,65,2,128,128,24,2};
    V constant;
    for(unsigned i=0;i<256;++i)constant.insert(constant.end(),{75,89,103,255});
    expect(jxr,constant);
    // The same 16x16 ramp with all bands, both overlap levels and lossless RGB.
    V detail(jxr.begin(), jxr.begin()+126);
    detail.insert(detail.end(), {
        193,0,0,0,0,0,0,0,87,77,80,72,79,84,79,0,
        17,70,192,113,0,15,0,15,96,0,192,0,0,12,0,0,
        0,192,0,0,0,0,1,0,0,0,8,0,42,255,255,0,
        0,1,1,210,8,6,132,0,0,1,2,56,9,156,2,193,
        60,25,96,101,16,8,9,99,25,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,1,3,78,99,141,
        162,33,218,46,122,86,87,0,242,204,53,232,163,231,253,21,
        96,169,38,238,112,63,7,10,54,151,45,217,220,97,136,36,
        88,180,88,79,142,29,231,115,139,175,163,194,37,18,45,97,
        177,243,135,135,198,73,69,255,197,137,235,184,236,242,177,227,
        12,195,70,65,225,98,116,152,155,235,132,54,122,38,45,206,
        201,207,40,254,95,11,52,244,108,228,161,244,240,36,215,28,
        104,145,225,97,99,99,198,246,32});
    V ramp;
    for(int y=15;y>=0;--y) for(int x=0;x<16;++x){
        for(int c=0;c<3;++c)ramp.push_back(std::uint8_t(7*y+3*x+14*c));
        ramp.push_back(255);
    }
    expect(detail,ramp);
    for(unsigned edge:{1u,4u}){
        auto thumb=cpv::decode_extra(detail,edge);
        if(thumb.width!=edge||thumb.height!=edge)throw std::runtime_error("JPEG XR thumbnail size");
    }
    // Spatial ordering, second macroblock partially outside the canvas.
    // The postfilter must address distinct tiles on either side of x=16.
    V wide(detail.begin(),detail.begin()+126);
    put(wide,66,20);
    wide.insert(wide.end(), {
        51,1,0,0,0,0,0,0,87,77,80,72,79,84,79,0,
        17,2,192,113,0,19,0,15,112,0,192,64,64,76,4,4,
        4,192,64,64,64,0,4,111,255,0,1,0,0,1,0,85,
        76,1,162,156,16,177,155,76,84,68,49,32,124,139,100,32,
        55,20,24,3,160,0,0,0,0,0,0,0,0,3,0,0,
        0,0,0,4,230,4,60,62,35,12,240,100,17,140,72,161,
        224,56,32,240,92,140,66,77,141,52,120,98,152,211,145,19,
        196,66,238,194,7,96,131,193,114,49,9,28,108,209,130,15,
        5,200,201,49,166,205,152,64,252,32,119,134,41,141,58,68,
        209,16,187,182,56,118,8,32,193,140,131,48,206,34,81,241,
        16,92,143,27,191,4,30,12,134,105,83,162,74,92,32,118,
        16,59,4,30,15,153,164,206,137,38,240,65,224,200,102,137,
        53,18,77,235,92,0,3,40,40,217,21,22,50,79,147,73,
        72,165,97,168,65,176,26,0,0,0,0,0,0,0,96,0,
        0,0,12,16,155,229,13,36,114,205,130,8,65,82,54,60,
        131,8,102,41,6,16,75,4,29,134,19,4,10,154,80,88,
        121,157,212,147,31,205,64,33,30,144,210,33,25,119,138,142,
        103,41,6,16,76,16,91,237,77,41,29,68,195,4,26,78,
        148,175,64,4,35,210,26,69,105,79,162,160,131,253,48,152,
        32,83,194,81,96,147,82,82,169,93,177});
    std::uint64_t digest=14695981039346656037ull;
    for(auto byte:cpv::decode_image(wide).pixels)digest=(digest^byte)*1099511628211ull;
    if(digest!=2814548937412212557ull)throw std::runtime_error("JPEG XR postfilter mismatch");
    auto ff = text("farbfeld");
    ff.insert(ff.end(), {0, 0, 0, 1, 0, 0, 0, 1, 255, 255, 0, 0, 0, 0, 255, 255});
    expect(ff, red);
    V sun(34);
    put(sun, 0, 0x956aa659);
    sun[7] = sun[11] = sun[23] = 1;
    sun[15] = 8;
    sun[32] = 255;
    expect(sun, white);
    V sgi(513);
    sgi[0] = 1;
    sgi[1] = 218;
    sgi[3] = sgi[5] = sgi[7] = sgi[9] = sgi[11] = 1;
    sgi[512] = 255;
    expect(sgi, white);
    for (auto *sample : {&jxr, &detail, &wide, &q, &ff, &pcx, &dcx, &dds, &texture, &pam, &ppm, &pf, &sgi, &sun}) {
        for (std::size_t n = 0; n < sample->size(); ++n) {
            try {
                (void)cpv::decode_extra(std::span(*sample).first(n));
            } catch (const std::runtime_error &) {
                continue;
            }
            throw std::runtime_error("Unexpected success on truncated raster");
        }
    }
    std::cout << "Extra formats, exact pixels, thumbnails and truncations PASS\n";
}
