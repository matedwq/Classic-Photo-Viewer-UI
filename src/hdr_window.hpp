#pragma once
#include "color_precision.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <d3d11.h>
#include <dxgi1_6.h>
#include <memory>
#include <vector>
#include <wrl/client.h>

// Optional presentation only. Image decoding and conversion to linear
// sRGB are complete before this window is created.
namespace cpv::hdr_window {
using Microsoft::WRL::ComPtr;
// Query only when HDR output is requested. Follow the main window to
// the correct monitor, even when the desktop spans multiple adapters.
inline float headroom(HWND owner) {
    static HMODULE library=LoadLibraryExW(L"dxgi.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(!library)return 0;
    auto create=reinterpret_cast<decltype(&CreateDXGIFactory1)>(GetProcAddress(library,"CreateDXGIFactory1"));
    ComPtr<IDXGIFactory1> factory;
    if(!create||FAILED(create(IID_PPV_ARGS(&factory))))return 0;
    auto screen=MonitorFromWindow(owner,MONITOR_DEFAULTTONEAREST);
    for(UINT i=0;;++i){
        ComPtr<IDXGIAdapter1> adapter;
        if(FAILED(factory->EnumAdapters1(i,&adapter)))break;
        for(UINT n=0;;++n){
            ComPtr<IDXGIOutput> output;
            if(FAILED(adapter->EnumOutputs(n,&output)))break;
            ComPtr<IDXGIOutput6> display;
            DXGI_OUTPUT_DESC1 info{};
            if(SUCCEEDED(output.As(&display))&&SUCCEEDED(display->GetDesc1(&info))&&
               info.Monitor==screen&&info.MaxLuminance>80.f)
                return std::min(info.MaxLuminance/80.f,125.f);
        }
    }
    return 0;
}
struct Surface {
    ComPtr<IDXGISwapChain3> chain;
    bool init(HWND window, unsigned width, unsigned height, const std::vector<float> &pixels) {
        // Loading from System32 keeps the SDR path available without DXGI 1.6.
        static HMODULE library = LoadLibraryExW(L"d3d11.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (!library)
            return false;
        auto create =
            reinterpret_cast<decltype(&D3D11CreateDevice)>(GetProcAddress(library, "D3D11CreateDevice"));
        ComPtr<ID3D11Device> device;
        ComPtr<ID3D11DeviceContext> context;
        if (!create || FAILED(create(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0,
                                     D3D11_SDK_VERSION, &device, nullptr, &context)))
            return false;
        ComPtr<IDXGIDevice> dx;
        ComPtr<IDXGIAdapter> adapter;
        ComPtr<IDXGIFactory2> factory;
        if (FAILED(device.As(&dx)) || FAILED(dx->GetAdapter(&adapter)) ||
            FAILED(adapter->GetParent(IID_PPV_ARGS(&factory))))
            return false;
        DXGI_SWAP_CHAIN_DESC1 desc{};
        desc.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
        desc.SampleDesc.Count = 1;
        desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        desc.BufferCount = 2;
        desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
        desc.AlphaMode = DXGI_ALPHA_MODE_IGNORE;
        ComPtr<IDXGISwapChain1> swap;
        if (FAILED(factory->CreateSwapChainForHwnd(device.Get(), window, &desc, nullptr, nullptr, &swap)) ||
            FAILED(swap.As(&chain)))
            return false;
        ComPtr<IDXGIOutput> output;
        ComPtr<IDXGIOutput6> advanced;
        DXGI_OUTPUT_DESC1 monitor{};
        if (FAILED(chain->GetContainingOutput(&output)) || FAILED(output.As(&advanced)) ||
            FAILED(advanced->GetDesc1(&monitor)) ||
            monitor.ColorSpace != DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020)
            return false;
        UINT support{};
        constexpr auto space = DXGI_COLOR_SPACE_RGB_FULL_G10_NONE_P709;
        if (FAILED(chain->CheckColorSpaceSupport(space, &support)) ||
            !(support & DXGI_SWAP_CHAIN_COLOR_SPACE_SUPPORT_FLAG_PRESENT) ||
            FAILED(chain->SetColorSpace1(space)))
            return false;
        ComPtr<ID3D11Texture2D> buffer;
        if (FAILED(chain->GetBuffer(0, IID_PPV_ARGS(&buffer))))
            return false;
        D3D11_TEXTURE2D_DESC size{};
        buffer->GetDesc(&size);
        if (!size.Width || !size.Height || std::size_t(size.Width) * size.Height > 36ull * 1024 * 1024 ||
            pixels.size() != 4ull * width * height)
            return false;
        std::vector<unsigned short> screen(4ull * size.Width * size.Height);
        double scale = std::min(double(size.Width) / width, double(size.Height) / height);
        unsigned w = std::clamp(unsigned(scale * width + .5), 1u, size.Width),
                 h = std::clamp(unsigned(scale * height + .5), 1u, size.Height);
        // Area integration in linear light for downsampling. Never clip
        // highlights to SDR white. One scRGB unit represents 80 cd/m².
        for (unsigned y = 0; y < h; ++y) {
            double y0 = double(y) * height / h, y1 = double(y + 1) * height / h;
            for (unsigned x = 0; x < w; ++x) {
                double x0 = double(x) * width / w, x1 = double(x + 1) * width / w;
                double rgb[3]{};
                for (unsigned j = unsigned(y0); j < y1 && j < height; ++j) {
                    double dy = std::min(y1, j + 1.) - std::max(y0, double(j));
                    for (unsigned i = unsigned(x0); i < x1 && i < width; ++i) {
                        auto src = pixels.data() + 4ull * (std::size_t(j) * width + i);
                        double weight = dy * (std::min(x1, i + 1.) - std::max(x0, double(i))) * src[3];
                        for (int k = 0; k < 3; ++k)
                            rgb[k] += weight * src[k];
                    }
                }
                auto dst = screen.data() +
                           4ull * ((y + (size.Height - h) / 2) * size.Width + x + (size.Width - w) / 2);
                for (unsigned c = 0; c < 3; ++c)
                    dst[c] = color::scRGB(float(rgb[c] / ((x1 - x0) * (y1 - y0))));
                dst[3] = 0x3c00;
            }
        }
        context->UpdateSubresource(buffer.Get(), 0, nullptr, screen.data(), size.Width * 8, 0);
        ShowWindow(window, SW_SHOW);
        return chain->Present(1, 0) == S_OK;
    }
};
inline LRESULT CALLBACK proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_NCDESTROY) {
        delete reinterpret_cast<Surface *>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
    }
    if (msg == WM_KEYDOWN || msg == WM_LBUTTONDOWN || msg == WM_RBUTTONDOWN || msg == WM_DISPLAYCHANGE ||
        (msg == WM_ACTIVATE && LOWORD(wp) == WA_INACTIVE && IsWindowVisible(hwnd))) {
        PostMessageW(hwnd, WM_CLOSE, 0, 0);
        return 0;
    }
    if (msg == WM_ERASEBKGND)
        return 1;
    return DefWindowProcW(hwnd, msg, wp, lp);
}
inline bool show(HWND owner, unsigned w, unsigned h, const std::vector<float> &linear) {
    WNDCLASSW wc{};
    wc.lpfnWndProc = proc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"ClassicPhotoHDR";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    if (!RegisterClassW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
        return false;
    MONITORINFO m{sizeof(m)};
    if (!GetMonitorInfoW(MonitorFromWindow(owner, MONITOR_DEFAULTTONEAREST), &m))
        return false;
    auto rect = m.rcMonitor;
    auto window = CreateWindowExW(WS_EX_TOOLWINDOW, wc.lpszClassName, L"Classic Photo Viewer HDR", WS_POPUP,
                                  rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top, owner,
                                  nullptr, wc.hInstance, nullptr);
    if (!window)
        return false;
    try {
        auto surface = std::make_unique<Surface>();
        if (surface->init(window, w, h, linear)) {
            SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(surface.release()));
            return true;
        }
    } catch (const std::exception &) {
    }
    DestroyWindow(window);
    return false;
}
} // namespace cpv::hdr_window
