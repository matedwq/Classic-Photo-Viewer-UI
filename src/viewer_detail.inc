// The UI only submits immutable requests and composites completed rectangles.
// A single worker owns the page's embedded-raster cache. It never touches a DC.
constexpr UINT detailReady = WM_APP + 79;

cpv::Image tiffDetail(const std::wstring &path, const cpv::FileSnapshot &snapshot, const cpv::TiffPage &page,
                      cpv::SvgViewport r) {
    auto level = cpv::tiff_level(page, std::max(r.pageWidth, r.pageHeight));
    auto sw = level.orientation >= 5 ? level.height : level.width;
    auto sh = level.orientation >= 5 ? level.width : level.height;
    double sx = double(sw) / r.pageWidth, sy = double(sh) / r.pageHeight;
    auto begin = [](unsigned x, double scale) { return unsigned(std::max(0., std::floor(x * scale) - 2)); };
    unsigned x = begin(r.x, sx), y = begin(r.y, sy);
    auto w = unsigned(std::min(double(sw), std::ceil((r.x + r.width) * sx) + 2)) - x;
    auto h = unsigned(std::min(double(sh), std::ceil((r.y + r.height) * sy) + 2)) - y;
    cpv::TiffRegion read{x, y, w, h};
    if (w > r.width + 4 || h > r.height + 4) {
        read.targetWidth = std::min(w, r.width + 4);
        read.targetHeight = std::min(h, r.height + 4);
    }
    TiffFile file(path);
    file.stop = r.stop;
    file.verify(path, snapshot);
    auto src = cpv::decode_tiff_region(file.input(), level.offset, read);
    file.verify(path, snapshot);
    return cpv::viewport::raster_region(src, r, r.stop, x / sx, y / sy, w / sx, h / sy);
}
void drawDetail(HWND hwnd, HDC dc, RECT view, cpv::zoom_model::Rect photo) {
    if (!currentSnapshot || (!document.vector && !document.scan && !document.reduced()))
        return;
    auto pw = photo.right - photo.left, ph = photo.bottom - photo.top;
    if (pw <= 0 || ph <= 0)
        return;
    if (pw <= int(image.width) && ph <= int(image.height)) {
        if (detailActive) {
            detailQueue.suspend();
            detailActive = false;
        }
        return;
    }
    using namespace cpv::viewport;
    auto x = [&](int pos) { return unsigned(std::clamp(pos - photo.left, 0, pw)); };
    auto y = [&](int pos) { return unsigned(std::clamp(pos - photo.top, 0, ph)); };
    POINT focus{view.right / 2, view.bottom / 2}, cursor{};
    if (GetCursorPos(&cursor) && ScreenToClient(hwnd, &cursor) && PtInRect(&view, cursor))
        focus = cursor;
    View key{detailEpoch, unsigned(document.index), document.turns, unsigned(dpi), unsigned(pw), unsigned(ph), full};
    auto wanted =
        visible(key, x(0), y(0), x(view.right), y(view.bottom), x(focus.x), y(focus.y), document.vector ? 512 : 1024);
    auto page = document.pages.empty() ? cpv::TiffPage{} : document.pages.at(document.index);
    auto render = [path = current, snapshot = *currentSnapshot, vector = document.vector, scan = document.scan,
                   page = std::move(page)](const Tile &cell, std::stop_token stop) {
        auto r = cell.region();
        r.stop = stop;
        auto pixels = vector ? vector_region(*vector, r, stop)
                      : scan ? raster_region(*scan, r, stop)
                             : tiffDetail(path, snapshot, page, r);
        if(stop.stop_requested())return cpv::Image{};
        if (hasTransparency(pixels))
            cpv::pixel_ops::convert(pixels.pixels.data(), pixels.pixels.data(), pixels.pixels.size() / 4,
                                    cell.view.dark ? cpv::pixel_ops::Op::black_canvas
                                                   : cpv::pixel_ops::Op::white_canvas);
        if(stop.stop_requested())return cpv::Image{};
        return orient(std::move(pixels), cell.view.turns);
    };
    detailActive = true;
    std::vector<Ready> previous;
    auto ready = detailQueue.request(
        std::move(wanted), std::move(render), [hwnd] { PostMessageW(hwnd, detailReady, 0, 0); }, &previous);
    BITMAPINFO bi{};
    auto &header = bi.bmiHeader;
    header.biSize = sizeof(header);
    header.biPlanes = 1;
    header.biBitCount = 32;
    header.biCompression = BI_RGB;
    for (const auto &tile : previous) {
        const auto &t = tile.key;
        auto mapX = [&](unsigned n) { return photo.left + int((Wide(n) * pw + t.view.width / 2) / t.view.width); };
        auto mapY = [&](unsigned n) { return photo.top + int((Wide(n) * ph + t.view.height / 2) / t.view.height); };
        int x0 = mapX(t.x), x1 = mapX(t.x + t.w), y0 = mapY(t.y), y1 = mapY(t.y + t.h);
        if (x1 <= 0 || y1 <= 0 || x0 >= view.right || y0 >= view.bottom || x0 == x1 || y0 == y1)
            continue;
        header.biWidth = LONG(t.w);
        header.biHeight = -LONG(t.h);
        StretchDIBits(dc, x0, y0, x1 - x0, y1 - y0, 0, 0, t.w, t.h, tile.image->pixels.data(), &bi, DIB_RGB_COLORS,
                      SRCCOPY);
    }
    for (auto &tile : ready) {
        const auto &t = tile.key;
        header.biWidth = LONG(t.w);
        header.biHeight = -LONG(t.h);
        SetDIBitsToDevice(dc, photo.left + int(t.x), photo.top + int(t.y), t.w, t.h, 0, 0, 0, t.h,
                          tile.image->pixels.data(), &bi, DIB_RGB_COLORS);
    }
}
