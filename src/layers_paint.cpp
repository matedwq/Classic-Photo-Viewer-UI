#include "svg.hpp"
#include "json_reader.hpp"
#include "read_number.hpp"
#include "deflate.hpp"
#include "jpeg.hpp"
#include "layers.hpp"
#include "document_zip.hpp"
#include <charconv>
#include "png.hpp"
#include <map>

namespace cpv::layers {
namespace {
Image picture(B b, unsigned edge) {
    if (has_png_signature(b)) {
        geometry(dword(b, 16), dword(b, 20));
        if (edge && edge <= 1024 && Size(dword(b, 16)) * dword(b, 20) >= 1024 * 1024 && b.size() > 28 &&
            !b[28] && std::max(dword(b, 16), dword(b, 20)) > 2 * edge)
            return decode_png_reduced(b, edge);
        return decode_png(b);
    }
    return decode_jpeg(b);
}
// CLIP has a read-only SQLite image. Read only ordinary table pages, never
// interpret SQL, extension data or serialized application objects.
struct Catalog {
    B data;
    unsigned size{}, usable{}, pages{}, visited{};
    Size allowance = 64ull << 20;
    explicit Catalog(B file) : data(file) {
        require(match(data, "SQLite format 3") && data.size() >= 100);
        size = word(data, 16);
        if (size == 1)
            size = 65536;
        require(size >= 512 && std::has_single_bit(size) && size > data[20] + 480u &&
                data.size() % size == 0);
        usable = size - data[20];
        pages = unsigned(data.size() / size);
    }
    B page(unsigned id) {
        require(id && id <= pages && ++visited <= pages + 8);
        return part(data, Size(id - 1) * size, usable);
    }
    static Size var(Reader &r) {
        Size n = 0;
        for (unsigned k = 0; k < 8; ++k) {
            auto v = r.byte();
            n = n * 128 + (v & 127);
            if (v < 128)
                return n;
        }
        return n * 256 + r.byte();
    }
    static Size length(Size type) {
        if (type < 12)
            return std::array<unsigned, 12>{0, 1, 2, 3, 4, 6, 8, 8, 0, 0, 0, 0}[type];
        return (type - 12) / 2;
    }
    static unsigned number(Size type, B bytes) {
        if (type == 8 || type == 9)
            return unsigned(type - 8);
        require(type >= 1 && type <= 4);
        unsigned n = 0;
        for (auto v : bytes)
            n = 256 * n + v;
        return n;
    }
    Size rowid{};
    Bytes payload(Reader cell) {
        Size n = var(cell);
        rowid=var(cell);
        require(n && n <= allowance);
        allowance -= n;
        auto local = n;
        if (n > usable - 35) {
            unsigned low = (usable - 12) * 32 / 255 - 23;
            local = low + (n - low) % (usable - 4);
            if (local > usable - 35)
                local = low;
        }
        auto body = cell.take(local);
        Bytes out;
        out.reserve(n);
        out.insert(out.end(), body.begin(), body.end());
        if (local != n) {
            auto next = cell.u32();
            while (out.size() != n) {
                Reader overflow{page(next)};
                next = overflow.u32();
                auto part = overflow.take(std::min<Size>(usable - 4, n - out.size()));
                out.insert(out.end(), part.begin(), part.end());
            }
            require(!next);
        }
        return out;
    }
    unsigned root{};
    Bytes image;
    std::function<void(Reader,Reader)> visit;
    void walk(unsigned id, bool schema, unsigned depth = 0) {
        require(depth < 12);
        auto p = page(id);
        auto start = id == 1 ? 100u : 0u;
        unsigned kind = p[start], n = word(p, start + 3);
        require(kind == 13 || kind == 5);
        for (unsigned i = 0; i < n; ++i) {
            unsigned at = word(p, start + (kind == 5 ? 12 : 8) + i * 2);
            require(at < p.size());
            Reader cell{p.subspan(at)};
            if (kind == 5)
                walk(cell.u32(), schema, depth + 1);
            else {
                auto bytes = payload(cell);
                Reader header{bytes};
                Size len = var(header);
                require(len <= bytes.size() && len >= bytes.size() - header.data.size());
                header.data = header.data.first(len - (bytes.size() - header.data.size()));
                Reader values{B(bytes).subspan(len)};
                if(visit){visit(header,values);continue;}
                // Column positions vary across CLIP versions. Match the
                // consecutive width/height/blob tuple, including older short
                // rows. A catalog can retain more than one preview size.
                B previous[2]{};
                Size types[2]{};
                bool table=false,preview=false;
                for(unsigned c=0;c<64&&!header.data.empty();++c){
                    auto type=var(header);
                    auto value=values.take(length(type));
                    if(schema){
                        if(c==0)table=text(value)=="table";
                        if(c==1)preview=text(value)=="CanvasPreview";
                        if(c==3 && table && preview){
                            root=number(type,value);
                            return;
                        }
                    }else if(value.size()>=33 && has_png_signature(value) &&
                             types[0]>=1&&types[0]<=4&&types[1]>=1&&types[1]<=4){
                        auto w=dword(value,16),h=dword(value,20);
                        if(w==number(types[0],previous[0]) && h==number(types[1],previous[1]) &&
                           w&&h&&Size(w)*h<=(64u<<20) &&
                           (image.empty()||Size(w)*h>Size(dword(image,16))*dword(image,20)))
                            image.assign(value.begin(),value.end());
                    }
                    previous[0]=previous[1];previous[1]=value;
                    types[0]=types[1];types[1]=type;
                }
            }
            if(schema&&root)return;
        }
        if (kind == 5)
            walk(dword(p, start + 8), schema, depth + 1);
    }
};
#include "clip_canvas.inc"
Scene clip(B b,bool poster=false) {
    require(b.size() >= 64 && match(b.subspan(24), "CHNKHead"));
    Reader r{b.subspan(48)};
    auto pos = r.u64();
    require(pos <= b.size() && match(b.subspan(pos), "CHNKSQLi"));
    Reader db{b.subspan(pos + 8)};
    const auto data=db.take(db.u64());
    Catalog catalog(data);
    try{
        catalog.walk(1,true);
        if(catalog.root)catalog.walk(catalog.root,false);
    }catch(const std::runtime_error&){}
    ClipStack stack;
    if(!poster||catalog.image.empty()){
        try{stack.load(data);}catch(const std::runtime_error&){stack={};}
    }
    auto& raw=catalog.image;
    if(!stack.root){
        unsigned w=dword(raw,16),h=dword(raw,20);
        geometry(w,h);
        Scene s{{"CLIP",w,h}};
        s.preview=true;
        s.draw=[bytes=std::move(raw)](unsigned,unsigned edge){return picture(bytes,edge);};
        return s;
    }
    Scene s{{"CLIP",stack.w,stack.h}};
    s.projection=std::make_shared<Scene::Projection>(Scene::Projection::layers);
    s.draw=[b,stack=std::move(stack),data=std::move(raw),how=s.projection](unsigned,unsigned edge){
        if(edge&&!data.empty()){
            try{return picture(data,edge);}catch(const std::runtime_error&){}
        }
        try{return stack.draw(b,edge,*how);}catch(const std::runtime_error&){
            if(data.empty())throw;
            auto im=picture(data,edge);
            *how=Scene::Projection::thumbnail;
            return im;
        }
    };
    return s;
}
// SAI2 JSSF stores one independent baseline scan per eight rows. Restore
// JPEG framing in memory and reuse the same strict entropy and IDCT path.
Scene sai_poster(B b) {
    geometry(le(b,20),le(b,24));
    const unsigned n=le(b,32);
    require(n&&n<=65536&&64+16*Size(n)<=b.size());
    Size begin=0,end=b.size(),last=64+16*Size(n);
    for(unsigned i=0;i<n;++i){
        Size offset=64+16*i,pos=le(b,offset+8);
        require(!le(b,offset+12)&&pos>=last&&pos<=b.size());
        if(begin){end=pos;break;}
        if(match(b.subspan(offset),"thum"))begin=pos;
        last=pos;
    }
    require(begin&&end-begin>=146&&end-begin<=(16u<<20));
    auto t=b.subspan(begin,end-begin);
    unsigned w=le(t,0),h=le(t,4);
    require(w&&h&&w<=4096&&h<=4096&&match(t.subspan(8),"jssf")&&
            le(t,12,2)==w&&le(t,14,2)==h&&le(t,16,2)==3);
    Bytes jpg{255,216,255,219,0,132,0};
    auto be=[&](unsigned v){jpg.push_back(Byte(v>>8));jpg.push_back(Byte(v));};
    jpg.insert(jpg.end(),t.begin()+18,t.begin()+82);
    jpg.push_back(1);
    jpg.insert(jpg.end(),t.begin()+82,t.begin()+146);
    auto tables=jpeg_standard_tables();
    be(0xffc4);be(unsigned(tables.size())+2);
    jpg.insert(jpg.end(),tables.begin(),tables.end());
    be(0xffc0);be(17);jpg.push_back(8);be(h);be(w);
    jpg.insert(jpg.end(),{3,1,17,0,2,17,1,3,17,1});
    be(0xffdd);be(4);be((w+7)/8);
    jpg.insert(jpg.end(),{255,218,0,12,3,1,0,2,17,3,17,0,63,0});
    Reader strips{t.subspan(146)};
    for(unsigned y=0;y<h;y+=8){
        if(y)be(0xffd0+((y/8-1)&7));
        auto row=strips.take(strips.u16(true));
        require(!row.empty());
        jpg.insert(jpg.end(),row.begin(),row.end());
    }
    require(strips.data.size()<=3);
    be(0xffd9);
    Scene s{{"SAI2",w,h}};
    s.preview=true;
    s.draw=[data=std::move(jpg)](unsigned,unsigned edge){return picture(data,edge);};
    return s;
}
#include "sai2.inc"
#include "affinity.inc"
Scene affinity(B b) {
    // A saved document may contain an older thumbnail and a later one.
    // Ignore incomplete records and prefer the largest valid canvas.
    B png;
    Size best=0;
    auto bytes=text(b);
    for(Size pos=0,k=0;k<256;++k){
        auto at=bytes.find(Str("\xff\xff\xff\xffThmb",8),pos);
        if(at==Str::npos||b.size()-at<29)break;
        pos=at+8;
        auto n=le(b,at+24);
        if(n<33||n>16u<<20||n>b.size()-at-29||le(b,at+12)!=n+13||b[at+28]!=1)continue;
        auto candidate=b.subspan(at+29,n);
        if(!has_png_signature(candidate)||dword(candidate,8)!=13||dword(candidate,12)!=0x49484452||
            image_crc32(candidate.subspan(12,17))!=dword(candidate,29))continue;
        auto x=dword(candidate,16),y=dword(candidate,20);
        Size area=Size(x)*y;
        if(x&&y&&x<=300000&&y<=300000&&area<=64u*1024*1024&&area>=best){
            png=candidate;best=area;
        }
        pos=at+29+n;
    }
    try{
        AffinityShapes layout(b);
        require(best<=1024*1024);
        Scene native{{"Affinity",layout.w,layout.h}};
        native.projection=std::make_shared<Scene::Projection>(Scene::Projection::layers);
        native.draw=[layout=std::move(layout),png,source=native.projection](unsigned,unsigned edge){
            if(png.empty())return layout.draw(edge);
            auto stored=picture(png,edge);
            if(edge)return stored;
            try{
                if(layout.agrees(stored)){
                    auto rendered=layout.draw(0);
                    *source=Scene::Projection::layers;
                    return rendered;
                }
            }catch(const std::runtime_error&){}
            *source=Scene::Projection::thumbnail;
            return stored;
        };
        return native;
    }catch(const std::runtime_error&){}
    require(best!=0);
    unsigned w = dword(png, 16), h = dword(png, 20);
    geometry(w, h);
    Scene s{{"Affinity", w, h}};
    s.preview = true;
    s.draw = [png](unsigned, unsigned edge) { return picture(png, edge); };
    return s;
}
#include "corel.inc"
struct Block {
    unsigned id;
    B data;
    explicit Block(Reader &r) {
        require(r.u32(true) == 0x004b427e);
        id = r.u16(true);
        data = r.take(r.u32(true));
    }
};
struct Psp {
    unsigned w{}, h{}, depth{}, compression{};
    B palette, composite, bank, preview, full;
    explicit Psp(B b) {
        Reader r{b};
        r.take(32);
        auto version = r.u16(true);
        r.u16(true);
        require(version >= 4 && version <= 40);
        for (unsigned k = 0; !r.data.empty() && k < 2048; ++k) {
            Block block(r);
            auto v = block.data;
            if (block.id == 0) {
                w = le(v, 4);
                h = le(v, 8);
                geometry(w, h);
                depth = le(v, 23, 2);
                compression = le(v, 21, 2);
            }
            if (block.id == 2)
                palette = part(v, le(v, 0), 4ull * le(v, 4));
            if (block.id == 3)
                bank = v;
            if (block.id == 16) {
                Reader grouped{v};
                grouped.take(le(grouped.data, 0));
                for (unsigned i = 0; !grouped.data.empty() && i < 1024; ++i) {
                    Block item(grouped);
                    if (item.id == 18 && (le(item.data, 12, 2) == 5 || le(item.data, 12, 2) == 8)) {
                        auto photo = part(item.data, le(item.data, 0), le(item.data, 4));
                        if (le(item.data, 12, 2) == 5)
                            preview = photo;
                        else
                            full = photo;
                    }
                    if (item.id == 9)
                        composite = item.data;
                }
            }
        }
        geometry(w, h);
    }
    Image channels(B data, unsigned width, unsigned height) {
        Reader r{data};
        auto header = r.take(le(r.data, 0));
        unsigned count = le(header, 6, 2);
        require(count > 0 && count <= 8);
        Size n = Size(width) * height;
        Image im{width, height, Bytes(n * 4, 255)};
        unsigned colors = 0;
        while (count--) {
            Block block(r);
            require(block.id == 5);
            Reader plane{block.data};
            auto head = plane.take(le(plane.data, 0));
            auto channel = le(head, 14, 2), kind = le(head, 12, 2);
            // PSP stores the combined RGB size even in a single channel record.
            unsigned size = unsigned(n) * (depth == 48 && channel ? 2 : 1);
            require(le(head, 8) == size || le(head, 8) == size * 3);
            auto bytes = plane.take(le(head, 4));
            Bytes decoded;
            if (compression == 2) {
                decoded = deflate::inflate_zlib(bytes, size);
                bytes = decoded;
            }
            if (compression == 1) {
                Reader stream{bytes};
                decoded.reserve(size);
                while (decoded.size() < size) {
                    auto run = stream.byte();
                    unsigned length = run & 127;
                    require(length && length <= size - decoded.size());
                    if (run & 128)
                        decoded.insert(decoded.end(), length, Byte(stream.byte()));
                    else {
                        auto chunk = stream.take(length);
                        decoded.insert(decoded.end(), chunk.begin(), chunk.end());
                    }
                }
                bytes = decoded;
            }
            require(bytes.size() == size && channel <= 3);
            bool mask = kind == 1 || kind == 9;
            if (!mask)
                colors |= channel ? (1u << (channel - 1)) : 7u;
            for (Size i = 0; i < n; ++i) {
                Byte v = size == n ? bytes[i] : Byte((le(bytes, i * 2, 2) + 128) / 257);
                auto p = im.pixels.data() + i * 4;
                if (mask)
                    p[3] = v;
                else if (channel)
                    p[3 - channel] = v;
                else if (!palette.empty()) {
                    auto rgb = part(palette, 4 * v, 4);
                    for (unsigned c = 0; c < 3; ++c)
                        p[c] = rgb[c];
                } else
                    p[0] = p[1] = p[2] = v;
            }
        }
        require(colors == 7);
        return im;
    }
    Image draw(unsigned edge) {
        if (edge && !preview.empty()) {
            try {
                return picture(preview, edge);
            } catch (const std::runtime_error &) {
            }
        }
        if (!composite.empty())
            return channels(composite, w, h);
        Canvas dst(w, h, edge);
        Budget budget;
        Reader r{bank};
        bool any = false;
        for (unsigned k = 0; !r.data.empty() && k < 2048; ++k) {
            Block block(r);
            require(block.id == 4);
            Reader data{block.data};
            auto meta = data.take(le(data.data, 0));
            auto i = 6u + le(meta, 4, 2);
            require(i + 36 <= meta.size());
            if (!(meta[i + 35] & 1) || !meta[i + 33])
                continue;
            require(meta[i] == 1, "Unsupported PSP layer");
            Blend mode=Blend::normal;
            switch(meta[i+34]){
            case 0: break;
            case 1: mode=Blend::darken; break;
            case 2: mode=Blend::lighten; break;
            case 7: mode=Blend::multiply; break;
            case 8: mode=Blend::screen; break;
            case 10: mode=Blend::overlay; break;
            case 11: mode=Blend::hard; break;
            case 12: mode=Blend::soft; break;
            case 13: mode=Blend::difference; break;
            case 14: mode=Blend::dodge; break;
            case 15: mode=Blend::burn; break;
            case 16: mode=Blend::exclusion; break;
            case 17: mode=Blend::hue; break;
            case 18: mode=Blend::saturation; break;
            case 19: mode=Blend::color; break;
            case 20: mode=Blend::luminosity; break;
            default: fail("Unsupported PSP blend");
            }
            int x = coord(le(meta, i + 17)), y = coord(le(meta, i + 21));
            int width = coord(le(meta, i + 25)) - x, height = coord(le(meta, i + 29)) - y;
            if (!width || !height)
                continue;
            budget.use(width, height);
            x += coord(le(meta, i + 1));
            y += coord(le(meta, i + 5));
            while (data.data.size() >= 10 && le(data.data, 0) == 0x004b427e) {
                Block extension(data);
                require(extension.id == 33);
            }
            auto image = channels(data.data, width, height);
            dst.place(image, x, y, meta[i + 33],mode);
            any = true;
        }
        require(any);
        return std::move(dst.image);
    }
};
Scene psp(B b) {
    Psp p(b);
    Scene s{{"PSPIMAGE", p.w, p.h}};
    s.savedComposite=!p.composite.empty();
    if (p.composite.empty() && !p.full.empty()) {
        s.preview = true;
        s.draw = [p](unsigned, unsigned edge) { return picture(edge ? p.preview : p.full, edge); };
    } else
        s.draw = [p](unsigned, unsigned edge) mutable { return p.draw(edge); };
    return s;
}
} // namespace
#include "pixelmator.inc"
#include "pixelmator_pro.inc"
Scene clip_poster(B b){return clip(b,true);}
Scene pdn(B);
Scene paint(B b) {
    if(match(b,"SAI-CANVAS-TYPE0"))return sai2(b);
    if(match(b,"RIFF")||match(b,"CPT9FILE"))return corel(b);
    if (match(b, "CSFCHUNK"))
        return clip(b);
    if (match(b, "PDN3"))
        return pdn(b);
    if (match(b, "Paint Shop Pro Image File"))
        return psp(b);
    return affinity(b);
}
} // namespace cpv::layers
