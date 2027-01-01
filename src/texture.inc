// Shared by texture containers, the viewer and Explorer. All pixels are straight BGRA.
namespace texture {
using Wide = std::uint64_t;
enum Format : U {
    BC1 = 1,
    BC2,
    BC3,
    BC4,
    BC5,
    BC6,
    BC7,
    BC4S,
    BC5S,
    BC6S = 16,
    ETC = 20,
    ETC2,
    Punch,
    ETCAlpha,
    EAC,
    EACS,
    EAC2,
    EAC2S,
    ASTC,
    UASTC,
    PV2,
    PV4,
    ATC,
    ATCE,
    ATCI,
    PVII2,
    PVII4,
    RGBA = 40,
    BGRA,
    RGB,
    BGR,
    ABGR,
    ARGB,
    BGRX,
    RGBX,
    L,
    LA,
    RG,
    A,
    R565,
    B565,
    B4444,
    R4444,
    R5551,
    B5551,
    F16,
    F32,
    H16,
    H32,
    U16,
    U16x4,
    RGB16F,
    RGB32F,
    RGB9,
    RGB10,
    F11,
    S8, RG16, RG16F, RG32F, RG8S, RGBA8S, R16S, RG16S, RGBA16S,
    RGB8S, BGR8S, BGRA8S, RGB16S, RGB16
};
byte clamp8(int n) { return byte(std::clamp(n, 0, 255)); }
byte srgb(float x) {
    if (!(x > 0))
        return 0;
    if (x >= 1)
        return 255;
    return byte(255 * (x <= .0031308f ? 12.92f * x : 1.055f * std::pow(x, 1.f / 2.4f) - .055f) + .5f);
}
float halfValue(U x) {
    if (x >= 0x7c00)
        return 0;
    return x < 1024 ? x / 16777216.f : std::bit_cast<float>((x << 13) + 0x38000000u);
}
byte halfCode(U x) {
    static const auto table = [] {
        std::array<byte, 15361> a{};
        for (U i = 0; i < a.size(); i++)
            a[i] = srgb(halfValue(i));
        return a;
    }();
    return x >= 0x7c00 ? 0 : table[std::min(15360u, x)];
}
struct Bits {
    B b;
    U pos{};
    U take(U n) {
        check(n <= 24 && pos + n <= 8 * b.size());
        U tmp = 0;
        const U at = pos / 8;
        for (U j = 0; j < (pos % 8 + n + 7) / 8; j++)
            tmp |= U(b[at + j]) << (8 * j);
        auto result = (tmp >> (pos % 8)) & ((1u << n) - 1);
        pos += n;
        return result;
    }
};
int sign(U v, U bits) {
    int top = 1 << (bits - 1);
    return int(v ^ top) - top;
}
U reverse(U x, U n) {
    U r = 0;
    while (n--) {
        r = r * 2 + (x & 1);
        x >>= 1;
    }
    return r;
}
#include "texture_bc6.inc"
void bc6(B b, P *dst, bool sn) {
    Bits bits{b};
    U m = bits.take(2);
    if (m >= 2)
        m |= bits.take(3) << 2;
    const auto &mode = modes[m];
    U base = mode.precision;
    if (!base) {
        std::fill_n(dst, 16, P{0, 0, 0, 255});
        return;
    }
    int e[12]{};
    for (auto f : mode.fields) {
        if (!f.width)
            break;
        U n = std::abs(int(f.width)), v = bits.take(n);
        e[f.channel] |= (f.width < 0 ? reverse(v, n) : v) << f.shift;
    }
    bool pair = (m & 3) != 3;
    U id = pair ? bits.take(5) : 0;
    for (int j = (pair ? 12 : 6) - 1; j >= 0; j--) {
        int v = e[j];
        if (j >= 3 && m != 3 && m != 30)
            v = (sign(v, mode.delta[j % 3]) + e[j % 3]) & ((1 << base) - 1);
        if (sn)
            v = sign(v, base);
        int mag = std::abs(v);
        if (base < 15 && mag) {
            int end = (1 << (base - U(sn))) - 1;
            mag = mag >= end ? (sn ? 32767 : 65535) : ((mag << 15) + 16384) >> (base - 1);
        }
        e[j] = v < 0 ? -mag : mag;
    }
    static constexpr int w3[] = {0, 9, 18, 27, 37, 46, 55, 64};
    static constexpr int w4[] = {0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 43, 47, 51, 55, 60, 64};
    for (U i = 0; i < 16; i++) {
        U index = bits.take((pair ? 3 : 4) - U(!i || (pair && i == anchorBC[id])));
        int weight = pair ? w3[index] : w4[index];
        auto src = e + (pair ? 6 * ((subsets2[id] >> (2 * i)) & 1) : 0);
        P p{0, 0, 0, 255};
        for (U k = 0; k < 3; k++) {
            int v = (src[k] * (64 - weight) + src[k + 3] * weight + 32) >> 6;
            p[2 - k] = v <= 0 ? 0 : halfCode((v * 31) >> (sn ? 5 : 6));
        }
        dst[i] = p;
    }
}
void classic(B block, U type, P *dst) {
    U bc = type == BC4S ? 4 : type == BC5S ? 5 : type;
    bool snorm = type == BC4S || type == BC5S;
    if (bc == BC7) {
        auto out = bc7(block);
        std::copy(out.begin(), out.end(), dst);
        return;
    }
    if (bc == BC6 || bc == BC6S) {
        bc6(block, dst, bc == BC6S);
        return;
    }
    if (bc == BC4 || bc == BC5) {
        auto first = bc4(block.first(8), snorm);
        if (bc == BC4)
            for (U i = 0; i < 16; i++)
                dst[i] = {first[i], first[i], first[i], 255};
        else {
            auto second = bc4(block.last(8), snorm);
            for (U i = 0; i < 16; i++)
                dst[i] = {byte(snorm ? 128 : 0), second[i], first[i], 255};
        }
        return;
    }
    std::array<P, 4> pal{};
    auto color = block.last(8);
    auto a = le(color, 0, 2), z = le(color, 2, 2), indices = le(color, 4);
    pal[0] = rgb565(a);
    pal[1] = rgb565(z);
    if (bc != 1 || a > z) {
        for (unsigned j = 0; j < 4; j++) {
            pal[2][j] = byte((2 * pal[0][j] + pal[1][j]) / 3);
            pal[3][j] = byte((pal[0][j] + 2 * pal[1][j]) / 3);
        }
    } else
        for (unsigned j = 0; j < 4; j++)
            pal[2][j] = byte((pal[0][j] + pal[1][j]) / 2);
    for (U j = 0; j < 16; j++)
        dst[j] = pal[(indices >> (2 * j)) & 3];
    if (bc == BC2)
        for (U j = 0; j < 16; j++)
            dst[j][3] = byte(((block[j / 2] >> (4 * (j % 2))) & 15) * 17);
    if (bc == BC3) {
        auto alpha = bc4(block.first(8));
        for (U j = 0; j < 16; j++)
            dst[j][3] = alpha[j];
    }
}
struct Codec {
    U type, x = 4, y = 4;
    U bytes() const {
        if (type >= RGBA) {
            constexpr U sizes[] = {4, 4, 3, 3, 4,  4, 4, 4, 1, 2, 2,  1, 2, 2, 2,
                                   2, 2, 2, 8, 16, 2, 4, 2, 8, 6, 12, 4, 4, 4, 1, 4, 4, 8, 2, 4, 2, 4, 8, 3, 3, 4, 6, 6};
            check(type - RGBA < std::size(sizes));
            return sizes[type - RGBA];
        }
        return type == ATC || type == BC1 || type == BC4 || type == BC4S || type == ETC || type == ETC2 ||
                       type == Punch || type == EAC || type == EACS || type == PV2 || type == PV4 || type==PVII2 || type==PVII4
                   ? 8
                   : 16;
    }
    size_t size(U w, U h, U align = 1) const {
        check(w && h && w <= 65536 && h <= 65536 && x && y);
        if (type >= RGBA)
            return size_t((w * bytes() + align - 1) & ~(align - 1)) * h;
        if(type==PVII2||type==PVII4){
            U sx=type==PVII2?8:4;
            return size_t((w+sx-1)/sx)*((h+3)/4)*8;
        }
        if (type == PV2 || type == PV4)
            return size_t(std::max(w, type == PV2 ? 16u : 8u)) * std::max(h, 8u) / (type == PV2 ? 4 : 2);
        return size_t((w + x - 1) / x) * ((h + y - 1) / y) * bytes();
    }
};
constexpr U footprints[][2] = {{4, 4}, {5, 4},  {5, 5},  {6, 5},  {6, 6},   {8, 5},   {8, 6},
                               {8, 8}, {10, 5}, {10, 6}, {10, 8}, {10, 10}, {12, 10}, {12, 12}};
Codec astcSize(U i) {
    check(i < std::size(footprints));
    return {ASTC, footprints[i][0], footprints[i][1]};
}
U level(U w, U h, U count, U edge) {
    check(count && count <= 32);
    U i = 0;
    while (edge && i + 1 < count && (std::max(w, h) >> (i + 1)) >= edge)
        i++;
    return i;
}
U dim(U v, U mip) { return std::max(v >> mip, 1u); }
#include "texture_astc.inc"
#include "texture_etc.inc"

#include "texture_basis.inc"
#include "texture_pv.inc"
P raw(B b, U t) {
    switch (t) {
    case RGB:
    case RGBX:
    case RGBA:
        return {b[2], b[1], b[0], byte(t == RGBA ? b[3] : 255)};
    case BGR:
    case BGRX:
    case BGRA:
        return {b[0], b[1], b[2], byte(t == BGRA ? b[3] : 255)};
    case ABGR:
        return {b[1], b[2], b[3], b[0]};
    case ARGB:
        return {b[3], b[2], b[1], b[0]};
    case BGR8S: case BGRA8S: case RGB8S: case RGB16S:
    case RG8S: case RGBA8S: case R16S: case RG16S: case RGBA16S: {
        // Visualize signed-normalized channels in [-1,1]. The most
        // negative two codes both represent -1 (DXGI and Vulkan).
        auto channel=[&](U i){
            bool wide=(t>=R16S&&t<=RGBA16S)||t==RGB16S;
            int v=wide?int(std::bit_cast<int16_t>(uint16_t(le(b,2*i,2)))):int(std::bit_cast<int8_t>(b[i]));
            int m=wide?32767:127;
            return byte(((std::max(v,-m)+m)*255+m)/(2*m));
        };
        auto r=channel(0);
        if(t==R16S)return {r,r,r,255};
        if(t==RG8S||t==RG16S)return {0,channel(1),r,255};
        if(t==BGR8S||t==BGRA8S)return {r,channel(1),channel(2),t==BGR8S?byte(255):channel(3)};
        return {channel(2),channel(1),r,t==RGB8S||t==RGB16S?byte(255):channel(3)};
    }
    case S8: {
        byte c = b[0] ^ 128;
        return {c, c, c, 255};
    }
    case L:
    case LA:
        return {b[0], b[0], b[0], byte(t == LA ? b[1] : 255)};
    case RG:
        return {0, b[1], b[0], 255};
    case A:
        return {255, 255, 255, b[0]};
    case R565:
    case B565: {
        auto p = rgb565(le(b, 0, 2));
        if (t == B565)
            std::swap(p[0], p[2]);
        return p;
    }
    case B4444:
        return {byte(expand4(b[0])), byte(expand4(b[0] >> 4)), byte(expand4(b[1])), byte(expand4(b[1] >> 4))};
    case R4444:
        return {byte(expand4(b[0] >> 4)), byte(expand4(b[1])), byte(expand4(b[1] >> 4)), byte(expand4(b[0]))};
    case R5551:
    case B5551: {
        U v = le(b, 0, 2);
        if (t == B5551)
            v = ((v & 32767) << 1) | (v >> 15);
        return {byte(expand5((v >> 1) & 31)), byte(expand5((v >> 6) & 31)), byte(expand5(v >> 11)),
                byte((v & 1) * 255)};
    }
    case U16:
        return {b[1], b[1], b[1], 255};
    case RG16:
        return {0,byte((le(b,2,2)+128)/257),byte((le(b,0,2)+128)/257),255};
    case RG16F:
        return {0,halfCode(le(b,2,2)),halfCode(le(b,0,2)),255};
    case RG32F:
        return {0,srgb(std::bit_cast<float>(le(b,4))),srgb(std::bit_cast<float>(le(b,0))),255};
    case RGB16:
        return {byte((le(b,4,2)+128)/257),byte((le(b,2,2)+128)/257),byte((le(b,0,2)+128)/257),255};
    case U16x4:
        return {b[5], b[3], b[1], b[7]};
    case RGB9: {
        U v = le(b, 0);
        float factor = std::ldexp(1.f, int(v >> 27) - 24);
        return {srgb(((v >> 18) & 511) * factor), srgb(((v >> 9) & 511) * factor), srgb((v & 511) * factor),
                255};
    }
    case F11: {
        U x = le(b, 0);
        return {halfCode((x >> 22) << 5), halfCode(((x >> 11) & 2047) << 4), halfCode((x & 2047) << 4), 255};
    }
    case RGB10: {
        U v = le(b, 0);
        return {byte(v >> 22), byte(v >> 12), byte(v >> 2), byte((v >> 30) * 85)};
    }
    default: {
        bool single = t == H16 || t == H32, half = t == F16 || t == H16 || t == RGB16F;
        auto channel = [&](U c) {
            return half ? halfValue(le(b, 2 * c, 2)) : std::bit_cast<float>(le(b, 4 * c));
        };
        P p{0, 0, 0, 255};
        for (U i = 0; i < 3; i++)
            p[2 - i] = srgb(channel(single ? 0 : i));
        if (t == F16 || t == F32) {
            float v = channel(3);
            p[3] = v > 0 ? byte(std::min(1.f, v) * 255 + .5f) : 0;
        }
        return p;
    }
    }
}
void atc(B b, P *dst, U type) {
    auto c = b.last(8);
    U a = le(c, 0, 2), packed = le(c, 4);
    P p = color(expand5((a >> 10) & 31), expand5((a >> 5) & 31), expand5(a & 31)), q = rgb565(le(c, 2, 2));
    P ramp[4] = {p, p, p, q};
    if (a & 32768) {
        ramp[0] = {0, 0, 0, 255};
        for (U j = 0; j < 3; j++)
            ramp[1][j] = clamp8(p[j] - q[j] / 4);
    } else
        for (U j = 0; j < 3; j++) {
            ramp[1][j] = byte((5 * p[j] + 3 * q[j]) / 8);
            ramp[2][j] = byte((3 * p[j] + 5 * q[j]) / 8);
        }
    for (U i = 0; i < 16; i++)
        dst[i] = ramp[(packed >> (2 * i)) & 3];
    if (type == ATCI) {
        auto v = bc4(b.first(8));
        for (U i = 0; i < 16; i++)
            dst[i][3] = v[i];
    }
    if (type == ATCE)
        for (U i = 0; i < 16; i++)
            dst[i][3] = byte(expand4(b[i / 2] >> ((i % 2) * 4)));
}
void surface(Output &o, B b, U w, U h, Codec f, U align = 1) {
    auto t = f.type, bytes = f.bytes();
    check(!o.source || size_t(w) * h <= 16 * 1024 * 1024);
    b = slice(b, 0, f.size(w, h, align));
    o.im = {w, h, std::vector<byte>(size_t(w) * h * 4)};
    if (t == PV2 || t == PV4 || t==PVII2 || t==PVII4) {
        if(t==PV2)pvrtc<true,false>(b,o);
        else if(t==PV4)pvrtc<false,false>(b,o);
        else if(t==PVII2)pvrtc<true,true>(b,o);
        else pvrtc<false,true>(b,o);
        return;
    }
    U workers = size_t(w) * h < 131072 ? 1 : o.edge ? 2 : 4;
    if (t >= RGBA) {
        size_t pitch = b.size() / h;
        heif_parallel_for(0, h, workers, [&](size_t y) {
            auto row = b.subspan(y * pitch, pitch);
            if (t == BGRA)
                std::memcpy(o.im.pixels.data() + 4 * y * w, row.data(), 4 * w);
            else
                for (U x = 0; x < w; x++)
                    o.put(y * w + x, raw(row.subspan(size_t(x) * bytes, bytes), t));
        });
        return;
    }
    auto cols = (w + f.x - 1) / f.x;
    heif_parallel_for(0, (h + f.y - 1) / f.y, workers, [&](size_t by) {
        P pixels[144];
        size_t y = by * f.y;
        for (U bx = 0; bx < cols; bx++) {
            auto block = b.subspan((by * cols + bx) * bytes, bytes);
            // Adjacent texels in empty or solid regions often repeat a
            // complete encoded block. Reuse its decoded tile within this
            // worker only. Partial edge tiles still clip independently.
            if(!bx||std::memcmp(block.data(),block.data()-bytes,bytes)!=0){
                if (t < ETC)
                    classic(block, t, pixels);
                else if (t == ASTC)
                    astc(block, pixels, f.x, f.y);
                else if (t == UASTC)
                    uastc(block, pixels);
                else if (t >= ATC)
                    atc(block, pixels, t);
                else
                    mobile(block, pixels, t);
            }
            U x = bx * f.x;
            for (U j = 0; j < f.y && y + j < h; j++)
                std::memcpy(o.im.pixels.data() + 4 * ((y + j) * w + x), pixels + j * f.x,
                            4 * std::min(f.x, w - x));
        }
    });
}
#include "texture_zstd.inc"
Codec vk(U t) {
    switch(t){
    case 10:return {S8};
    case 17:return {RG8S};
    case 24:return {RGB8S};
    case 31:return {BGR8S};
    case 38:case 52:return {RGBA8S};
    case 45:return {BGRA8S};
    case 51:case 57:return {RGBA};
    case 84:return {RGB16};
    case 85:return {RGB16S};
    case 71:return {R16S};
    case 78:return {RG16S};
    case 92:return {RGBA16S};
    }
    if (t >= 157 && t <= 184)
        return astcSize((t - 157) / 2);
    if (t >= 1000066000 && t < 1000066014)
        return astcSize(t - 1000066000);
    if (t >= 131 && t <= 146) {
        constexpr U bc[] = {BC1, BC1, BC2, BC3, BC4, BC5, BC6, BC7};
        U v = bc[(t - 131) / 2];
        if (t == 140 || t == 142 || t == 144)
            v = v == 4 ? BC4S : v == 5 ? BC5S : BC6S;
        return {v};
    }
    if (t >= 147 && t <= 156) {
        constexpr U etcTypes[] = {ETC2, ETC2, Punch, Punch, ETCAlpha, ETCAlpha, EAC, EACS, EAC2, EAC2S};
        return {etcTypes[t - 147]};
    }
    switch (t) {
    case 2:
        return {R4444};
    case 4:
        return {R565};
    case 5:
        return {B565};
    case 6:
        return {R5551};
    case 8:
        return {B5551};
    case 9:
    case 15:
        return {L};
    case 16:
    case 22:
        return {RG};
    case 23:
    case 29:
        return {RGB};
    case 30:
    case 36:
        return {BGR};
    case 37:
    case 43:
        return {RGBA};
    case 44:
    case 50:
        return {BGRA};
    case 64:
        return {RGB10};
    case 70:
        return {U16};
    case 77: return {RG16};
    case 83: return {RG16F};
    case 103: return {RG32F};
    case 76:
        return {H16};
    case 90:
        return {RGB16F};
    case 91:
        return {U16x4};
    case 97:
        return {F16};
    case 100:
        return {H32};
    case 106:
        return {RGB32F};
    case 109:
        return {F32};
    case 122:
        return {F11};
    case 123:
        return {RGB9};
    case 1000054002:
    case 1000054006:
        return {PVII2};
    case 1000054003:
    case 1000054007:
        return {PVII4};
    case 1000054000:
    case 1000054004:
        return {PV2};
    case 1000054001:
    case 1000054005:
        return {PV4};
    default:
        throw std::runtime_error("Unsupported Vulkan texture format");
    }
}
Codec gl(U t, U layout, U pixel) {
    if (t >= 0x93b0 && t <= 0x93bd)
        return astcSize(t - 0x93b0);
    if (t >= 0x93d0 && t <= 0x93dd)
        return astcSize(t - 0x93d0);
    if (t >= 0x9270 && t <= 0x9279)
        return vk(t < 0x9274 ? t - 0x9270 + 153 : t - 0x9274 + 147);
    if (t >= 0x8c00 && t <= 0x8c03)
        return {t & 1 ? PV2 : PV4};
    switch (t) {
    case 0x9137:
        return {PVII2};
    case 0x9138:
        return {PVII4};
    case 0x83f0:
    case 0x83f1:
    case 0x8c4c:
    case 0x8c4d:
        return {BC1};
    case 0x83f2:
    case 0x8c4e:
        return {BC2};
    case 0x83f3:
    case 0x8c4f:
        return {BC3};
    case 0x8dbb:
        return {BC4};
    case 0x8dbc:
        return {BC4S};
    case 0x8dbd:
        return {BC5};
    case 0x8dbe:
        return {BC5S};
    case 0x8e8c:
    case 0x8e8d:
        return {BC7};
    case 0x8e8e:
        return {BC6S};
    case 0x8e8f:
        return {BC6};
    case 0x8c72:
        return {BC5};
    case 0x8c92:
        return {ATC};
    case 0x8c93:
        return {ATCE};
    case 0x87ee:
        return {ATCI};
    case 0x8c3a:
        return {F11};
    case 0x8d64:
        return {ETC};
    case 0x8c3d:
        return {RGB9};
    }
    if (pixel == 0x8363)
        return {R565};
    if (pixel == 0x8033)
        return {R4444};
    if (pixel == 0x8034)
        return {R5551};
    if (pixel==0x1400){
        if(layout==0x1907)return {RGB8S};
        if(layout==0x80e0)return {BGR8S};
        if(layout==0x1908)return {RGBA8S};
        if(layout==0x80e1)return {BGRA8S};
        if(layout==0x8227)return {RG8S};
        if(layout==0x1903)return {S8};
    }
    if (pixel==0x1402){
        if(layout==0x1903)return {R16S};
        if(layout==0x8227)return {RG16S};
        if(layout==0x1907)return {RGB16S};
        if(layout==0x1908)return {RGBA16S};
    }
    if (pixel==0x1403 && layout==0x1907)return {RGB16};
    if (pixel==0x1403 && layout==0x1908)return {U16x4};
    if (pixel == 0x140b)
        return {layout == 33319 ? RG16F : layout == 6408 ? F16 : layout == 6407 ? RGB16F : H16};
    if (pixel == 0x1406)
        return {layout == 33319 ? RG32F : layout == 6408 ? F32 : layout == 6407 ? RGB32F : H32};
    if (pixel == 0x1403 && layout == 33319)return {RG16};
    if (pixel == 0x1403 && layout == 6403)
        return {U16};
    if (!pixel) {
        if (t == 0x8058)
            return {RGBA};
        if (t == 0x8229)
            return {L};
    }
    check(pixel == 0x1401);
    switch (layout) {
    case 6408:
        return {RGBA};
    case 6407:
        return {RGB};
    case 32993:
        return {BGRA};
    case 32992:
        return {BGR};
    case 0x8d94:
    case 6403:
    case 6409:
        return {L};
    case 6410:
        return {LA};
    case 33319:
        return {RG};
    case 6406:
        return {A};
    default:
        throw std::runtime_error("Unsupported KTX component format");
    }
}
void basisPixels(Output &o, U w, U h, const BasisLZ &books, B rgb, B alpha) {
    o.im = {w, h, std::vector<byte>(size_t(w) * h * 4)};
    books.layer(o, rgb, false);
    if (!alpha.empty())
        books.layer(o, alpha, true);
}
void orientation(B keys, Output &o, bool big = false) {
    U count = 0;
    while (keys.size() >= 4) {
        check(++count <= 4096);
        U n = big ? be(keys, 0) : le(keys, 0);
        auto key = slice(keys, 4, n);
        if (n>=15 && is(key,"KTXswizzle") && !key[10]) {
            int map[4]{};
            constexpr S swizzles="rgba01";
            for(U j=0;j<4;j++){
                auto pos=swizzles.find(char(key[11+j]));
                check(pos!=S::npos);
                map[j]=int(pos);
            }
            auto& pix=o.im.pixels;
            for(size_t i=0;i<pix.size();i+=4){
                const byte v[]={pix[i+2],pix[i+1],pix[i],pix[i+3],0,255};
                pix[i]=v[map[2]];pix[i+1]=v[map[1]];pix[i+2]=v[map[0]];pix[i+3]=v[map[3]];
            }
        }
        if (is(key, "KTXorientation") && n >= 17 && key[14] == 0) {
            S value(reinterpret_cast<const char *>(key.data() + 15), n - 15);
            bool x = value[0] == 'l' || value.find("S=l") != S::npos;
            bool y = value[1] == 'u' || value.find("T=u") != S::npos;
            U w = o.im.width, h = o.im.height;
            if (x || y)
                for (U i = 0; i < w * h; i++) {
                    U a = i % w, b = i / w, j = (y ? h - 1 - b : b) * w + (x ? w - 1 - a : a);
                    if (j > i)
                        for (U c = 0; c < 4; c++)
                            std::swap(o.im.pixels[4 * i + c], o.im.pixels[4 * j + c]);
                }
        }
        size_t skip = 4 + ((n + 3) & ~3u);
        check(skip <= keys.size());
        keys = keys.subspan(skip);
    }
}
inline constexpr U grids[][3]={{3,3,3},{4,3,3},{4,4,3},{4,4,4},{5,4,4},
                                    {5,5,4},{5,5,5},{6,5,5},{6,6,5},{6,6,6}};
void astcSlab(Output& o,B slab,U w,U h,U dx,U dy,U dz){
    o.info.width=w;o.info.height=h;
    o.allocate();
    const U cols=(w+dx-1)/dx,rows=(h+dy-1)/dy;
    check(slab.size()==size_t(cols)*rows*16);
    U workers=size_t(w)*h<131072?1:o.edge?2:4;
    heif_parallel_for(0,rows,workers,[&](size_t row){
        P tile[36];
        U y=U(row)*dy;
        for(U x=0;x<w;x+=dx){
            auto block=slab.subspan((row*cols+x/dx)*16,16);
            if(!x||std::memcmp(block.data(),block.data()-16,16))
                astc(block,tile,dx,dy,dz,o.face%dz);
            for(U j=0;j<std::min(dy,h-y);j++)
                std::memcpy(o.im.pixels.data()+4*(size_t(y+j)*w+x),tile+dx*j,4*std::min(dx,w-x));
        }
    });
}
void ktx(B b, Output &o, bool second) {
    if (!second) {
        bool big = le(b, 12) == 0x01020304;
        check(big || le(b, 12) == 0x04030201);
        auto word = [&](size_t off) { return big ? be(b, off) : le(b, off); };
        U w = word(36), h = std::max(1u, word(40)), layers = std::max(1u, word(48)),
          faces = std::max(1u, word(52));
        if (!o.init("KTX", w, h))
            return;
        check((faces == 1 || faces == 6) && layers <= 4096 && word(44) <= 65536);
        auto codec = gl(word(28), word(24), word(16));
        auto keys = slice(b, 64, word(60));
        size_t at = 64 + keys.size();
        U mip = o.choose(w,h,std::max(word(56),1u));
        for (U i = 0; i < mip; i++) {
            auto n = word(at);
            check(n <= o.length(b) && n <= 0xfffffffc);
            size_t stored=(n+3)&~3u;
            // Older KTX writers report only the active RGB bytes, but
            // physically align each row to four bytes.
            if(layers==1 && word(44)<=1 && n==codec.size(dim(w,i),dim(h,i))) {
                auto aligned=codec.size(dim(w,i),dim(h,i),4);
                if(aligned>stored && at+4+aligned*faces+4<=b.size()) {
                    auto next=word(at+4+stored*faces);
                    auto expected=codec.size(dim(w,i+1),dim(h,i+1));
                    if(next!=expected && next!=codec.size(dim(w,i+1),dim(h,i+1),4) &&
                       word(at+4+aligned*faces)==expected)stored=aligned;
                }
            }
            at += 4 + stored * (layers == 1 ? faces : 1);
        }
        U size=word(at);
        check(size&&size<=0xfffffffc);
        size_t pitch=codec.size(dim(w,mip),dim(h,mip),4);
        U images=layers==1&&faces==6?1:layers*faces*dim(word(44),mip);
        if(images>1&&size%images==0)pitch=size/images;
        if(images==1)pitch=(size+3)&~3u;
        size_t off=at+4+pitch*o.face;
        auto mw=dim(w,mip),mh=dim(h,mip);
        size_t bytes=images==1?size:pitch;
        auto padded=codec.size(mw,mh,4);
        if(o.mip!=UINT32_MAX && images==1 && size==codec.size(mw,mh) && padded>pitch &&
           off+padded+4<=b.size() && mip+1<word(56)) {
            auto next=codec.size(dim(w,mip+1),dim(h,mip+1));
            if(word(off+pitch)!=next && word(off+padded)==next)bytes=padded;
        }
        auto data = o.payload(b,off,bytes);
        std::vector<byte> swapped;
        if (big && word(20) > 1) {
            U n = word(20);
            check((n == 2 || n == 4) && data.size() % n == 0);
            swapped.assign(data.begin(), data.end());
            for (size_t i = 0; i < data.size(); i += n)
                std::reverse(swapped.begin() + i, swapped.begin() + i + n);
            data = swapped;
        }
        surface(o, data, mw, mh, codec, data.size() == codec.size(mw, mh) ? 1 : 4);
        orientation(keys, o, big);
        return;
    }
    U w = le(b, 20), h = std::max(1u, le(b, 24)), layers = std::max(1u, le(b, 32)), faces = le(b, 36),
      levels = std::max(1u, le(b, 40));
    if (!o.init("KTX2", w, h))
        return;
    check((faces == 1 || faces == 6) && layers <= 4096 && le(b, 28) <= 65536);
    U mip = o.choose(w,h,levels);
    w = dim(w, mip);
    h = dim(h, mip);
    auto wide = [&](U i) {
        check(!le(b, i + 4));
        return le(b, i);
    };
    U entry = 80 + 24 * mip, compression = le(b, 44);
    check(!o.source || size_t(w) * h <= 16 * 1024 * 1024);
    B data;
    if (compression) data=o.payload(b,wide(entry),wide(entry+8));
    auto keys = slice(b, le(b, 56), le(b, 60));
    U format = le(b, 12);
    auto dfd = slice(b, le(b, 48), le(b, 52));
    check(dfd.size() >= 16);
    // Some exporters supply only the Khronos ASTC data format
    // descriptor. Require a single 16-byte block and a known footprint.
    if(!format&&dfd[12]==162&&compression!=1){
        check(dfd.size()>=28&&le(dfd,0)==dfd.size()&&le(dfd,10,2)>=24&&
              dfd[19]==0&&dfd[20]==16);
        for(U k=21;k<28;++k)check(!dfd[k]);
        const U x=dfd[16]+1,y=dfd[17]+1,z=dfd[18]+1;
        if(z==1){
            for(U i=0;i<std::size(footprints);++i)
                if(x==footprints[i][0]&&y==footprints[i][1])format=157+2*i;
        }else{
            for(U i=0;i<std::size(grids);++i)
                if(x==grids[i][0]&&y==grids[i][1]&&z==grids[i][2])format=1000288000+3*i;
        }
        check(format!=0);
    }
    auto inflateLevel=[&](U size){
        auto expand=[&]{
            auto v=compression==2?zstd(data,size):deflate::inflate_zlib(data,size);
            check(v.size()==size);
            return std::make_shared<const std::vector<byte>>(std::move(v));
        };
        if(!o.level||size>(8u<<20))return expand();
        std::lock_guard guard(o.level->lock);
        if(o.level->entry!=entry){
            o.level->data=expand();
            o.level->entry=entry;
        }
        return o.level->data;
    };
    // VK_EXT_texture_compression_astc_3d. Only the slab containing
    // the requested Z slice needs to be read for a raw level.
    if(format>=1000288000&&format<1000288030){
        const auto& shape=grids[(format-1000288000)/3];
        auto dx=shape[0],dy=shape[1],dz=shape[2];
        check(le(b,28)&&layers==1&&faces==1&&o.face<dim(le(b,28),mip));
        auto z=dim(le(b,28),mip);
        const size_t plane=size_t((w+dx-1)/dx)*((h+dy-1)/dy)*16;
        const auto total=plane*((z+dz-1)/dz),pos=plane*(o.face/dz);
        std::shared_ptr<const std::vector<byte>> unpack;
        if(compression){
            check((compression==2||compression==3)&&wide(entry+16)==total&&
                  total<=(size_t(o.edge?64:128)<<20));
            unpack=inflateLevel(U(total));
            data=slice(*unpack,pos,plane);
        }else{
            check(wide(entry+8)==total);
            data=o.payload(b,size_t(wide(entry))+pos,plane);
        }
        astcSlab(o,data,w,h,dx,dy,dz);
    }else if (compression == 1) {
        check(!format && dfd[12] == 163);
        // The shared codebooks are independent of the selected level.
        // Retain both buffers while decoding the colour and alpha slices.
        std::vector<byte> bookBuffer;
        B g;
        U offset = wide(64), size = wide(72);
        if (o.source) {
            check(size && size <= 8u * 1024 * 1024 && offset <= o.source->length &&
                  size <= o.source->length - offset);
            bookBuffer.resize(size);
            o.source->read(o.source->context, offset, bookBuffer);
            g = bookBuffer;
        } else
            g = slice(b, offset, size);
        size_t at = 20 + size_t(levels) * faces * layers * 20;
        auto desc = slice(g, 20 + (size_t(mip) * faces * layers + o.face) * 20, 20);
        auto section = [&](U off) {
            U n = le(g, off);
            auto v = slice(g, at, n);
            at += n;
            return v;
        };
        auto ends = section(4), sel = section(8), tables = section(12);
        BasisLZ books(le(g, 0, 2), le(g, 2, 2), ends, sel, tables);
        if(le(desc,0)&2){
            // KTX2 ETC1S P-frames refer to the same block in the
            // previous layer, independently for the two payloads.
            check(faces==1&&o.face<layers&&o.face);
            auto frame=[&](U i){return slice(g,20+(size_t(mip)*layers+i)*20,20);};
            U first=o.face;
            while(first&&(le(frame(first),0)&2))--first;
            check(!(le(frame(first),0)&2)&&o.face-first<512&&
                  size_t(w)*h*(1+o.face-first)<=128u<<20);
            o.im={w,h,std::vector<byte>(size_t(w)*h*4)};
            std::vector<BasisLZ::Block> rgb,alpha;
            for(U i=first;i<=o.face;++i){
                auto d=frame(i);
                check(bool(le(d,16))==bool(le(desc,16)));
                books.layer(o,slice(data,le(d,4),le(d,8)),false,&rgb,i==first);
                if(le(d,16))books.layer(o,slice(data,le(d,12),le(d,16)),true,&alpha,i==first);
            }
        }else basisPixels(o, w, h, books, slice(data, le(desc, 4), le(desc, 8)),
                         slice(data, le(desc, 12), le(desc, 16)));
    } else {
        Codec codec{};
        if (format)
            codec = vk(format);
        else {
            // UASTC LDR and direct HDR 4x4 / 6x6 ASTC levels.
            check(dfd[12]==166 || dfd[12]==167 || dfd[12]==168);
            codec=dfd[12]==166?Codec{UASTC}:astcSize(dfd[12]==167?0:4);
        }
        std::shared_ptr<const std::vector<byte>> unpack;
        if (compression) {
            U size = wide(entry + 16);
            check(size <= (size_t(o.edge ? 64 : 128) << 20) && size >= codec.size(w, h));
            check(compression == 2 || compression == 3);
            unpack=inflateLevel(size);
            data=*unpack;
        }
        auto span=codec.size(w,h);
        if (!compression) {
            check(span && o.face<wide(entry+8)/span);
            data=o.payload(b,size_t(wide(entry))+span*o.face,span);
        } else data=slice(data,span*o.face,span);
        surface(o,data,w,h,codec);
    }
    orientation(keys, o);
}
void basis(B b, Output &o) {
    U count = le(b, 14, 3), at = le(b, 65);
    check(count && count <= 65536 && le(b, 4, 2) >= 77 && le(b, 8) == o.length(b) - le(b, 4, 2));
    auto list = slice(b, at, 23 * count);
    U w = le(list, 5, 2), h = le(list, 7, 2);
    if (!o.init("Basis", w, h))
        return;
    U type = b[20];
    // Standalone Basis also carries unmodified ASTC LDR surfaces. Basis
    // numbers the 10x5 and 10x6 footprints before 8x8, unlike Vulkan.
    constexpr U astcIndex[] = {0, 1, 2, 3, 4, 5, 6, 8, 9, 7, 10, 11, 12, 13};
    check(type <= 3 || (type >= 19 && type < 19 + std::size(astcIndex)));
    U best = 0;
    for (U i = 0; i < count; i++) {
        auto d = list.subspan(i * 23, 23);
        if(o.mip!=UINT32_MAX){
            if(le(d,0,3)==o.face&&d[3]==o.mip&&(type || !(d[4]&1))){best=i*23;break;}
            continue;
        }
        if (le(d, 0, 3))break;
        if (d[3] < 32 && (type || !(d[4] & 1)) && d[3] > list[best + 3] && std::max(w, h) >> d[3] >= o.edge && o.edge)
            best = i * 23;
    }
    auto d = list.subspan(best, 23);
    check(d[3] < 32 && (o.mip==UINT32_MAX||(le(d,0,3)==o.face&&d[3]==o.mip)));
    // Standalone Basis can bundle unrelated images. A later image
    // has its own dimensions, independent of the first mip chain.
    if(o.face){
        w=le(d,5,2);h=le(d,7,2);
        check(o.init("Basis",w,h));
    }else{
        w = dim(w, d[3]);
        h = dim(h, d[3]);
    }
    check(w == le(d, 5, 2) && h == le(d, 7, 2));
    auto payload = [&](B v) { return slice(b, le(v, 13), le(v, 17)); };
    if (type) {
        auto encoding = type == 1 ? Codec{UASTC} : astcSize(type >= 19 ? astcIndex[type - 19] : type == 2 ? 0 : 4);
        check(le(d, 9, 2) == (w + encoding.x - 1) / encoding.x &&
              le(d, 11, 2) == (h + encoding.y - 1) / encoding.y);
        surface(o, o.payload(b,le(d,13),le(d,17)), w, h, encoding);
    } else {
        check(!o.source);
        BasisLZ books(le(b, 39, 2), le(b, 48, 2), slice(b, le(b, 41), le(b, 45, 3)),
                      slice(b, le(b, 50), le(b, 54, 3)), slice(b, le(b, 57), le(b, 61)));
        B alpha;
        if (best + 46 <= list.size() && (list[best + 27] & 1) && list[best + 26] == d[3] &&
            le(list,best+23,3)==le(d,0,3))
            alpha = payload(list.subspan(best + 23, 23));
        if(b[23]==3 && o.face) {
            // Predictive texture arrays reference the prior block at the
            // same coordinates. Start at the nearest independent slice.
            std::vector<size_t> chain;
            for(size_t k=best+23;k;){
                k-=23;
                auto frame=list.subspan(k,23);
                if(frame[3]!=d[3]||(frame[4]&1))continue;
                check(chain.size()<=o.face&&le(frame,0,3)==o.face-chain.size());
                chain.push_back(k);
                if(frame[4]&2)break;
            }
            check((list[chain.back()+4]&2)&&chain.size()<=512&&
                  size_t(w)*h*chain.size()<=128u<<20);
            o.im={w,h,std::vector<byte>(size_t(w)*h*4)};
            std::vector<BasisLZ::Block> previous,opacity;
            for(auto it=chain.rbegin();it!=chain.rend();++it){
                auto frame=list.subspan(*it,23);
                check(le(frame,5,2)==w&&le(frame,7,2)==h);
                books.layer(o,payload(frame),false,&previous,it==chain.rbegin());
                if(!alpha.empty()){
                    auto mask=slice(list,*it+23,23);
                    check((mask[4]&1)&&mask[3]==d[3]&&le(mask,0,3)==le(frame,0,3)&&
                          le(mask,5,2)==w&&le(mask,7,2)==h);
                    books.layer(o,payload(mask),true,&opacity,it==chain.rbegin());
                }
            }
        }else basisPixels(o, w, h, books, payload(d), alpha);
    }
}
Codec vtfCodec(U t) {
    switch (t) {
    case 0:
        return {RGBA};
    case 1:
        return {ABGR};
    case 2:
    case 9:
        return {RGB};
    case 3:
    case 10:
        return {BGR};
    case 4:
        return {R565};
    case 5:
        return {L};
    case 6:
        return {LA};
    case 8:
        return {A};
    case 11:
        return {ARGB};
    case 12:
        return {BGRA};
    case 13:
    case 20:
        return {BC1};
    case 14:
        return {BC2};
    case 15:
        return {BC3};
    case 16:
        return {BGRX};
    case 17:
        return {B565};
    case 19:
        return {B4444};
    case 21:
        return {B5551};
    case 22:
        return {RG};
    case 24:
        return {F16};
    case 25:
        return {U16x4};
    case 27:
        return {H32};
    case 28:
        return {RGB32F};
    case 29:
        return {F32};
    case 37:
        return {BC5};
    case 38:
        return {BC4};
    default:
        throw std::runtime_error("VTF encoding");
    }
}
void vtf(B b, Output &o) {
    U version = le(b, 8), w = le(b, 16, 2), h = le(b, 18, 2), flags = le(b, 20), frames = le(b, 24, 2),
      faces = flags & 0x400 ? (version < 5 && le(b, 26, 2) != 65535 ? 7 : 6) : 1;
    check(le(b, 4) == 7 && version <= 6 && frames && b.size() >= 64);
    if (!o.init("VTF", w, h))
        return;
    size_t offset = le(b, 12);
    check(offset >= 64 && offset <= b.size());
    auto codec = vtfCodec(le(b, 52));
    U levels = b[56], mip = o.choose(w,h,levels);
    U depth = version >= 2 ? std::max(1u, le(b, 63, 2)) : 1;
    if (version >= 3 && le(b, 68)) {
        U n = le(b, 68);
        check(n <= 4096 && offset >= 80 + 8 * n);
        offset = 0;
        for (U i = 0; i < n; i++)
            if (le(b, 80 + 8 * i) == 48)
                offset = le(b, 84 + 8 * i);
        check(offset >= le(b, 12));
    } else if (b[61] && b[62])
        offset += vtfCodec(le(b, 57)).size(b[61], b[62]);
    for (U i = levels - 1; i > mip; i--) {
        size_t bytes = codec.size(dim(w, i), dim(h, i)), count = size_t(frames) * faces * dim(depth, i);
        check(count <= o.length(b) / bytes);
        offset += bytes * count;
    }
    w = dim(w, mip);
    h = dim(h, mip);
    surface(o, o.payload(b, offset + size_t(o.face)*codec.size(w,h), codec.size(w, h)), w, h, codec);
}
U blpLevels(B b,U header,size_t length) {
    U n=1;
    while(n<16 && le(b,header+4*n) && le(b,header+64+4*n)) {
        // Some BLP1 files repeat the same full JPEG at every level.
        size_t pos=le(b,header+4*n);
        if(pos>=length || le(b,header+64+4*n)>length-pos || pos==le(b,header+4*(n-1)))break;
        ++n;
    }
    return n;
}
void blp(B b, Output &o, bool modern) {
    U header = modern ? 20 : 28, w = le(b, 12), h = le(b, 16);
    if (!o.init("BLP", w, h))
        return;
    U encoding = modern ? b[8] : le(b, 4), alpha = modern ? b[9] : le(b, 8) & 255;
    U mip = o.choose(w,h,blpLevels(b,header,o.length(b)));
    w = dim(w, mip);
    h = dim(h, mip);
    check(!o.source || size_t(w) * h <= 16 * 1024 * 1024);
    auto data = o.payload(b, le(b, header + mip * 4), le(b, header + 64 + mip * 4));
    if (encoding == 0) {
        U at = header + 128;
        auto prefix = slice(b, at + 4, le(b, at));
        check(prefix.size() <= 65536);
        std::vector<byte> jpeg(prefix.begin(), prefix.end());
        jpeg.insert(jpeg.end(), data.begin(), data.end());
        o.im = decode_blp_jpeg(jpeg, w, h);
    } else if (encoding == 1) {
        check(alpha == 0 || alpha == 1 || alpha == 4 || alpha == 8);
        auto palette = slice(b, header + 128, 1024);
        size_t n = size_t(w) * h;
        check(data.size() >= n + (n * alpha + 7) / 8);
        o.im = {w, h, std::vector<byte>(4 * n)};
        for (size_t i = 0; i < n; i++) {
            auto p = palette.data() + 4 * data[i];
            auto a = alpha ? scale((data[n + i * alpha / 8] >> (i * alpha % 8)) & ((1 << alpha) - 1),
                                   (1 << alpha) - 1)
                           : byte(255);
            o.put(i, {p[0], p[1], p[2], a});
        }
    } else {
        check(modern && (encoding == 2 || encoding == 3));
        surface(o, data, w, h, {encoding == 3 ? BGRA : b[10] == 7 ? BC3 : b[10] == 1 ? BC2 : BC1});
    }
}
Codec pvrCodec(U id, U sizes) {
    if (sizes) {
        if (id == 0x61626772 && sizes == 0x08080808)
            return {RGBA};
        if (id == 0x61726762 && sizes == 0x08080808)
            return {BGRA};
        if (id == 0x626772 && sizes == 0x080808)
            return {RGB};
        if (id == 0x626772 && sizes == 0x050605)
            return {R565};
        if (id == 0x61626772 && sizes == 0x04040404)
            return {R4444};
        if (id == 0x61626772 && sizes == 0x01050505)
            return {R5551};
        if (id == 0x61 && sizes == 8)
            return {A};
        if (id == 0x6c && sizes == 8)
            return {L};
        if (id == 0x616c && sizes == 0x808)
            return {LA};
        throw std::runtime_error("PVR component layout");
    }
    if (id >= 27 && id <= 40)
        return astcSize(id - 27);
    switch (id) {
    case 4:
        return {PVII2};
    case 5:
        return {PVII4};
    case 0:
    case 1:
        return {PV2};
    case 2:
    case 3:
        return {PV4};
    case 6:
        return {ETC};
    case 7:
        return {BC1};
    case 9:
        return {BC2};
    case 11:
        return {BC3};
    case 12:
        return {BC4};
    case 13:
        return {BC5};
    case 14:
        return {BC6};
    case 15:
        return {BC7};
    case 22:
        return {ETC2};
    case 23:
        return {ETCAlpha};
    case 24:
        return {Punch};
    case 25:
        return {EAC};
    case 26:
        return {EAC2};
    default:
        throw std::runtime_error("PVR compression");
    }
}
void pvr(B b, Output &o, bool legacy) {
    U w = le(b, legacy ? 8 : 28), h = le(b, legacy ? 4 : 24);
    if (!o.init("PVR", w, h))
        return;
    U count = le(b, legacy ? 12 : 44) + unsigned(legacy), mip = o.choose(w,h,count);
    Codec codec;
    size_t offset = 52;
    U faces = 1, depth = 1;
    if (!legacy && le(b, 12) == 0) {
        U id = le(b, 8);
        if (id == 270 || id == 276 || id == 282 || id == 480 || id == 486) {
            check(!o.source && w % 2 == 0 && h % 2 == 0 && le(b, 20) == 0);
            bool planar = id <= 282;
            U dx = id == 270 ? 1 : 2, dy = id == 282 || id == 486 ? 2 : 1;
            size_t n = size_t(w) * h, c = n / (dx * dy);
            auto bytes = slice(b, 52ull + le(b, 48), n + 2 * c);
            o.allocate();
            for (U y = 0; y < h; y++)
                for (U x = 0; x < w; x++) {
                    size_t i = size_t(y) * w + x, j = size_t(y / dy) * (w / dx) + x / dx;
                    int l = bytes[i], u = int(bytes[n + (planar ? j : j * 2)]) - 128,
                        v = int(bytes[n + (planar ? c + j : j * 2 + 1)]) - 128;
                    o.put(i, color(l + ((359 * v + 128) >> 8), l - ((88 * u + 183 * v + 128) >> 8),
                                   l + ((454 * u + 128) >> 8)));
                }
            return;
        }
    }
    if (legacy) {
        constexpr U table[] = {R4444, R5551, RGBA, R565, 0, RGB, L, LA, PV2, PV4, BGRA, A};
        U i = (le(b, 16) & 255) - 16;
        if (i<std::size(table) && table[i]) codec={table[i]};
        else {
            // Legacy MGL true color, luminance and PVRTC payloads.
            constexpr U mobile[]={R4444,R5551,R565,0,RGB,RGBA,0,L,LA,0,0,0,PV2,PV4};
            U kind=le(b,16)&255;
            check(kind<std::size(mobile) && mobile[kind]);
            codec={mobile[kind]};
        }
    } else {
        codec = pvrCodec(le(b, 8), le(b, 12));
        offset += le(b, 48);
        depth = le(b, 32);
        U layers = le(b, 36);
        check(layers && layers <= 4096 && depth && depth <= 65536 && (le(b, 40) == 1 || le(b, 40) == 6));
        faces = layers * le(b, 40);
    }
    for (U i = 0; i < mip; i++) {
        auto size = codec.size(dim(w, i), dim(h, i));
        size_t images = size_t(faces) * dim(depth, i);
        check(images <= o.length(b) / size);
        offset += size * images;
    }
    w = dim(w, mip);
    h = dim(h, mip);
    surface(o, o.payload(b, offset + size_t(o.face)*codec.size(w,h), codec.size(w, h)), w, h, codec);
}
#include "texture_palette.inc"
bool wal(B b) {
    if (b.size() < 100 || !b[0] || le(b, 40) != 100)
        return false;
    U w = le(b, 32), h = le(b, 36);
    if (!w || !h || (w | h) % 8 || w > 8192 || h > 8192)
        return false;
    U at = 100;
    for (U i = 0; i < 4; i++) {
        if (le(b, 40 + 4 * i) != at)
            return false;
        at += (w >> i) * (h >> i);
    }
    return at <= b.size() && std::find(b.begin(), b.begin() + 32, 0) != b.begin() + 32;
}
void indexed(Output &o, B data, B palette, U w, U h, bool transparent) {
    size_t size = size_t(w) * h;
    check(data.size() >= size && palette.size() >= 768);
    o.im = {w, h, std::vector<byte>(4 * size)};
    for (size_t i = 0; i < size; i++) {
        auto p = palette.data() + 3 * data[i];
        o.put(i, {p[2], p[1], p[0], byte(transparent && data[i] == 255 ? 0 : 255)});
    }
}
void wad(B b, Output &o) {
    U n = le(b, 4);
    check(n <= 65536);
    auto dir = slice(b, le(b, 8), size_t(n) * 32);
    for (U i = 0; i < n; i++) {
        auto e = dir.subspan(32 * i, 32);
        if (e[13] || (e[12] != 67 && e[12] != 68 && e[12] != 66))
            continue;
        U pos = le(e, 0), len = le(e, 4);
        if (pos > b.size() || len > b.size() - pos || len < 40)
            continue;
        auto src = b.subspan(pos, len);
        bool qpic = e[12] == 66;
        U w = le(src, qpic ? 0 : 16), h = le(src, qpic ? 4 : 20);
        if (!w || !h || w > 8192 || h > 8192 || size_t(w) * h > len)
            continue;
        U mip = qpic ? 0 : level(w, h, 4, o.edge), offset = qpic ? 8 : le(src, 24 + 4 * mip);
        if (offset > len || dim(w, mip) * dim(h, mip) > len - offset)
            continue;
        B palette = q1Palette;
        if (is(b, "WAD3")) {
            U end = qpic ? 8 + w * h : le(src, 36);
            if (end > len)
                continue;
            if (!qpic)
                end += dim(w, 3) * dim(h, 3);
            if (end > len || len - end < 770 || le(src, end, 2) != 256)
                continue;
            palette = src.subspan(end + 2, 768);
        }
        if (o.init("WAD", w, h))
            indexed(o, src.subspan(offset), palette, dim(w, mip), dim(h, mip), src[0] == '{');
        return;
    }
    throw std::runtime_error("No supported texture in WAD");
}
bool read_container(B b, Output &o) {
    if (le(b, 0) == 0x5ca1ab13) {
        U w = le(b, 7, 3), h = le(b, 10, 3);
        U z=le(b,13,3);
        if (b[6]!=1) {
            U dx=b[4],dy=b[5],dz=b[6];
            check(std::any_of(std::begin(grids),std::end(grids),[&](auto &g){
                return dx==g[0] && dy==g[1] && dz==g[2];
            }));
            check(z && z<=65536 && o.face<z);
            U nx=(w+dx-1)/dx,ny=(h+dy-1)/dy;
            size_t plane=size_t(nx)*ny*16;
            check(plane && (z+dz-1)/dz<=(b.size()-16)/plane);
            if (o.init("ASTC",w,h)) {
                astcSlab(o,slice(b,16+plane*(o.face/dz),plane),w,h,dx,dy,dz);
            }
            return true;
        }
        check(z == 1);
        if (o.init("ASTC", w, h)) {
            bool valid = false;
            for (auto &v : footprints)
                valid |= v[0] == b[4] && v[1] == b[5];
            check(valid);
            surface(o, b.subspan(16), w, h, {ASTC, b[4], b[5]});
        }
    } else if (is(b, "PKM 10") || is(b, "PKM 20")) {
        U w = be(b, 12, 2), h = be(b, 14, 2), t = be(b, 6, 2);
        constexpr U types[] = {ETC, ETC2, ETCAlpha, ETCAlpha, Punch, EAC, EAC2, EACS, EAC2S};
        check(t < 9 && be(b, 8, 2) == ((w + 3) & ~3u) && be(b, 10, 2) == ((h + 3) & ~3u));
        if (o.init("PKM", w, h))
            surface(o, b.subspan(16), w, h, {types[t]});
    } else if (is(b, "\xabKTX 11\xbb\r\n\x1a\n") || is(b, "\xabKTX 20\xbb\r\n\x1a\n"))
        ktx(b, o, b[5] == '2');
    else if (is(b, "sB") && b.size() >= 77 && le(b, 4, 2) == 77)
        basis(b, o);
    else if (is(b, "BLP1") || is(b, "BLP2"))
        blp(b, o, b[3] == '2');
    else if (le(b, 0) == 0x465456)
        vtf(b, o);
    else if (le(b, 0) == 0x03525650)
        pvr(b, o, false);
    else if (le(b, 0) == 52 && b.size() >= 52 && is(b.subspan(44), "PVR!"))
        pvr(b, o, true);
    else if (is(b, "WAD3") || is(b, "WAD2"))
        wad(b, o);
    else if (b.size() >= 892 && b[0] == 3 && b[1] && le(b, 44) == 892 && le(b, 36) && le(b, 40) &&
             Wide(le(b, 36)) * le(b, 40) <= b.size() - 892) {
        U w = le(b, 36), h = le(b, 40);
        if (o.init("WAL", w, h))
            indexed(o, b.subspan(892), b.subspan(120, 768), w, h, b[888] != 0);
    } else if (wal(b)) {
        U w = le(b, 32), h = le(b, 36);
        if (o.init("WAL", w, h)) {
            U mip = level(w, h, 4, o.edge);
            indexed(o, b.subspan(le(b, 40 + 4 * mip)), q2Palette, w >> mip, h >> mip, false);
        }
    } else
        return false;
    return true;
}
} // namespace texture
