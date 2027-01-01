#include "read_number.hpp"
// Bounded page readers. Bytes never become file names, commands or external URLs.
// A document's page index is independent of animation time.
#include "documents.hpp"
#include "raw_parallel.hpp"
#include "checksums.hpp"
#include "document_zip.hpp"
#include "image_decode.hpp"
#include "heif_raster.hpp"
#include "heif_icc.hpp"
#include "professional_internal.hpp"
#include "j2k.hpp"
#include "jpeg.hpp"
#include "png.hpp"
#include "svg.hpp"
#include "cyrillic.hpp"
#include "tiff.hpp"
#include "tiff_fax.hpp"
#include "tiff_lzw.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <cmath>
#include <cstring>
#include <map>
#include <mutex>
#include <numeric>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
namespace cpv::docs {
using namespace scene;
using U = unsigned;
using Str = std::string;
using Bytes = std::vector<uint8_t>;
using Zip = layers::Archive;
static S view(B b) { return {reinterpret_cast<const char *>(b.data()), b.size()}; }
static B bytes(S s) { return {reinterpret_cast<const uint8_t *>(s.data()), s.size()}; }
static void check(bool ok) {
    if (!ok)
        throw std::runtime_error("Invalid or unsupported document");
}
static U be(B b, size_t p, U n = 4) {
    U a = 0;
    for (auto x : slice(b, p, n))
        a = a * 256 + x;
    return a;
}
static bool digit(char c) { return c >= '0' && c <= '9'; }
static char lower(char c) { return c >= 'A' && c <= 'Z' ? char(c + 32) : c; }
static Str folded(S s) {
    Str a(s);
    for (auto &c : a)
        c = lower(c);
    return a;
}
static void dimensions(U w, U h) { check(w && h && w <= 65535 && h <= 65535 && uint64_t(w) * h <= 32u * 1024 * 1024); }
static void charge(size_t &left, size_t cost) {
    check(left >= cost);
    left -= cost;
}
// Bound the initial canvas of engineering drawings. Glyphs, paths and
// image resources remain in the display list for visible-region zoom.
static double overviewScale(double w,double h,double scale) {
    check(w>0&&h>0&&w<=1e8&&h<=1e8);
    if(w*scale<=65535&&h*scale<=65535&&
       std::ceil(w*scale)*std::ceil(h*scale)<=32u*1024*1024)return scale;
    return std::min(scale,4096./std::max(w,h));
}
static U roundSize(double v) {
    check(v > 0 && v <= 65535);
    return U(std::ceil(v));
}
static bool natural(S a, S b) {
    while (!a.empty() && !b.empty()) {
        if (digit(a[0]) && digit(b[0])) {
            auto number = [](S &s) {
                size_t i = 0;
                while (i < s.size() && digit(s[i]))
                    i++;
                auto n = s.substr(0, i);
                s.remove_prefix(i);
                while (n.size() > 1 && n.front() == '0')
                    n.remove_prefix(1);
                return n;
            };
            auto x = number(a), y = number(b);
            if (x.size() != y.size())
                return x.size() < y.size();
            if (x != y)
                return x < y;
        } else {
            if (lower(a[0]) != lower(b[0]))
                return lower(a[0]) < lower(b[0]);
            a.remove_prefix(1);
            b.remove_prefix(1);
        }
    }
    return a.size() < b.size();
}
static bool imageName(S name) {
    if (name.starts_with("__MACOSX/") || name.find("/.") != S::npos || name.starts_with(".") ||
        name.find('\0') != S::npos)
        return false;
    auto dot = name.rfind('.');
    if (dot == S::npos)
        return false;
    auto ext = folded(name.substr(dot));
    return ext == ".jpg" || ext == ".jpeg" || ext == ".png" || ext == ".webp" || ext == ".gif" || ext == ".bmp";
}
// Never recurse into an inner archive. Validate the embedded raster type before dispatch.
static std::pair<U, U> rasterSize(B b) {
    S s = view(b);
    U w = 0, h = 0;
    if (s.starts_with("\xff\xd8")) {
        size_t p = 2;
        for (U i = 0; i < 1024 && p < b.size(); ++i) {
            check(b[p] == 255);
            while (p < b.size() && b[p] == 255)
                ++p;
            check(p < b.size());
            auto code = b[p++];
            auto n = be(b, p, 2);
            check(n >= 2 && n <= b.size() - p);
            if (code == 192 || code == 193 || code == 194 || code == 201 || code == 202) {
                check(n >= 8);
                w = be(b, p + 5, 2);
                h = be(b, p + 3, 2);
                break;
            }
            p += n;
        }
    } else if (s.starts_with("\211PNG\r\n\032\n")) {
        w = be(b, 16);
        h = be(b, 20);
    } else if (s.starts_with("GIF87a") || s.starts_with("GIF89a")) {
        w = le(b, 6, 2);
        h = le(b, 8, 2);
    } else if (s.starts_with("BM") && le(b, 14) >= 40) {
        w = le(b, 18);
        h = le(b, 22);
        if (h > 0x80000000u)
            h = 0u - h;
    } else if (s.starts_with("RIFF") && s.size() >= 30 && s.substr(8, 7) == "WEBPVP8") {
        if (s[15] == 'X') {
            w = 1 + le(b, 24, 3);
            h = 1 + le(b, 27, 3);
        }
        if (s[15] == 'L') {
            auto d = le(b, 21);
            w = 1 + (d & 16383);
            h = 1 + ((d >> 14) & 16383);
        }
        if (s[15] == ' ') {
            w = le(b, 26, 2) & 16383;
            h = le(b, 28, 2) & 16383;
        }
    }
    dimensions(w, h);
    return {w, h};
}
static Image raster(B b, U edge) {
    auto [w, h] = rasterSize(b);
    if (b[0] == 255) {
        U d = 1;
        while (edge && d < 8 && std::max(w, h) >= 2 * edge * d)
            d *= 2;
        return decode_jpeg_reduced(b, d);
    }
    if (b[0] == 137 && edge && edge < std::max(w, h) && edge <= 1024 && size_t(w) * h >= 1024 * 1024 &&
        b.size() >= 33 && b[24] >= 8 && !b[28])
        return decode_png_reduced(b, edge);
    return decode_image(b);
}
using Extract = std::function<Bytes(U)>;
static Scene comic(S format, U n, Extract get) {
    check(n && n <= 4096);
    auto cover = std::make_shared<Bytes>(get(0));
    auto [w, h] = rasterSize(*cover);
    Scene s{{format, w, h}};
    s.pages = n;
    s.draw = [n, get = std::move(get), cover](U i, U edge) {
        check(i < n);
        if (!i)
            return raster(*cover, edge);
        return raster(get(i), edge);
    };
    return s;
}
static bool space(char c) { return static_cast<unsigned char>(c) <= 32; }
static void trim(S &s) {
    while (!s.empty() && space(s.front()))
        s.remove_prefix(1);
}
static double num(S v, double fallback = 0) {
    trim(v);
    if (v.starts_with("+"))
        v.remove_prefix(1);
    double n = 0;
    auto r = ::cpv::read_number(v.data(), v.data() + v.size(), n);
    return r.ec == std::errc() && std::isfinite(n) && std::abs(n) < 1e8 ? n : fallback;
}
static Str fmt(double d) {
    check(std::isfinite(d) && std::abs(d) <= 1e8);
    char b[48];
    auto r = std::to_chars(b, b + sizeof b, d, std::chars_format::general, 9);
    check(r.ec == std::errc());
    return {b, r.ptr};
}
static Str escaped(S s) {
    Str t;
    for (char c : s) {
        if (c == '&')
            t += "&amp;";
        else if (c == '<')
            t += "&lt;";
        else if (c == '>')
            t += "&gt;";
        else if (c == '"')
            t += "&quot;";
        else if (!space(c) || c == ' ')
            t += c;
    }
    return t;
}
static Str hexColor(double r, double g, double b) {
    const char *digits = "0123456789abcdef";
    Str v = "#";
    for (double c : {r, g, b}) {
        auto x = U(std::clamp(c, 0., 1.) * 255 + .5);
        v += digits[x >> 4];
        v += digits[x & 15];
    }
    return v;
}
struct Matrix {
    double a = 1, b = 0, c = 0, d = 1, e = 0, f = 0;
    Matrix operator*(Matrix m) const {
        return {a * m.a + c * m.b, b * m.a + d * m.b,     a * m.c + c * m.d,
                b * m.c + d * m.d, a * m.e + c * m.f + e, b * m.e + d * m.f + f};
    }
    Str svg() const {
        return " transform=\"matrix(" + fmt(a) + " " + fmt(b) + " " + fmt(c) + " " + fmt(d) + " " + fmt(e) + " " +
               fmt(f) + ")\"";
    }
};
struct Page {
    U w, h, edge, marks = 0;
    Str xml;
    SvgAssets assets;
    bool detailed, painted = false;
    Page(U x, U y, U t, bool rich) : w(x), h(y), edge(t), detailed(rich) {
        dimensions(w, h);
        assets.document = true;
        xml = "<svg width=\"" + fmt(w) + "\" height=\"" + fmt(h) + "\" viewBox=\"0 0 " + fmt(w) + " " + fmt(h) +
              "\"><rect width=\"100%\" height=\"100%\" fill=\"white\"/>";
    }
    void add(Str tag) {
        check(++marks <= 40000 && tag.size() + xml.size() <= 8u << 20);
        // Opening a clip or an opacity group alone draws nothing.
        if (!tag.starts_with("<defs>") && !tag.starts_with("<g ") && tag != "</g>")
            painted = true;
        xml += tag;
    }
    U clips=0;
    Str clip(Str path,Matrix m,bool even) {
        Str name="pageClip"+std::to_string(++clips);
        add("<defs><clipPath id=\""+name+"\"><path d=\""+path+"\" clip-rule=\""+
            (even?"evenodd":"nonzero")+"\""+m.svg()+"/></clipPath></defs>");
        return "<g clip-path=\"url(#"+name+")\">";
    }
    void outline(const Str& shape) {
        double extent = 0;
        for (S q = shape; !q.empty();) {
            double x = 0;
            auto r = ::cpv::read_number(q.data(), q.data() + q.size(), x);
            if (r.ec != std::errc()) {
                q.remove_prefix(1);
                continue;
            }
            extent = std::max(extent, std::abs(x));
            q.remove_prefix(r.ptr - q.data());
        }
        assets.outlines.push_back({shape, extent + 1});
    }
    std::vector<SvgPage::TextRun> text;
    void includeGlyph(SvgPage::TextRun& run,U id,Matrix m) const {
        double extent=assets.outlines.at(id).extent;
        // Include the rounding error of matrix serialization (9 digits).
        double dx=extent*(std::abs(m.a)+std::abs(m.c));
        double dy=extent*(std::abs(m.b)+std::abs(m.d));
        dx+=1e-7*(1+dx+std::abs(m.e));
        dy+=1e-7*(1+dy+std::abs(m.f));
        run.left=std::min(run.left,m.e-dx);
        run.top=std::min(run.top,m.f-dy);
        run.right=std::max(run.right,m.e+dx);
        run.bottom=std::max(run.bottom,m.f+dy);
    }
    void addText(Str tag,SvgPage::TextRun run){
        run.begin=xml.size();
        add(std::move(tag));
        run.end=xml.size();
        text.push_back(run);
    }
    U storeImage(Image im) {
        U id = U(assets.decoded.size());
        assets.bytes += im.pixels.size();
        check(assets.bytes <= 128u << 20 && id < 512);
        assets.decoded.emplace(id, std::move(im));
        return id;
    }
    void placeImage(U id, Matrix m, double opacity, S tint = {}) {
        Str paint;
        if (!tint.empty()) paint = " data-stencil=\"1\" fill=\"" + Str(tint) + "\"";
        // This self-contained command maps the unit square through the page
        // matrix. Exclude offscreen scans before parsing a zoomed tile.
        auto dx=1e-7*(1+std::abs(m.e)+std::abs(m.a)+std::abs(m.c));
        auto dy=1e-7*(1+std::abs(m.f)+std::abs(m.b)+std::abs(m.d));
        SvgPage::TextRun bounds{};
        bounds.left=m.e+std::min(0.,m.a)+std::min(0.,m.c)-dx;
        bounds.right=m.e+std::max(0.,m.a)+std::max(0.,m.c)+dx;
        bounds.top=m.f+std::min(0.,m.b)+std::min(0.,m.d)-dy;
        bounds.bottom=m.f+std::max(0.,m.b)+std::max(0.,m.d)+dy;
        addText("<image href=\"#raster" + std::to_string(id) + "\" width=\"1\" height=\"1\" preserveAspectRatio=\"none\"" +
            paint + " opacity=\""+fmt(opacity)+"\""+m.svg() + "/>",bounds);
    }
    void image(Image im, Matrix m, double opacity=1) {
        placeImage(storeImage(std::move(im)),m,opacity);
    }
    std::shared_ptr<SvgPage> finish() {
        check(painted);
        xml += "</svg>";
        return std::make_shared<SvgPage>(SvgPage{std::move(xml),std::move(assets),std::move(text),w,h});
    }
};
// A bounded fallback retains the previous basic preview on pages where
// outline expansion or nested clipping exhausts the rendering budget.
// Retain the same display list for zoom as was used for the overview.
static void setDocument(Scene& scene, auto build) {
    scene.prepare = [build=std::move(build)](U i, U edge, std::shared_ptr<SvgPage>* selected) {
        auto render = [&](bool detailed) {
            auto page = build(i, edge, detailed);
            auto image = page->draw(edge);
            if(selected) *selected = std::move(page);
            return image;
        };
        try {return render(true);}
        catch(const std::runtime_error&) {return render(false);}
    };
    scene.draw = [prepare=scene.prepare](U i, U edge){return prepare(i, edge, nullptr);};
}
static std::vector<double> values(S v, size_t limit=16) {
    std::vector<double> a;
    while (!v.empty()) {
        if (v.front() == ',' || space(v.front())) {
            v.remove_prefix(1);
            continue;
        }
        double f;
        auto r = ::cpv::read_number(v.data(), v.data() + v.size(), f);
        if (r.ec != std::errc())
            break;
        check(std::isfinite(f) && std::abs(f) < 1e7 && a.size() < limit);
        a.push_back(f);
        v.remove_prefix(size_t(r.ptr - v.data()));
    }
    return a;
}
static Matrix matrix(S t) {
    auto a = values(t);
    if (a.size() != 6)
        return {};
    return {a[0], a[1], a[2], a[3], a[4], a[5]};
}

#include "document_comics.inc"
#include "document_djvu.inc"
#include "document_font.inc"
#include "document_print.inc"
#include "document_xps.inc"
#include "document_fb2.inc"
bool signature(B b) noexcept {
    auto s = view(b);
    return s.starts_with("%PDF-") || s.starts_with("%!") || s.starts_with("\305\320\323\306") ||
           s.starts_with("Rar!\032\007") || s.starts_with("AT&TFORM") || postscriptFragment(s) || fixedPageHeader(s) || fictionBookHeader(s);
}
Scene thumbnail_scene(B b) {
    if (fictionBookHeader(view(b)))
        return fictionBook(view(b), true);
    return parse_scene(b);
}
Scene parse(B b) {
    S s = view(b);
    if (s.starts_with("Rar!"))
        return rar(b);
    if (s.starts_with("AT&TFORM"))
        return djvu(b);
    if(fixedPageHeader(s)){
        check(b.size()<=8u<<20);
        return xps(nullptr,xmlBytes(b));
    }
    if (fictionBookHeader(s)) return fictionBook(s);
    return printDocument(b);
}
Scene zip(std::shared_ptr<Zip> a) {
    if (a->entries.contains("[Content_Types].xml"))
        return xps(a);
    if (!a->entries.contains("manifest.json") && !a->entries.contains("mimetype") &&
        !a->entries.contains("META-INF/container.xml")) {
        std::vector<Str> names;
        for (auto &[k, v] : a->entries)
            if (imageName(k) && v.size)
                names.push_back(k);
        if (!names.empty()) {
            std::stable_sort(names.begin(), names.end(), natural);
            U count = U(names.size());
            return comic("CBZ", count, [a, names = std::move(names)](U i) {
                a->left = 32u << 20;
                return a->get(names.at(i), 32u << 20);
            });
        }
    }
    Scene none;
    none.pages = 0;
    return none;
}
} // namespace cpv::docs
