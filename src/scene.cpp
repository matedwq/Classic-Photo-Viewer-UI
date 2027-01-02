#include "scientific.hpp"
#include "j2k.hpp"
#include "scene.hpp"
#include "decode_policy.hpp"
#include "documents.hpp"
#include "layers.hpp"
#include "deflate.hpp"
#include "jpeg.hpp"
#include "png.hpp"
#include "svg.hpp"
#include "webp_alpha.hpp"
#include <algorithm>
#include <charconv>
#include <bit>
#include <cmath>
#include <map>
#include <array>
#include <cstring>
#include <stdexcept>
#include <string>
namespace cpv::scene {
void require(bool ok) {
    if (!ok)
        throw std::runtime_error("Invalid or unsupported animation or vector");
}
B slice(B b, size_t i, size_t n) {
    require(i <= b.size() && n <= b.size() - i);
    return b.subspan(i, n);
}
unsigned le(B b, size_t i, unsigned n) {
    auto p = slice(b, i, n);
    unsigned v = 0;
    while (n)
        v = (v << 8) | p[--n];
    return v;
}
static unsigned be(B b, size_t i, unsigned width=4) {
    unsigned v = 0;
    for (auto c : slice(b, i, width))
        v = (v << 8) | c;
    return v;
}
unsigned crc(B bytes) { return image_crc32(bytes); }
static S text(B b) {
    return {reinterpret_cast<const char *>(b.data()), b.size()};
}
static void dimensions(unsigned w, unsigned h) {
    require(w && h && w <= 65536 && h <= 65536 && uint64_t(w) * h <= 32 * 1024 * 1024);
}
Scene vector_page(S kind,unsigned w,unsigned h,std::string xml){
    auto page=std::make_shared<SvgPage>();
    page->markup=std::move(xml);
    return vector_page(kind,w,h,std::move(page));
}
Scene vector_page(S kind,unsigned w,unsigned h,std::shared_ptr<SvgPage> page){
    Scene scene{{kind,w,h}};
    scene.prepare=[page](unsigned,unsigned edge,std::shared_ptr<SvgPage>* selected){
        auto im=page->draw(edge);
        if(selected)*selected=page;
        return im;
    };
    scene.draw=[page](unsigned,unsigned edge){return page->draw(edge);};
    return scene;
}
#include "tinyvg.inc"
#include "cgm.inc"
#include "retro_animation.inc"
static bool iff_anim(B b){return b.size()>=12&&text(b).starts_with("FORM")&&text(b.subspan(8)).starts_with("ANIM");}
static Scene ani(B b) {
    // Some cursor writers include the RIFF identifier and size in cbSize.
    // Validate every subordinate chunk and the actual end of the file.
    require(le(b, 4) == b.size() - 8 || le(b, 4) == b.size());
    B head, rates, sequence;
    std::vector<B> icons;
    auto chunks = [](B rest, auto visit) {
        unsigned count = 0;
        while (!rest.empty()) {
            require(++count <= 16384);
            auto n = le(rest, 4);
            visit(text(rest.first(4)), slice(rest, 8, n));
            auto used = size_t(8) + n + (n & 1);
            require(used <= rest.size());
            rest = rest.subspan(used);
        }
    };
    chunks(b.subspan(12), [&](S tag, B data) {
        if (tag == "anih") {
            // Some RIFF writers repeat anih after LIST. Only a bit-exact
            // duplicate can be ignored, never a conflicting directory.
            require(head.empty() || std::equal(head.begin(),head.end(),data.begin(),data.end()));
            head = data;
        }
        if (tag == "rate")
            rates = data;
        if (tag == "seq ")
            sequence = data;
        if (tag == "LIST" && text(data).starts_with("fram"))
            chunks(data.subspan(4), [&](S name, B icon) {
                if (name == "icon") {
                    require(icons.size() < 4096 && icon.size() >= 22 &&
                            (le(icon, 0) == 65536 || le(icon, 0) == 131072));
                    icons.push_back(icon);
                }
            });
    });
    require(head.size() == 36 && le(head, 0) == 36 && le(head, 4) == icons.size() && !icons.empty() &&
            (le(head, 32) & 1));
    unsigned n = le(head, 8);
    bool seq = (le(head, 32) & 2) != 0;
    require(n && n <= 16384 && (!seq ? n <= icons.size() : sequence.size() == n * 4) &&
            (rates.empty() || rates.size() == n * 4));
    std::vector<B> order;
    std::vector<unsigned> delays;
    std::vector<std::uint64_t> duration;
    uint64_t ticks = 0;
    for (unsigned i = 0; i < n; ++i) {
        unsigned id = seq ? le(sequence, 4 * i) : i;
        require(id < icons.size());
        order.push_back(icons[id]);
        unsigned rate = rates.empty() ? le(head, 28) : le(rates, 4 * i);
        if (!rate)
            rate = 6;
        require(rate <= 3600000);
        auto ms = [](uint64_t x) { return (x * 1000 + 30) / 60; };
        delays.push_back(unsigned(ms(ticks + rate) - ms(ticks)));
        duration.push_back((std::uint64_t(rate)*1000000000+30)/60);
        ticks += rate;
    }
    // Some ANI encoders store the Windows display size in CUR but a
    // higher-resolution PNG in the sole directory entry. Use real dimensions.
    for (auto &item : order) {
        if (le(item, 4, 2) != 1)
            continue;
        auto off = le(item, 18), length = le(item, 14);
        if (off >= 22 && off <= item.size() && length == item.size() - off &&
            has_png_signature(item.subspan(off))) {
            item = item.subspan(off);
            dimensions(be(item, 16), be(item, 20));
            require(be(item, 16) <= 1024 && be(item, 20) <= 1024);
        }
    }
    auto info = has_png_signature(order[0]) ? ExtraImageInfo{"PNG", be(order[0], 16), be(order[0], 20)}
                                            : extra_info(order[0]);
    require(info.format == "ICO" || info.format == "CUR" || info.format == "PNG");
    Scene s{{"ANI", info.width, info.height}, n};
    s.durationNS=std::move(duration);
    // Sequence entries can reference the same compressed cursor repeatedly.
    std::map<const uint8_t*, unsigned> uses;
    if (seq)
        for (auto frame : order)
            ++uses[frame.data()];
    s.draw = [order = std::move(order), uses = std::move(uses),
              cache = std::map<const uint8_t*, Image>{}, total = size_t{}](unsigned i, unsigned edge) mutable {
        auto frame = order.at(i);
        auto key = frame.data();
        if (!edge && !cache.empty())
            if (auto it = cache.find(key); it != cache.end())
                return it->second;
        auto im = has_png_signature(frame) ? decode_png(frame) : decode_extra(frame, edge);
        if (!edge && !uses.empty() && uses.at(key) > 1 && total + im.pixels.size() <= 4 * 1024 * 1024) {
            total += im.pixels.size();
            cache.emplace(key, im);
        }
        return im;
    };
    s.delay = [v = std::move(delays)](unsigned i) { return v.at(i); };
    return s;
}
static void append(V &v, B part) {
    v.insert(v.end(), part.begin(), part.end());
}
static void put(V &v, unsigned x) {
    for (int n = 24; n >= 0; n -= 8)
        v.push_back(uint8_t(x >> n));
}
static void chunk(V &v, S name, B data) {
    put(v, unsigned(data.size()));
    auto pos = v.size();
    v.insert(v.end(), name.begin(), name.end());
    append(v, data);
    put(v, crc(B(v).subspan(pos)));
}
struct Part {
    S tag;
    B data, raw;
};
static Part take(B &b) {
    unsigned n = be(b, 0);
    B raw = slice(b, 0, size_t(n) + 12);
    b = b.subspan(raw.size());
    require(crc(raw.subspan(4, n + 4)) == be(raw, n + 8));
    return {text(raw.subspan(4, 4)), raw.subspan(8, n), raw};
}
static constexpr std::array<uint8_t, 8> pngMagic{137, 80, 78, 71, 13, 10, 26, 10};
static Image jng(B b, unsigned edge) {
    auto h = take(b).data;
    unsigned w = be(h, 0), height = be(h, 4);
    require(h.size() == 16 && (h[8] == 8 || h[8] == 10 || h[8] == 12 || h[8] == 14) &&
            (h[9]==8||h[9]==12||h[9]==20) && h[10]==8 && (h[11]==0||h[11]==8));
    bool alpha = h[8] >= 12;
    V image, mask, wide;
    // Depth 20 includes a complete 8-bit JPEG before JSEP and a second
    // 12-bit stream. Chunk bounds and CRCs apply to both renditions.
    bool second=false,extra=false;
    while (!b.empty()) {
        auto c = take(b);
        if (c.tag == "JDAT"){
            if(!second)append(image,c.data);
            else if(!c.data.empty()){
                extra=true;
                if(!edge)append(wide,c.data);
            }
        }else if(c.tag=="JSEP"){
            require(h[9]==20&&!second&&!image.empty()&&c.data.empty());
            second=true;
        }else if (c.tag == "IDAT") {
            require(alpha && h[13] == 0);
            append(mask, c.data);
        } else if (c.tag == "JDAA") {
            require(alpha && h[13] == 8);
            append(mask, c.data);
        } else
            require(c.tag == "IEND" || (c.tag[0] & 32));
    }
    unsigned d = 1;
    require(h[9]!=20||extra);
    if (edge && !alpha)
        while (d < 8 && std::max(w, height) / d >= 2ull * edge)
            d *= 2;
    // In a dual rendition the full view uses the extended stream when
    // usable. Shell posters need only the required eight-bit rendition.
    const auto components=(h[8]&2)?3u:1u;
    Image out;
    if(!wide.empty()){
        try{out=decode_jng_jpeg(wide,1,w,height,components,12);}
        catch(const std::runtime_error&){/* independent fallback below */}
    }
    if(!out.width)out=decode_jng_jpeg(image,d,w,height,components,h[9]==12?12:8);
    require(out.width == (w + d - 1) / d && out.height == (height + d - 1) / d);
    if (alpha) {
        Image a;
        if (h[13] == 8){
            require(h[12]==8);
            a=decode_jng_jpeg(mask,1,w,height,1,8);
        }
        else {
            V png(pngMagic.begin(), pngMagic.end()), ih(h.begin(), h.begin() + 8);
            ih.insert(ih.end(), {h[12], 0, 0, h[14], h[15]});
            chunk(png, "IHDR", ih);
            chunk(png, "IDAT", mask);
            chunk(png, "IEND", {});
            // Non-interlaced alpha can be written directly to the colour
            // surface. Keep PNG's full precision until rounding the sample.
            if(!h[15]){
                unsigned y=0;
                png_rows(png,[&](B row){
                    require(y<height&&row.size()==size_t(w)*4);
                    auto* dst=out.pixels.data()+size_t(y++)*w*4;
                    for(unsigned x=0;x<w;++x)dst[4*x+3]=row[4*x];
                });
                require(y==height);
                return out;
            }
            a = decode_png(png);
        }
        require(a.width == w && a.height == height);
        for (size_t i = 0; i < a.pixels.size(); i += 4)
            out.pixels[i + 3] = a.pixels[i];
    }
    return out;
}
struct ObjectClip {
    int left,right,top,bottom;
    bool operator==(const ObjectClip&)const=default;
};
// Each immutable delta keeps a span of the original file. A later SHOW
// or seek sees exactly the object revision that was current at that time.
struct MngDelta {
    B data;
    unsigned op,w,h,x,y,depth;
    std::shared_ptr<const MngDelta> prior;
};
using Revision=std::shared_ptr<const MngDelta>;
static void applyDelta(Image& image,B base,const MngDelta& d){
    V png(pngMagic.begin(),pngMagic.end()),ih;
    const bool alpha=d.op==2||d.op==5;
    const bool colour=d.op==3||d.op==6;
    const unsigned type=alpha?0u:colour?(base[17]&2):base[17];
    for(auto n:{d.w,d.h})for(int k=24;k>=0;k-=8)ih.push_back(uint8_t(n>>k));
    ih.insert(ih.end(),{8,uint8_t(type),0,0,base[20]});
    chunk(png,"IHDR",ih);
    append(png,d.data);
    auto block=decode_png(png);
    if(!d.op){image=std::move(block);return;}
    require(block.width==d.w&&block.height==d.h&&d.w<=image.width&&d.h<=image.height&&
            d.x<=image.width-d.w&&d.y<=image.height-d.h);
    for(unsigned y=0;y<d.h;++y){
        auto dst=image.pixels.data()+4*(size_t(d.y+y)*image.width+d.x);
        auto src=block.pixels.data()+4*size_t(y)*d.w;
        for(unsigned x=0;x<d.w;++x,dst+=4,src+=4){
            for(unsigned k=alpha?3:0;k<(colour||(!(type&4)&&!alpha)?3u:4u);++k){
                auto v=src[alpha?0:k];
                dst[k]=d.op<=3?uint8_t(dst[k]+v):v;
            }
        }
    }
}
struct Frame {
    B stream;
    unsigned delay;
    bool jpeg;
    int x, y;
    bool clear;
    std::array<uint8_t,4> background;
    ObjectClip clip;
    Revision revision{};
};
static Scene mng(B b, bool single) {
    B rest = b.subspan(8);
    unsigned w = 0, h = 0, hz = 0, delay = 1, loops = 1;
    unsigned object = 0, defaultDelay = 1, mode = 1;
    // FRAM modes 2 and 4 present a group of layers as one timed frame.
    std::vector<unsigned> ends;
    std::vector<std::uint64_t> duration;
    bool incomplete=false;
    bool firstLayer=true;
    uint64_t remainder = 0;
    std::array<uint8_t, 4> background{};
    if (!single) {
        auto header = take(rest);
        require(header.tag == "MHDR" && header.data.size() == 28);
        w = be(header.data, 0);
        h = be(header.data, 4);
        hz = be(header.data, 8);
        dimensions(w, h);
    }
    struct Buffer {
        bool jpeg{},simple{};
        unsigned w{},h{};
        B stream{};
        Revision revision{};
    };
    struct Object {
        ObjectClip clip;
        int x{},y{};
        bool hidden{},concrete{};
        std::shared_ptr<Buffer> buffer;
    };
    Object blank{{0,int(w),0,int(h)}};
    std::map<unsigned,Object> objects;
    auto id=[](B p,size_t off){return unsigned(p[off])*256+p[off+1];};
    size_t visits=0;
    auto range=[&](unsigned a,unsigned z,auto op){
        for(auto i=objects.lower_bound(std::min(a,z));i!=objects.end()&&i->first<=std::max(a,z);++i){
            require(++visits<=(1u<<20));
            op(i->second);
        }
    };
    auto setClip=[&](ObjectClip& clip,B data,bool relative){
        auto bound=[&](unsigned i,int old){
            auto v=int64_t(int32_t(be(data,i)))+(relative?old:0);
            require(v>=-16777216&&v<=16777216);
            return int(v);
        };
        clip={bound(0,clip.left),bound(4,clip.right),bound(8,clip.top),bound(12,clip.bottom)};
    };
    struct Repeat { unsigned level,remaining; B body; };
    std::vector<Repeat> repeats;
    // Revisit bounded LOOP bodies in stream order. This keeps changes to
    // object positions, frame boundaries and the fractional timer intact.
    uint64_t revisited=0;
    std::vector<Frame> frames;
    const Buffer emptyBuffer{};
    auto emit=[&](const Object& obj){
        require(frames.size()<4096);
        const bool group=mode==2||mode==4;
        unsigned ms=0;
        if(!group||firstLayer){
            if(frames.empty())remainder=hz/2;
            uint64_t ticks=uint64_t(delay)*1000+remainder;
            ms=hz?unsigned(std::clamp<uint64_t>(ticks/hz,1,3600000)):100;
            remainder=hz?ticks%hz:0;
            duration.push_back(hz?std::clamp<std::uint64_t>((std::uint64_t(delay)*1000000000+hz/2)/hz,
                                1000000,3600000000000ULL):100000000);
            ends.push_back(unsigned(frames.size()));
            delay=defaultDelay;
        }else{
            ms=frames.back().delay;
            ends.back()=unsigned(frames.size());
        }
        // Snapshot the revision, not the shared mutable buffer. A future
        // change via a partial clone must not alter a past frame on seek.
        const auto& data=obj.buffer?*obj.buffer:emptyBuffer;
        frames.push_back({data.stream,ms,data.jpeg,obj.x,obj.y,
                          mode==3||(mode==4&&firstLayer),background,obj.clip,data.revision});
        firstLayer=false;
    };
    bool end = false;
    unsigned count = 0;
    while (!rest.empty()) {
        require(++count <= 65536);
        auto start = rest;
        auto c = take(rest);
        auto p = c.data;
        if(!repeats.empty()){
            revisited+=start.size()-rest.size();
            require(revisited<=(256ull<<20));
        }
        if (c.tag == "MEND") {
            require(!single && p.empty() && repeats.empty());
            end = true;
            break;
        }
        if (c.tag=="LOOP" && !single){
            require(p.size()==5 && repeats.size()<16 && (repeats.empty() || p[0]>repeats.back().level));
            unsigned n=be(p,1);
            require(n>0 && n<=4096);
            repeats.push_back({p[0],n,rest});
        }else if(c.tag=="ENDL" && !single){
            require(p.size()==1 && !repeats.empty() && p[0]==repeats.back().level);
            auto &loop=repeats.back();
            if(--loop.remaining)rest=loop.body;
            else repeats.pop_back();
        }else if (c.tag == "TERM" && !single) {
            require(!p.empty());
            if (p[0] == 3) {
                require(p.size() == 10);
                loops = be(p, 6);
                if (loops >= 0x7fffffff)
                    loops = 0;
            } else
                require(p[0] == 0);
        } else if (c.tag == "FRAM" && !single) {
            firstLayer=true;
            delay=defaultDelay;
            if (p.empty())
                continue;
            require(p[0] <= 4);
            if (p[0])
                mode = p[0];
            if (p.size() > 1) {
                auto k = text(p).find(char(0), 1);
                require(k != S::npos && p.size() >= k + 5);
                require(p[k + 1] <= 2);
                if (p[k + 1])
                    delay = be(p, k + 5);
                if (p[k + 1] == 2)
                    defaultDelay = delay;
            }
        } else if (!single && c.tag=="DISC"){
            require(!(p.size()&1));
            if(p.empty())objects.clear();
            for(size_t pos=0;pos<p.size();pos+=2)objects.erase(id(p,pos));
            if(!objects.contains(object))object=0;
        } else if(!single && c.tag=="CLON"){
            require((p.size()>=4&&p.size()<=7)||p.size()==16);
            const auto parent=id(p,0),key=id(p,2);
            const unsigned kind=p.size()>=5?p[4]:0;
            require(parent&&key&&kind<=2&&objects.contains(parent)&&!objects.contains(key));
            auto clone=objects.at(parent);
            if(!kind&&clone.buffer)clone.buffer=std::make_shared<Buffer>(*clone.buffer);
            if(p.size()>=6){require(p[5]<=1);clone.hidden=p[5]!=0;}
            if(p.size()>=7){
                require(p[6]<=1&&(!kind||!p[6]));
                if(p[6])clone.concrete=false;
            }
            if(p.size()==16){
                require(p[7]<=1);
                auto locate=[&](unsigned offset,int old){
                    auto v=int64_t(int32_t(be(p,offset)))+(p[7]?old:0);
                    require(v>=-65536&&v<=65536);
                    return int(v);
                };
                clone.x=locate(8,clone.x);
                clone.y=locate(12,clone.y);
            }
            if(kind==2){
                objects.erase(parent);
                if(object==parent)object=key;
            }
            require(objects.size()<4096);
            objects.emplace(key,clone);
            if(clone.buffer&&!clone.hidden)emit(clone);
        } else if(!single && c.tag=="SHOW"){
            require(p.empty()||p.size()==2||p.size()==4||p.size()==5);
            unsigned a=p.empty()?1:id(p,0),z=p.empty()?65535:p.size()==2?a:id(p,2);
            unsigned show=p.empty()?2:p.size()==5?p[4]:0;
            require(a&&z&&show<=7);
            std::vector<Object*> targets;
            range(a,z,[&](Object& obj){if(obj.buffer)targets.push_back(&obj);});
            if(a>z)std::reverse(targets.begin(),targets.end());
            if(show>=6&&!targets.empty()){
                auto cur=std::find_if(targets.begin(),targets.end(),[](auto ob){return !ob->hidden;});
                auto next=cur==targets.end()||++cur==targets.end()?targets.begin():cur;
                for(auto ob:targets)ob->hidden=ob!=*next;
            }
            bool displayed=false;
            for(auto ob:targets){
                if(show==0||show==3)ob->hidden=false;
                if(show==1)ob->hidden=true;
                if(show==4||show==5)ob->hidden=!ob->hidden;
                if(!(show&1)&&!ob->hidden){emit(*ob);displayed=true;}
            }
            if(!(show&1)&&!displayed)emit(blank);
        } else if(!single && c.tag=="DHDR" && p.size()>=4 && p[2]<=1 && p[3]<=7 &&
                  objects.contains(id(p,0)) && objects.at(id(p,0)).buffer && objects.at(id(p,0)).buffer->simple){
            const auto key=id(p,0),op=unsigned(p[3]);
            auto& obj=objects.at(key);
            require(key&&obj.concrete&&p.size()==(op==7?4u:op?20u:12u));
            auto& buffer=*obj.buffer;
            // An explicit IPNG chooses the inherited PNG parameters even
            // when the DHDR image type is zero. It is not part of IDAT.
            if(rest.size()>=12&&text(rest.subspan(4,4))=="IPNG"){
                require(++count<=65536&&take(rest).data.empty());
            }else require(p[2]==1);
            auto body=rest;
            bool data=false;
            for(;;){
                require(++count<=65536);
                auto part=take(rest);
                if(part.tag=="IEND"){require(part.data.empty());break;}
                if(part.tag=="IDAT")data=true;
                else require(part.tag[0]&32);
            }
            require(data==(op!=7));
            if(data){
                unsigned dw=be(p,4),dh=be(p,8),dx=op?be(p,12):0,dy=op?be(p,16):0;
                dimensions(dw,dh);
                if(op)require(dw<=buffer.w&&dh<=buffer.h&&dx<=buffer.w-dw&&dy<=buffer.h-dh);
                if(op==2||op==5)require(buffer.stream[17]&4);
                auto prior=op?buffer.revision:Revision{};
                const unsigned depth=prior?prior->depth+1:1;
                require(depth<=256);
                buffer.revision=std::make_shared<MngDelta>(MngDelta{body.first(body.size()-rest.size()),
                                                  op,dw,dh,dx,dy,depth,std::move(prior)});
                if(!op){buffer.w=dw;buffer.h=dh;}
            }
            if(!obj.hidden)emit(obj);
        } else if(!single && !frames.empty() && (c.tag=="DHDR" || c.tag=="MAGN")){
            // Preserve the complete prefix for unsupported object operations.
            incomplete=true;
            while(!rest.empty()){
                require(++count<=65536);
                auto next=take(rest);
                if(next.tag=="MEND"){
                    require(next.data.empty());end=true;break;
                }
            }
            break;
        } else if (c.tag == "DEFI" && !single) {
            require(p.size()>=2&&(p.size()<=4||p.size()==12||p.size()==28));
            object=id(p,0);
            auto& obj=objects.try_emplace(object,blank).first->second;
            require(objects.size()<=4096);
            if(p.size()>2){require(p[2]<=1);obj.hidden=p[2]!=0;}
            if(p.size()>3){require(p[3]<=1);obj.concrete=p[3]!=0;}
            if(p.size()==28)setClip(obj.clip,p.subspan(12),false);
            if(p.size()>=12){
                obj.x=int32_t(be(p,4));obj.y=int32_t(be(p,8));
                require(obj.x>=-65536&&obj.x<=65536&&obj.y>=-65536&&obj.y<=65536);
            }
        } else if ((c.tag=="CLIP"||c.tag=="MOVE")&&!single){
            const bool moving=c.tag=="MOVE";
            require(p.size()==(moving?13:21)&&p[4]<=1);
            range(id(p,0),id(p,2),[&](Object& obj){
                if(!moving){setClip(obj.clip,p.subspan(5),p[4]!=0);return;}
                auto move = [&](int origin, size_t off) {
                    auto a = int64_t(int32_t(be(p, off))) + (p[4] ? origin : 0);
                    require(a >= -65536 && a <= 65536);
                    return int(a);
                };
                obj.x=move(obj.x,5);obj.y=move(obj.y,9);
            });
        } else if (c.tag == "BACK" && !single) {
            require(p.size() >= 6);
            if (p.size() > 6 && (p[6] & 1))
                background = {p[4], p[2], p[0], 255};
        } else if (c.tag == "JHDR" || (c.tag == "IHDR" && !single)) {
            auto fw = be(p, 0), fh = be(p, 4);
            dimensions(fw, fh);
            if (single) {
                w = fw;
                h = fh;
                blank.clip={0,int(w),0,int(h)};
            }
            bool simple=c.tag=="IHDR"&&p.size()==13&&p[8]==8&&
                        (p[9]==0||p[9]==2||p[9]==4||p[9]==6);
            for (;;) {
                require(++count <= 65536);
                auto item = take(rest);
                if (item.tag=="tRNS"||item.tag=="iCCP"||item.tag=="cICP")simple=false;
                if (item.tag == "IEND") {
                    require(item.data.empty());
                    break;
                }
                require(item.tag != "IHDR" && item.tag != "JHDR" && item.tag != "MEND");
            }
            auto& obj=objects.try_emplace(object,blank).first->second;
            if(!obj.buffer)obj.buffer=std::make_shared<Buffer>();
            *obj.buffer=Buffer{c.tag=="JHDR",simple,fw,fh,start.first(start.size()-rest.size()),{}};
            if(!obj.hidden)emit(obj);
            if (single) {
                end = true;
                break;
            }
        } else
            require(!single && ((c.tag[0] & 32) || c.tag == "BACK"));
    }
    require(end && rest.empty() && !frames.empty());
    Scene s{{single ? "JNG" : "MNG", w, h}, unsigned(ends.size()), loops};
    s.durationNS=std::move(duration);
    if(incomplete){s.preview=true;s.plays=1;}
    auto list = std::make_shared<std::vector<Frame>>(std::move(frames));
    s.delay = [list,ends](unsigned i) { return list->at(ends.at(i)).delay; };
    bool overlays = ends.size()!=list->size() || std::any_of(list->begin(), list->end(), [=](const Frame &f) {
        return f.stream.empty() || f.revision || f.clip!=ObjectClip{0,int(w),0,int(h)} || (!f.clear && (f.x || f.y || be(f.stream, 8) != w || be(f.stream, 12) != h || f.jpeg || f.stream.size() < 18 ||
                            f.stream[17] == 4 || f.stream[17] == 6 || f.stream[17] == 3));
    });
    s.draw = [list, ends=std::move(ends), w, h, overlays, single, previous = Image{}, next = 0u](unsigned i, unsigned edge) mutable {
        i=ends.at(i);
        const unsigned reduced=overlays&&!single?0:edge;
        // Replay from the first layer only for a nonsequential seek.
        if (edge || !overlays || i < next) {
            previous = {};
            next = 0;
        }
        if (!overlays)
            next = i;
        Image result;
        do {
            auto index = next;
            auto &f = list->at(index);
            auto background = f.background;
            bool whole = !f.stream.empty() && !f.revision && f.clip==ObjectClip{0,int(w),0,int(h)} && !f.x && !f.y && be(f.stream, 8) == w && be(f.stream, 12) == h;
            Image im;
            if(f.stream.empty())im={};
            else if(f.revision){
                std::vector<const MngDelta*> changes;
                for(auto rev=f.revision.get();rev;rev=rev->prior.get())changes.push_back(rev);
                if(changes.back()->op){
                    V png(pngMagic.begin(),pngMagic.end());
                    append(png,f.stream);
                    im=decode_png(png);
                }
                for(auto it=changes.rbegin();it!=changes.rend();++it)applyDelta(im,f.stream,**it);
            }
            else if (f.jpeg)
                im = jng(f.stream, whole ? reduced : 0);
            else {
                V png(pngMagic.begin(), pngMagic.end());
                append(png, f.stream);
                bool reduce = whole && reduced && edge <= 1024 && std::max(w, h) > edge && png.size() >= 29 &&
                              !png[28] && uint64_t(w) * h >= 8388608;
                im = reduce ? decode_png_reduced(png, edge) : decode_png(png);
            }
            if (whole && (!overlays || !index || f.clear) && !background[3]) {
                result = std::move(im);
            } else {
                if (!f.clear && previous.width)
                    result = std::move(previous);
                else {
                    result = Image{w, h, V(size_t(w) * h * 4)};
                    if (background[3])
                        for (size_t j = 0; j < result.pixels.size(); j += 4)
                            std::memcpy(result.pixels.data() + j, background.data(), 4);
                }
                // DEFI and MOVE are signed. Intersect in image coordinates
                // before forming either pointer, even for off-canvas objects.
                const int left=std::max(0,std::max(0,f.clip.left)-f.x);
                const int right=std::min(int(im.width),std::min(int(w),f.clip.right)-f.x);
                const int top=std::max(0,std::max(0,f.clip.top)-f.y);
                const int bottom=std::min(int(im.height),std::min(int(h),f.clip.bottom)-f.y);
                for (int y=top;left<right && y<bottom;++y) {
                    auto dst=result.pixels.data()+4*(size_t(y+f.y)*w+(left+f.x));
                    auto src=im.pixels.data()+4*(size_t(y)*im.width+left);
                    for (int x=left;x<right;++x,src+=4,dst+=4) {
                        if(!src[3])continue;
                        if(src[3]==255 || !dst[3]){std::memcpy(dst,src,4);continue;}
                        unsigned a = 255 * src[3], b = (255 - src[3]) * dst[3], sum = a + b;
                        if (!sum)
                            continue;
                        for (unsigned c = 0; c < 3; ++c)
                            dst[c] = uint8_t((src[c] * a + dst[c] * b + sum / 2) / sum);
                        dst[3] = uint8_t((sum + 127) / 255);
                    }
                }
            }
            ++next;
            if (overlays && next<=i)
                previous=std::move(result);
            else if (overlays && !edge && next < list->size())
                previous = result;
        } while (next <= i);
        if (edge)
            next = 0;
        return result;
    };
    return s;
}
} // namespace cpv::scene
#include "mj2.inc"
#include "photo_views.inc"
#include "rive.inc"
namespace cpv {
bool scene_signature(SceneBytes b) noexcept {
    if (b.size() < 8)
        return false;
    if(scene::text(b).starts_with("RIVE"))return true;
    if(scene::Cgm::signature(b)||scene::le(b,0,3)==0x15672||scene::iff_anim(b)||scene::flic_signature(b))return true;
    if(collection_signature(b)||science::signature(b)||docs::signature(b)||scene::motion(b)||layers::signature(b))return true;
    auto v = scene::text(b);
    if (scene::svga_signature(b))return true;
    if (v.starts_with("RIFF") && v.substr(8, 4) == "ACON")
        return true;
    if (v.starts_with("\212MNG\r\n\032\n") || v.starts_with("\213JNG\r\n\032\n") || v.starts_with("PK\3\4") ||
        v.starts_with("\37\213\10"))
        return true;
    if ((b.size() >= 88 && scene::le(b, 0) == 1 && v.substr(40, 4) == " EMF") || scene::le(b, 0) == 0x9ac6cdd7 ||
        ((scene::le(b, 0) == 0x90001 || scene::le(b, 0) == 0x90002) &&
         (scene::le(b, 4, 2) == 0x300 || scene::le(b, 4, 2) == 0x100)))
        return true;
    if (v.starts_with("\xef\xbb\xbf"))
        v.remove_prefix(3);
    auto k = v.substr(0, 256).find_first_not_of(" \t\r\n");
    return k != v.npos && v[k] == '{';
}
Scene parse_scene(SceneBytes b) {
    using namespace scene;
    require(scene_signature(b) && science::within_viewer_limit(b));
    if(text(b).starts_with("RIVE"))return rive::parse(b);
    if(Cgm::signature(b))return Cgm{b}.parse();
    if(iff_anim(b))return retro<Amiga>(b,"IFF ANIM");
    if(flic_signature(b))return retro<Flic>(b,b[4]==17?"FLI":"FLC");
    if(le(b,0,3)==0x15672)return TinyVG{b}.parse();
    if(collection_signature(b))return parse_collection(b);
    if(science::signature(b))return science::parse(TiffInput(b));
    if(b.size()>128u*1024*1024)require(text(b).starts_with("PK\3\4")||text(b).starts_with("Rar!\032\007"));
    if(docs::signature(b))return docs::parse(b);
    if(motion(b))return mj2(b);
    auto sig = text(b);
    if(layers::signature(b))return layers::parse(b);
    if (sig.starts_with("RIFF"))
        return ani(b);
    if (b[0] == 138 || b[0] == 139)
        return mng(b, b[0] == 139);
    if (sig.starts_with("\37\213\10")) {
        auto xml = std::make_shared<V>(deflate::inflate_gzip(b, pack::limit));
        if(text(*xml).starts_with("gimp xcf ")){
            auto result=layers::xcf(*xml);
            result.draw=[xml,draw=std::move(result.draw)](unsigned page,unsigned edge){return draw(page,edge);};
            return result;
        }
        if(science::signature(*xml)){
            auto scene=science::parse(TiffInput(*xml));
            scene.draw=[xml,draw=std::move(scene.draw)](unsigned page,unsigned edge){return draw(page,edge);};
            return scene;
        }
        if(xml->size()>=8){
            const auto sig32=le(*xml,0);
            const bool emf=sig32==1&&xml->size()>=88&&text(*xml).substr(40,4)==" EMF";
            if(emf||sig32==0x9ac6cdd7||sig32==0x90001||sig32==0x90002){
                require(xml->size()<=64u*1024*1024);
                auto result=metafile(*xml,emf);
                result.info.format=emf?"EMZ":"WMZ";
                return result;
            }
        }
        require(xml->size()<=8*1024*1024);
        if (!has_svg_signature(*xml))
            return lottie(*xml, "TGS");
        require(xml->front() != 31);
        Scene s{read_svg(*xml, nullptr, 0)};
        s.prepare=[xml](unsigned,unsigned edge,std::shared_ptr<SvgPage>* selected){
            auto page=std::make_shared<SvgPage>();
            page->markup.assign(reinterpret_cast<const char*>(xml->data()),xml->size());
            auto result=page->draw(edge);
            if(selected)*selected=std::move(page);
            return result;
        };
        s.svgActive=std::make_shared<bool>(true);
        s.draw = [xml,active=s.svgActive,assets=std::make_shared<SvgAssets>()](unsigned i, unsigned edge) {
            Image im;
            read_svg(*xml, &im, edge, uint64_t(i) * 40,edge?nullptr:active.get(),assets.get());
            return im;
        };
        auto a = text(*xml);
        if (a.find("<animate") != S::npos || a.find("<set ")!=S::npos || a.find("@keyframes") != S::npos)
            s.frames = 0xffffffffu;
        if(s.frames>1)
            s.present=[xml,active=s.svgActive,assets=SvgAssets{},last=0u](unsigned i,Image& im)mutable{
                if(i>last&&double(i)*40<assets.unchangedUntil)return false;
                Image frame;
                read_svg(*xml,&frame,0,uint64_t(i)*40,active.get(),&assets);
                im=std::move(frame);
                last=i;
                return true;
            };
        s.delay = [](unsigned) { return 40u; };
        return s;
    }
    if(svga_signature(b))return svga_movie(b);
    if (sig.starts_with("PK\3\4"))
        return layers::archive(b);
    if (le(b, 0) == 1 || le(b, 0) == 0x9ac6cdd7 || le(b, 0) == 0x90001 || le(b, 0) == 0x90002)
        return metafile(b, le(b, 0) == 1);
    return lottie(b, "Lottie");
}
// Keep physical page numbers stable. A corrupt cover should not prevent
// opening the book. Limit retries so Explorer never walks the whole file.
template<class Render>
static Image first_readable(const Scene &s,unsigned &page, Render render) {
    auto type=s.info.format;
    bool book=s.frames==1 && (type=="PDF" || type=="DjVu" || type=="XPS" || type=="OXPS");
    for (page=0;;++page) {
        try { return render(page); }
        catch (const docs::MissingSheet &) {
            if (!book || page+1>=s.pages || page>=3) throw;
        }
    }
}
// Lottie (including the TGS and dotLottie containers) samples immutable
// commands by frame number. Cache only a whole short loop. A held sample
// shares the previous pixels, and a failed allocation just disables reuse.
void ScenePlayback::remember_sample(){
    if(!index_){
        if(scene_.framesPerSecond<=0||scene_.plays==1||scene_.frames<2||
           scene_.frames>256||decode_policy.scalar)return;
    }else if(loop_.empty())return;
    if(image_.pixels.empty()||image_.pixels.size()>(24u<<20)/scene_.frames){
        loop_.clear();
        return;
    }
    try{
        if(!index_)loop_.reserve(scene_.frames);
        if(unchanged_)loop_.push_back(loop_.back());
        else loop_.push_back(std::make_shared<const Image>(image_));
    }catch(const std::bad_alloc&){loop_.clear();}
}
void ScenePlayback::open_first_page() {
    if(scene_.present){
        scene_.present(0,image_);
        remember_sample();
        done_=scene_.frames==1;
        return;
    }
    image_=first_readable(scene_,index_,[&](unsigned i){
        return scene_.prepare && scene_.frames==1 ? scene_.prepare(i,0,&prepared_) : scene_.draw(i,0);
    });
    done_=scene_.frames==1;
}
Image Scene::poster(unsigned edge) const {
    unsigned first{};
    Image im=first_readable(*this,first,[&](unsigned i){return draw(i,edge);});
    if (!edge || frames < 2 || (info.format != "Aseprite" && info.format != "TGS" && info.format != "Lottie" && info.format != "SVGA" && info.format != "dotLottie" && info.format != "Rive"))
        return im;
    auto visible = [](const Image &image) {
        for (size_t i = 3; i < image.pixels.size(); i += 4)
            if (image.pixels[i])
                return true;
        return false;
    };
    // A fade-in shouldn't produce a blank shell icon. Seek directly to
    // independent vector samples without stepping through the timeline.
    if (!visible(im))
        for (unsigned i : {frames / 4, frames / 2, 3 * frames / 4}) {
            if (!i)
                continue;
            try {
                auto alt = draw(i, edge);
                if (visible(alt))
                    return alt;
            } catch (const std::runtime_error &) {
            }
        }
    return im;
}
ScenePlayback::ScenePlayback(SceneBytes data) {
    scene::require(science::within_viewer_limit(data));
    scene::require(scene_signature(data));
    // Only the indexed raster containers borrow their compressed frame bytes.
    if (scene::text(data).starts_with(scene::S("\0\xffKA",4))||scene::text(data).starts_with("CPT9FILE")||scene::iff_anim(data)||scene::flic_signature(data)||collection_signature(data)||science::signature(data)||docs::signature(data)||scene::text(data).starts_with("PK\3\4")||scene::motion(data)||(data.size()>=128 && data[4]==224 && data[5]==165 && scene::le(data,0)==data.size()) || data[0] == 138 || data[0] == 139 || scene::text(data).starts_with("RIFF")) {
        source_.assign(data.begin(), data.end());
        data = source_;
    }
    scene_ = parse_scene(data);
    open_first_page();
}
ScenePlayback::ScenePlayback(std::vector<std::uint8_t>&& data):source_(std::move(data)){
    scene_=parse_scene(source_);
    open_first_page();
    if(done_&&scene_.pages==1&&!levels()){ scene_.draw={}; scene_.prepare={}; }
}
Image ScenePlayback::page(unsigned i,std::shared_ptr<SvgPage>* prepared) const{
    scene::require((scene_.pages>1||levels())&&i<scene_.pages);
    if(prepared&&scene_.prepare)return scene_.prepare(i,0,prepared);
    return scene_.draw(i,0);
}
std::uint64_t ScenePlayback::presentation_ns() const {
    if(index_<scene_.durationNS.size())return scene_.durationNS[index_];
    if(scene_.framesPerSecond>0)
        return std::uint64_t(1000000000./scene_.framesPerSecond+.5);
    return std::uint64_t(std::max(10u,delay_ms()))*1000000;
}
bool ScenePlayback::advance() {
    if(scene_.svgActive && !*scene_.svgActive){done_=true;return false;}
    if (done_)
        return false;
    auto next = index_ + 1;
    if (next == scene_.frames) {
        ++loops_;
        if (scene_.plays && loops_ >= scene_.plays) {
            done_ = true;
            return false;
        }
        next = 0;
    }
    if(loops_&&loop_.size()==scene_.frames){
        unchanged_=loop_[next]==loop_[index_];
        image_={};
    }else if(scene_.present)unchanged_=!scene_.present(next,image_);
    else image_=scene_.draw(next,0);
    index_ = next;
    if(!loops_&&scene_.present)remember_sample();
    return true;
}
} // namespace cpv
