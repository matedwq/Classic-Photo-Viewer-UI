// Independent WIC oracle; never linked into viewer.
#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#include "embedded_graphics.hpp"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
using Microsoft::WRL::ComPtr;
namespace fs=std::filesystem;
void hr(HRESULT code){if(FAILED(code))throw std::runtime_error("WIC error "+std::to_string(static_cast<unsigned long>(code)));}
struct ComScope{ComScope(){hr(CoInitializeEx(nullptr,COINIT_MULTITHREADED));}~ComScope(){CoUninitialize();}};
int wmain(int argc,wchar_t** argv){try{
    if(argc!=2)throw std::runtime_error("usage: cpv_verify_png_pixels <capture directory>");
    ComScope com;ComPtr<IWICImagingFactory> factory;
    hr(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(factory.GetAddressOf())));
    const fs::path dir(argv[1]);
    std::size_t count=cpv::embedded_graphics_count(),pixels=0,channels=0;
    if(count!=119)throw std::runtime_error("unexpected corpus count");
    for(std::size_t i=0;i<count;++i){
        auto path=dir/("graphics_"+std::to_string(i)+".png");
        std::ifstream f(path,std::ios::binary);if(!f)throw std::runtime_error("missing original PNG");
        std::vector<std::uint8_t> source(std::istreambuf_iterator<char>(f),{});
        auto bytes=cpv::embedded_graphics_bytes(i);
        if(source.size()!=bytes.size()||!std::equal(source.begin(),source.end(),bytes.begin()))throw std::runtime_error("embedded PNG bytes differ");
        auto actual=cpv::embedded_graphics_image(i);
        ComPtr<IWICBitmapDecoder> decoder;hr(factory->CreateDecoderFromFilename(path.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnLoad,decoder.GetAddressOf()));
        ComPtr<IWICBitmapFrameDecode> frame;hr(decoder->GetFrame(0,frame.GetAddressOf()));
        UINT w=0,h=0;hr(frame->GetSize(&w,&h));
        if(w!=actual.width||h!=actual.height)throw std::runtime_error("pixel dimensions differ");
        ComPtr<IWICFormatConverter> converter;hr(factory->CreateFormatConverter(converter.GetAddressOf()));
        hr(converter->Initialize(frame.Get(),GUID_WICPixelFormat32bppBGRA,WICBitmapDitherTypeNone,nullptr,0.0,WICBitmapPaletteTypeCustom));
        std::vector<std::uint8_t> expected(actual.pixels.size());
        hr(converter->CopyPixels(nullptr,w*4,static_cast<UINT>(expected.size()),expected.data()));
        if(expected!=actual.pixels){
            auto diff=std::mismatch(expected.begin(),expected.end(),actual.pixels.begin());
            std::cerr<<"Pixel mismatch graphics_"<<i<<" offset="<<(diff.first-expected.begin())<<" oracle="<<unsigned(*diff.first)<<" native="<<unsigned(*diff.second)<<"\n";
            return 2;
        }
        pixels+=std::size_t(w)*h;channels+=expected.size();
        std::cout<<"Original PNG pixels graphics_"<<i<<" "<<w<<"x"<<h<<" BGRA exact PASS\n";
    }
    std::cout<<"Independent WIC straight BGRA pixel comparison: "<<count<<"/"<<count<<" PASS; pixels="<<pixels<<" channels="<<channels<<"\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
