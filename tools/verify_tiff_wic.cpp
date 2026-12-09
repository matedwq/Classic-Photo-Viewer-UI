// Independent Windows TIFF decode oracle, test only.
#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#include "tiff.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
using Microsoft::WRL::ComPtr;
namespace fs=std::filesystem;
void hr(HRESULT x){if(FAILED(x))throw std::runtime_error("WIC HRESULT "+std::to_string(static_cast<unsigned long>(x)));}
struct ComScope{ComScope(){hr(CoInitializeEx(nullptr,COINIT_MULTITHREADED));}~ComScope(){CoUninitialize();}};
int wmain(int argc,wchar_t** argv){try{
    if(argc!=2)throw std::runtime_error("usage: cpv_verify_tiff_wic directory");
    ComScope com;ComPtr<IWICImagingFactory> f;
    hr(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(f.GetAddressOf())));
    fs::path dir(argv[1]);unsigned count=0;
    std::ofstream report(dir/"wic.tsv");if(!report)throw std::runtime_error("report");
    report<<"file\twidth\theight\tresult\n";
    for(auto& entry:fs::directory_iterator(dir)){
        auto path=entry.path();if(!entry.is_regular_file()||path.extension()!=L".tif")continue;
        std::ifstream in(path,std::ios::binary);if(!in)throw std::runtime_error("fixture read");
        std::vector<std::uint8_t> b(std::istreambuf_iterator<char>(in),{});
        auto actual=cpv::decode_tiff(b);
        ComPtr<IWICBitmapDecoder> d;hr(f->CreateDecoderFromFilename(path.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnLoad,d.GetAddressOf()));
        ComPtr<IWICBitmapFrameDecode> frame;hr(d->GetFrame(0,frame.GetAddressOf()));
        UINT w=0,h=0;hr(frame->GetSize(&w,&h));
        if(w!=actual.width||h!=actual.height)throw std::runtime_error("WIC dimensions");
        ComPtr<IWICFormatConverter> cv;hr(f->CreateFormatConverter(cv.GetAddressOf()));
        hr(cv->Initialize(frame.Get(),GUID_WICPixelFormat32bppBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom));
        std::vector<std::uint8_t> expected(actual.pixels.size());hr(cv->CopyPixels(nullptr,w*4,static_cast<UINT>(expected.size()),expected.data()));
        const bool ok=expected==actual.pixels;
        report<<path.filename().string()<<'\t'<<w<<'\t'<<h<<'\t'<<(ok?"PASS":"FAIL")<<std::endl;
        std::cout<<"TIFF WIC "<<path.filename().string()<<": "<<(ok?"PASS":"FAIL")<<std::endl;
        if(!ok)throw std::runtime_error("TIFF WIC exact mismatch");
        ++count;
    }
    if(count!=6)throw std::runtime_error("expected six TIFF fixtures");
    std::cout<<"Independent WIC TIFF: 6/6 exact PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
