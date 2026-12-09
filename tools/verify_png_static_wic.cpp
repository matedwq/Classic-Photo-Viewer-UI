// Independent decoder oracle for generated static PNGs (test only).
#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#include "png.hpp"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <vector>
#include <cmath>
using Microsoft::WRL::ComPtr;
namespace fs=std::filesystem;
void hr(HRESULT x){if(FAILED(x))throw std::runtime_error("WIC HRESULT "+std::to_string(static_cast<unsigned long>(x)));}
struct ComScope{ComScope(){hr(CoInitializeEx(nullptr,COINIT_MULTITHREADED));}~ComScope(){CoUninitialize();}};
int wmain(int argc,wchar_t** argv){try{
    if(argc!=2)throw std::runtime_error("usage: cpv_verify_png_static_wic directory");
    ComScope com;ComPtr<IWICImagingFactory> f;
    hr(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(f.GetAddressOf())));
    fs::path dir(argv[1]);std::vector<fs::path> paths;
    for(auto& e:fs::directory_iterator(dir))if(e.is_regular_file()&&e.path().extension()==L".png")paths.push_back(e.path());
    std::sort(paths.begin(),paths.end());
    if(paths.size()!=52)throw std::runtime_error("expected 52 PNG fixtures");
    std::ofstream report(dir/"wic.tsv");if(!report)throw std::runtime_error("report");
    report<<"file\twidth\theight\tmax_visible_rgb\tmax_alpha\ttransparent_rgb_max\tresult\n";
    unsigned passed=0;
    for(auto& path:paths){
        std::ifstream in(path,std::ios::binary);if(!in)throw std::runtime_error("fixture read");
        std::vector<std::uint8_t> b(std::istreambuf_iterator<char>(in),{});
        if(b.size()<33)throw std::runtime_error("fixture header");
        auto actual=cpv::decode_png(b);
        ComPtr<IWICBitmapDecoder> d;hr(f->CreateDecoderFromFilename(path.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnLoad,d.GetAddressOf()));
        ComPtr<IWICBitmapFrameDecode> frame;hr(d->GetFrame(0,frame.GetAddressOf()));
        UINT w=0,h=0;hr(frame->GetSize(&w,&h));
        if(w!=actual.width||h!=actual.height)throw std::runtime_error("WIC dimensions");
        ComPtr<IWICFormatConverter> cv;hr(f->CreateFormatConverter(cv.GetAddressOf()));
        hr(cv->Initialize(frame.Get(),GUID_WICPixelFormat32bppBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom));
        std::vector<std::uint8_t> expected(actual.pixels.size());hr(cv->CopyPixels(nullptr,w*4,static_cast<UINT>(expected.size()),expected.data()));
        unsigned rgb=0,alpha=0,hidden=0;
        for(std::size_t i=0;i<expected.size();i+=4){
            alpha=std::max(alpha,static_cast<unsigned>(std::abs(int(expected[i+3])-int(actual.pixels[i+3]))));
            for(unsigned k=0;k<3;++k){
                auto e=static_cast<unsigned>(std::abs(int(expected[i+k])-int(actual.pixels[i+k])));
                if(expected[i+3]==0&&actual.pixels[i+3]==0)hidden=std::max(hidden,e);
                else rgb=std::max(rgb,e);
            }
        }
        // WIC may truncate instead of round 16-bit samples. Fully transparent
        // RGB can be normalized by an independent decoder; native exact
        // hidden-channel values remain mandatory in the analytical oracle.
        const unsigned limit=b[24]==16?1u:0u;
        bool ok=rgb<=limit&&alpha<=limit;
        std::cout<<"Static PNG WIC "<<path.filename().string()<<" "<<w<<"x"<<h<<" RGB max="<<rgb<<" alpha max="<<alpha<<" hidden max="<<hidden<<" "<<(ok?"PASS":"FAIL")<<"\n";
        report<<path.filename().string()<<'\t'<<w<<'\t'<<h<<'\t'<<rgb<<'\t'<<alpha<<'\t'<<hidden<<'\t'<<(ok?"PASS":"FAIL")<<'\n';report.flush();
        passed+=ok;
    }
    std::cout<<"Independent WIC static PNG: "<<passed<<"/52 PASS\n";return passed==52?0:2;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
