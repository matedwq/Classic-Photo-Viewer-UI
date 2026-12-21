// Self-contained UTF-8 FictionBook. Retain references into the input and
// expand only the requested image. No XML entity declarations or remote links.
static bool fictionBookHeader(S s) noexcept {
    s = s.substr(0, 4096);
    if (s.starts_with("\xef\xbb\xbf"))
        s.remove_prefix(3);
    trim(s);
    if (s.starts_with("<?xml")) {
        auto n = s.find("?>");
        if (n == S::npos)
            return false;
        s.remove_prefix(n + 2);
        trim(s);
    }
    return s.starts_with("<FictionBook") && s.size() > 12 && (space(s[12]) || s[12] == '>');
}
namespace fiction {
static Bytes base64(S text) {
    check(text.size() <= 48u << 20);
    Bytes out;
    out.reserve(text.size() / 4 * 3);
    U acc = 0, bits = 0, pad = 0;
    for (char c : text) {
        if (space(c))
            continue;
        if (c == '=') {
            check(++pad <= 2);
            continue;
        }
        U v = c >= 'A' && c <= 'Z'   ? c - 'A'
              : c >= 'a' && c <= 'z' ? 26 + c - 'a'
              : c >= '0' && c <= '9' ? 52 + c - '0'
              : c == '+'             ? 62
              : c == '/'             ? 63
                                     : 64;
        check(v < 64 && !pad);
        acc = (acc << 6) | v;
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out.push_back(uint8_t(acc >> bits));
        }
    }
    check(bits == 2 * pad && !out.empty());
    return out;
}
struct Line {
    Str text;
    U y, size;
};
struct Leaf {
    std::vector<Line> lines;
    S image;
};
struct Layout {
    std::vector<Leaf> leaves;
    U y = 0, len = 0, size = 22;
    Str line;
    void start(S image = {}) {
        check(leaves.size() < 4096);
        leaves.push_back({{}, image});
        y = 48;
    }
    void flush() {
        if (line.empty())
            return;
        if (leaves.empty() || !leaves.back().image.empty() || y + size > 1232)
            start();
        y += size + 8;
        leaves.back().lines.push_back({std::move(line), y, size});
        line.clear();
        len = 0;
    }
    void paragraph(S text, U font) {
        size = font;
        const U limit = 8000 / (6 * size);
        while (!text.empty()) {
            trim(text);
            if (text.empty())
                break;
            U chars = 0;
            size_t bytes = 0;
            while (bytes < text.size() && !space(text[bytes])) {
                if ((text[bytes] & 192) != 128) {
                    if (chars == limit)
                        break;
                    ++chars;
                }
                ++bytes;
            }
            if (len + 1 + chars > limit)
                flush();
            if (len) {
                line += ' ';
                len++;
            }
            line.append(text.substr(0, bytes));
            len += chars;
            text.remove_prefix(bytes);
        }
        flush();
        y += 10;
    }
};
} // namespace fiction
static Scene fictionBook(S source, bool coverOnly = false) {
    check(source.size() <= 128u << 20 && source.find("<!DOCTYPE") == S::npos);
    std::map<S, S> pictures;
    fiction::Layout layout;
    bool body = false, cover = false, closed = false, heading = false;
    Str paragraph;
    auto finish = [&] {
        layout.paragraph(paragraph, heading ? 30 : 22);
        paragraph.clear();
    };
    U tags = 0;
    for (S s = source; !s.empty();) {
        auto pos = s.find('<');
        if (pos == S::npos)
            break;
        if (body) {
            check(paragraph.size() + pos <= 1u << 20);
            paragraph.append(s.substr(0, pos));
        }
        s.remove_prefix(pos);
        if (s.starts_with("<!--")) {
            auto end = s.find("-->");
            check(end != S::npos);
            s.remove_prefix(end + 3);
            continue;
        }
        auto end = s.find('>');
        check(end != S::npos && end < 65536 && ++tags <= 500000);
        auto tag = s.substr(1, end - 1);
        s.remove_prefix(end + 1);
        auto name = tag.substr(0, tag.find_first_of(" \t\r\n"));
        if (name.ends_with('/'))
            name.remove_suffix(1);
        if (name == "binary") {
            auto id = field(tag, "id");
            auto last = s.find("</binary>");
            check(last != S::npos && !id.empty() && id.size() <= 512 && pictures.size() < 8192);
            pictures.emplace(id, s.substr(0, last));
            if (coverOnly && closed && !layout.leaves.empty() && layout.leaves.front().image == id)
                break;
            s.remove_prefix(last + 9);
        } else if (name == "coverpage")
            cover = true;
        else if (name == "/coverpage")
            cover = false;
        else if (name == "body") {
            // Explorer can skip text layout when a local cover is declared.
            // A dangling cover reference falls back to the normal first page.
            if (coverOnly && !layout.leaves.empty() && !layout.leaves.front().image.empty()) {
                const auto endBody = s.find("</body>");
                check(endBody != S::npos);
                s.remove_prefix(endBody);
            }
            body = true;
        }
        else if (name == "/body") {
            finish();
            body = false;
            closed = true;
        } else if (name == "image" && (cover || body)) {
            auto href = field(tag, "xlink:href");
            if (href.empty())
                href = field(tag, "l:href");
            if (href.empty())
                href = field(tag, "href");
            if (href.starts_with('#') && href.size() > 1 && href.size() <= 513) {
                finish();
                layout.start(href.substr(1));
            }
        } else if (body) {
            if (name == "title" || name == "subtitle") {
                finish();
                heading = true;
            }
            if (name == "/title" || name == "/subtitle") {
                finish();
                heading = false;
            }
            if (name == "p" || name == "/p" || name == "/v" || name == "empty-line" || name == "/section")
                finish();
        } else if (name == "/FictionBook")
            break;
    }
    check(closed);
    auto &pages = layout.leaves;
    std::erase_if(pages, [&](auto &p) { return !p.image.empty() && !pictures.contains(p.image); });
    if (coverOnly && pages.empty())
        return fictionBook(source, false);
    check(!pages.empty());
    Scene scene{{"FB2", 900, 1280}};
    scene.preview = true;
    scene.pages = U(pages.size());
    setDocument(scene, [pages = std::move(pages), pictures = std::move(pictures)](U i, U edge, bool detailed) {
        Page out(900, 1280, edge, detailed);
        auto &leaf = pages.at(i);
        if (!leaf.image.empty()) {
            auto data = fiction::base64(pictures.at(leaf.image));
            auto [w, h] = rasterSize(data);
            double k = std::min(900. / w, 1280. / h);
            out.image(raster(data, edge), Matrix{w * k, 0, 0, h * k, (900 - w * k) / 2, (1280 - h * k) / 2});
        }
        for (auto &row : leaf.lines)
            out.add("<text x=\"48\" y=\"" + fmt(row.y) + "\" font-size=\"" + fmt(row.size) + "\" fill=\"#101010\">" +
                    escaped(row.text) + "</text>");
        return out.finish();
    });
    return scene;
}
