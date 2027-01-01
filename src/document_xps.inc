// FixedPage subset. References can resolve only to members of the same package.
static S field(S tag, S key) {
    size_t p = 0;
    while ((p = tag.find(key, p)) != S::npos) {
        bool ok = p && space(tag[p - 1]);
        p += key.size();
        if (!ok)
            continue;
        S v = tag.substr(p);
        trim(v);
        if (!v.starts_with('='))
            continue;
        v.remove_prefix(1);
        trim(v);
        if (v.empty() || (v[0] != '"' && v[0] != 39))
            continue;
        auto end = v.find(v[0], 1);
        check(end != S::npos);
        return v.substr(1, end - 1);
    }
    return {};
}
static Str relative(S base, S target) {
    check(!target.empty() && target.size() <= 4096 && target.find_first_of(":\\") == S::npos);
    if (target.front() == '/')
        return Str(target.substr(1));
    auto path = base.substr(0, base.rfind('/') + 1);
    while (target.starts_with("../")) {
        check(!path.empty());
        path = path.substr(0, path.substr(0, path.size() - 1).rfind('/') + 1);
        target.remove_prefix(3);
    }
    return Str(path) + Str(target);
}
// scRGB components are linear. Keep alpha independent of the sRGB curve.
// For an unsupported ContextColor profile use the component fallback.
static std::optional<std::pair<Str,double>> extendedColor(S s){
    bool linear=s.starts_with("sc#");
    if(linear)s.remove_prefix(3);
    else if(s.starts_with("ContextColor ")){
        s.remove_prefix(13);
        trim(s);
        auto pos=s.find_first_of(" \t");
        if(pos==S::npos)return {};
        s.remove_prefix(pos);
    }else return {};
    auto a=values(s);
    auto srgb=[](double c){
        c=std::clamp(c,0.,1.);
        return c<=.0031308?12.92*c:1.055*std::pow(c,1./2.4)-.055;
    };
    Str rgb="none";
    double opacity=1;
    if(linear && (a.size()==3 || a.size()==4)){
        auto n=a.size()-3;
        if(n)opacity=a[0];
        rgb=hexColor(srgb(a[n]),srgb(a[n+1]),srgb(a[n+2]));
    }else if(!linear && !a.empty()){
        opacity=a[0];
        if(a.size()==2)rgb=hexColor(a[1],a[1],a[1]);
        if(a.size()==4)rgb=hexColor(a[1],a[2],a[3]);
        if(a.size()==5)rgb=printing::cmyk(a[1],a[2],a[3],a[4]);
    }
    return std::pair{rgb,std::clamp(opacity,0.,1.)};
}
static S resourceKey(S ref){
    return ref.starts_with("{StaticResource ") && ref.ends_with('}') ? ref.substr(16,ref.size()-17) : S{};
}
static Str xcolor(S s) {
    if(auto c=extendedColor(s))return c->first;
    if (s.size() == 9 && s.front() == '#') {
        if (s.substr(1, 2) == "00")
            return "none";
        return "#" + Str(s.substr(3));
    }
    if (s.size() <= 16 && s.size() && s[0] != '{')
        return escaped(s);
    return "none";
}
static double xalpha(S color) {
    if(auto c=extendedColor(color))return c->second;
    if (color.size() != 9 || color.front() != '#')
        return 1.;
    int a = printing::hex(color[1]), b = printing::hex(color[2]);
    return a < 0 || b < 0 ? 1. : (16 * a + b) / 255.;
}
// Embedded FixedPage fonts use the reverse byte order of the GUID
// printed in the resource name for their first 32 bytes.
static OutlineFont xfont(Bytes data, S path,U face) {
    if (folded(path).ends_with(".odttf")) {
        auto file = path.substr(path.rfind('/') + 1);
        check(file.size() == 42 && data.size() >= 32);
        int key[16]{};
        U n = 0;
        for (char c : file.substr(0, 36)) {
            if (c == '-')
                continue;
            auto digit = printing::hex(c);
            check(n < 32 && digit >= 0);
            key[n / 2] = 16 * key[n / 2] + digit;
            ++n;
        }
        check(n == 32);
        for (U i = 0; i < 32; ++i)
            data[i] ^= uint8_t(key[15 - i % 16]);
    }
    return OutlineFont(std::move(data),face);
}
using XGlyphs=std::map<std::pair<const OutlineFont*,U>,U>;
static Str xglyphs(OutlineFont &font, S t, Str color, Matrix m,Page& page,XGlyphs& outlines,size_t& budget,SvgPage::TextRun& run) {
    auto text = field(t, "UnicodeString"), indices = field(t, "Indices");
    if (text.starts_with("{}"))
        text.remove_prefix(2);
    const bool rtl=(printing::integer(field(t,"BidiLevel"))&1)!=0;
    U remaining=0;
    double size = num(field(t, "FontRenderingEmSize"), 12), scale = size / font.em;
    double x = num(field(t, "OriginX")), y = num(field(t, "OriginY"));
    Str result;
    for (U n = 0; !text.empty() || !indices.empty(); ++n) {
        check(n < 4096);
        U gid = 0;
        // Cluster headers count UTF-16 code units, not UTF-8 bytes.
        trim(indices);
        U units=remaining?0:1;
        bool cluster=indices.starts_with('(');
        if(cluster){
            check(!remaining);
            auto end=indices.find(')');
            check(end>1&&end<16);
            auto counts=indices.substr(1,end-1);
            auto colon=counts.find(':');
            units=printing::integer(counts.substr(0,colon));
            remaining=colon==S::npos?1:printing::integer(counts.substr(colon+1));
            check(units && units<=4096 && remaining && remaining<=4096);
            indices.remove_prefix(end+1);
        }
        if(remaining)--remaining;
        while(units && !text.empty()){
            U ch = uint8_t(text.front());
            text.remove_prefix(1);
            if (ch == '&') {
                // Only predefined XML entities and Unicode scalar references.
                auto end = text.find(';');
                check(end > 0 && end <= 12);
                S name = text.substr(0,end);
                text.remove_prefix(end+1);
                if (name == "lt") ch = '<';
                else if (name == "gt") ch = '>';
                else if (name == "amp") ch = '&';
                else if (name == "quot") ch = '"';
                else if (name == "apos") ch = 39;
                else {
                    check(name.starts_with('#'));
                    int base = name.starts_with("#x") ? 16 : 10;
                    name.remove_prefix(base == 16 ? 2 : 1);
                    auto r = std::from_chars(name.data(),name.data()+name.size(),ch,base);
                    check(r.ec == std::errc{} && r.ptr == name.data()+name.size() && ch && ch <= 0x10ffff &&
                          (ch < 0xd800 || ch > 0xdfff));
                }
            } else if (ch >= 128) {
                check(ch >= 194 && ch < 245);
                U more = ch >= 240 ? 3 : ch >= 224 ? 2 : 1;
                ch &= 63 >> more;
                for (U i = 0; i < more; ++i) {
                    check(!text.empty() && (text.front() & 192) == 128);
                    ch = ch * 64 + (text.front() & 63);
                    text.remove_prefix(1);
                }
            }
            if(!gid)gid=font.map(ch);
            auto width=ch>65535 && cluster?2u:1u;
            check(width<=units);
            units-=width;
        }
        check(!cluster || !units);
        S fields[4]{};
        if (!indices.empty()) {
            auto end = indices.find(';');
            auto row = indices.substr(0, end);
            indices = end == S::npos ? S{} : indices.substr(end + 1);
            for (S &f : fields) {
                auto sep = row.find(',');
                f = row.substr(0, sep);
                trim(f);
                if (sep == S::npos)
                    break;
                row.remove_prefix(sep + 1);
            }
            if (!fields[0].empty())
                gid = printing::integer(fields[0]);
        }
        check(gid && gid < font.glyphs);
        auto &path = font.shape(gid);
        double advance=size*(fields[1].empty()?font.advance(gid):num(fields[1])/100);
        double offset=num(fields[2])*size/100;
        auto matrix=m*Matrix{scale,0,0,-scale,rtl?x-offset-size*font.advance(gid):x+offset,
                             y-num(fields[3])*size/100};
        if(!path.empty()){
            auto it=outlines.find({&font,gid});
            if(it==outlines.end()){
                charge(budget,path.size());
                auto id=U(page.assets.outlines.size());
                page.outline(path);
                it=outlines.emplace(std::pair{&font,gid},id).first;
            }
            page.includeGlyph(run,it->second,matrix);
            result+="<path data-outline=\""+std::to_string(it->second)+"\" fill=\""+color+"\""+matrix.svg()+"/>";
        }
        check(result.size() <= 512u * 1024);
        x+=rtl?-advance:advance;
    }
    check(!remaining);
    return result;
}
static Str xmlBytes(B b) {
    if(b.size()<2 || (be(b,0,2)!=0xfffe && be(b,0,2)!=0xfeff))return Str(view(b));
    const bool little=b.front()==255;
    auto word=[&](size_t i){return little?le(b,i,2):be(b,i,2);};
    check(!(b.size()%2));
    Str s;
    for(size_t i=2;i<b.size();i+=2){
        U c=word(i);
        if(c>=0xd800 && c<0xdc00){
            i+=2;
            auto low=word(i);
            check(low>=0xdc00 && low<0xe000);
            c=65536+((c-0xd800)<<10)+(low-0xdc00);
        }
        if(c<128)s+=char(c);
        else printing::CharacterMap::append(s,c);
    }
    return s;
}
static S element(S &xml) {
    while (!xml.empty()) {
        auto p = xml.find('<');
        if (p == S::npos)
            break;
        xml.remove_prefix(p + 1);
        if (xml.starts_with("!--")) {
            p = xml.find("-->");
            check(p != S::npos);
            xml.remove_prefix(p + 3);
            continue;
        }
        auto end = xml.find('>');
        check(end != S::npos);
        auto tag = xml.substr(0, end);
        xml.remove_prefix(end + 1);
        return tag;
    }
    return {};
}
static S localTag(S t) {
    auto name=t.substr(0,t.find_first_of(" \r\n\t"));
    if (auto i=name.find(':');i!=S::npos) t.remove_prefix(i+1);
    return t;
}
// Only package-local resources are resolved. Generated SVG IDs never
// contain arbitrary part names or user-supplied XAML expressions.
static Str gradient(S tag,S body,const Str& id,bool radial){
    auto pair=[](S text,double x,double y) {
        auto p=values(text);
        return p.size()==2?std::pair{p[0],p[1]}:std::pair{x,y};
    };
    Str kind=radial?"radialGradient":"linearGradient";
    Str xml="<defs><"+kind+" id=\""+id+"\"";
    if(field(tag,"MappingMode")=="Absolute")xml+=" gradientUnits=\"userSpaceOnUse\"";
    Matrix m=matrix(field(tag,"Transform"));
    if(radial){
        auto [x,y]=pair(field(tag,"Center"),.5,.5);
        auto [u,v]=pair(field(tag,"GradientOrigin"),.5,.5);
        double rx=num(field(tag,"RadiusX"),.5),ry=num(field(tag,"RadiusY"),.5);
        if(rx<=0 || ry<=0)return {};
        m=m*Matrix{rx,0,0,ry,x,y};
        xml+=" cx=\"0\" cy=\"0\" r=\"1\" fx=\""+fmt((u-x)/rx)+"\" fy=\""+fmt((v-y)/ry)+"\"";
    }else{
        auto [x,y]=pair(field(tag,"StartPoint"),0,0);
        auto [u,v]=pair(field(tag,"EndPoint"),1,1);
        xml+=" x1=\""+fmt(x)+"\" y1=\""+fmt(y)+"\" x2=\""+fmt(u)+"\" y2=\""+fmt(v)+"\"";
    }
    auto method=field(tag,"SpreadMethod");
    if(method=="Reflect")xml+=" spreadMethod=\"reflect\"";
    if(method=="Repeat")xml+=" spreadMethod=\"repeat\"";
    xml+=" gradientTransform=\"matrix("+fmt(m.a)+" "+fmt(m.b)+" "+fmt(m.c)+" "+fmt(m.d)+" "+fmt(m.e)+" "+fmt(m.f)+")\">";
    unsigned stops=0;
    double opacity=std::clamp(num(field(tag,"Opacity"),1),0.,1.);
    for(unsigned j=0;j<256;++j){
        if(body.find('>')==S::npos)break;
        auto raw=element(body);
        auto t=localTag(raw);
        if(t.empty() || t=="/RadialGradientBrush" || t=="/LinearGradientBrush" ||
           (raw.starts_with('/')&&(t=="RadialGradientBrush"||t=="LinearGradientBrush")))break;
        if(!t.starts_with("GradientStop "))continue;
        auto c=field(t,"Color");
        auto rgb=xcolor(c);
        if(rgb=="none")rgb="#"+Str(c.size()==9?c.substr(3):"000000");
        xml+="<stop offset=\""+fmt(std::clamp(num(field(t,"Offset")),0.,1.))+
             "\" stop-color=\""+rgb+"\" stop-opacity=\""+fmt(xalpha(c)*opacity)+"\"/>";
        ++stops;
    }
    return stops?xml+"</"+kind+"></defs>":Str{};
}
static ExtraImageInfo fixedInfo(S xml,double* scale=nullptr) {
    while (true) {
        S t = localTag(element(xml));
        check(!t.empty());
        if (t.starts_with("FixedPage") && t.size() > 9 && space(t[9])) {
            double x=num(field(t,"Width")),y=num(field(t,"Height"));
            double k=overviewScale(x,y,1);
            if(scale)*scale=k;
            auto w=roundSize(x*k),h=roundSize(y*k);
            dimensions(w, h);
            return {t.find("openxps") != S::npos ? "OXPS" : "XPS", w, h};
        }
    }
}
// The optional XPS fill-rule prefix allows XML whitespace between
// the command and its value. It is not part of SVG path syntax.
static bool takeFillRule(S& path,bool defaultEven) {
    trim(path);
    if (!path.starts_with('F')) return defaultEven;
    auto rest=path.substr(1);
    trim(rest);
    if (rest.empty() || (rest[0]!='0' && rest[0]!='1')) return defaultEven;
    path=rest.substr(1);
    return rest[0]=='0';
}
// A detached .fpage contains no package members. Recognize its root
// without treating arbitrary XML or a reference to a disk file as a page.
static bool fixedPageHeader(S s) noexcept {
    char prefix[512];
    if(s.starts_with("\xff\xfe")||s.starts_with("\xfe\xff")){
        size_t n=std::min(sizeof(prefix),(s.size()-2)/2);
        auto off=s.front()==char(255)?2:3;
        for(size_t i=0;i<n;++i)prefix[i]=s[off+2*i];
        s=S(prefix,n);
    }else if(s.starts_with("\xef\xbb\xbf"))s.remove_prefix(3);
    s=s.substr(0,512);
    trim(s);
    if(s.starts_with("<?xml")){
        auto end=s.find("?>");
        if(end==S::npos)return false;
        s.remove_prefix(end+2);
        trim(s);
    }
    return s.size()>10&&s.starts_with("<FixedPage")&&space(s[10]);
}
static Scene xps(std::shared_ptr<Zip> a,Str standalone={}) {
    std::vector<Str> names;
    Str sequence;
    std::vector<Str> docs;
    std::map<Str, Str> parts;
    if(!a) names.emplace_back("page.fpage");
    else for (auto &[path, e] : a->entries) {
        auto k=folded(path);
        check(parts.emplace(k,path).second);
        if (k.ends_with(".fpage")) names.push_back(path);
        if (k.ends_with(".fdoc")) docs.push_back(path);
        if (k.ends_with(".fdseq") && sequence.empty()) sequence=path;
    }
    // Interleaved OPC packages keep numbered fragments of one part.
    if(a)for (auto &[path,e]:a->entries) {
        if (!folded(path).ends_with(".fpage/[0].piece")) continue;
        Str base=path.substr(0,path.rfind('/'));
        if (parts.emplace(folded(base),base).second) names.push_back(base);
    }
    auto pageXml=[a](const Str &path) {
        constexpr size_t limit=8u<<20;
        if (a->entries.contains(path)) return xmlBytes(a->get(path,limit));
        Bytes joined;
        for (U i=0;i<4096;++i) {
            auto prefix=path+"/["+std::to_string(i)+"]";
            bool last=a->entries.contains(prefix+".last.piece");
            auto b=a->get(prefix+(last?".last.piece":".piece"),limit-joined.size());
            joined.insert(joined.end(),b.begin(),b.end());
            if (last) return xmlBytes(joined);
        }
        throw std::runtime_error("Incomplete FixedPage");
    };
    check(!names.empty() && names.size()<=4096 && docs.size()<=4096);
    std::stable_sort(names.begin(),names.end(),natural);
    std::stable_sort(docs.begin(),docs.end(),natural);
    auto references=[&](const Str &path,S kind,std::vector<Str> &order) {
        auto data=xmlBytes(a->get(path,2u<<20));
        S xml=data;
        while (!xml.empty()) {
            auto tag=localTag(element(xml));
            if (tag.empty()) break;
            if (tag.substr(0,tag.find_first_of(" \t\r\n"))!=kind) continue;
            auto it=parts.find(folded(relative(path,field(tag,"Source"))));
            check(it!=parts.end() && order.size()<4096);
            order.push_back(it->second);
        }
    };
    try {
        std::vector<Str> documents,order;
        if (!sequence.empty()) references(sequence,"DocumentReference",documents);
        for (auto &path:documents.empty()?docs:documents) references(path,"PageContent",order);
        if (!order.empty()) names=std::move(order);
    } catch (const std::runtime_error &) {
        // A broken sequence still permits access to the physical parts.
    }
    if(a)a->left=64u<<20;
    auto first=a?pageXml(names[0]):std::move(standalone);
    Scene scene{fixedInfo(first)};
    scene.preview = true;
    scene.pages = U(names.size());
    setDocument(scene, [a, pageXml, parts = std::move(parts), names = std::move(names),
                        first = std::move(first)](U i, U edge, bool detailed) {
        if(a)a->left = 64u << 20;
        auto &name = names.at(i);
        Str other;
        if (i)
            other = pageXml(name);
        S xml = i ? other : first;
        double scale=1;
        auto info = fixedInfo(xml,&scale);
        Page out(info.width, info.height, edge, detailed);
        std::vector<std::pair<Matrix, U>> stack;
        XGlyphs outlines;
        std::map<Str, std::shared_ptr<OutlineFont>> fonts;
        std::map<Str,double,std::less<>> maskAlpha;
        std::map<Str,Str,std::less<>> geometries,fills;
        std::map<Str,Matrix,std::less<>> transforms;
        auto resolveMatrix=[&](S tag){
            auto value=field(tag,"RenderTransform");
            if(auto it=transforms.find(resourceKey(value));it!=transforms.end())return it->second;
            return matrix(value);
        };
        auto groups = [&](S tag, Matrix mat, double alpha = 1.) {
            U count = 0;
            double opacity = std::clamp(num(field(tag, "Opacity"), 1) * alpha, 0., 1.);
            auto mask=field(tag,"OpacityMask");
            auto found=maskAlpha.find(resourceKey(mask));
            opacity*=found==maskAlpha.end()?xalpha(mask):found->second;
            if (opacity != 1) {
                out.add("<g opacity=\"" + fmt(opacity) + "\">");
                ++count;
            }
            if(!detailed)return count;
            auto clip = field(tag, "Clip");
            if(auto it=geometries.find(resourceKey(clip));it!=geometries.end())clip=it->second;
            if (!clip.empty() && clip.front() != '{') {
                bool even = takeFillRule(clip,true);
                out.add(out.clip(escaped(clip), mat, even));
                ++count;
            }
            return count;
        };
        auto close = [&](U count) {
            for (U j = 0; j < count; j++)
                out.add("</g>");
        };
        Matrix m{scale,0,0,scale,0,0};
        size_t budget = 64u << 20;
        std::map<Str,std::pair<Str,Str>> brushes;
        std::map<Str,U> images;
        std::map<Str,double,std::less<>> brushAlpha;
        U gradientId=0;
        auto paintGradient=[&](S tag,S body){
            if(gradientId>=4096)return Str{};
            auto id="xpsPaint"+std::to_string(++gradientId);
            auto def=gradient(tag,body.substr(0,65536),id,tag.starts_with("RadialGradientBrush"));
            if(def.empty())return Str{};
            out.add(std::move(def));
            return "url(#"+id+")";
        };
        auto resource=[&](S tag,S body){
            auto key=field(tag,"x:Key");
            if(key.empty()||key.size()>512||geometries.size()+fills.size()+transforms.size()>=4096)return;
            if(tag.starts_with("MatrixTransform ")&&!field(tag,"Matrix").empty())
                transforms.emplace(Str(key),matrix(field(tag,"Matrix")));
            if(tag.starts_with("PathGeometry ")){
                auto figures=field(tag,"Figures");
                if(!figures.empty()){
                    charge(budget,figures.size());
                    geometries.emplace(Str(key),Str(figures));
                }
            }
            if(tag.starts_with("SolidColorBrush ")){
                auto color=field(tag,"Color");
                if(fills.emplace(Str(key),Str(color)).second){
                    double opacity=std::clamp(num(field(tag,"Opacity"),1),0.,1.);
                    brushAlpha.emplace(Str(key),opacity);
                    maskAlpha.emplace(Str(key),opacity*xalpha(color));
                }
            }
            if(tag.starts_with("RadialGradientBrush ") || tag.starts_with("LinearGradientBrush ")){
                auto paint=paintGradient(tag,body);
                if(!paint.empty())fills.emplace(Str(key),std::move(paint));
            }
        };
        auto remember=[&](S tag,S base) {
            S id=field(tag,"x:Key");
            if (!id.empty() && id.size()<=512 && brushes.size()<4096) {
                charge(budget,tag.size()+base.size());
                brushes.emplace(Str(id),std::pair{Str(tag),Str(base)});
            }
        };
        // Resolve nested dictionaries relative to their own package part.
        // Visit each part once, including cycles. No external URI fetches.
        std::set<Str> loaded;
        auto importPart=[&](auto&& self,S base,S source,unsigned depth)->void{
            if(depth>=12||loaded.size()>=128)return;
            try{
                auto key=folded(relative(base,source));
                auto part=parts.find(key);
                if(part==parts.end()||!loaded.emplace(key).second)return;
                auto xml=xmlBytes(a->get(part->second,2u<<20));
                charge(budget,xml.size());
                S tail=xml;
                while(!tail.empty()){
                    auto item=localTag(element(tail));
                    if(item.empty())break;
                    if(item.starts_with("ResourceDictionary ")&&!field(item,"Source").empty())
                        self(self,part->second,field(item,"Source"),depth+1);
                    else if(item.starts_with("ImageBrush "))remember(item,part->second);
                    else resource(item,tail);
                }
            }catch(const std::runtime_error&){ /* Retain other usable page resources. */ }
        };
        auto brush=[&](S tag,S base,Matrix mat) {
            auto ref=field(tag,"ImageSource");
            auto rect=values(field(tag,"Viewport"));
            if (ref.empty() || rect.size()!=4) return;
            auto member=parts.find(folded(relative(base,ref)));
            if (member==parts.end()) return;
            auto it=images.find(member->second);
            if (it==images.end()) {
                auto data=a->get(member->second,32u<<20);
                Image bitmap;
                if (view(data).starts_with("II*") || view(data).starts_with(S("MM\0*",4))) {
                    auto pages=tiff_pages(TiffInput(data));
                    check(!pages.empty());
                    auto main=pages[0].full;
                    dimensions(main.width,main.height);
                    charge(budget,size_t(main.width)*main.height);
                    bitmap=decode_tiff(data);
                } else {
                    auto [w,h]=rasterSize(data);
                    charge(budget,size_t(w)*h);
                    bitmap=raster(data,edge);
                }
                it=images.emplace(member->second,out.storeImage(std::move(bitmap))).first;
            }
            U count=groups(tag,mat);
            out.placeImage(it->second,mat*matrix(field(tag,"Transform"))*
                           Matrix{rect[2],0,0,rect[3],rect[0],rect[1]},1);
            close(count);
        };
        bool blank=true;
        auto body=xml;
        while (!body.empty()) {
            auto t=localTag(element(body));
            if (t.empty()) break;
            if (!t.starts_with("FixedPage ") && !t.starts_with("/FixedPage") && !t.starts_with('?')) {
                blank=false;
                break;
            }
        }
        if (blank && xml.find("FixedPage>")!=S::npos) out.painted=true;
        for (U n = 0;; n++) {
            S t = element(xml);
            if (t.empty())
                break;
            check(n < 80000);
            bool closing=t.starts_with('/');
            t=localTag(t);
            auto kind=t.substr(0,t.find_first_of(" \r\n\t"));
            if (closing && kind=="Canvas") kind="/Canvas";
            if (closing && kind!="/Canvas") continue;
            if (kind=="ResourceDictionary" && !field(t,"Source").empty()) {
                importPart(importPart,name,field(t,"Source"),0);
                continue;
            }
            if (kind == "/Canvas") {
                if (!stack.empty()) {
                    m = stack.back().first;
                    close(stack.back().second);
                    stack.pop_back();
                }
                continue;
            }
            if (kind == "Canvas" && !t.ends_with('/')) {
                check(stack.size() < 64);
                stack.emplace_back(m, 0);
                m = m * resolveMatrix(t);
                stack.back().second = groups(t, m);
                continue;
            }
            if (kind != "Glyphs" && kind != "Path" && kind != "ImageBrush"){
                resource(t,xml);
                continue;
            }
            auto mat = m * resolveMatrix(t);
            auto fill=field(t,"Fill");
            auto resolvePaint=[&](S& paint){
                auto key=resourceKey(paint);
                if(auto it=fills.find(key);it!=fills.end())paint=it->second;
                auto alpha=brushAlpha.find(key);
                return xalpha(paint)*(alpha==brushAlpha.end()?1.:alpha->second);
            };
            double fillAlpha=resolvePaint(fill);
            auto color = fill.starts_with("url(#xpsPaint") ? escaped(fill) : xcolor(fill);
            if (kind == "Path") {
                auto path=field(t,"Data");
                if(path.starts_with('{')){
                    auto it=geometries.find(resourceKey(path));
                    path=it==geometries.end()?S{}:S(it->second);
                }
                S imageBrush,afterPath;
                Str maskPaint;
                double maskOpacity=1;
                if(auto it=fills.find(resourceKey(field(t,"OpacityMask")));it!=fills.end()&&
                   it->second.starts_with("url(#xpsPaint"))maskPaint=it->second;
                auto stroke=field(t,"Stroke");
                double strokeAlpha=resolvePaint(stroke);
                Str line=stroke.starts_with("url(#xpsPaint")?escaped(stroke):xcolor(stroke);
                // Attribute, resource and property-element brushes share the same renderer.
                if (!t.ends_with('/')) {
                    S q=xml.substr(0,65536);
                    bool fillBrush=false,strokeBrush=false,maskBrush=false;
                    for (U j=0;j<256;++j) {
                        if (q.find('>')==S::npos) break;
                        auto raw=element(q);
                        S child=localTag(raw);
                        if(raw.starts_with('/')&&!child.starts_with('/')){
                            if(child=="Path")child="/Path";
                            if(child=="Path.Fill")child="/Path.Fill";
                            if(child=="Path.Stroke")child="/Path.Stroke";
                            if(child=="Path.OpacityMask")child="/Path.OpacityMask";
                        }
                        if(child=="/Path"){
                            // q is bounded lookahead. Advance the original page
                            // past the closing tag, preserving all later bytes.
                            afterPath=xml.substr(std::size_t(q.data()-xml.data()));
                            break;
                        }
                        if (child.empty() || child.starts_with("/Path>") ||
                            child.starts_with("Path ")) break;
                        if (child.starts_with("PathGeometry ") && path.empty()) {
                            path=field(child,"Figures");
                            mat=mat*matrix(field(child,"Transform"));
                        }
                        if (child=="Path.Fill") fillBrush=true;
                        if (child=="/Path.Fill") fillBrush=false;
                        if(child=="Path.Stroke")strokeBrush=true;
                        if(child=="/Path.Stroke")strokeBrush=false;
                        if(fillBrush && child.starts_with("ImageBrush "))imageBrush=child;
                        if(child=="Path.OpacityMask")maskBrush=true;
                        if(child=="/Path.OpacityMask")maskBrush=false;
                        if(maskBrush){
                            if(child.starts_with("SolidColorBrush ")){
                                maskOpacity=xalpha(field(child,"Color"))*
                                    std::clamp(num(field(child,"Opacity"),1),0.,1.);
                            }else if(child.starts_with("LinearGradientBrush ")||
                                     child.starts_with("RadialGradientBrush ")){
                                maskPaint=paintGradient(child,q);
                            }
                            continue;
                        }
                        if(!fillBrush&&!strokeBrush)continue;
                        if(child.starts_with("SolidColorBrush ")){
                            auto c=field(child,"Color");
                            if(fillBrush)fill=c;
                            (fillBrush?color:line)=xcolor(c);
                            (fillBrush?fillAlpha:strokeAlpha)=xalpha(c)*std::clamp(num(field(child,"Opacity"),1),0.,1.);
                        }else if(child.starts_with("LinearGradientBrush")||child.starts_with("RadialGradientBrush")){
                            auto paint=paintGradient(child,q);
                            if(!paint.empty()){
                                (fillBrush?color:line)=std::move(paint);
                                (fillBrush?fillAlpha:strokeAlpha)=1;
                            }
                        }
                    }
                }
                U count = groups(t, mat,maskOpacity);
                bool even = takeFillRule(path,false);
                if(detailed&&!maskPaint.empty()&&!path.empty()&&gradientId<4096){
                    // Preserve the path's own brush coordinates when clipping
                    // a region from a larger, partially transparent page.
                    auto id="xpsMask"+std::to_string(++gradientId);
                    auto width=fmt(num(field(t,"StrokeThickness"),1));
                    out.add("<defs><mask id=\""+id+"\" mask-type=\"alpha\" maskUnits=\"userSpaceOnUse\" x=\"0\" y=\"0\" width=\""+
                            fmt(out.w)+"\" height=\""+fmt(out.h)+"\"><path d=\""+escaped(path)+
                            "\" fill=\""+maskPaint+"\" stroke=\""+(line=="none"?Str("none"):maskPaint)+
                            "\" stroke-width=\""+width+"\""+mat.svg()+"/></mask></defs>");
                    out.add("<g mask=\"url(#"+id+")\">");
                    ++count;
                }
                if(!imageBrush.empty() && afterPath.data() && !path.empty()){
                    out.add(out.clip(escaped(path),mat,even));
                    try{brush(imageBrush,name,mat);}catch(const std::runtime_error&){}
                    close(1);
                    xml=afterPath;
                }
                if (fill.starts_with("{StaticResource ") && fill.ends_with('}') && !path.empty()) {
                    charge(budget,path.size());
                    auto found=brushes.find(Str(fill.substr(16,fill.size()-17)));
                    if (found!=brushes.end()) {
                        out.add(out.clip(escaped(path),mat,even));
                        try { brush(found->second.first,found->second.second,mat); }
                        catch (const std::runtime_error &) {}
                        close(1);
                    }
                }
                if (!path.empty() && (line != "none" || color != "none"))
                    out.add("<path d=\"" + escaped(path) + "\" fill=\"" + color + "\" fill-rule=\"" +
                            (even ? "evenodd" : "nonzero") + "\" stroke=\"" + line + "\" stroke-width=\"" +
                            fmt(num(field(t, "StrokeThickness"), 1)) + "\" fill-opacity=\"" +
                            fmt(fillAlpha) + "\" stroke-opacity=\"" + fmt(strokeAlpha) +
                            "\"" + mat.svg() + "/>");
                close(count);
            } else if (kind == "Glyphs") {
                auto text = field(t, "UnicodeString");
                if (color == "none")
                    color = "black";
                U count = groups(t, mat, fillAlpha);
                Str paths;
                SvgPage::TextRun run;
                auto uri = field(t, "FontUri");
                if (detailed && !uri.empty())
                    try {
                        auto pos=uri.rfind('#');
                        U face=pos==S::npos?0:printing::integer(uri.substr(pos+1));
                        auto key = folded(relative(name, uri.substr(0,pos)));
                        if (auto part = parts.find(key); part != parts.end()) {
                            auto [it, fresh] = fonts.try_emplace(key+"#"+std::to_string(face));
                            if (fresh && fonts.size() <= 16)
                                it->second = std::make_shared<OutlineFont>(xfont(a->get(part->second, 8u << 20), key,face));
                            if (it->second)
                                paths = xglyphs(*it->second, t, color, mat,out,outlines,budget,run);
                        }
                    } catch (const std::runtime_error &) {
                    }
                if (!paths.empty())
                    out.addText(std::move(paths),run);
                else if (!text.empty())
                    out.add("<text fill=\"" + color + "\" x=\"" + fmt(num(field(t, "OriginX"))) + "\" y=\"" +
                            fmt(num(field(t, "OriginY"))) + "\" font-size=\"" +
                            fmt(num(field(t, "FontRenderingEmSize"), 12)) + "\"" + mat.svg() + ">" + escaped(text) +
                            "</text>");
                close(count);
            } else {
                if (!field(t,"x:Key").empty()) remember(t,name);
                else try { brush(t,name,mat); }
                catch (const std::runtime_error &) {
                    // An unreadable resource must not erase the text layer.
                }
            }
        }
        for (auto i = stack.rbegin(); i != stack.rend(); ++i)
            close(i->second);
        return out.finish();
    });
    return scene;
}
