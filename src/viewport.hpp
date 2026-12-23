#pragma once
#include "svg.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <condition_variable>
#include <functional>
#include <list>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <thread>

namespace cpv::viewport {
using U = unsigned;
using Wide = std::uint64_t;
struct View {
    Wide source{};
    U page{}, turns{}, dpi{}, width{}, height{};
    bool dark{};
    bool operator==(const View &) const = default;
};
struct Tile {
    View view;
    U x, y, w, h;
    bool operator==(const Tile &) const = default;
    SvgViewport region() const {
        SvgViewport r{view.width, view.height, x, y, w, h};
        for (U k = 0; k < view.turns; ++k)
            r = {r.pageHeight, r.pageWidth, r.y, r.pageWidth - r.x - r.width, r.height, r.width};
        return r;
    }
};
// Snap to a global device grid. Panning reuses all overlapping cells.
inline std::vector<Tile> visible(View v, U x, U y, U right, U bottom, U focusX, U focusY, U side = 512) {
    if (!side || x >= right || y >= bottom || right > v.width || bottom > v.height)
        return {};
    std::vector<Tile> list;
    for (U j = y / side * side; j < bottom; j += side)
        for (U i = x / side * side; i < right; i += side) {
            if (list.size() >= 256)
                return {};
            list.push_back({v, i, j, std::min(side, v.width - i), std::min(side, v.height - j)});
        }
    auto score = [&](const Tile &t) {
        auto dx = double(t.x) + t.w * .5 - focusX, dy = double(t.y) + t.h * .5 - focusY;
        return dx * dx + dy * dy;
    };
    std::stable_sort(list.begin(), list.end(), [&](auto &a, auto &b) { return score(a) < score(b); });
    return list;
}
inline Image orient(Image src, U turns) {
    if (!turns)
        return src;
    U w = turns & 1 ? src.height : src.width, h = turns & 1 ? src.width : src.height;
    Image out{w, h, std::vector<std::uint8_t>(src.pixels.size())};
    for (U y = 0; y < h; ++y)
        for (U x = 0; x < w; ++x) {
            U a = turns == 1 ? y : turns == 2 ? w - 1 - x : h - 1 - y;
            U b = turns == 1 ? w - 1 - x : turns == 2 ? h - 1 - y : x;
            std::copy_n(src.pixels.data() + 4 * (size_t(b) * src.width + a), 4,
                        out.pixels.data() + 4 * (size_t(y) * w + x));
        }
    return out;
}
// Render outside the clip for antialiasing and bounded filter kernels.
inline Image vector_region(SvgPage &source, SvgViewport r, std::stop_token stop) {
    U pad = source.markup.find("filter") != std::string::npos ? 64 : 2;
    U dx = std::min(pad, r.x), dy = std::min(pad, r.y);
    auto clip = r;
    clip.x -= dx;
    clip.y -= dy;
    clip.width += dx + std::min(pad, r.pageWidth - r.x - r.width);
    clip.height += dy + std::min(pad, r.pageHeight - r.y - r.height);
    clip.stop = stop;
    auto im = source.draw(0, &clip);
    if(stop.stop_requested())throw std::runtime_error("Cancelled");
    for (U y = 0; y < r.height; ++y) {
        auto from = im.pixels.data() + 4 * (size_t(y + dy) * im.width + dx);
        auto to = im.pixels.data() + 4 * size_t(y) * r.width;
        std::memmove(to, from, 4 * r.width);
    }
    im.width = r.width;
    im.height = r.height;
    im.pixels.resize(4 * size_t(r.width) * r.height);
    return im;
}
// Global sample coordinates keep interpolation identical across tile boundaries.
// The input may be a cropped strip at a selected TIFF pyramid level.
inline Image raster_region(const Image &src, SvgViewport r, std::stop_token stop, double x0 = 0, double y0 = 0,
                           double spanX = 0, double spanY = 0) {
    if (!spanX)
        spanX = r.pageWidth;
    if (!spanY)
        spanY = r.pageHeight;
    if (!src.width || !src.height || !r.width || !r.height || Wide(r.width) * r.height > 16u * 1024 * 1024)
        throw std::runtime_error("Invalid scan region");
    if(stop.stop_requested())throw std::runtime_error("Cancelled");
    Image out{r.width, r.height, std::vector<std::uint8_t>(4 * size_t(r.width) * r.height)};
    if (src.width == spanX && src.height == spanY && x0 == std::floor(x0) && y0 == std::floor(y0) && r.x >= x0 &&
        r.y >= y0 && r.x + r.width <= x0 + spanX && r.y + r.height <= y0 + spanY) {
        for (U y = 0; y < r.height; ++y) {
            if(stop.stop_requested())throw std::runtime_error("Cancelled");
            size_t start = size_t(r.y + y - U(y0)) * src.width + r.x - U(x0);
            std::memcpy(out.pixels.data() + 4 * size_t(y) * r.width, src.pixels.data() + 4 * start, 4 * r.width);
        }
        return out;
    }
    struct Tap {
        U a, b, k;
    };
    auto tap = [](double v, U n) {
        v = std::clamp(v - .5, 0., double(n - 1));
        return Tap{U(v), std::min(U(v) + 1, n - 1), U((v - U(v)) * 256 + .5)};
    };
    // Wide direct requests use the same bounded workspace as viewer tiles.
    if(r.width>4096){
        for(U x=0;x<r.width;x+=4096){
            auto strip=r;
            strip.x+=x;
            strip.width=std::min(4096u,r.width-x);
            auto part=raster_region(src,strip,stop,x0,y0,spanX,spanY);
            for(U y=0;y<r.height;++y)
                std::memcpy(out.pixels.data()+4*(size_t(y)*r.width+x),
                            part.pixels.data()+4*size_t(y)*strip.width,4*strip.width);
        }
        return out;
    }
    std::vector<Tap> xs;
    xs.reserve(r.width);
    for (U x = 0; x < r.width; ++x)
        xs.push_back(tap((r.x + x + .5 - x0) * src.width / spanX, src.width));
    // A tile enlarged from a scan often uses the same source row many
    // times. Cache two horizontal passes without intermediate rounding.
    // The largest channel is 255 * 255 * 256 * 256, below UINT32_MAX.
    using Cell=std::array<U,4>;
    std::array<std::vector<Cell>,2> lines;
    std::array<U,2> keys{src.height,src.height};
    auto horizontal=[&](U index)->const Cell*{
        auto slot=index&1;
        auto& line=lines[slot];
        if(keys[slot]==index)return line.data();
        keys[slot]=index;
        line.resize(r.width);
        const auto* base=src.pixels.data()+4*size_t(index)*src.width;
        for(U x=0;x<r.width;++x){
            const auto& col=xs[x];
            auto a=base+4*col.a,b=base+4*col.b;
            auto l=a[3]*(256-col.k),h=b[3]*col.k;
            for(U c=0;c<3;++c)line[x][c]=a[c]*l+b[c]*h;
            line[x][3]=l+h;
        }
        return line.data();
    };
    for(U y=0;y<r.height;++y){
        if(stop.stop_requested())throw std::runtime_error("Cancelled");
        auto row=tap((r.y+y+.5-y0)*src.height/spanY,src.height);
        auto dst=out.pixels.data()+4*size_t(y)*r.width;
        // Consecutive rows occupy opposite slots. At the bottom they coincide.
        auto a=horizontal(row.a),b=horizontal(row.b);
        for(U x=0;x<r.width;++x,dst+=4){
            auto mix=[&](U c){return a[x][c]*(256-row.k)+b[x][c]*row.k;};
            const auto alpha=mix(3);
            if(alpha==255u*65536)
                for(U c=0;c<3;++c)dst[c]=std::uint8_t((mix(c)+alpha/2)/(255u*65536));
            else if(alpha)
                for(U c=0;c<3;++c)dst[c]=std::uint8_t((mix(c)+alpha/2)/alpha);
            dst[3]=std::uint8_t((alpha+32768)>>16);
        }
    }
    return out;
}
struct Ready {
    Tile key;
    std::shared_ptr<const Image> image;
};
// The viewer owns one history per open file. Use moves for the overview
// and share the immutable drawing commands with the single tile worker.
class PageHistory {
  public:
    struct Entry {
        size_t index{};
        Image overview;
        std::shared_ptr<SvgPage> page;
        std::shared_ptr<const Image> scan;
        unsigned width{},height{};
        size_t bytes{};
    };
  private:
    static constexpr size_t limit=64u<<20;
    std::array<Entry,3> recent{};
  public:
    Entry take(size_t index) {
        for(auto &e:recent)
            if(e.bytes && e.index==index) return std::exchange(e,Entry{});
        return {};
    }
    void remember(Entry previous) {
        if(!previous.overview.width || previous.overview.pixels.empty()) return;
        size_t cost=previous.overview.pixels.capacity();
        if(previous.scan) cost+=previous.scan->pixels.capacity();
        if(previous.page) {
            // An encoded asset can be materialized lazily on the worker.
            // Cache only predecoded pages, reserving the curve cache ceiling.
            const auto &assets=previous.page->assets;
            if(!assets.encoded.empty()) return;
            cost+=previous.page->markup.capacity()+assets.bytes+(4u<<20);
            cost+=assets.outlines.capacity()*sizeof(SvgAssets::Outline);
            for(const auto &line:assets.outlines) cost+=line.commands.capacity();
        }
        if(cost>limit) return;
        previous.bytes=cost;
        std::array<Entry,3> next{};
        next[0]=std::move(previous);
        size_t n=1;
        for(auto &e:recent) {
            if(!e.bytes || e.index==next.front().index) continue;
            if(n==next.size() || e.bytes>limit-cost) break;
            cost+=e.bytes;
            next[n++]=std::move(e);
        }
        recent=std::move(next);
    }
};


class Queue {
  public:
    using Render = std::function<Image(const Tile &, std::stop_token)>;

  private:
    using Notify = std::function<void()>;
    struct Batch {
        std::vector<Tile> tiles;
        Render render;
        Notify notify;
    };
    std::mutex lock_;
    std::condition_variable wake_;
    std::stop_source cancel_;
    bool closing_ = false;
    std::optional<Tile> active_;
    std::list<Ready> cache_;
    size_t bytes_ = 0;
    static constexpr size_t budget = 96u << 20;
    Batch work_;
    std::thread worker_;
    void run() {
        std::unique_lock guard(lock_);
        for (;;) {
            wake_.wait(guard, [&] { return closing_ || !work_.tiles.empty(); });
            if (closing_)
                return;
            auto key = work_.tiles.back();
            work_.tiles.pop_back();
            active_ = key;
            Render render;
            Notify notify;
            try {
                render = work_.render;
                notify = work_.notify;
            } catch (...) {
                active_.reset();
                continue;
            }
            auto stop = cancel_.get_token();
            guard.unlock();
            std::shared_ptr<Image> im;
            try {
                auto result = render(key, stop);
                if (result.width == key.w && result.height == key.h && result.pixels.size() == 4ull * key.w * key.h)
                    im = std::make_shared<Image>(std::move(result));
            } catch (...) { /* Keep overview. A failed tile is cached to avoid retry loops. */
            }
            guard.lock();
            active_.reset();
            if (stop.stop_requested() || closing_)
                continue;
            try {
                cache_.push_front({key, im});
                if (im)
                    bytes_ += im->pixels.capacity();
                while (bytes_ > budget || cache_.size() > 96) {
                    auto &old = cache_.back().image;
                    if (old)
                        bytes_ -= old->pixels.capacity();
                    cache_.pop_back();
                }
            } catch (...) {
                continue;
            }
            guard.unlock();
            if (im && notify)
                try {
                    notify();
                } catch (...) { /* The next paint will find the tile. */
                }
            guard.lock();
        }
    }

  public:
    Queue() = default;
    Queue(const Queue &) = delete;
    ~Queue() {
        {
            std::lock_guard guard(lock_);
            closing_ = true;
            cancel_.request_stop();
        }
        wake_.notify_one();
        if (worker_.joinable())
            worker_.join();
    }
    // Keep completed tiles on same-file navigation. View keys include the
    // source epoch, page, rotation, output size, DPI and display mode.
    void suspend() {
        std::lock_guard guard(lock_);
        cancel_.request_stop();
        active_.reset();
        work_={};
    }
    void clear() {
        std::lock_guard guard(lock_);
        cancel_.request_stop();
        active_.reset();
        work_ = {};
        cache_.clear();
        bytes_ = 0;
    }
    std::vector<Ready> request(std::vector<Tile> tiles, Render render, Notify notify,
                               std::vector<Ready> *previous = nullptr) {
        std::vector<Ready> ready;
        std::lock_guard guard(lock_);
        if (!worker_.joinable())
            worker_ = std::thread([this] { run(); });
        if (active_ && std::find(tiles.begin(), tiles.end(), *active_) == tiles.end()) {
            cancel_.request_stop();
            active_.reset();
        }
        if (cancel_.stop_requested())
            cancel_ = std::stop_source{};
        Batch next{{}, std::move(render), std::move(notify)};
        size_t used = 0;
        for (auto &key : tiles) {
            used += 4ull * (key.w + 128) * (key.h + 128);
            if (used > budget)
                break;
            auto found = std::find_if(cache_.begin(), cache_.end(), [&](auto &r) { return r.key == key; });
            if (found != cache_.end()) {
                if (found->image)
                    ready.push_back(*found);
                cache_.splice(cache_.begin(), cache_, found);
            } else if (!active_ || *active_ != key)
                next.tiles.push_back(key);
        }
        // Reproject a recent scale only while the new one is incomplete.
        // Never borrow from another page, orientation, DPI or canvas.
        if (previous && ready.size() != tiles.size() && !tiles.empty()) {
            const auto &v = tiles.front().view;
            // During a rapid zoom the most recent scale may have only
            // one finished cell. Prefer the scale covering most
            // pixels of the requested region, using recency to break ties.
            struct Candidate { View view; double coverage{}; };
            std::vector<Candidate> scales;
            for (const auto &item : cache_) {
                const auto &t = item.key;
                auto k = t.view;
                if (!item.image || k == v || k.source != v.source || k.page != v.page || k.turns != v.turns ||
                    k.dpi != v.dpi || k.dark != v.dark || !k.width || !k.height)
                    continue;
                double sx = double(v.width) / k.width, sy = double(v.height) / k.height;
                double area = 0;
                for (const auto &cell : tiles) {
                    double w = std::min<double>(cell.x+cell.w,(t.x+t.w)*sx) - std::max<double>(cell.x,t.x*sx);
                    double h = std::min<double>(cell.y+cell.h,(t.y+t.h)*sy) - std::max<double>(cell.y,t.y*sy);
                    if (w > 0 && h > 0) area += w*h;
                }
                if (!area) continue;
                auto match = std::find_if(scales.begin(),scales.end(),[&](const auto &a){return a.view==k;});
                if (match == scales.end()) scales.push_back({k,area});
                else match->coverage += area;
            }
            auto best = std::max_element(scales.begin(),scales.end(),[](const auto &a,const auto &b){
                return a.coverage < b.coverage;
            });
            if (best != scales.end())
                for (const auto &item : cache_)
                    if (item.image && item.key.view == best->view) previous->push_back(item);
        }
        std::reverse(next.tiles.begin(), next.tiles.end());
        work_ = std::move(next);
        wake_.notify_one();
        return ready;
    }
};
} // namespace cpv::viewport
