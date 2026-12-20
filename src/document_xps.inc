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
static ExtraImageInfo fixedInfo(S xml) {
    while (true) {
        S t = element(xml);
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
    Str doc;
    std::map<Str, Str> parts;
    for (auto &[path, e] : a->entries) {
        auto k = folded(path);
        check(parts.emplace(k, path).second);
        if (k.ends_with(".fpage"))
            names.push_back(path);
        if (k.ends_with(".fdoc") && doc.empty())
            doc = path;
    }
    check(!names.empty() && names.size() <= 4096);
    std::stable_sort(names.begin(), names.end(), natural);
    if (!doc.empty()) {
        auto data = xmlBytes(a->get(doc, 2u << 20));
        S q = data;
        std::vector<Str> order;
        for (;;) {
            auto t = element(q);
            if (t.empty())
                break;
            if (!t.starts_with("PageContent "))
                continue;
            auto path = relative(doc, field(t, "Source"));
            if (auto it = parts.find(folded(path)); it != parts.end())
                order.push_back(it->second);
            check(order.size() <= 4096);
        }
        if (order.size() == names.size())
            names = std::move(order);
    }
    auto first = xmlBytes(a->get(names[0], 8u << 20));
    Scene scene{fixedInfo(first)};
    scene.preview = true;
    scene.pages = U(names.size());
    scene.draw = [a, parts = std::move(parts), names = std::move(names), first = std::move(first)](U i, U edge) {
        a->left = 64u << 20;
        auto &name = names.at(i);
        Str other;
        if (i)
            other = xmlBytes(a->get(name, 8u << 20));
        S xml = i ? other : first;
        auto info = fixedInfo(xml);
        Page out(info.width, info.height, edge);
        std::vector<Matrix> stack;
        Matrix m;
        size_t budget = 64u << 20;
        for (U n = 0;; n++) {
            S t = element(xml);
            if (t.empty())
                break;
            check(n < 80000);
            auto kind = t.substr(0, t.find_first_of(" \r\n\t"));
            if (kind == "/Canvas") {
                if (!stack.empty()) {
                    m = stack.back();
                    stack.pop_back();
                }
                continue;
            }
            if (kind == "Canvas" && !t.ends_with('/')) {
                check(stack.size() < 64);
                stack.push_back(m);
                m = m * matrix(field(t, "RenderTransform"));
                continue;
            }
            if (kind != "Glyphs" && kind != "Path" && kind != "ImageBrush")
                continue;
            auto mat = m * matrix(field(t, "RenderTransform"));
            auto color = xcolor(field(t, "Fill"));
            if (kind == "Path") {
                auto path = field(t, "Data");
                bool even = path.starts_with("F0");
                if (even || path.starts_with("F1"))
                    path.remove_prefix(2);
                auto line = xcolor(field(t, "Stroke"));
                if (!path.empty() && (line != "none" || color != "none"))
                    out.add("<path d=\"" + escaped(path) + "\" fill=\"" + color + "\" fill-rule=\"" +
                            (even ? "evenodd" : "nonzero") + "\" stroke=\"" + line + "\" stroke-width=\"" +
                            fmt(num(field(t, "StrokeThickness"), 1)) + "\"" + mat.svg() + "/>");
            } else if (kind == "Glyphs") {
                auto text = field(t, "UnicodeString");
                if (text.empty())
                    continue;
                if (color == "none")
                    color = "black";
                out.add("<text fill=\"" + color + "\" x=\"" + fmt(num(field(t, "OriginX"))) + "\" y=\"" +
                        fmt(num(field(t, "OriginY"))) + "\" font-size=\"" +
                        fmt(num(field(t, "FontRenderingEmSize"), 12)) + "\"" + mat.svg() + ">" + escaped(text) +
                        "</text>");
            } else {
                auto ref = field(t, "ImageSource");
                auto rect = values(field(t, "Viewport"));
                if (!ref.empty() && rect.size() == 4) {
                    auto member = parts.find(folded(relative(name, ref)));
                    if (member == parts.end())
                        continue;
                    auto data = a->get(member->second, 32u << 20);
                    Image bitmap;
                    if (view(data).starts_with("II*") || view(data).starts_with(S("MM\0*", 4))) {
                        auto pages = tiff_pages(TiffInput(data));
                        check(!pages.empty());
                        auto main = pages[0].full;
                        dimensions(main.width, main.height);
                        charge(budget, size_t(main.width) * main.height);
                        bitmap = decode_tiff(data);
                    } else {
                        auto [w, h] = rasterSize(data);
                        charge(budget, size_t(w) * h);
                        bitmap = raster(data, edge);
                    }
                    out.image(std::move(bitmap),
                              mat * matrix(field(t, "Transform")) * Matrix{rect[2], 0, 0, rect[3], rect[0], rect[1]});
                }
            }
        }
        return out.finish();
    };
    return scene;
}
