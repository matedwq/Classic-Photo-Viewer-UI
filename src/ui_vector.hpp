#pragma once
#include "bmp.hpp"
#include <array>
#include <initializer_list>

// UI artwork only. Device pixels, y down, half-open integer clips.
// Colors are straight sRGB. resolve() returns the viewer's straight BGRA.
namespace cpv::vg {
using Byte = std::uint8_t;
struct Color {
    Byte r{}, g{}, b{}, a{255};
    constexpr bool operator==(const Color&) const = default;
};
struct Point { double x, y; };
struct Rect { int left, top, right, bottom; };
struct Bounds { double left, top, right, bottom; };
struct Stop { double position; Color color; };
enum class Rule { nonzero, evenOdd };

class Paint {
public:
    Paint(Color color);
    static Paint linear(Point from, Point to, std::span<const Stop> stops);
    static Paint radial(Point center, Point radii, std::span<const Stop> stops);
    Color sample(Point p) const;
private:
    enum class Kind { solid, linear, radial };
    Kind kind_ = Kind::solid;
    Point origin_{}, factor_{};
    std::array<Stop,16> stops_{};
    std::size_t count_ = 1;
    void setStops(std::span<const Stop> stops);
};

class Path {
public:
    Path& move(Point to);
    Path& line(Point to);
    Path& quadratic(Point control, Point to);
    Path& cubic(Point first, Point second, Point to);
    // Axis-aligned elliptical endpoint arc. Clockwise in screen coordinates.
    Path& arc(Point radii, bool largeArc, bool clockwise, Point to);
    Path& ellipse(Point center, Point radii);
    Path& circle(Point center, double radius);
    Path& rectangle(Bounds box, double radius = 0);
    Path& close();
    Bounds bounds() const;
private:
    friend class Canvas;
    struct Node { Point p; bool begins; };
    std::vector<Node> nodes_;
    Point first_{};
    bool closed_ = false;
    Point current() const;
    void append(Point p, bool start);
    void flatten(Point a, Point b, Point c, Point d, int depth);
    void sweep(Point center, Point radii, double start, double angle, Point end);
};

struct Vertex { Point p; Color color; };
struct Triangle { unsigned a,b,c; };

class Canvas {
public:
    // samples is the number of subsamples along each axis.
    Canvas(int width, int height, int samples = 4);
    void clip(Rect rect);
    void resetClip();
    void fill(const Path& path, const Paint& paint, Rule rule = Rule::nonzero);
    // Round caps and joins. Overlapping parts of one stroke composite once.
    void stroke(const Path& path, const Paint& paint, double width);
    void mesh(std::span<const Vertex> vertices, std::span<const Triangle> triangles);
    // Procedural layers replace the sample. The shader receives its prior color.
    template<class Shader> void shade(Shader fn) {
        for (int y=clip_.top; y<clip_.bottom; ++y)
            for (int x=clip_.left; x<clip_.right; ++x) {
                auto& dst = pixels_[y*stride_+x];
                dst = fn(Point{(x+.5)/ss_, (y+.5)/ss_}, dst);
            }
    }
    Image resolve() const;
private:
    int width_, height_, ss_, stride_;
    Rect clip_{};
    std::vector<Color> pixels_;
    void span(int y, int begin, int end, const Paint& paint);
};
} // namespace cpv::vg
