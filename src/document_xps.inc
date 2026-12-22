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
static Str xcolor(S s) {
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
    if (color.size() != 9 || color.front() != '#')
        return 1.;
    int a = printing::hex(color[1]), b = printing::hex(color[2]);
    return a < 0 || b < 0 ? 1. : (16 * a + b) / 255.;
}
// Embedded FixedPage fonts use the reverse byte order of the GUID
// printed in the resource name for their first 32 bytes.
static OutlineFont xfont(Bytes data, S path) {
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
    return OutlineFont(std::move(data));
}
static Str xglyphs(OutlineFont &font, S t, Str color, Matrix m) {
    auto text = field(t, "UnicodeString"), indices = field(t, "Indices");
    if (text.starts_with("{}"))
        text.remove_prefix(2);
    check(indices.find('(') == S::npos);
    double size = num(field(t, "FontRenderingEmSize"), 12), scale = size / font.em;
    double x = num(field(t, "OriginX")), y = num(field(t, "OriginY"));
    Str result;
    for (U n = 0; !text.empty() || !indices.empty(); ++n) {
        check(n < 4096);
        U gid = 0;
        if (!text.empty()) {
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
            gid = font.map(ch);
        }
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
        auto matrix = m * Matrix{scale, 0, 0, -scale, x + num(fields[2]) * size / 100, y - num(fields[3]) * size / 100};
        if (!path.empty())
            result += "<path d=\"" + path + "\" fill=\"" + color + "\"" + matrix.svg() + "/>";
        check(result.size() <= 512u * 1024);
        x += size * (fields[1].empty() ? font.advance(gid) : num(fields[1]) / 100);
    }
    return result;
}
static Str xmlBytes(B b) {
    if (b.size() < 2 || le(b, 0, 2) != 65279)
        return Str(view(b));
    Str s;
    for (size_t i = 2; i + 1 < b.size(); i += 2) {
        U c = le(b, i, 2);
        if (c < 128)
            s += char(c);
        else {
            if (c > 2047) {
                s += char(224 | (c >> 12));
                s += char(128 | ((c >> 6) & 63));
            } else
                s += char(192 | (c >> 6));
            s += char(128 | (c & 63));
        }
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
static ExtraImageInfo fixedInfo(S xml) {
    while (true) {
        S t = localTag(element(xml));
        check(!t.empty());
        if (t.starts_with("FixedPage") && t.size() > 9 && space(t[9])) {
            auto w = roundSize(num(field(t, "Width"))), h = roundSize(num(field(t, "Height")));
            dimensions(w, h);
            return {t.find("openxps") != S::npos ? "OXPS" : "XPS", w, h};
        }
    }
}
static Scene xps(std::shared_ptr<Zip> a) {
    std::vector<Str> names;
    Str sequence;
    std::vector<Str> docs;
    std::map<Str, Str> parts;
    for (auto &[path, e] : a->entries) {
        auto k=folded(path);
        check(parts.emplace(k,path).second);
        if (k.ends_with(".fpage")) names.push_back(path);
        if (k.ends_with(".fdoc")) docs.push_back(path);
        if (k.ends_with(".fdseq") && sequence.empty()) sequence=path;
    }
    // Interleaved OPC packages keep numbered fragments of one part.
    for (auto &[path,e]:a->entries) {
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
    a->left=64u<<20;
    auto first=pageXml(names[0]);
    Scene scene{fixedInfo(first)};
    scene.preview = true;
    scene.pages = U(names.size());
    setDocument(scene, [a, pageXml, parts = std::move(parts), names = std::move(names),
                        first = std::move(first)](U i, U edge, bool detailed) {
        a->left = 64u << 20;
        auto &name = names.at(i);
        Str other;
        if (i)
            other = pageXml(name);
        S xml = i ? other : first;
        auto info = fixedInfo(xml);
        Page out(info.width, info.height, edge, detailed);
        std::vector<std::pair<Matrix, U>> stack;
        std::map<Str, std::shared_ptr<OutlineFont>> fonts;
        auto groups = [&](S tag, Matrix mat, double alpha = 1.) {
            U count = 0;
            if (!detailed)
                return count;
            double opacity = std::clamp(num(field(tag, "Opacity"), 1) * alpha, 0., 1.);
            opacity *= xalpha(field(tag, "OpacityMask"));
            if (opacity != 1) {
                out.add("<g opacity=\"" + fmt(opacity) + "\">");
                ++count;
            }
            auto clip = field(tag, "Clip");
            if (!clip.empty() && clip.front() != '{') {
                bool even = !clip.starts_with("F1");
                if (clip.starts_with("F0") || !even)
                    clip.remove_prefix(2);
                out.add(out.clip(escaped(clip), mat, even));
                ++count;
            }
            return count;
        };
        auto close = [&](U count) {
            for (U j = 0; j < count; j++)
                out.add("</g>");
        };
        Matrix m;
        size_t budget = 64u << 20;
        std::map<Str,std::pair<Str,Str>> brushes;
        std::map<Str,U> images;
        auto remember=[&](S tag,S base) {
            S id=field(tag,"x:Key");
            if (!id.empty() && id.size()<=512 && brushes.size()<4096) {
                charge(budget,tag.size()+base.size());
                brushes.emplace(Str(id),std::pair{Str(tag),Str(base)});
            }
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
                try {
                    auto part=parts.find(folded(relative(name,field(t,"Source"))));
                    if (part!=parts.end()) {
                        auto source=xmlBytes(a->get(part->second,2u<<20));
                        S q=source;
                        while (!q.empty()) {
                            S item=localTag(element(q));
                            if (item.empty()) break;
                            if (item.starts_with("ImageBrush ")) remember(item,part->second);
                        }
                    }
                } catch (const std::runtime_error &) {}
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
                m = m * matrix(field(t, "RenderTransform"));
                stack.back().second = groups(t, m);
                continue;
            }
            if (kind != "Glyphs" && kind != "Path" && kind != "ImageBrush")
                continue;
            auto mat = m * matrix(field(t, "RenderTransform"));
            auto color = xcolor(field(t, "Fill"));
            if (kind == "Path") {
                auto path=field(t,"Data");
                // Property-element syntax for geometry and solid brushes.
                if (!t.ends_with('/') && (path.empty() || color=="none")) {
                    S q=xml.substr(0,65536);
                    bool fillBrush=false;
                    for (U j=0;j<64;++j) {
                        if (q.find('>')==S::npos) break;
                        S child=localTag(element(q));
                        if (child.empty() || child.starts_with("/Path>") || child=="/Path" ||
                            child.starts_with("Path ")) break;
                        if (child.starts_with("PathGeometry ") && path.empty()) {
                            path=field(child,"Figures");
                            mat=mat*matrix(field(child,"Transform"));
                        }
                        if (child=="Path.Fill") fillBrush=true;
                        if (child=="/Path.Fill") fillBrush=false;
                        if (fillBrush && child.starts_with("SolidColorBrush ") && color=="none") color=xcolor(field(child,"Color"));
                    }
                }
                U count = groups(t, mat);
                bool even = path.starts_with("F0");
                if (even || path.starts_with("F1"))
                    path.remove_prefix(2);
                auto line=xcolor(field(t,"Stroke"));
                auto fill=field(t,"Fill");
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
                            fmt(xalpha(field(t, "Fill"))) + "\" stroke-opacity=\"" + fmt(xalpha(field(t, "Stroke"))) +
                            "\"" + mat.svg() + "/>");
                close(count);
            } else if (kind == "Glyphs") {
                auto text = field(t, "UnicodeString");
                if (color == "none")
                    color = "black";
                U count = groups(t, mat, xalpha(field(t, "Fill")));
                Str paths;
                auto uri = field(t, "FontUri");
                if (detailed && !uri.empty())
                    try {
                        auto key = folded(relative(name, uri));
                        if (auto part = parts.find(key); part != parts.end()) {
                            auto [it, fresh] = fonts.try_emplace(key);
                            if (fresh && fonts.size() <= 16)
                                it->second = std::make_shared<OutlineFont>(xfont(a->get(part->second, 8u << 20), key));
                            if (it->second)
                                paths = xglyphs(*it->second, t, color, mat);
                        }
                    } catch (const std::runtime_error &) {
                    }
                if (!paths.empty())
                    out.add(std::move(paths));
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
