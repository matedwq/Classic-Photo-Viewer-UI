#include "extra_formats.hpp"
#include "image_decode.hpp"
#include "svg.hpp"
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
} // namespace
int main() {
    V red{0, 0, 255, 255}, white{255, 255, 255, 255};
    expect(text("! XPM2\n1 1 1 2\naa c #f00\naa\n"),red);
    expect(text(R"(/* XPM */
static char *pic[] = {
"2 1 2 1",
"  c None",
". c blue",
" ."};)"),V{0,0,0,0,255,0,0,255});
    expect(text(R"(<svg viewBox='0 0 1 1'><rect width='1' height='1' fill='red'/></svg>)"),red);
    expect(text(R"svg(<svg viewBox="0 0 2 1"><g transform="translate(1 0)" style="fill:#ff0000">
               <path d="M0,0 h1v1H0Z"/></g></svg>)svg"),{0,0,0,0,0,0,255,255});
    expect(text("<svg width='1' height='1'><image width='1' height='1' href='data:image/png;base64,"
                "iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAIAAACQd1PeAAAADElEQVR4nGP4z8AAAAMBAQDJ/pLvAAAAAElFTkSuQmCC'/></svg>"),red);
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
