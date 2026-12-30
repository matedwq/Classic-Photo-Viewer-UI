#include "color_precision.hpp"
#include "heif_parallel.hpp"
#include "read_number.hpp"
#include "professional_internal.hpp"
#include <charconv>
#include <cstring>
#include "decode_policy.hpp"
#include "jpeg.hpp"
#include "jxr.hpp"
#include "heif_alpha.hpp"
#include "heif_icc.hpp"
namespace cpv::pro {
Byte srgb(float v) {
    if (!(v > 0))
        return 0;
    if (v >= 1)
        return 255;
    static const auto table = [] {
        std::array<Byte, 65536> a{};
        for (unsigned i = 0; i < a.size(); ++i) {
            double f = i / 65535.;
            a[i] = unit(float(f <= 0.0031308 ? 12.92 * f : 1.055 * std::pow(f, 1. / 2.4) - .055));
        }
        return a;
    }();
    return table[unsigned(v * 65535 + .5f)];
}
namespace {
bool tga_header(B b) {
    if (b.size() < 18 || b[1] > 1 || (b[17] & 192) || !word(b, 12, true) || !word(b, 14, true))
        return false;
    unsigned type = b[2] & ~8u, depth = b[16];
    auto color = [](unsigned n) { return n == 15 || n == 16 || n == 24 || n == 32; };
    if (b[1] && (!word(b, 5, true) || !color(b[7])))
        return false;
    if (!b[1] && (word(b, 5, true) || b[7]))
        return false;
    if (type == 1)
        return b[1] && (depth == 8 || depth == 16);
    if (type == 2)
        return color(depth);
    return type == 3 && (depth == 8 || depth == 16);
}
Image targa(B b, ProfessionalInfo &info, bool render, unsigned edge) {
    require(tga_header(b), "Invalid Targa header");
    auto w = word(b, 12, true), h = word(b, 14, true), first = word(b, 3, true), count = word(b, 5, true);
    geometry(w, h);
    unsigned kind = b[2] & 7, depth = b[16], bits = kind == 1 ? b[7] : depth, step = (depth + 7) / 8,
             palstep = (b[7] + 7) / 8;
    bool rle = (b[2] & 8) != 0;
    Reader r{b};
    r.take(18 + b[0]);
    auto palette = r.take(count * palstep);
    Size n = Size(w) * h;
    require(r.data.size() >= (rle ? ((n + 127) / 128) * (1 + step) : n * step), "Truncated Targa pixels");
    info = {"TGA",
            rle ? "RLE" : "Uncompressed",
            kind == 1   ? "Indexed"
            : kind == 3 ? "Grayscale"
                        : "RGB",
            w,
            h,
            bits,
            kind == 3                                    ? step
            : bits == 32 || (bits == 16 && (b[17] & 15)) ? 4u
                                                         : 3u};
    if (!render)
        return {};
    Grid grid(w, h, edge);
    auto color = [&](B in, Byte *out) {
        if (kind == 1) {
            unsigned i = step == 1 ? in[0] : word(in, 0, true);
            require(i >= first && i - first < count, "Targa palette index");
            in = palette.subspan((i - first) * palstep, palstep);
        }
        out[3] = 255;
        if (kind == 3) {
            out[0] = out[1] = out[2] = in[0];
            if (step == 2)
                out[3] = in[1];
        } else if (bits < 24) {
            auto v = word(in, 0, true);
            for (unsigned c = 0; c < 3; ++c) {
                auto q = (v >> (5 * c)) & 31;
                out[c] = Byte((q << 3) | (q >> 2));
            }
            if (bits == 16 && (b[17] & 15))
                out[3] = v & 32768 ? 255 : 0;
        } else {
            std::copy_n(in.data(), 3, out);
            if (bits == 32 && (b[17] & 15))
                out[3] = in[3];
        }
    };
    const bool flipX = b[17] & 16, flipY = !(b[17] & 32);
    if (!rle) {
        for (unsigned j = 0; j < grid.image.height; ++j) {
            unsigned y = grid.y(j);
            if (flipY)
                y = h - 1 - y;
            for (unsigned i = 0; i < grid.image.width; ++i) {
                unsigned x = grid.x(i);
                if (flipX)
                    x = w - 1 - x;
                color(r.data.subspan((Size(y) * w + x) * step, step), grid.at(i, j));
            }
        }
    } else {
        auto xs = Grid::inverse(w, grid.image.width, flipX), ys = Grid::inverse(h, grid.image.height, flipY);
        for (Size k = 0; k < n;) {
            unsigned packet = r.byte(), len = (packet & 127) + 1;
            require(len <= n - k, "Targa packet overflow");
            auto samples = r.take(packet & 128 ? step : len * step);
            for (unsigned i = 0; i < len;) {
                auto j = ys[k / w];
                unsigned x = unsigned(k % w), amount = std::min(w - x, len - i);
                if (j >= 0)
                    for (unsigned a = 0; a < amount; ++a)
                        if (xs[x + a] >= 0)
                            color(samples.subspan(packet & 128 ? 0 : (i + a) * step, step),
                                  grid.at(xs[x + a], j));
                i += amount;
                k += amount;
            }
        }
    }
    return std::move(grid.image);
}
Image radiance(B b, ProfessionalInfo &info, bool render, unsigned edge, ProfessionalView view = {}) {
    Reader r{b};
    auto line = [&]() {
        auto size = std::min<Size>(r.data.size(), 8192);
        auto end = std::find(r.data.begin(), r.data.begin() + size, '\n');
        require(end != r.data.begin() + size, "Invalid Radiance header");
        auto s = r.take(Size(end - r.data.begin()) + 1);
        return Str(reinterpret_cast<const char *>(s.data()),
                   s.size() - (s.size() > 1 && s[s.size() - 2] == '\r' ? 2 : 1));
    };
    auto id = line();
    require(id == "#?RADIANCE" || id == "#?RGBE");
    bool xyz = false, format = false;
    for (;;) {
        require(b.size() - r.data.size() < 65536);
        auto field = line();
        if (field.empty())
            break;
        if (field.starts_with("FORMAT=")) {
            xyz = field == "FORMAT=32-bit_rle_xyze";
            require(!format && (xyz || field == "FORMAT=32-bit_rle_rgbe"), "Unsupported Radiance encoding");
            format = true;
        }
    }
    require(format);
    auto spec = line();
    auto spaces = [&] {
        while (!spec.empty() && (spec[0] == ' ' || spec[0] == '\t'))
            spec.remove_prefix(1);
    };
    struct Axis {
        char axis;
        bool reversed;
        unsigned length;
    };
    auto axis = [&] {
        spaces();
        require(spec.size() >= 4 && (spec[0] == '+' || spec[0] == '-') && (spec[1] == 'X' || spec[1] == 'Y'));
        Axis a{spec[1], spec[0] == (spec[1] == 'X' ? '-' : '+'), 0};
        spec.remove_prefix(2);
        spaces();
        auto [ptr, ec] = ::cpv::read_number(spec.data(), spec.data() + spec.size(), a.length);
        require(ec == std::errc{});
        spec.remove_prefix(Size(ptr - spec.data()));
        return a;
    };
    auto major = axis(), minor = axis();
    spaces();
    require(major.axis != minor.axis && spec.empty());
    bool transpose = major.axis == 'X';
    auto h = transpose ? minor.length : major.length, w = transpose ? major.length : minor.length;
    geometry(w, h);
    info = {"HDR", "Radiance RLE", xyz ? "XYZE" : "RGBE", w, h, 32, 3};
    if (!render)
        return {};
    Grid grid(w, h, edge);
    Display display(grid, view);
    unsigned n = minor.length;
    auto rows = Grid::inverse(major.length, transpose ? grid.image.width : grid.image.height, major.reversed);
    auto cols = Grid::inverse(n, transpose ? grid.image.height : grid.image.width, minor.reversed);
    const Byte *lookup = nullptr;
    if (!xyz && !view.linear && !view.shoulder && view.exposure == 1) {
        static const auto table = [] {
            std::array<Byte, 65536> out{};
            for (int e = 1; e < 256; ++e) {
                auto scale = std::ldexp(1.f, e - 136);
                for (unsigned x = 0; x < 256; ++x)
                    out[e * 256 + x] = srgb(x * scale);
            }
            return out;
        }();
        lookup = table.data();
    }
    Bytes row(n * 4);
    for (int j : rows) {
        auto tag = part(r.data, 0, 4);
        if (n >= 8 && n <= 32767 && tag[0] == 2 && tag[1] == 2 && !(tag[2] & 128)) {
            require(word(tag, 2) == n, "Radiance scanline length");
            r.take(4);
            for (unsigned c = 0; c < 4; ++c)
                for (unsigned x = 0; x < n;) {
                    unsigned code = r.byte(), len = code > 128 ? code - 128 : code;
                    require(len && len <= n - x, "Radiance packet overflow");
                    auto data = r.take(code > 128 ? 1 : len);
                    if (j >= 0) {
                        if (code > 128)
                            std::fill_n(row.data() + c * n + x, len, data[0]);
                        else
                            std::copy_n(data.data(), len, row.data() + c * n + x);
                    }
                    x += len;
                }
        } else {
            unsigned shift = 0;
            for (unsigned x = 0; x < n;) {
                auto p = r.take(4);
                if (p[0] == 1 && p[1] == 1 && p[2] == 1) {
                    require(x && shift <= 16);
                    unsigned len = unsigned(p[3]) << shift;
                    require(len <= n - x);
                    for (unsigned c = 0; c < 4; ++c)
                        std::fill_n(row.data() + c * n + x, len, row[c * n + x - 1]);
                    x += len;
                    shift += 8;
                } else {
                    for (unsigned c = 0; c < 4; ++c)
                        row[c * n + x] = p[c];
                    ++x;
                    shift = 0;
                }
            }
        }
        if (j < 0)
            continue;
        for (unsigned k = 0; k < n; ++k)
            if (cols[k] >= 0) {
                int i = cols[k];
                auto dst = transpose ? grid.at(j, i) : grid.at(i, j);
                if (lookup) {
                    const auto *curve = lookup + 256 * row[3 * n + k];
                    dst[0] = curve[row[2 * n + k]];
                    dst[1] = curve[row[n + k]];
                    dst[2] = curve[row[k]];
                    dst[3] = 255;
                    continue;
                }
                static const auto scales = [] {
                    std::array<float, 256> values{};
                    for (int i = 1; i < 256; ++i)
                        values[i] = std::ldexp(1.f, i - 136);
                    return values;
                }();
                float scale = scales[row[3 * n + k]];
                float x = row[k] * scale, y = row[n + k] * scale, z = row[2 * n + k] * scale;
                if (xyz)
                    display.store(dst, 3.24045f * x - 1.53714f * y - .49853f * z,
                                  -.96927f * x + 1.87601f * y + .04156f * z,
                                  .05564f * x - .20403f * y + 1.05723f * z);
                else
                    display.store(dst, x, y, z);
            }
    }
    return std::move(grid.image);
}
// Only inspect APP segments before the first scan. Never mistake an EXIF
// thumbnail, entropy bytes or a second photo in an MPO for a gain image.
using PrimaryMatrix=std::array<std::array<double,3>,3>;
// Columns map linear source components to linear sRGB. The inverse
// expresses that common working space in the alternate image primaries.
PrimaryMatrix inversePrimary(const PrimaryMatrix& m){
    PrimaryMatrix inv{};
    for(unsigned i=0;i<3;++i)for(unsigned j=0;j<3;++j){
        const unsigned a=(j+1)%3,b=(j+2)%3,c=(i+1)%3,d=(i+2)%3;
        inv[i][j]=m[a][c]*m[b][d]-m[a][d]*m[b][c];
    }
    const double det=m[0][0]*inv[0][0]+m[0][1]*inv[1][0]+m[0][2]*inv[2][0];
    require(std::isfinite(det)&&std::abs(det)>1e-6);
    for(auto& col:inv)for(auto& v:col){
        v/=det;
        require(std::isfinite(v)&&std::abs(v)<128);
    }
    return inv;
}
struct Gain {
    B data;
    bool alternateSpace=false;
    PrimaryMatrix fromAlternate{},toAlternate{};
    Bytes icc;
    float minimum=0,maximum=0;
    bool reverse=false;
    float weight(float headroom) const {
        float top=maximum;
        if(!top)for(auto c:channels)top=std::max(top,c.hi);
        return color::gainWeight(headroom,minimum,top)-(reverse?1.f:0.f);
    }
    struct Channel { float lo=0,hi=0,gamma=1,base=0,alternate=0; };
    std::array<Channel,3> channels{};

};
B app(B b,unsigned tag,Str prefix) {
    require(match(b,"\xff\xd8"));
    for (Size p=2,n=0;n<512 && p<4*1024*1024;++n) {
        auto marker=word(b,p);
        if (marker==0xffda || marker==0xffd9) break;
        require((marker>>8)==255);
        auto len=word(b,p+2);
        require(len>=2);
        auto v=part(b,p+4,len-2);
        if (marker==tag && match(v,prefix)) return v.subspan(prefix.size());
        p+=2+len;
    }
    return {};
}
// ISO 18477 parts 6 and 7 profile C. Only the simple additive
// configuration is invertible here. Refinements, custom matrices,
// nonlinear residuals and unsupported boxes stay on the SDR path.
// APP11 fragments of one box must be contiguous in sequence number,
// even when packets from the colour and alpha streams are interleaved.
struct XtLayer {
    std::vector<B> segments;
    unsigned remaining=0,id=0,total=0;
    void add(unsigned size,unsigned instance,unsigned seq,B payload){
        if(segments.empty()){
            require(size>8&&size<=32u*1024*1024);
            total=size;remaining=size-8;id=instance;
        }
        require(size==total&&instance==id&&seq==segments.size()+1&&!payload.empty()&&payload.size()<=remaining);
        remaining-=unsigned(payload.size());
        segments.push_back(payload);
    }
    JpegResidual decode(unsigned w,unsigned h)const{
        if(segments.size()==1)return decode_jpeg_residual(segments.front(),w,h);
        Bytes joined;
        joined.reserve(total-8);
        for(auto segment:segments)joined.insert(joined.end(),segment.begin(),segment.end());
        return decode_jpeg_residual(joined,w,h);
    }
};
struct Xt {
    B tone;
    XtLayer residual,alpha;
    bool floating=false,associated=false;
};
// Part 9 unit opacity with a sequential eight-bit base. Both straight
// and associated data can use the same independent alpha decoder.
void alphaSpec(B payload,Xt& xt){
    Reader specs{payload};
    unsigned seen=0;
    while(!specs.data.empty()){
        const unsigned len=specs.u32();
        auto key=specs.take(4);
        require(len>=8);
        auto data=specs.take(len-8);
        unsigned flag=0;
        if(match(key,"AMUL")){
            require(data.size()==10&&(data[0]==0x10||data[0]==0x20)&&
                    std::all_of(data.begin()+1,data.end(),[](Byte v){return !v;}));
            xt.associated=data[0]==0x20;
            flag=1;
        }else if(match(key,"OCON")){
            require(data.size()==3&&data[0]==3&&word(data,1)==0x1000);
            flag=2;
        }else if(match(key,"CURV")){
            require(data.size()==18&&word(data,0)==0x1510&&!dword(data,2)&&
                    dword(data,6)==std::bit_cast<unsigned>(1.f/255)&&!dword(data,10)&&!dword(data,14));
            flag=4;
        }else if(match(key,"LDCT")){
            require(data.size()==1&&!data[0]);
            flag=8;
        }else fail("JPEG XT alpha transform");
        require(!(seen&flag));seen|=flag;
    }
    require(seen==15);
}
Xt readXt(B b){
    Xt xt;
    bool brand=false,configured=false;
    bool alphaBrand=false,alphaConfigured=false;
    for(Size p=2,n=0;p<b.size()&&n<2048;++n){
        unsigned marker=word(b,p);
        if(marker==0xffda||marker==0xffd9)break;
        unsigned length=word(b,p+2);
        require((marker>>8)==255&&length>=2);
        B v=part(b,p+4,length-2);
        p+=length+2;
        if(marker!=0xffeb||!match(v,"JP"))continue;
        auto seq=dword(v,4),size=dword(v,8);
        auto type=part(v,12,4),payload=v.subspan(16);
        if(match(type,"RESI")||match(type,"ALFA")){
            auto& layer=match(type,"RESI")?xt.residual:xt.alpha;
            layer.add(size,word(v,2),seq,payload);
            continue;
        }
        require(seq==1&&size==8+payload.size());
        if(match(type,"ftyp")){
            require(!brand&&payload.size()>=12&&payload.size()%4==0&&match(payload,"jpxt"));
            bool integer=false;
            for(Size i=8;i<payload.size();i+=4){
                auto code=payload.subspan(i,4);
                xt.floating|=match(code,"xrad");
                alphaBrand|=match(code,"acfp");
                integer|=match(code,"irfp");
            }
            require(integer!=xt.floating);
            brand=true;
        }else if(match(type,"TONE")){
            require(xt.tone.empty()&&payload.size()==513&&payload[0]==8);
            xt.tone=payload.subspan(1);
        }else if(match(type,"ASPC")){
            require(brand&&alphaBrand&&!alphaConfigured);
            alphaSpec(payload,xt);
            alphaConfigured=true;
        }else if(match(type,"SPEC")){
            require(brand&&!configured);
            Reader specs{payload};
            unsigned seen=0;
            while(!specs.data.empty()){
                unsigned len=specs.u32();
                auto key=specs.take(4);
                require(len>=8);
                auto data=specs.take(len-8);
                unsigned flag=0;
                if(match(key,"LTRF")||match(key,"RTRF")){
                    require(data.size()==1&&data.front()==0x20);
                    flag=match(key,"LTRF")?4:8;
                }else if(match(key,"LPTS")){
                    require(data.size()==2&&word(data,0)==0);
                    flag=1;
                }else if(match(key,"OCON")){
                    require(data.size()==3&&data[0]==(xt.floating?0x86:0x82)&&word(data,1)==0);
                    flag=2;
                }else fail("JPEG XT transform");
                require(!(seen&flag));seen|=flag;
            }
            require(seen==3||seen==15);
            configured=true;
        }else require(match(type,"LCHK"));
    }
    require(brand&&configured&&!xt.tone.empty()&&!xt.residual.segments.empty()&&!xt.residual.remaining);
    require(alphaBrand==alphaConfigured&&alphaBrand==!xt.alpha.segments.empty()&&!xt.alpha.remaining);
    return xt;
}
Image xtImage(B b,const Xt& xt,ProfessionalView view){
    require(!view.layer);
    auto image=decode_jpeg_xt_base(b);
    const Size area=Size(image.width)*image.height;
    require(area<=32ull*1024*1024);
    const auto layer=xt.residual.decode(image.width,image.height);
    require(layer.channels==1||layer.channels==3);
    JpegResidual opacity;
    if(!xt.alpha.segments.empty()){
        opacity=xt.alpha.decode(image.width,image.height);
        require(opacity.precision==8&&opacity.channels==1);
    }
    const int middle=1<<(layer.precision-1),scale=1<<(16-layer.precision);
    std::array<int,256> tone{};
    for(unsigned i=0;i<256;++i)tone[i]=int(word(xt.tone,2*i));
    Display display(image,view);
    heif_parallel_for(0,image.height,area>=262144?4:1,[&](Size y){
        for(Size i=y*image.width;i<(y+1)*image.width;++i){
            auto p=image.pixels.data()+4*i;
            int l=layer.codes[i]-middle,u=0,v=0;
            if(layer.channels==3){
                u=layer.codes[i+area]-middle;v=layer.codes[i+2*area]-middle;
            }
            auto channel=[&](Byte sample,int chroma){
                int code=std::clamp(tone[sample]+l*scale+int((std::int64_t(chroma)*scale+32768)>>16),0,65535);
                if(!xt.floating)return code/65535.f;
                const unsigned bits=unsigned(std::min(code,0x7bff));
                if(bits<1024)return bits*0x1p-24f;
                return std::bit_cast<float>((bits<<13)+(112u<<23));
            };
            float alpha=opacity.codes.empty()?1.f:opacity.codes[i]/255.f;
            const float factor=xt.associated?(alpha>0?1/alpha:0):1;
            display.store(p,channel(p[2],91881*v)*factor,channel(p[1],-22554*u-46802*v)*factor,
                          channel(p[0],116130*u)*factor,alpha);
        }
    });
    return image;
}

Gain parseGain(Gain g,B iso,B xmp){
    if(!iso.empty()){
        Reader r{iso};
        require(r.u16()==0);
        r.u16();
        unsigned flags=r.byte();
        require(!(flags&63));
        // ISO 21496-1 can request application in the alternate colour
        // space. The gain image ICC defines its primaries, not a transfer
        // to be applied to the gain codes. Never guess an inverse CLUT.
        if(!(flags&64)){
            const auto alternate=jpeg_profile(g.data);
            if(!alternate.empty()){
                auto profile=std::make_unique<MatrixIcc>();
                read_matrix_icc(*profile,alternate,false);
                require(!profile->lut);
                g.fromAlternate=profile->columns;
                g.toAlternate=inversePrimary(profile->columns);
                g.alternateSpace=true;
            }else require(!(flags&128));
        }
        auto rational=[&](bool sign){
            unsigned a=r.u32(),d=r.u32();
            require(d!=0);
            return float((sign?double(std::bit_cast<std::int32_t>(a)):double(a))/d);
        };
        float base=rational(false),alt=rational(false);
        require(base<=16 && alt<=16 && base!=alt);
        g.reverse=base>alt;
        g.minimum=std::min(base,alt);
        g.maximum=std::max(base,alt);
        for (unsigned i=0;i<3;++i) {
            if(i && !(flags&128)){g.channels[i]=g.channels[0];continue;}
            auto& c=g.channels[i];
            c={rational(true),rational(true),rational(false),rational(true),rational(true)};
            require(c.lo>=-16 && c.hi<=16 && c.lo<=c.hi && c.gamma>0 && c.gamma<=16 &&
                    std::abs(c.base)<=1 && std::abs(c.alternate)<=1);
        }
    }else{
        require(!xmp.empty());
        Str xml(reinterpret_cast<const char*>(xmp.data()),xmp.size());
        constexpr Str uri="http://ns.adobe.com/hdr-gain-map/1.0/";
        if(auto pos=xml.find(uri);pos!=Str::npos){
            constexpr Str spaces=" \t\r\n";
            auto trim=[&](Str v){
                const auto start=v.find_first_not_of(spaces);
                return start==Str::npos?Str{}:v.substr(start,v.find_last_not_of(spaces)-start+1);
            };
            Str prefix="hdrgm";
            auto decl=xml.rfind("xmlns:",pos);
            if(decl!=Str::npos){
                auto attr=xml.substr(decl+6,pos-decl-6);
                auto eq=attr.find('=');
                if(eq!=Str::npos && (trim(attr.substr(eq+1))=="\""||trim(attr.substr(eq+1))=="'"))
                    prefix=trim(attr.substr(0,eq));
            }
            require(!prefix.empty()&&prefix.size()<=64);
            auto field=[&](Str name){
                std::string key=std::string(prefix)+":"+std::string(name);
                auto at=xml.find(key);
                if(at==Str::npos)return Str{};
                auto v=trim(xml.substr(at+key.size()));
                if(v.starts_with('>')){
                    auto end=v.find("</"+key+">");
                    require(end!=Str::npos);
                    return trim(v.substr(1,end-1));
                }
                require(v.starts_with('='));
                v=trim(v.substr(1));
                require(v.starts_with('"')||v.starts_with('\''));
                auto end=v.find(v[0],1);
                require(end!=Str::npos);
                return trim(v.substr(1,end-1));
            };
            auto capacity=[&](Str name){
                auto v=field(name);
                if(v.empty())return 0.f;
                float f{};
                auto result=::cpv::read_number(v.data(),v.data()+v.size(),f);
                require(result.ec==std::errc{}&&result.ptr==v.data()+v.size()&&
                        std::isfinite(f)&&f>=0&&f<=16);
                return f;
            };
            g.minimum=capacity("HDRCapacityMin");
            g.maximum=capacity("HDRCapacityMax");
            require(!g.maximum||g.maximum>=g.minimum);
            auto base=field("BaseRenditionIsHDR");
            g.reverse=base=="True"||base=="true"||base=="1";
            require(g.reverse||base.empty()||base=="False"||base=="false"||base=="0");
            auto read=[&](Str name,float def,float Gain::Channel::*slot){
                Str v=field(name);
                bool sequence=v.find("<rdf:Seq>")!=Str::npos;
                for(auto& c:g.channels){
                    c.*slot=def;
                    if(!sequence&&v.empty())continue;
                    if(sequence){
                        auto li=v.find("<rdf:li>");
                        require(li!=Str::npos);
                        v=trim(v.substr(li+8));
                    }
                    auto end=v.data()+v.size();
                    auto n=::cpv::read_number(v.data(),end,c.*slot);
                    require(n.ec==std::errc{}&&std::isfinite(c.*slot));
                    if(sequence){
                        v=trim(v.substr(n.ptr-v.data()));
                        require(v.starts_with("</rdf:li>"));
                    }else require(n.ptr==end);
                }
            };
            read("GainMapMin",0,&Gain::Channel::lo);
            read("GainMapMax",1,&Gain::Channel::hi);
            read("Gamma",1,&Gain::Channel::gamma);
            read("OffsetSDR",1.f/64,&Gain::Channel::base);
            read("OffsetHDR",1.f/64,&Gain::Channel::alternate);
            if(g.reverse)for(auto& c:g.channels)std::swap(c.base,c.alternate);
            for(auto c:g.channels)require(c.lo>=-16&&c.lo<=c.hi&&c.hi<=16&&c.gamma>0&&c.gamma<=16&&
                c.base>=0&&c.base<=1&&c.alternate>=0&&c.alternate<=1);
            return g;
        }
        require(xml.find("urn:com:apple:photo:2020:aux:hdrgainmap")!=Str::npos);
        constexpr Str key="<HDRGainMap:HDRGainMapHeadroom>";
        auto at=xml.find(key);
        // Apple stores headroom in stops. Older version 1 XMP has no
        // explicit value. Use the conventional three-stop rendering.
        if(at==Str::npos){
            require(xml.find("<HDRGainMap:HDRGainMapVersion>65536</")!=Str::npos);
            for(auto& c:g.channels)c.hi=3;
            return g;
        }
        float headroom=0;
        auto end=xml.data()+xml.size();
        auto parsed=::cpv::read_number(xml.data()+at+key.size(),end,headroom);
        require(parsed.ec==std::errc{} && parsed.ptr<end && *parsed.ptr=='<' && headroom>0 && headroom<=16);
        for(auto& c:g.channels)c.hi=headroom;
    }
    return g;
}
Gain phoneGain(B b,Image* gain,unsigned* maximum){
    B iso,xmp;
    require(heif_gain(b,gain,maximum,iso,xmp));
    Gain g;
    if(!iso.empty()||!xmp.empty())return parseGain(g,iso,xmp);
    // Apple v1 files without headroom use a three-stop estimate.
    for(auto& c:g.channels)c.hi=3;
    return g;
}
Gain gainMetadata(B b) {
    Gain g;
    auto mp=app(b,0xffe2,Str("MPF\0",4));
    bool le=match(mp,"II");
    require((le||match(mp,"MM")) && word(mp,2,le)==42);
    Size q=dword(mp,4,le), count=word(mp,q,le);
    require(count<=128);
    for(Size i=0;i<count;++i){
        Size p=q+2+12*i;
        if(word(mp,p,le)!=0xb002)continue;
        require(word(mp,p+2,le)==7 && dword(mp,p+4,le)>=32);
        Size entry=dword(mp,p+8,le);
        Size len=dword(mp,entry+20,le);
        Size start=Size(mp.data()-b.data())+dword(mp,entry+24,le);
        // MP offsets are authoritative. Accept zero padding for alignment,
        // but never search entropy data for an unreferenced second SOI.
        require(start<=b.size()&&len<=64u*1024*1024);
        Size end=start;
        while(end>2&&start-end<4096&&!b[end-1])--end;
        require(end>=2&&word(b,end-2)==0xffd9);
        g.data=part(b,start,len);
        break;
    }
    require(match(g.data,"\xff\xd8"));
    g.icc=jpeg_profile(b);
    auto iso=app(g.data,0xffe2,Str("urn:iso:std:iso:ts:21496:-1\0",28));
    auto xmp=iso.empty()?app(g.data,0xffe1,Str("http://ns.adobe.com/xap/1.0/\0",29)):B{};
    return parseGain(g,iso,xmp);
}
// Wide-gamut JPEGs have no gain plane. Preserve negative primary
// contributions through the float surface and clip only in the SDR copy.
Image profileImage(B b,ProfessionalView view) {
    require(view.layer==0);
    auto profile=std::make_unique<MatrixIcc>();
    auto icc=jpeg_profile(b);
    read_matrix_icc(*profile,icc,gray_icc(icc));
    auto image=decode_jpeg(b);
    Display display(image,view);
    std::array<std::array<std::array<float,3>,256>,3> table{};
    if(!profile->lut)for(unsigned c=0;c<3;++c)for(unsigned i=0;i<256;++i){
        const auto x=i*4096./255;
        unsigned k=std::min(4095u,unsigned(x));
        const auto& curve=profile->curves[c];
        double t=std::lerp(curve[k],curve[k+1],x-k);
        for(unsigned j=0;j<3;++j)table[c][i][j]=float(t*profile->columns[c][j]);
    }
    heif_parallel_for(0,image.height,image.pixels.size()>=1048576?4:1,[&](Size row){
        auto p=image.pixels.data()+4*row*image.width;
        for(unsigned x=0;x<image.width;++x,p+=4){
            if(profile->lut){
                auto v=profile->lookup({p[2]/255.,p[1]/255.,p[0]/255.});
                display.store(p,float(v[0]),float(v[1]),float(v[2]),p[3]/255.f);
            }else{
                const auto &r=table[0][p[2]],&g=table[1][p[1]],&blue=table[2][p[0]];
                display.store(p,r[0]+g[0]+blue[0],r[1]+g[1]+blue[1],r[2]+g[2]+blue[2],p[3]/255.f);
            }
        }
    });
    return image;
}
Image gainImage(B b,ProfessionalView view) {
    require(!view.layer);
    bool phone=!match(b,"\xff\xd8");
    Gain g;
    if(!phone){
        try{g=gainMetadata(b);}
        catch(const std::runtime_error&){
            if(!app(b,0xffeb,"JP").empty())return xtImage(b,readXt(b),view);
            return profileImage(b,view);
        }
    }
    bool base=false;
    auto src=phone?decode_heif_image_primary(b,&base):decode_jpeg(b);
    if(!g.reverse && !view.linear && !view.shoulder && view.exposure==1){
        if(!phone&&!g.icc.empty())manage_jpeg(src,b);
        return src;
    }
    Image gain;
    unsigned maximum=255;
    if(phone){
        g=phoneGain(b,&gain,&maximum);
        if(!maximum){phone=false;maximum=255;}
    }else if(g.weight(view.linear||view.shoulder?view.headroom:1.f)!=0)gain=decode_jpeg(g.data);
    require(gain.width<=src.width && gain.height<=src.height);
    // All source channels are consumed before writing the output pixel.
    Display display(src,view);
    std::array<std::array<float,256>,3> transfer{};
    std::array<std::array<double,3>,3> matrix{{{1,0,0},{0,1,0},{0,0,1}}};
    if(!g.icc.empty()){
        auto profile=std::make_unique<MatrixIcc>();
        read_matrix_icc(*profile,g.icc,gray_icc(g.icc));
        require(!profile->lut);
        matrix=profile->columns;
        for(unsigned c=0;c<3;++c)for(unsigned i=0;i<256;++i){
            double v=i*4096./255;
            unsigned k=std::min(4095u,unsigned(v));
            transfer[c][i]=float(std::lerp(profile->curves[c][k],profile->curves[c][k+1],v-k));
        }
    }else for(auto& t:transfer)for(unsigned i=0;i<256;++i){
        float v=i/255.f;
        t[i]=v<=.04045f?v/12.92f:std::pow((v+.055f)/1.055f,2.4f);
    }
    struct Sample { unsigned lo,hi; float f; };
    auto sample=[](unsigned i,unsigned n,unsigned m){
        double v=std::clamp((i+.5)*m/n-.5,0.,double(m-1));
        return Sample{unsigned(v),std::min(unsigned(v)+1,m-1),float(v-unsigned(v))};
    };
    const float weight=g.weight(view.linear||view.shoulder?view.headroom:1.f);
    const bool alternate=g.alternateSpace&&weight!=0;
    PrimaryMatrix toGain{};
    if(alternate){
        for(unsigned c=0;c<3;++c)for(unsigned j=0;j<3;++j)for(unsigned i=0;i<3;++i)
            toGain[c][j]+=matrix[c][i]*g.toAlternate[i][j];
        matrix=g.fromAlternate;
    }
    const bool direct=weight!=0&&gain.width==src.width&&gain.height==src.height&&!phone;
    std::vector<Sample> columns(weight==0||direct?0:src.width);
    for(unsigned x=0;x<columns.size();++x)columns[x]=sample(x,src.width,gain.width);
    // One gain sample and exponent per pixel when the map and
    // the three transfer functions are identical.
    const bool shared=weight!=0&&std::all_of(g.channels.begin()+1,g.channels.end(),[&](auto k){
        auto a=g.channels[0];return k.lo==a.lo&&k.hi==a.hi&&k.gamma==a.gamma;
    })&&(phone||(!g.data.empty()&&[&]{
        for(unsigned tag:{0xffc0u,0xffc1u,0xffc2u}){
            auto frame=app(g.data,tag,{});
            if(frame.size()>=6)return frame[5]==1;
        }
        return false;
    }()));
    // At 1:1 the interpolation fractions are exactly zero. Tabulate every
    // possible code with the same transfer and exponent, without quantizing.
    auto multiplier=[&](unsigned c,float t){
        const auto k=g.channels[c];
        if(k.gamma!=1)t=std::pow(t,1/k.gamma);
        return std::exp2(weight*std::lerp(k.lo,k.hi,t));
    };
    std::array<std::array<float,256>,3> factors;
    const bool uniformCodes=!phone&&!direct&&weight!=0&&!decode_policy.scalar&&
                            Size(src.width)*src.height>=4096;
    if(direct||uniformCodes)for(unsigned c=0;c<(shared?1u:3u);++c)
        for(unsigned i=0;i<256;++i)factors[c][i]=multiplier(c,i/255.f);
    const auto workers=Size(src.width)*src.height>=262144?4u:1u;
    // A full-sized map in the base sRGB primaries needs no interpolation
    // or matrix product. Keep the exact transfer, offsets and exposure.
    // Scalar mode remains an independent reference including signed zero.
    if(direct&&!alternate&&g.icc.empty()&&!decode_policy.scalar){
        auto render=[&]<bool mono>(){
            heif_parallel_for(0,src.height,workers,[&](Size row){
                const auto begin=row*src.width*4;
                auto p=src.pixels.data()+begin;
                auto m=gain.pixels.data()+begin;
                std::uint32_t previous=0,previousMap=0;
                for(unsigned x=0;x<src.width;++x,p+=4,m+=4){
                    std::uint32_t pixel,map;
                    std::memcpy(&pixel,p,4);
                    std::memcpy(&map,m,4);
                    if(x&&previous==pixel&&previousMap==map){
                        std::memcpy(p,p-4,4);
                        if(view.linear){
                            auto q=view.linear->data()+begin+4*x;
                            std::memcpy(q,q-4,4*sizeof(float));
                        }
                        continue;
                    }
                    previous=pixel;previousMap=map;
                    auto channel=[&](unsigned c){
                        const auto& k=g.channels[c];
                        const auto i=mono?0u:c;
                        const auto value=(transfer[c][p[2-c]]+k.base)*factors[i][m[2-i]]-k.alternate;
                        return 0.f+value;
                    };
                    display.store(p,channel(0),channel(1),channel(2));
                }
            });
        };
        if(shared)render.template operator()<true>();
        else render.template operator()<false>();
        return src;
    }
    heif_parallel_for(0,src.height,workers,[&](Size rowIndex){
        const unsigned y=unsigned(rowIndex);
        auto v=columns.empty()?Sample{}:sample(y,src.height,gain.height);
        for(unsigned x=0;x<src.width;++x){
            auto u=columns.empty()?Sample{}:columns[x];
            auto p=src.pixels.data()+4*(Size(y)*src.width+x);
            float rgb[3]{},base[3]{};
            if(alternate)for(unsigned i=0;i<3;++i)for(unsigned j=0;j<3;++j)
                base[j]+=float(toGain[i][j])*transfer[i][p[2-i]];
            float factor=1;
            for(unsigned c=0;c<3;++c){
                auto line=[&](unsigned row){
                    auto a=gain.pixels.data()+4*Size(row)*gain.width;
                    auto code=[&](unsigned x){
                        return phone?float(a[4*x]+256*a[4*x+1]):float(a[4*x+2-c]);
                    };
                    return std::lerp(code(u.lo),code(u.hi),u.f);
                };
                auto k=g.channels[c];
                if(weight!=0&&(!shared||!c)){
                    if(direct)factor=factors[c][gain.pixels[4*(Size(y)*src.width+x)+2-c]];
                    else if(uniformCodes){
                        const auto top=gain.pixels.data()+Size(v.lo)*gain.width*4;
                        const auto bottom=gain.pixels.data()+Size(v.hi)*gain.width*4;
                        const auto a=top[4*u.lo+2-c],b=top[4*u.hi+2-c];
                        const auto d=bottom[4*u.lo+2-c],e=bottom[4*u.hi+2-c];
                        if(a==b&&a==d&&a==e)factor=factors[c][a];
                        else factor=multiplier(c,std::lerp(std::lerp(float(a),float(b),u.f),
                            std::lerp(float(d),float(e),u.f),v.f)/maximum);
                    }else factor=multiplier(c,std::lerp(line(v.lo),line(v.hi),v.f)/maximum);
                }
                const auto initial=alternate?base[c]:transfer[c][p[2-c]];
                float value=weight==0?initial:(initial+k.base)*factor-k.alternate;
                for(unsigned j=0;j<3;++j)rgb[j]+=float(matrix[c][j])*value;
            }
            display.store(p,rgb[0],rgb[1],rgb[2]);
        }
    });
    return src;
}

Image run(B b, ProfessionalInfo &info, bool render, unsigned edge) {
    require(edge <= 1024);
    if (match(b, "8BPS"))
        return photoshop(b, info, render, edge);
    if (match(b, "\x76\x2f\x31\x01"))
        return exr(b, info, render, edge);
    if (match(b, "#?"))
        return radiance(b, info, render, edge);
    if (tga_header(b) && !match(b, "SDPX") && !match(b, "XPDS"))
        return targa(b, info, render, edge);
    return film(b, info, render, edge);
}
} // namespace
} // namespace cpv::pro
namespace cpv {
bool png_hdr_signature(ProfessionalBytes) noexcept;
Image decode_png_hdr(ProfessionalBytes,const ProfessionalView&);
bool hdr_signature(ProfessionalBytes b) noexcept {
    if(jxr_signature(b))return jxr_hdr(b);
    if(!b.empty()&&b.front()==137)return png_hdr_signature(b);
    if(b.size()>=12&&pro::match(b.subspan(4),"ftyp")){
        auto prefix=pro::Str(reinterpret_cast<const char*>(b.data()),std::min<pro::Size>(b.size(),4u<<20));
        if(prefix.substr(0,72).find("heic")==pro::Str::npos&&prefix.find("aux:hdrgainmap")==pro::Str::npos)return false;
        try{(void)pro::phoneGain(b,nullptr,nullptr);return true;}catch(const std::exception&){return false;}
    }
    if (pro::match(b,"\xff\xd8")) {
        try { (void)pro::gainMetadata(b); return true; }
        catch (const std::exception&) {
            try{
                if(!pro::app(b,0xffeb,"JP").empty()){(void)pro::readXt(b);return true;}
                auto icc=jpeg_profile(b);
                if(icc.empty())return false;
                auto profile=std::make_unique<MatrixIcc>();
                read_matrix_icc(*profile,icc,gray_icc(icc));
                return true;
            }catch(const std::exception&){return false;}
        }
    }
    return pro::match(b, "\x80\x2a\x5f\xd7") || pro::match(b, "\xd7\x5f\x2a\x80") ||
           ((pro::match(b,"SDPX") || pro::match(b,"XPDS")) && b.size() >= 1664 &&
            ((b[800] >= 50 && b[800] <= 52) || b[800]==6 || (b[800]>=1 && b[800]<=4)) && b[801] >= 1 && b[801] <= 3) ||
           pro::match(b, "\x76\x2f\x31\x01") || pro::match(b, "#?RADIANCE") || pro::match(b, "#?RGBE");
}
Image decode_hdr(ProfessionalBytes b, const ProfessionalView &view) {
    if(jxr_signature(b))return decode_jxr_hdr(b,view);
    if(!b.empty()&&b.front()==137)return decode_png_hdr(b,view);
    if(pro::match(b,"\xff\xd8"))return pro::gainImage(b,view);
    pro::require(hdr_signature(b));
    if(b.size()>=12&&pro::match(b.subspan(4),"ftyp"))return pro::gainImage(b,view);
    ProfessionalInfo info;
    if (b[0] == '#')
        return pro::radiance(b, info, true, 0, view);
    if (b[0] != 0x76)
        return pro::film(b, info, true, 0, view);
    return pro::exr(b, info, true, 0, view);
}
bool professional_signature(ProfessionalBytes b) noexcept {
    using namespace pro;
    return match(b, "8BPS") || match(b, "\x76\x2f\x31\x01") || match(b, "#?RADIANCE") || match(b, "#?RGBE") ||
           match(b, "SDPX") || match(b, "XPDS") || match(b, "\x80\x2a\x5f\xd7") ||
           match(b, "\xd7\x5f\x2a\x80") || tga_header(b);
}
ProfessionalInfo professional_info(ProfessionalBytes b) {
    ProfessionalInfo info;
    pro::run(b, info, false, 0);
    return info;
}
Image decode_professional(ProfessionalBytes b, unsigned edge, bool* saved_composite) {
    ProfessionalInfo info;
    auto image=pro::run(b, info, true, edge);
    if(saved_composite)*saved_composite=pro::match(b,"8BPS") && info.compression!="Layer composite";
    return image;
}
} // namespace cpv
