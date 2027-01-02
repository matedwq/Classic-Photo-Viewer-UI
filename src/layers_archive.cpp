#include "read_number.hpp"
#include "json_reader.hpp"
#include "jpeg.hpp"
#include "color_precision.hpp"
#include "documents.hpp"
#include "document_zip.hpp"
#include "deflate.hpp"
#include "layers.hpp"
#include "camera_package.hpp"
#include "heif_alpha.hpp"
#include "webp_alpha.hpp"
#include "png.hpp"
#include "svg.hpp"
#include <charconv>
#include <map>
#include <string>
namespace cpv::layers {
namespace {

Str attr(Str tag, Str key, Str def = {}) {
    Size p = 0;
    while ((p = tag.find(key, p)) != Str::npos) {
        auto begin = p;
        p += key.size();
        if (begin && tag[begin - 1] > ' ')
            continue;
        auto j = tag.find_first_not_of(" \t\r\n", p);
        if (j == Str::npos || tag[j] != '=')
            continue;
        j = tag.find_first_not_of(" \t\r\n", j + 1);
        require(j != Str::npos && (tag[j] == '"' || tag[j] == '\''));
        auto end = tag.find(tag[j], j + 1);
        require(end != Str::npos);
        return tag.substr(j + 1, end - j - 1);
    }
    return def;
}
template <class T> T number(Str s) {
    require(!s.empty());
    T v{};
    auto end = s.data() + s.size();
    auto result = ::cpv::read_number(s.data(), end, v);
    require(result.ec == std::errc{} && result.ptr == end && v >= -1000000 && v <= 1000000);
    return v;
}
struct Doc {
    Str format;
    unsigned w, h;
    Bytes xml;
};
Doc document(Archive &a, Str format) {
    bool ora = format == "ORA";
    auto data = a.get(ora ? "stack.xml" : "maindoc.xml", 4 << 20);
    auto s = text(data);
    auto i = s.find(ora ? "<image" : "<IMAGE");
    require(i != Str::npos);
    s.remove_prefix(i);
    s = s.substr(0, s.find('>'));
    int w = number<int>(attr(s, ora ? "w" : "width", "0")),
        h = number<int>(attr(s, ora ? "h" : "height", "0"));
    geometry(w, h);
    return {format, unsigned(w), unsigned(h), std::move(data)};
}
Image png(B b, unsigned edge) {
    require(has_png_signature(b));
    auto w = dword(b, 16), h = dword(b, 20);
    geometry(w, h);
    if (edge && edge <= 1024 && std::max(w, h) > edge * 2 && b.size() > 28 && !b[28] &&
        Size(w) * h >= 1024 * 1024)
        return decode_png_reduced(b, edge);
    if (Size(w) * h >= 16ull << 20) {
        auto result = decode_png_for_display(b);
        require(!result.partial && !result.embedded);
        return std::move(result.image);
    }
    return decode_png(b);
}
// Krita 2 tiles use LZF on channel planes. Literal (flag zero) tiles
// and pre-versioned streams store interleaved pixels.
Bytes tile(B bytes, Size size) {
    Reader r{bytes};
    auto flag = r.byte();
    if (!flag) {
        require(r.data.size() == size);
        return Bytes(r.data.begin(), r.data.end());
    }
    require(flag == 1);
    Bytes out;
    out.reserve(size);
    while (!r.data.empty()) {
        auto code = r.byte();
        if (code < 32) {
            require(code + 1 <= size - out.size());
            auto literal = r.take(code + 1);
            out.insert(out.end(), literal.begin(), literal.end());
        } else {
            unsigned count = code >> 5;
            if (count == 7)
                count += r.byte();
            count += 2;
            unsigned distance = ((code & 31) << 8) + r.byte() + 1;
            require(distance <= out.size() && count <= size - out.size());
            while (count--)
                out.push_back(out[out.size() - distance]);
        }
    }
    require(out.size() == size);
    Bytes pixels(size);
    for (Size i = 0; i < size; ++i)
        pixels[i] = out[(i % (size / 4096)) * 4096 + i / (size / 4096)];
    return pixels;
}
Image krita(Archive &a, const Doc &d, unsigned edge) {
    Canvas canvas(d.w, d.h, edge);
    std::vector<Str> layers;
    // Parse groups in paint order by visiting the XML backwards. Closing
    // tags start isolated canvases, opening tags composite the result once.
    auto xml = text(d.xml);
    while (!xml.empty()) {
        auto i = xml.find('<');
        if (i == Str::npos) break;
        xml.remove_prefix(i + 1);
        auto end = xml.find('>');
        require(end != Str::npos && end < 65536);
        auto tag = xml.substr(0, end);
        xml.remove_prefix(end + 1);
        if (tag.starts_with("layer ") || tag == "/layer") {
            require(layers.size() < 1024);
            layers.push_back(tag);
        }
    }
    require(!layers.empty() && layers.size() * a.entries.size() <= 1000000);
    Budget budget;
    std::vector<Canvas> groups;
    auto target = [&]() -> Canvas & { return groups.empty() ? canvas : groups.back(); };
    auto merge = [&](const Canvas &layer, unsigned opacity, Blend mode) {
        auto &dst = target().image.pixels;
        auto &src = layer.image.pixels;
        for (Size j = 0; j < src.size(); j += 4)
            target().merge(&dst[j],layer,j,opacity,mode);
    };
    // Resolve a clone to its paint device, even when the source is hidden
    // or above the clone. Never use the already composited destination.
    std::map<Str,Str> devices;
    for(auto tag:layers)if(attr(tag,"nodetype")=="paintlayer"||attr(tag,"nodetype")=="shapelayer"){
        auto id=attr(tag,"uuid");
        if(!id.empty())require(devices.emplace(id,tag).second);
    }
    for (auto it = layers.rbegin(); it != layers.rend(); ++it) {
        auto tag = *it;
        if (tag == "/layer") {
            require(groups.size() < 16 && Size(d.w)*d.h*(groups.size()+3) <= (96u << 20));
            budget.use(d.w,d.h);
            groups.emplace_back(d.w,d.h,edge);
            continue;
        }
        auto type = attr(tag, "nodetype", attr(tag, "layertype"));
        auto opacity = number<int>(attr(tag, "opacity", "255"));
        require(opacity >= 0 && opacity <= 255);
        auto op = attr(tag, "compositeop", "normal");
        auto mode = op=="erase"?Blend::erase:op=="burn"?Blend::burn:blend(op);
        int x = number<int>(attr(tag, "x", "0")), y = number<int>(attr(tag, "y", "0"));
        if (type == "grouplayer") {
            require(!tag.ends_with("/") && !groups.empty() && !x && !y);
            auto group = std::move(groups.back());
            groups.pop_back();
            if (attr(tag,"visible") != "0") merge(group,opacity,mode);
            continue;
        }
        require(tag.ends_with("/"));
        if (attr(tag, "visible") == "0") continue;
        auto filter=attr(tag,"filtername");
        bool adjustment=type=="adjustmentlayer"&&(filter=="invert"||filter=="desaturate")&&mode==Blend::normal;
        if(type=="clonelayer"){
            auto device=devices.find(attr(tag,"clonefromuuid"));
            require(device!=devices.end()&&attr(tag,"clonetype","0")=="0"&&attr(tag,"hasmask","0")=="0");
            tag=device->second;
            require(tag.ends_with("/")&&attr(tag,"hasmask","0")=="0");
            x+=number<int>(attr(tag,"x","0"));y+=number<int>(attr(tag,"y","0"));
            type=attr(tag,"nodetype");
        }
        const bool solid=type=="generatorlayer"&&attr(tag,"generatorname")=="color";
        const bool shape=type=="shapelayer";
        require(type=="paintlayer"||adjustment||solid||shape);
        const auto model = attr(tag, "colorspacename", "RGBA");
        const bool gray = model.starts_with("GRAYA");
        require(gray || model.starts_with("RGBA"));
        const auto precision = model.substr(gray ? 5 : 4);
        const bool fp = precision == "F16" || precision == "F32";
        require(fp || precision.empty() || precision == "16" || precision == "8");
        const unsigned bytesPerChannel = precision == "F32" ? 4 :
                                         precision == "16" || fp ? 2 : 1;
        const unsigned step = solid ? 1 : bytesPerChannel * (gray ? 2 : 4);
        std::string suffix = "/layers/" + std::string(attr(tag, "filename"));
        if (adjustment) suffix += ".selection";
        if (shape) suffix += ".shapelayer/content.svg";
        if (solid) suffix += ".pixelselection";
        auto file = std::find_if(a.entries.begin(), a.entries.end(),
                                 [&](const auto &p) { return p.first.ends_with(suffix); });
        require(file != a.entries.end());
        bool masked = attr(tag, "hasmask", "0") == "1";
        if(shape){
            require(!masked&&!x&&!y);
            if(!file->second.size)continue; // Empty vector device.
            auto svg=a.get(file->first,12u<<20);
            auto root=text(svg);
            auto first=root.find("<svg ");
            require(first!=Str::npos);
            root.remove_prefix(first);
            auto end=root.find('>');
            require(end!=Str::npos&&end<65536);
            // Krita writes physical point dimensions. Use its viewBox with
            // the actual document raster to avoid applying a second DPI scale.
            auto view=attr(root.substr(0,end),"viewBox");
            require(!view.empty()&&view.size()<128&&
                    view.find_first_not_of("0123456789., +-eE")==Str::npos);
            auto markup="<svg width='"+std::to_string(d.w)+"' height='"+std::to_string(d.h)+
                "' viewBox='"+std::string(view)+"' preserveAspectRatio='none'"+std::string(root.substr(end));
            budget.use(d.w,d.h);
            auto& output=target();
            Image vector;
            // Krita can export 257 stops per gradient. Preserve the individual
            // values while retaining the ordinary limit on geometry tags.
            SvgAssets assets;
            assets.krita=true;
            read_svg(B{reinterpret_cast<const Byte*>(markup.data()),markup.size()},&vector,std::max(output.image.width,output.image.height),0,nullptr,&assets);
            require(vector.width==output.image.width&&vector.height==output.image.height);
            for(Size j=0;j<vector.pixels.size();j+=4)
                output.paint(&output.image.pixels[j],&vector.pixels[j],opacity,mode);
            continue;
        }
        std::array<Byte,3> rgb{};
        if(solid){
            require(!masked);
            auto params=a.get(file->first.substr(0,file->first.size()-Str(".pixelselection").size())+".filterconfig",65536);
            auto config=text(params);
            auto key=config.find("name=\"color\"");
            require(key!=Str::npos);
            auto pos=config.find(">#",key);
            require(pos!=Str::npos&&config.substr(pos+2,7).ends_with("<"));
            for(unsigned k=0;k<3;++k){
                auto p=config.data()+pos+2+2*k;
                auto r=std::from_chars(p,p+2,rgb[2-k],16);
                require(r.ec==std::errc{}&&r.ptr==p+2);
            }
        }
        // Legacy Krita uses one byte for selections, two for gray/alpha masks.
        auto applyMask = [&](const std::string &name, Canvas &layer, bool invert) {
            auto bytes = a.get(name, 64 << 20);
            Reader in{bytes};
            auto integer = [&](char sep) {
                auto t = text(in.data.first(std::min<Size>(in.data.size(), 32)));
                auto n = t.find(sep);
                require(n != Str::npos);
                in.take(n+1);
                return number<int>(t.substr(0,n));
            };
            int count = integer('\n');
            require(count >= 0 && count <= 16384);
            while (count--) {
                budget.use(64,64);
                int left = x + integer(','), top = y + integer(',');
                require(integer(',') == 64 && integer('\n') == 64);
                auto tile = in.take(invert ? 4096 : 8192);
                layer.visit(left, top, 64, 64, [&](Byte *dst, unsigned u, unsigned v) {
                    unsigned index = v*64+u;
                    if (invert) {
                        auto weight = mul(tile[index], opacity);
                        // Default desaturate uses HSL lightness. Keep alpha
                        // and the unselected part of the backdrop intact.
                        auto bounds=std::minmax_element(dst,dst+3);
                        unsigned gray=(*bounds.first+*bounds.second+1)/2;
                        for(unsigned k=0;k<3;++k){
                            unsigned v=filter=="invert"?255-dst[k]:gray;
                            dst[k]=Byte((dst[k]*(255-weight)+v*weight+127)/255);
                        }
                        layer.reset_pixel(dst);
                    } else {
                        auto gray = tile[2*index], alpha = tile[2*index+1];
                        dst[3]=Byte(mul(dst[3],255-mul(255-gray,alpha)));
                    }
                });
            }
            require(in.data.empty());
        };
        if (adjustment) {
            applyMask(file->first, target(), true);
            continue;
        }
        auto data = a.get(file->first, 64 << 20);
        Reader r{data};
        auto field = [&](char ch) {
            auto t = text(r.data.first(std::min<Size>(r.data.size(), 96)));
            auto pos = t.find(ch);
            require(pos != Str::npos);
            r.take(pos + 1);
            return t.substr(0, pos);
        };
        auto first = field('\n');
        bool modern = first == "VERSION 2";
        Bytes bg(step);
        if (modern) {
            require(field('\n') == "TILEWIDTH 64" && field('\n') == "TILEHEIGHT 64");
            require(field('\n') == "PIXELSIZE " + std::to_string(step));
            first = field('\n');
            require(first.starts_with("DATA "));
            first.remove_prefix(5);
            if (a.entries.contains(file->first + ".defaultpixel"))
                bg = a.get(file->first + ".defaultpixel", step);
        }
        require(bg.size() == step);
        int n = number<int>(first);
        require(n >= 0 && n <= 16384);
        auto put = [&](Byte *dst, B src) {
            if(solid){
                std::copy_n(rgb.data(),3,dst);dst[3]=src[0];
                return;
            }
            // Integer paint devices use BGRA, floating point devices linear
            // RGBA. Coverage is always linear, including on gray devices.
            if (step == 4 && !gray) {
                std::copy_n(src.data(), 4, dst);
                return;
            }
            auto component = [&](unsigned c, bool alpha) -> Byte {
                unsigned p = c * bytesPerChannel;
                if (bytesPerChannel == 1) return src[p];
                if (!fp) return Byte((le(src,p,2) + 128) / 257);
                float v = bytesPerChannel == 2 ? color::halfValue(le(src,p,2)) :
                                                 std::bit_cast<float>(le(src,p));
                return alpha ? unit(v) : srgb(v);
            };
            if (gray) dst[0] = dst[1] = dst[2] = component(0,false);
            else for (unsigned k=0;k<3;++k) dst[k] = component(fp ? 2-k : k,false);
            dst[3] = component(gray ? 1 : 3,true);
        };
        Byte fill[4];
        put(fill, bg);
        if (!n && !fill[3])
            continue;
        budget.use(d.w, d.h);
        if (!masked && !n && opacity == 255 && mode == Blend::normal && fill[3] == 255) {
            auto &dst = target().image.pixels;
            target().fraction.clear();
            if (fill[0] == 255 && fill[1] == 255 && fill[2] == 255)
                std::fill(dst.begin(), dst.end(), 255);
            else
                for (Size j = 0; j < dst.size(); j += 4)
                    std::copy_n(fill, 4, &dst[j]);
            continue;
        }
        Canvas layer(d.w, d.h, edge);
        auto &src = layer.image.pixels;
        if (fill[3])
            for (Size j = 0; j < src.size(); j += 4)
                std::copy_n(fill, 4, &src[j]);
        while (n--) {
            budget.use(64, 64);
            int left = x + number<int>(field(',')), top = y + number<int>(field(','));
            Bytes decoded;
            B pixels;
            if (modern) {
                require(field(',') == "LZF");
                auto len = number<int>(field('\n'));
                require(len > 0 && len <= 65537);
                decoded = tile(r.take(len), step * 4096);
                pixels = decoded;
            } else {
                require(field('\n') == "64,64");
                pixels = r.take(step * 4096);
            }
            layer.visit(left, top, 64, 64, [&](Byte *p, unsigned u, unsigned v) {
                put(p, pixels.subspan(step * (v * 64 + u), step));
            });
        }
        if (masked) applyMask(file->first + ".mask",layer,false);
        merge(layer,opacity,mode);
    }
    require(groups.empty());
    return std::move(canvas.image);
}
Image stack(Archive &a, const Doc &doc, unsigned edge) {
    auto xml = text(doc.xml);
    std::vector<Str> tags;
    while (!xml.empty()) {
        auto begin = xml.find('<');
        if (begin == Str::npos)
            break;
        xml.remove_prefix(begin + 1);
        if (xml.starts_with("!--")) {
            auto end = xml.find("-->");
            require(end != Str::npos);
            xml.remove_prefix(end + 3);
            continue;
        }
        auto end = xml.find('>');
        require(end != Str::npos && end < 65536);
        auto tag = xml.substr(0, end);
        xml.remove_prefix(end + 1);
        if (tag.starts_with("layer ") || tag.starts_with("stack") || tag.starts_with("/stack")) {
            require(tags.size() < 4096);
            tags.push_back(tag);
        }
    }
    struct State {
        int x, y;
        unsigned alpha;
        bool isolate;
    };
    std::vector<State> states{{0, 0, 255, false}};
    enum class Action { paint, enter, leave, maskIn, maskOut };
    struct Layer {
        Str src;
        State state;
        Blend mode;
        bool repeat, spectral;
        Action action = Action::paint;
    };
    std::vector<Layer> list;
    for (auto tag : tags) {
        if (tag.starts_with("/stack")) {
            require(states.size() > 1);
            if (states.back().isolate)
                list.push_back({{}, states.back(), Blend::normal, false, false, Action::enter});
            states.pop_back();
            continue;
        }
        auto s = states.back();
        s.x = coord(unsigned(s.x) + unsigned(number<int>(attr(tag, "x", "0"))));
        s.y = coord(unsigned(s.y) + unsigned(number<int>(attr(tag, "y", "0"))));
        auto opacity = number<double>(attr(tag, "opacity", "1"));
        require(opacity >= 0 && opacity <= 1);
        s.alpha = attr(tag, "visibility") == "hidden" ? 0 : mul(s.alpha, unsigned(opacity * 255 + .5));
        auto op = attr(tag, "composite-op", "svg:src-over");
        if (tag.starts_with("stack")) {
            require(states.size() < 32);
            if (tag.ends_with("/")) continue;
            // XML is top first. Composite the group once, after its children,
            // so overlapping siblings do not compound the group opacity.
            s.isolate = s.alpha && (s.alpha != 255 || (states.size() > 1 && attr(tag,"isolation") == "isolate") ||
                                     op != "svg:src-over");
            if (s.isolate) {
                list.push_back({{}, s, blend(op), false, false, Action::leave});
                s.alpha = 255;
            }
            states.push_back(s);
        } else if (s.alpha) {
            auto src = attr(tag, "src");
            bool spectral = op == "mypaint:spectral-wgm";
            if(op=="svg:dst-in" || op=="svg:dst-out")
                list.push_back({src,s,Blend::normal,false,false,op=="svg:dst-in"?Action::maskIn:Action::maskOut});
            else list.push_back({src, s, spectral ? Blend::normal : blend(op),
                                !src.empty() && attr(tag,"background_tile")==src, spectral});
        }
    }
    require(states.size() == 1 && !list.empty());
    Canvas canvas(doc.w, doc.h, edge);
    Budget budget;
    std::vector<Canvas> parents;
    for (auto i = list.rbegin(); i != list.rend(); ++i) {
        if (i->action == Action::enter) {
            budget.use(canvas.image.width,canvas.image.height);
            require(canvas.image.pixels.size() * (parents.size()+2) <= (384ull << 20));
            parents.push_back(std::move(canvas));
            canvas = Canvas(doc.w,doc.h,edge);
            continue;
        }
        if (i->action == Action::leave) {
            require(!parents.empty());
            auto &dst = parents.back().image.pixels;
            for (Size k=0;k<dst.size();k+=4)
                parents.back().merge(dst.data()+k,canvas,k,i->state.alpha,i->mode);
            canvas=std::move(parents.back());
            parents.pop_back();
            continue;
        }
        auto data = a.get(i->src, 64 << 20);
        budget.use(dword(data, 16), dword(data, 20));
        auto im = png(data, 0);
        if(i->action==Action::maskIn || i->action==Action::maskOut){
            budget.use(canvas.image.width,canvas.image.height);
            for(unsigned y=0;y<canvas.image.height;++y){
                unsigned v=canvas.y(y)-i->state.y;
                for(unsigned x=0;x<canvas.image.width;++x){
                    unsigned u=canvas.x(x)-i->state.x;
                    unsigned a=u<im.width && v<im.height?im.pixels[(Size(v)*im.width+u)*4+3]:0;
                    auto dst=canvas.at(x,y);
                    auto factor=255-mul(i->state.alpha,i->action==Action::maskIn?255-a:a);
                    if(factor==255)continue;
                    dst[3]=Byte(mul(dst[3],factor));
                    if(!dst[3])dst[0]=dst[1]=dst[2]=0;
                    canvas.reset_pixel(dst);
                }
            }
            continue;
        }
        // An opaque bottom tile is independent of the spectral blend.
        // Never approximate a non-empty overlying pigment layer as RGB.
        if (i->spectral && i != list.rbegin()) {
            for (Size k=3;k<im.pixels.size();k+=4) require(!im.pixels[k]);
            continue;
        }
        if (i->repeat) {
            require(i == list.rbegin() && i->state.alpha == 255);
            budget.use(doc.w,doc.h);
            for (unsigned y=0;y<canvas.image.height;++y) {
                unsigned v = unsigned((int(canvas.y(y))-i->state.y)%int(im.height)+int(im.height))%im.height;
                for (unsigned x=0;x<canvas.image.width;++x) {
                    unsigned u = unsigned((int(canvas.x(x))-i->state.x)%int(im.width)+int(im.width))%im.width;
                    std::copy_n(im.pixels.data()+4*(Size(v)*im.width+u),4,canvas.at(x,y));
                }
            }
        } else canvas.place(im, i->state.x, i->state.y, i->state.alpha, i->mode);
    }
    return std::move(canvas.image);
}
#include "cdr_layers.inc"
// CorelDRAW X4 and later provide passive page renders. Never interpret
// macros or embedded documents. Select just the requested archive member.
Scene drawing(std::shared_ptr<Archive> a){
    bool pngPages=a->entries.contains("previews/page1.png")||
        (!a->entries.contains("metadata/thumbnails/page1.bmp")&&a->entries.contains("previews/thumbnail.png"));
    std::string prefix=pngPages?"previews/":"metadata/thumbnails/";
    std::string extension=pngPages?".png":".bmp";
    auto thumb=prefix+"thumbnail"+extension;
    std::vector<std::string> pages;
    for(unsigned i=1;i<=4096;++i){
        auto name=prefix+"page"+std::to_string(i)+extension;
        if(!a->entries.contains(name))break;
        pages.push_back(name);
    }
    if(pages.empty()&&!a->entries.contains(thumb)&&a->entries.contains("content/root.dat")){
        // No proof bitmap. Keep the stricter object reader and use the
        // page's physical dimensions, including its independent X/Y DPI.
        auto page=std::make_shared<CorelPage>(*a,1);
        Scene s{{"CDR",page->w,page->h}};
        s.preview=page->links;
        while(s.pages<4096&&a->entries.contains("content/data/page"+std::to_string(s.pages+1)+".dat"))
            ++s.pages;
        s.draw=[page,a,count=s.pages](unsigned index,unsigned edge){
            require(index<count);
            auto current=page;
            if(index){
                auto local=*a;
                current=std::make_shared<CorelPage>(local,index+1);
            }
            auto w=current->w,h=current->h,m=std::max(w,h);
            if(edge&&m>edge*2ull){
                w=std::max(1u,unsigned((Size(w)*edge*2+m/2)/m));
                h=std::max(1u,unsigned((Size(h)*edge*2+m/2)/m));
            }
            return current->render(w,h);
        };
        return s;
    }
    if(pages.empty())pages.push_back(thumb);
    auto first=a->get(pages[0],32<<20);
    unsigned w=pngPages?dword(first,16):le(first,18);
    unsigned h=pngPages?dword(first,20):unsigned(std::abs(coord(le(first,22))));
    geometry(w,h);
    Scene s{{"CDR",w,h}};
    s.preview=true;
    s.pages=unsigned(pages.size());
    s.projection=std::make_shared<Scene::Projection>(Scene::Projection::thumbnail);
    s.draw=[a,pages=std::move(pages),first=std::move(first),pngPages,source=s.projection](unsigned i,unsigned edge){
        auto read=[&](B b){return pngPages?png(b,edge):decode_bmp(b);};
        if(!i&&edge)return read(first);
        auto local=*a;
        auto stored=i?read(local.get(pages.at(i),32<<20)):read(first);
        if(!edge&&local.entries.contains("content/root.dat")){
            try{
                auto image=CorelPage(local,i+1).checked(stored);
                *source=Scene::Projection::layers;
                return image;
            }catch(const std::runtime_error&){}
            *source=Scene::Projection::thumbnail;
        }
        return stored;
    };
    return s;
}

#include "sketch_canvas.inc"
#include "design_preview.inc"
#include "procreate.inc"
Scene procreate(Archive& a){
    auto bytes=a.get("QuickLook/Thumbnail.png",16u<<20);
    require(has_png_signature(bytes)&&bytes.size()>=33&&dword(bytes,8)==13&&dword(bytes,12)==0x49484452);
    unsigned w=dword(bytes,16),h=dword(bytes,20);
    geometry(w,h);
    require(Size(w)*h<=16u*1024*1024);
    Scene s{{"Procreate",w,h}};
    s.preview=true;
    s.draw=[data=std::move(bytes)](unsigned,unsigned edge){return png(data,edge);};
    return s;
}
std::optional<Image> preview(Archive &a, Str format, unsigned w, unsigned h, unsigned edge) {
    if (!edge)
        return {};
    auto name = format == "ORA" ? "Thumbnails/thumbnail.png" : "preview.png";
    if (!a.entries.contains(name))
        return {};
    try {
        auto data = a.get(name, 4 << 20);
        auto x = dword(data, 16), y = dword(data, 20);
        if (std::max(x, y) < std::min({edge, 128u, std::max(w, h)}) || Size(x) * y > 4 * 1024 * 1024 ||
            std::abs(double(x) * h - double(y) * w) > 2 * std::max(w, h) + .03 * x * h)
            return {};
        return png(data, edge);
    } catch (const std::runtime_error &) {
        return {};
    }
}
} // namespace
std::optional<Quick> archive_thumbnail(TiffInput input, unsigned edge) {
    Archive a(input);
    auto format = a.format();
    if(format=="Sketch"||format=="PXM"||format=="PXD"){
        try{
            auto s=design_preview(a,format,edge);
            return Quick{s.poster(edge),format,s.info.width,s.info.height};
        }catch(const std::runtime_error&){
            if(format=="PXD"){
                auto s=pixelmator_pro(a);
                return Quick{s.poster(edge),format,s.info.width,s.info.height};
            }
            auto dir=std::make_shared<Archive>(std::move(a));
            auto s=format=="PXM"?pixelmator_canvas(dir):sketch_canvas(dir);
            return Quick{s.poster(edge),format,s.info.width,s.info.height};
        }
    }
    if(format=="Procreate"){
        try{
            auto s=procreate(a);
            return Quick{s.poster(edge),format,s.info.width,s.info.height};
        }catch(const std::runtime_error&){
            auto s=procreate_canvas(std::make_shared<Archive>(std::move(a)));
            return Quick{s.poster(edge),format,s.info.width,s.info.height};
        }
    }
    if(format=="CDR"){
        auto s=drawing(std::make_shared<Archive>(std::move(a)));
        return Quick{s.poster(edge),s.info.format,s.info.width,s.info.height};
    }
    if (format.empty()){
        auto s=docs::zip(std::make_shared<Archive>(std::move(a)));
        if(!s.pages)return {};
        return Quick{s.poster(edge),s.info.format,s.info.width,s.info.height};
    }
    auto d = document(a, format);
    if (auto im = preview(a, format, d.w, d.h, edge))
        return Quick{std::move(*im), format, d.w, d.h};
    return {};
}
Scene archive(B b,unsigned requested) {
    auto a = std::make_shared<Archive>(TiffInput(b));
    if(a->entries.contains("movie.spec")||a->entries.contains("movie.binary"))return scene::svga_movie({},a.get());
    auto format = a->format();
    if(format=="Sketch"){
        try{return design_preview(*a,format,0);}
        catch(const std::runtime_error&){return sketch_canvas(a);}
    }
    if(format=="PXM"||format=="PXD"){
        Scene scene;
        try{scene=design_preview(*a,format,requested);}
        catch(const std::runtime_error&){
            if(format=="PXD")return pixelmator_pro(*a);
            return pixelmator_canvas(a);
        }
        if(requested)return scene;
        scene.draw=[a,format,draw=std::move(scene.draw)](unsigned page,unsigned edge){
            if(edge&&edge<=256){
                auto local=*a;
                try{return design_preview(local,format,edge).draw(0,edge);}
                catch(const std::runtime_error&){}
            }
            return draw(page,edge);
        };
        return scene;
    }
    if(format.empty()){
        auto package=std::make_shared<CameraPackage>(*a);
        if(!package->member.empty()){
            auto bytes=package->original(*a);
            RawInfo info;
            if(has_cr2_signature(bytes))info=cr2_info(bytes);
            else if(has_dng_signature(bytes))info=dng_info(bytes);
            else info=camera_info(bytes);
            unsigned width=info.crop_width?info.crop_width:info.width;
            unsigned height=info.crop_height?info.crop_height:info.height;
            if(info.orientation>=5)std::swap(width,height);
            Scene photo{{"EIP",width,height}};
            // A stored member borrows the source. The captured package owns
            // inflated bytes for the whole lifetime of a deferred render.
            photo.draw=[package,bytes](unsigned,unsigned){
                if(package->extension=="CR2")return decode_cr2(bytes);
                if(package->extension=="DNG")return decode_dng(bytes);
                return decode_camera(bytes);
            };
            return photo;
        }
    }
    if(format=="Procreate"){
        try{return procreate_canvas(a);}
        catch(const std::runtime_error&){return procreate(*a);}
    }
    if(format=="CDR")return drawing(a);
    if (format.empty()){
        auto result=docs::zip(a);
        if(result.pages)return result;
        return scene::lottie(b, "dotLottie");
    }
    auto d = document(*a, format);
    Scene s{{format, d.w, d.h}};
    s.preview = format == "KRA" && !a->entries.contains("mergedimage.png") &&
                (text(d.xml).find("hasmask=\"1\"") != Str::npos ||
                 text(d.xml).find("nodetype=\"grouplayer\"") != Str::npos);
    // Some MyPaint archives have a tiny, differently sized placeholder
    // for mergedimage.png. Never substitute that for the document.
    if (format == "ORA" && a->entries.contains("Thumbnails/thumbnail.png") &&
        text(d.xml).find("mypaint:spectral-wgm") != Str::npos) {
        auto merged = a->entries.find("mergedimage.png");
        if (merged == a->entries.end()) s.preview = true;
        else if (merged->second.size <= 65536) {
            auto data = a->get("mergedimage.png", 65536);
            s.preview = dword(data,16)!=d.w || dword(data,20)!=d.h;
        }
    }
    s.projection=std::make_shared<Scene::Projection>(Scene::Projection::layers);
    bool usePreview = s.preview;
    s.draw = [a, source=s.projection, usePreview, d = std::move(d)](unsigned, unsigned edge) {
        a->left = 128ull << 20;
        if (auto im = preview(*a, d.format, d.w, d.h, edge))
            return std::move(*im);
        if (a->entries.contains("mergedimage.png")) {
            try {
                auto data = a->get("mergedimage.png", 64 << 20);
                require(dword(data, 16) == d.w && dword(data, 20) == d.h);
                auto merged=png(data,edge);
                if(!edge)*source=Scene::Projection::merged;
                return merged;
            } catch (const std::runtime_error &) {
            }
        }
        if (usePreview || d.format=="KRA") {
            try {
                return d.format == "KRA" ? krita(*a,d,edge) : stack(*a,d,edge);
            } catch (const std::runtime_error &) {
                if(d.format=="KRA"&&!a->entries.contains("preview.png"))throw;
                // Unsupported compositions retain their labelled fallback.
            }
            if(!edge)*source=Scene::Projection::thumbnail;
            return png(a->get(d.format == "ORA" ? "Thumbnails/thumbnail.png" : "preview.png", 4 << 20), edge);
        }
        return stack(*a, d, edge);
    };
    return s;
}
} // namespace cpv::layers

namespace cpv::layers {
namespace {
#include "medibang.inc"
}
Quick mdi_thumbnail(B prefix){
    MdiPack doc(prefix,true);
    return {doc.thumb(),"MDP",doc.width,doc.height};
}
Scene medibang(B b){
    MdiPack doc(b);
    Scene s{{"MDP",doc.width,doc.height}};
    s.projection=std::make_shared<Scene::Projection>(Scene::Projection::layers);
    s.draw=[source=s.projection,doc=std::move(doc)](unsigned,unsigned edge){
        if(edge){
            try{
                auto thumb=doc.thumb();
                if(std::max(thumb.width,thumb.height)>=edge)return thumb;
            }catch(const std::runtime_error&){}
        }
        try{return doc.render(edge);}
        catch(const std::runtime_error&){
            auto thumb=doc.thumb();
            if(!edge)*source=Scene::Projection::thumbnail;
            return thumb;
        }
    };
    return s;
}
} // namespace cpv::layers
