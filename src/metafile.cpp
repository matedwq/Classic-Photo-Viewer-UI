#include "scene.hpp"
#include "svg.hpp"
#include "cyrillic.hpp"
#include <algorithm>
#include <bit>
#include <charconv>
#include <cmath>
#include <map>
#include <numbers>
#include <string>

namespace cpv::scene {
namespace {
// Interpret records as data only. Do not play a metafile through GDI, resolve
// external objects, invoke escapes or splice record strings into XML.
using Str = std::string;
double i16(B r, size_t p) {
    return int16_t(le(r, p, 2));
}
double i32(B r, size_t p) {
    return int32_t(le(r, p));
}
double real(B r, size_t p) {
    float x = std::bit_cast<float>(le(r, p));
    require(std::abs(x) <= 1e7);
    return x;
}
Str num(double d) {
    require(std::abs(d) <= 1e7);
    char buf[48];
    auto result = std::to_chars(buf, buf + 48, d, std::chars_format::general, 10);
    require(result.ec == std::errc{});
    return Str(buf, result.ptr);
}
Str pair(double x, double y) {
    return num(x) + " " + num(y);
}
Str color(unsigned v, bool argb = false) {
    Str s = "#";
    auto add = [&](unsigned c) {
        s += "0123456789abcdef"[(c >> 4) & 15];
        s += "0123456789abcdef"[c & 15];
    };
    if (argb) {
        add(v >> 16);
        add(v >> 8);
        add(v);
        add(v >> 24);
    } else {
        add(v);
        add(v >> 8);
        add(v >> 16);
    }
    return s;
}
struct Object {
    int type = 0;
    Str ink = "none";
    double size = 1;
    unsigned hatch=6,style=0,charset=0;
    double angle=0;
};
struct Matrix {
    double a = 1, b = 0, c = 0, d = 1, e = 0, f = 0;
    Matrix operator*(Matrix m) const {
        return {a * m.a + c * m.b, b * m.a + d * m.b,     a * m.c + c * m.d,
                b * m.c + d * m.d, a * m.e + c * m.f + e, b * m.e + d * m.f + f};
    }
    Str svg() const { return "matrix(" + pair(a, b) + " " + pair(c, d) + " " + pair(e, f) + ")"; }
};
struct State {
    Str pen = "#000000", brush = "#ffffff", text = "#000000";
    double width = 1, size = 12, x = 0, y = 0, ox = 0, oy = 0, vx = 0, vy = 0, wx = 0, wy = 0, dx = 0, dy = 0;
    Matrix world;
    bool even = true,opaque=true;
    Str background="white";
    unsigned hatch=6,style=0,charset=0;
    double angle=0;
    unsigned align=0;
    Matrix matrix() const {
        double sx = wx && dx ? dx / wx : 1, sy = wy && dy ? dy / wy : 1;
        return Matrix{sx, 0, 0, sy, vx - ox * sx, vy - oy * sy} * world;
    }
};
struct Reader {
    State dc;
    std::vector<State> stack;
    std::map<unsigned, Object> objects;
    Str body, plus, path;
    bool recording = false;
    double x = 0, y = 0, w = 0, h = 0;
    unsigned count = 0;
    Matrix transform;
    std::map<unsigned, Str> brushes, paths;
    std::map<unsigned, Object> pens;
    size_t stored = 0;
    B bitmap;
    SvgAssets assets;
    // Preserve paint order in mixed vector/raster files. The source scanlines
    // are finite, padded and may run upwards. AC_SRC_ALPHA stores associated
    // channels, unlike the straight BGRA used by the document renderer.
    void place(B info,B data,double sx,double sy,double sw,double sh,
               double dx,double dy,double dw,double dh,unsigned opacity=255,
               bool associated=false,unsigned key=0xffffffffu) {
        if(info.size()<40 || le(info,0)!=40 || le(info,12,2)!=1 || le(info,16) || le(info,32) ||
           assets.decoded.size()>=256 || !dw || !dh || !(w>0 && h>0))return;
        auto bpp=le(info,14,2);
        double width=i32(info,4),height=std::abs(i32(info,8));
        if((bpp!=24&&bpp!=32)||(associated&&bpp!=32)||sx<0||sy<0||sw<=0||sh<=0||
           sx+sw>width||sy+sh>height||sw>65536||sh>65536||sw*sh*4+assets.bytes>(64u<<20))return;
        size_t step=bpp/8, stride=(size_t(width)*step+3)&~size_t(3);
        if(size_t(height)>data.size()/stride)return;
        Image im{unsigned(sw),unsigned(sh)};
        im.pixels.resize(size_t(sw)*size_t(sh)*4);
        for(unsigned row=0;row<im.height;++row){
            size_t line=size_t(sy)+row;
            if(i32(info,8)>0)line=size_t(height)-line-1;
            auto in=data.data()+line*stride+size_t(sx)*step;
            auto out=im.pixels.data()+size_t(row)*im.width*4;
            for(unsigned col=0;col<im.width;++col,in+=step,out+=4){
                unsigned a=associated?in[3]:255;
                for(unsigned c=0;c<3;++c)
                    out[c]=uint8_t(associated&&a?std::min(255u,(255u*in[c]+a/2)/a):in[c]);
                unsigned rgb=unsigned(in[0])<<16|unsigned(in[1])<<8|in[2];
                out[3]=uint8_t(key==rgb?0:a);
            }
        }
        unsigned id=unsigned(assets.decoded.size());
        assets.bytes+=im.pixels.size();
        assets.decoded.emplace(id,std::move(im));
        auto m=dc.matrix()*Matrix{dw,0,0,dh,dx,dy};
        add("<image href='#raster"+std::to_string(id)+"' width='1' height='1' preserveAspectRatio='none' transform='"+
            m.svg()+"' opacity='"+num(opacity/255.)+"'/>");
    }
    void raster(B header, B bits) {
        if (!bitmap.empty() || header.size() < 40 || le(header, 0) != 40 ||
            header.size() + bits.size() > (64u << 20))
            return;
        if (header.data() + header.size() == bits.data())
            bitmap = {header.data(), header.size() + bits.size()};
    }
    void add(Str str, bool enhanced = false) {
        auto &dst = enhanced ? plus : body;
        require(dst.size() + str.size() < 8 * 1024 * 1024);
        dst += str;
    }
    std::map<Str,Str> patterns;
    Str brush(){
        if(dc.hatch>=6)return dc.brush;
        // GDI brush style 2. The background mode belongs to the DC at
        // paint time, so one selected brush can produce several patterns.
        auto key=dc.brush+std::to_string(dc.hatch)+(dc.opaque?dc.background:"");
        if(auto it=patterns.find(key);it!=patterns.end())return it->second;
        if(patterns.size()>=128)return dc.brush;
        static constexpr const char* strokes[]={
            "M0 4H8","M4 0V8","M0 0L8 8","M0 8L8 0",
            "M0 4H8M4 0V8","M0 0L8 8M0 8L8 0"};
        Str id="hatch"+std::to_string(patterns.size());
        Str pattern="<defs><pattern id='"+id+"' patternUnits='userSpaceOnUse' width='8' height='8'>";
        if(dc.opaque)pattern+="<rect width='8' height='8' fill='"+dc.background+"'/>";
        add(pattern+"<path fill='none' stroke='"+dc.brush+"' d='"+strokes[dc.hatch]+"'/></pattern></defs>");
        return patterns.emplace(key,"url(#"+id+")").first->second;
    }
    void shape(Str geom, bool fill = true, bool line = true) {
        if (geom.empty())
            return;
        if(line&&dc.style>=1&&dc.style<=4){
            // PS_DASH, PS_DOT, PS_DASHDOT, PS_DASHDOTDOT in pen units.
            static constexpr unsigned pattern[4][6]={{4,2},{1,2},{4,2,1,2},{4,2,1,2,1,2}};
            geom+=" stroke-dasharray='";
            for(auto unit:pattern[dc.style-1])if(unit)geom+=num(unit*dc.width)+" ";
            geom+="'";
        }
        add(geom + " transform='" + dc.matrix().svg() + "' fill='" + (fill ? brush() : "none") + "' fill-rule='" +
            (dc.even ? "evenodd" : "nonzero") + "' stroke='" + (line ? dc.pen : "none") + "' stroke-width='" +
            num(dc.width) + "'/>");
    }
    void vector(Str d, bool fill = true, bool line = true) {
        if (d.empty())
            return;
        if (recording) {
            require(path.size() + d.size() < 4 * 1024 * 1024);
            path += d;
        } else
            shape("<path d='" + d + "'", fill, line);
    }
    void line(double u, double v, bool move) {
        if (!move)
            vector((recording && !path.empty() ? "" : "M" + pair(dc.x, dc.y)) + "L" + pair(u, v), false);
        else if (recording)
            vector("M" + pair(u, v));
        dc.x = u;
        dc.y = v;
    }
    static Str box(double u, double v, double r, double b, bool oval) {
        if (oval)
            return "<ellipse cx='" + num((u + r) / 2) + "' cy='" + num((v + b) / 2) + "' rx='" +
                   num(std::abs(r - u) / 2) + "' ry='" + num(std::abs(b - v) / 2) + "'";
        return "<rect x='" + num(std::min(u, r)) + "' y='" + num(std::min(v, b)) + "' width='" +
               num(std::abs(r - u)) + "' height='" + num(std::abs(b - v)) + "'";
    }
    void poly(B r, unsigned n, bool small, unsigned op, Str* compound=nullptr) {
        require(n <= 160000);
        bool to = op == 5 || op == 6, curve = op == 2 || op == 5;
        if (!n)
            return;
        auto coord = small ? i16 : i32;
        unsigned z = small ? 2 : 4;
        Str d = to && (!recording || path.empty()) ? "M" + pair(dc.x, dc.y) : "";
        double u = 0, v = 0;
        for (unsigned i = 0; i < n; ++i) {
            u = coord(r, 2 * i * z);
            v = coord(r, (2 * i + 1) * z);
            d += (!i && !to) ? "M" : curve ? ((i + unsigned(to) + 2) % 3 ? " " : "C") : "L";
            d += pair(u, v);
        }
        if (to) {
            dc.x = u;
            dc.y = v;
        }
        if (op == 3)
            d += "Z";
        if(compound){
            require(compound->size()+d.size()<4*1024*1024);
            *compound+=d;
        }else vector(d, op == 3);
    }
    void label(B b, unsigned n, bool wide, double u, double v) {
        require(n <= 16384);
        Str s;
        for (unsigned i = 0; i < n; i++) {
            auto c = le(b, i * (wide ? 2 : 1), wide ? 2 : 1);
            if(!wide&&dc.charset==204)c=windows_cyrillic(c);
            if(c=='&')s+="&amp;";
            else if(c=='<')s+="&lt;";
            else if(c=='>')s+="&gt;";
            else if (c >= 32 && c < 127)
                s += char(c);
            else if ((wide||dc.charset==204)&&c>=160&&c<0xd800) {
                if(c>=2048){
                    s+=char(224|(c>>12));
                    s+=char(128|((c>>6)&63));
                }else s+=char(192|(c>>6));
                s += char(128 | (c & 63));
            } else
                s += ' ';
        }
        if(s.empty())return;
        if(dc.align&1){u=dc.x;v=dc.y;}
        auto mat=dc.matrix();
        const auto theta=-dc.angle*std::numbers::pi/1800.;
        const auto co=std::cos(theta),sn=std::sin(theta);
        if(dc.angle!=0){
            mat=mat*Matrix{co,sn,-sn,co,u,v};
            u=v=0;
        }
        Str anchor=(dc.align&6)==6?" text-anchor='middle'":(dc.align&6)==2?" text-anchor='end'":"";
        if((dc.align&24)==8)v-=.2*dc.size;
        add("<text transform='" + mat.svg() + "' x='" + num(u) + "' y='" + num(v) + "' font-size='" +
            num(dc.size) + "' fill='" + dc.text + "'"+anchor+">" + s + "</text>");
        if(dc.align&1){
            auto advance=.55*n*dc.size;
            dc.x+=co*advance;dc.y+=sn*advance;
        }
    }
    void textBox(B b,unsigned n,bool wide,double u,double v,unsigned flags,B rect,bool narrow=false){
        if(flags&16)return; // glyph indices do not carry character codes
        if(flags&6){
            auto coord=[&](unsigned i){return narrow?i16(rect,i*2):i32(rect,i*4);};
            Str area=box(coord(0),coord(1),coord(2),coord(3),false)+" transform='"+dc.matrix().svg()+"'";
            if(flags&2)add(area+" fill='"+dc.background+"'/>");
            if(flags&4){
                auto id="textClip"+std::to_string(count);
                // Emit four corners, with no repeated arc endpoints. A
                // rectangular clip can then stay in sample coordinates
                // instead of charging a full-page mask for each label.
                auto rectPath="M"+pair(coord(0),coord(1))+"H"+num(coord(2))+
                              "V"+num(coord(3))+"H"+num(coord(0))+"Z";
                add("<defs><clipPath id='"+id+"'><path d='"+rectPath+"' transform='"+
                    dc.matrix().svg()+"'/></clipPath></defs><g clip-path='url(#"+id+")'>");
            }
        }
        label(b,n,wide,u,v);
        if(flags&4)add("</g>");
    }
    void polyDraw(B r,bool small){
        unsigned n=le(r,24),step=small?4:8;
        require(n<=160000);
        auto pts=slice(r,28,n*step),types=slice(r,28+n*step,n);
        auto coord=[&](unsigned i,unsigned j){return small?i16(pts,i*4+j*2):i32(pts,i*8+j*4);};
        Str d=recording&&!path.empty()?"":"M"+pair(dc.x,dc.y);
        for(unsigned i=0;i<n;){
            unsigned op=types[i]&~1u,span=op==4?3:1;
            if((op!=2&&op!=4&&op!=6)||span>n-i)return;
            d+=op==6?'M':op==4?'C':'L';
            for(unsigned k=0;k<span;k++,i++){
                if((types[i]&~1u)!=op)return;
                dc.x=coord(i,0);dc.y=coord(i,1);
                if(k)d+=' ';
                d+=pair(dc.x,dc.y);
            }
            if(types[i-1]&1)d+='Z';
        }
        if(n)vector(std::move(d),false);
    }
    void save() {
        require(stack.size() < 64);
        stack.push_back(dc);
    }
    void restore(double level) {
        int64_t k = level < 0 ? int64_t(stack.size()) + int64_t(level) : int64_t(level) - 1;
        if (k >= 0 && uint64_t(k) < stack.size()) {
            dc = stack[size_t(k)];
            stack.resize(size_t(k));
        }
    }
    void select(unsigned id, unsigned stock) {
        if (id & stock) {
            id &= ~stock;
            if (id <= 5) {
                static constexpr const char *b[] = {"white", "#c0c0c0", "#808080", "#404040", "black", "none"};
                dc.brush = b[id];dc.hatch=6;
            } else if (id <= 8) {
                dc.pen = id == 6 ? "white" : id == 7 ? "black" : "none";
                dc.width = 1;dc.style=0;
            }
            return;
        }
        auto o = objects.find(id);
        if (o == objects.end())
            return;
        auto &v = o->second;
        if (v.type == 1) {
            dc.pen = v.ink;
            dc.width = v.size;dc.style=v.style;
        }
        if (v.type == 2){
            dc.brush = v.ink;
            dc.hatch=v.hatch;
        }
        if (v.type == 3){
            dc.size = v.size;
            dc.charset=v.charset;
            dc.angle=v.angle;
        }
    }
    void create(unsigned id, Object o) {
        require(objects.size() < 16384);
        objects.insert_or_assign(id, std::move(o));
    }
    void wmf(unsigned op, B p) {
        auto s = [&](unsigned i) { return i16(p, i * 2); };
        if ((op == 0xf43 || op == 0xb41) && p.size() > (op == 0xf43 ? 22 : 20)) {
            auto dib = p.subspan(op == 0xf43 ? 22 : 20);
            if (dib.size() >= 40 && le(dib, 0) == 40 && dib.size() <= (64u << 20))
                bitmap = dib;
            if(dib.size()>=40&&le(p,0)==0xcc0020&&(op!=0xf43||!le(p,4,2))){
                unsigned k=op==0xf43?3:2;
                place(dib.first(40),dib.subspan(40),s(k+3),s(k+2),s(k+1),s(k),s(k+7),s(k+6),s(k+5),s(k+4));
            }
        } else if(op==0x102)dc.opaque=s(0)==2;
        else if(op==0x201)dc.background=color(le(p,0));
        else if (op == 0x20b) {
            dc.ox = s(1);
            dc.oy = s(0);
        } else if (op == 0x20c) {
            dc.wx = s(1);
            dc.wy = s(0);
            if (!w || !h) {
                w = std::abs(dc.wx);
                h = std::abs(dc.wy);
            }
        } else if (op == 0x20d) {
            dc.vx = s(1);
            dc.vy = s(0);
        } else if (op == 0x20e) {
            dc.dx = s(1);
            dc.dy = s(0);
        } else if (op == 0x104)
            dc.even = s(0) == 1;
        else if (op == 0x1e)
            save();
        else if (op == 0x127)
            restore(s(0));
        else if (op == 0x12d)
            select(le(p, 0, 2), 0x8000);
        else if (op == 0x1f0)
            objects.erase(le(p, 0, 2));
        else if (op == 0x2fa || op == 0x2fc || op == 0x2fb || op == 0x142 || op == 0xf7 || op == 0x6ff ||
                 op == 0x1f9) {
            unsigned id = 0;
            while (objects.contains(id)) {
                require(++count <= 2000000);
                ++id;
            }
            if (op == 0x2fa)
                create(id, {1, (le(p, 0, 2) & 15) == 5 ? "none" : color(le(p, 6)), std::max(1., std::abs(s(1))),6,le(p,0,2)&15u});
            else if (op == 0x2fc)
                create(id, {2, s(0) == 1 ? "none" : color(le(p, 2)),1,s(0)==2&&p.size()>=8?le(p,6,2):6u});
            else if (op == 0x2fb)
                create(id, {3, {}, std::abs(s(0)),6,0,p.size()>13?unsigned(p[13]):0u,p.size()>=6?s(2):0.});
            else
                create(id, {});
        } else if(op==0x12e)dc.align=le(p,0,2);
        else if (op == 0x209)
            dc.text = color(le(p, 0));
        else if (op == 0x214 || op == 0x213)
            line(s(1), s(0), op == 0x214);
        else if (op == 0x418 || op == 0x41b)
            shape(box(s(3), s(2), s(1), s(0), op == 0x418));
        else if (op == 0x324 || op == 0x325) {
            unsigned n = le(p, 0, 2);
            poly(p.subspan(2), n, true, op == 0x324 ? 3 : 4);
        } else if (op == 0x538) {
            unsigned n = le(p, 0, 2);
            // All loops of a PolyPolygon share one fill rule and brush.
            Str compound;
            size_t at = 2 + 2 * n;
            for (unsigned i = 0; i < n; i++) {
                auto m = le(p, 2 + 2 * i, 2);
                poly(slice(p, at, m * 4), m, true, 3,&compound);
                at += 4 * m;
            }
            vector(std::move(compound));
        } else if (op == 0xa32) {
            unsigned n = le(p, 4, 2);
            unsigned flags=le(p,6,2);
            textBox(slice(p,(flags&6)?16:8,n),n,false,s(1),s(0),flags,p.subspan(8),true);
        } else if (op == 0x521) {
            unsigned n = le(p, 0, 2), j = 1 + (n + 1) / 2;
            label(slice(p, 2, n), n, false, s(j + 1), s(j));
        }
    }
    static Matrix matrix(B p) {
        return {real(p, 0), real(p, 4), real(p, 8), real(p, 12), real(p, 16), real(p, 20)};
    }
    void extended(B records) {
        while (!records.empty()) {
            require(++count < 2000000);
            unsigned op = le(records, 0, 2), flags = le(records, 2, 2), size = le(records, 4),
                     length = le(records, 8);
            require(size >= 12 && size <= records.size() && length <= size - 12);
            auto p = records.subspan(12, length);
            records = records.subspan(size);
            if (op == 0x4008 && !(flags & 0x8000)) {
                auto id = flags & 255;
                brushes.erase(id);
                pens.erase(id);
                paths.erase(id);
                unsigned kind = flags >> 8;
                if (kind == 1 && le(p, 4) == 0)
                    brushes[id] = color(le(p, 8), true);
                if (kind == 2 && p.size() >= 32 && le(p, 8) == 0 && le(p, 24) == 0)
                    pens[id] = {1, color(le(p, 28), true), std::max(.01, real(p, 16))};
                if (kind == 3) {
                    auto n = le(p, 4), format = le(p, 8, 2);
                    if (format & 0x1800)
                        continue;
                    auto coord = (format & 0x4000) ? i16 : real;
                    unsigned z = (format & 0x4000) ? 2 : 4;
                    require(n <= 160000);
                    auto types = slice(p, 12 + 2 * z * n, n);
                    Str d;
                    unsigned control = 0;
                    for (unsigned j = 0; j < n; ++j) {
                        unsigned type = types[j] & 7;
                        if (type == 3) {
                            d += control ? " " : "C";
                            control = (control + 1) % 3;
                        } else {
                            require(!control);
                            d += type ? "L" : "M";
                        }
                        d += pair(coord(p, 12 + 2 * z * j), coord(p, 12 + (2 * j + 1) * z));
                        if (types[j] & 128)
                            d += "Z";
                    }
                    require(!control);
                    stored += d.size();
                    require(stored <= 8 * 1024 * 1024);
                    paths[id] = std::move(d);
                }
            }
            if (op == 0x4014 || op == 0x4015) {
                auto obj = paths.find(flags & 255);
                if (obj == paths.end())
                    continue;
                auto source = le(p, 0);
                Str ink;
                if (op == 0x4014) {
                    if (flags & 0x8000)
                        ink = color(source, true);
                    else if (brushes.contains(source))
                        ink = brushes[source];
                    else
                        continue;
                    ink = "fill='" + ink + "'";
                } else {
                    if (!pens.contains(source))
                        continue;
                    auto &pen = pens[source];
                    ink = "fill='none' stroke='" + pen.ink + "' stroke-width='" + num(pen.size) + "'";
                }
                add("<path d='" + obj->second + "' transform='" + transform.svg() + "' " + ink + "/>", true);
            }
            if (op == 0x402c)
                transform = (flags & 0x2000) ? matrix(p) * transform : transform * matrix(p);
            if (op == 0x402a)
                transform = matrix(p);
            else if (op == 0x402b)
                transform = {};
            else if (op == 0x402d)
                transform = transform * Matrix{1, 0, 0, 1, real(p, 0), real(p, 4)};
            else if (op == 0x402e)
                transform = transform * Matrix{real(p, 0), 0, 0, real(p, 4)};
            else if (op == 0x400a || op == 0x400e || op == 0x400c) {
                auto id = le(p, 0);
                if (!(flags & 0x8000) && !brushes.contains(id))
                    continue;
                auto ink = (flags & 0x8000) ? color(id, true) : brushes[id];
                auto coord = (flags & 0x4000) ? i16 : real;
                auto z = (flags & 0x4000) ? 2u : 4u;
                unsigned n = op == 0x400e ? 1 : le(p, 4);
                require(n <= 32000);
                auto attr = " transform='" + transform.svg() + "' fill='" + ink + "'/>";
                if (op == 0x400c) {
                    if (flags & 0x800)
                        continue;
                    Str d = "<polygon points='";
                    for (unsigned i = 0; i < n; ++i)
                        d += pair(coord(p, 8 + 2 * i * z), coord(p, 8 + (2 * i + 1) * z)) + " ";
                    add(d + "'" + attr, true);
                } else
                    for (unsigned i = 0; i < n; ++i) {
                        unsigned j = (op == 0x400e ? 4 : 8) + 4 * i * z;
                        auto u = coord(p, j), v = coord(p, j + z);
                        add(box(u, v, u + coord(p, j + 2 * z), v + coord(p, j + 3 * z), op == 0x400e) + attr, true);
                    }
            }
        }
    }
    unsigned gradients=0;
    void gradientFill(B r){
        // EMR_GRADIENTFILL uses pairs of TRIVERTEX indices for rectangular
        // meshes. GDI ignores the alpha word and uses high colour bytes.
        if(r.size()<36)return;
        auto vertices=le(r,24),pairs=le(r,28),mode=le(r,32);
        if(mode>2||vertices>(r.size()-36)/16)return;
        size_t first=36+size_t(vertices)*16;
        const size_t stride=mode==2?12:8;
        if(pairs>(r.size()-first)/stride)return;
        auto rgb=[&](size_t off){
            return color(r[off+9]|(unsigned(r[off+11])<<8)|(unsigned(r[off+13])<<16));
        };
        for(unsigned j=0;j<pairs&&gradients<256;++j){
            auto at=first+j*stride;
            auto a=le(r,at),b=le(r,at+4);
            if(a>=vertices||b>=vertices)continue;
            size_t u=36+size_t(a)*16,v=36+size_t(b)*16;
            auto left=i32(r,u),top=i32(r,u+4),right=i32(r,v),bottom=i32(r,v+4);
            if(mode==2){
                auto c=le(r,at+8);
                if(c>=vertices)continue;
                size_t w=36+size_t(c)*16;
                double px=i32(r,w),py=i32(r,w+4);
                Matrix map{right-left,bottom-top,px-left,py-top,left,top};
                if(map.a*map.d==map.b*map.c||std::max({std::abs(map.a),std::abs(map.b),
                   std::abs(map.c),std::abs(map.d),std::abs(left),std::abs(top)})>1e7)continue;
                Str id="mesh"+std::to_string(gradients++);
                add("<defs><linearGradient data-cpv-triangle='1' gradientUnits='userSpaceOnUse' id='"+id+
                    "' gradientTransform='"+map.svg()+"'><stop offset='0' stop-color='"+rgb(u)+
                    "'/><stop offset='.5' stop-color='"+rgb(v)+"'/><stop offset='1' stop-color='"+rgb(w)+
                    "'/></linearGradient></defs><path d='M"+pair(left,top)+"L"+pair(right,bottom)+"L"+
                    pair(px,py)+"Z' transform='"+dc.matrix().svg()+"' fill='url(#"+id+")'/>");
                continue;
            }
            if(left==right||top==bottom)continue;
            if(mode?top>bottom:left>right)std::swap(u,v);
            Str id="ramp"+std::to_string(gradients++);
            Str axis=mode?" x2='0' y2='1'":" x2='1' y2='0'";
            add("<defs><linearGradient id='"+id+"'"+axis+"><stop offset='0' stop-color='"+rgb(u)+
                "'/><stop offset='1' stop-color='"+rgb(v)+"'/></linearGradient></defs>"+
                box(left,top,right,bottom,false)+" transform='"+dc.matrix().svg()+"' fill='url(#"+id+")'/>");
        }
    }
    void emf(unsigned op, B r) {
        auto s = [&](unsigned i) { return i32(r, i); };
        if(op==118)gradientFill(r);
        else if ((op == 81 || op == 76 || op == 77 || op == 114 || op == 116 || op == 80) && r.size() >= 80) {
            unsigned offset = op == 81 || op == 80 ? 48 : 84;
            if (offset + 16 <= r.size() && le(r, offset + 4) && le(r, offset + 12))
            {
                auto info=slice(r,le(r,offset),le(r,offset+4)),data=slice(r,le(r,offset+8),le(r,offset+12));
                raster(info,data);
                if(op==81&&!le(r,64)&&le(r,68)==0xcc0020)
                    place(info,data,s(32),s(36),s(40),s(44),s(24),s(28),s(72),s(76));
                if((op==114||op==116)&&r.size()>=108&&!le(r,80)){
                    unsigned mode=le(r,40);
                    if(op==116||!(mode&0xfe00ffffu))
                        place(info,data,s(44),s(48),s(100),s(104),s(24),s(28),s(32),s(36),
                              op==114?(mode>>16)&255:255,op==114&&(mode>>24),op==116?mode&0xffffff:0xffffffffu);
                }
            }
        } else if (op == 45 || op == 46 || op == 47 || op == 55) {
            double left = s(8), top = s(12), right = s(16), bottom = s(20);
            double u = (left + right) / 2, v = (top + bottom) / 2, a = std::abs(right - left) / 2,
                   b = std::abs(bottom - top) / 2;
            if (a <= 0 || b <= 0)
                return;
            auto angle = [&](unsigned i) { return std::atan2((s(i + 4) - v) / b, (s(i) - u) / a); };
            auto start = angle(24), finish = angle(32);
            auto pos = [&](double t) { return pair(u + a * std::cos(t), v + b * std::sin(t)); };
            if (finish >= start)
                finish -= 2 * std::numbers::pi;
            Str d = "M" + pos(start) + "A" + pair(a, b) + " 0 " + (start - finish > std::numbers::pi ? "1" : "0") +
                    " 0 " + pos(finish);
            if (op == 47)
                d += "L" + pair(u, v);
            if (op == 46 || op == 47)
                d += "Z";
            vector(d, op == 46 || op == 47);
        } else if (op == 9) {
            dc.wx = s(8);
            dc.wy = s(12);
        } else if (op == 10) {
            dc.ox = s(8);
            dc.oy = s(12);
        } else if (op == 11) {
            dc.dx = s(8);
            dc.dy = s(12);
        } else if (op == 12) {
            dc.vx = s(8);
            dc.vy = s(12);
        } else if(op==18)dc.opaque=le(r,8)==2;
        else if(op==25)dc.background=color(le(r,8));
        else if (op == 19)
            dc.even = s(8) == 1;
        else if(op==22)dc.align=le(r,8);
        else if (op == 24)
            dc.text = color(le(r, 8));
        else if (op == 33)
            save();
        else if (op == 34)
            restore(s(8));
        else if (op == 35)
            dc.world = matrix(r.subspan(8));
        else if (op == 36) {
            auto mode = le(r, 32);
            auto m = matrix(r.subspan(8));
            dc.world = mode == 1 ? Matrix{} : mode == 2 ? m * dc.world : mode == 3 ? dc.world * m : m;
        } else if (op == 37)
            select(le(r, 8), 0x80000000u);
        else if (op == 40)
            objects.erase(le(r, 8));
        else if (op == 38 || op == 95) {
            unsigned k = op == 38 ? 12 : 28;
            create(le(r, 8),
                   {1, (le(r, k) & 15) == 5 ? "none" : color(le(r, k + 12)), std::max(1., std::abs(s(k + 4))),6,le(r,k)&15u});
        } else if (op == 39)
            create(le(r, 8), {2, le(r, 12) == 1 ? "none" : color(le(r, 16)),1,le(r,12)==2&&r.size()>=24?le(r,20):6u});
        else if (op == 82)
            create(le(r, 8), {3, {}, std::abs(s(12)),6,0,r.size()>35?unsigned(r[35]):0u,r.size()>=24?s(20):0.});
        else if (op == 27 || op == 54)
            line(s(8), s(12), op == 27);
        else if (op == 42 || op == 43 || op == 44)
            shape(box(s(8), s(12), s(16), s(20), op == 42));
        else if (op == 59) {
            path.clear();
            recording = true;
        } else if (op == 60 || op == 68)
            recording = false;
        else if (op == 61 && recording) {
            require(path.size() < 4000000);
            path += "Z";
        } else if (op >= 62 && op <= 64) {
            recording = false;
            vector(path, op != 64, op != 62);
            path.clear();
        } else if ((op >= 2 && op <= 6) || (op >= 85 && op <= 89)) {
            auto n = le(r, 24);
            poly(r.subspan(28), n, op >= 85, op >= 85 ? op - 83 : op);
        } else if (op == 7 || op == 8 || op == 90 || op == 91) {
            auto n = le(r, 24);
            require(n <= 32000);
            bool closed=op==8||op==91;
            Str compound;
            size_t at = 32 + n * 4;
            for (unsigned j = 0; j < n; ++j) {
                auto m = le(r, 32 + 4 * j);
                require(m <= 160000);
                auto z = m * (op >= 90 ? 4 : 8);
                poly(slice(r, at, z), m, op >= 90, closed?3:4,closed?&compound:nullptr);
                at += z;
            }
            if(closed)vector(std::move(compound));
        } else if(op==56||op==92){
            polyDraw(r,op==92);
        } else if(op==108){
            unsigned n=le(r,16),flags=le(r,20),pos=(flags&256)?36:52;
            require(n<=16384);
            bool wide=!(flags&512);
            textBox(slice(r,pos,n*(wide?2:1)),n,wide,s(8),s(12),flags&256?flags&~6u:flags,r.subspan(36));
        } else if(op==83||op==84||op==96||op==97){
            // EMR_POLYTEXTOUT stores a contiguous array of EMRTEXT
            // descriptors. String offsets refer to the enclosing record.
            bool wide=op==84||op==97;
            auto runs=op>=96?le(r,36):1u;
            require(runs<=4096);
            unsigned total=0;
            for(unsigned i=0;i<runs;++i){
                unsigned base=op>=96?40+i*40:36;
                auto n=le(r,base+8),flags=le(r,base+16);
                require(n<=16384&&n<=262144-total);
                total+=n;
                if(flags&16)continue;
                auto chars=slice(r,le(r,base+12),n*(wide?2:1));
                textBox(chars,n,wide,s(base),s(base+4),flags,r.subspan(base+20));
            }
        } else if (op == 70 && r.size() >= 16 && le(r, 12) == 0x2b464d45) {
            auto n = le(r, 8);
            require(n >= 4);
            extended(slice(r, 16, n - 4));
        }
    }
    Scene read(B b, bool enhanced) {
        size_t pos = 0;
        if (enhanced) {
            require(b.size() >= 88 && le(b, 4) >= 88 && le(b, 48) <= b.size());
            x = i32(b, 8);
            y = i32(b, 12);
            w = i32(b, 16) - x + 1;
            h = i32(b, 20) - y + 1;
            if (w <= 1 || h <= 1) {
                w = (i32(b, 32) - i32(b, 24)) * 96 / 2540;
                h = (i32(b, 36) - i32(b, 28)) * 96 / 2540;
                x = y = 0;
            }
        } else {
            if (le(b, 0) == 0x9ac6cdd7) {
                x = i16(b, 6);
                y = i16(b, 8);
                w = i16(b, 10) - x;
                h = i16(b, 12) - y;
                pos = 22;
            }
            require(le(b, pos + 2, 2) == 9);
            pos += 18;
        }
        bool end = false;
        while (pos < b.size()) {
            require(++count < 2000000);
            size_t n = enhanced ? le(b, pos + 4) : size_t(le(b, pos)) * 2;
            require(n >= (enhanced ? 8 : 6));
            B r = slice(b, pos, n);
            pos += n;
            unsigned op = enhanced ? le(r, 0) : le(r, 4, 2);
            if (op == (enhanced ? 14u : 0u)) {
                end = true;
                break;
            }
            if (enhanced)
                emf(op, r);
            else
                wmf(op, r.subspan(6));
        }
        require(end);
        if (body.empty() && plus.empty() && !bitmap.empty()) {
            auto info = extra_info(bitmap);
            require(info.format == "DIB");
            Scene out{{enhanced ? "EMF" : "WMF", info.width, info.height}};
            out.draw = [dib = V(bitmap.begin(), bitmap.end())](unsigned, unsigned edge) {
                return decode_extra(dib, edge);
            };
            return out;
        }
        require(w > 0 && h > 0 && (!body.empty() || !plus.empty()));
        if (!enhanced && dc.wx && dc.wy) {
            x = 0;
            y = 0;
            w = std::abs(dc.dx ? dc.dx : dc.wx);
            h = std::abs(dc.dy ? dc.dy : dc.wy);
        }
        double scale = std::min({1., 8192 / std::max(w, h), std::sqrt(16000000. / (w * h))});
        unsigned width = std::max(1u, unsigned(std::ceil(w * scale))),
                 height = std::max(1u, unsigned(std::ceil(h * scale)));
        Str xml = "<svg width='" + num(width) + "' height='" + num(height) + "' viewBox='" + pair(x, y) + " " +
                  pair(w, h) + "'>" + (body.empty() ? plus : body) + "</svg>";
        auto page=std::make_shared<SvgPage>();
        page->markup=std::move(xml);
        page->assets=std::move(assets);
        return vector_page(enhanced?"EMF":"WMF",width,height,std::move(page));
    }
};
} // namespace
Scene metafile(B bytes, bool enhanced) {
    return Reader{}.read(bytes, enhanced);
}
} // namespace cpv::scene
