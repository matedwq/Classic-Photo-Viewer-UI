// Independent WIC encoder and decoder oracle, test-only executable.
#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <propidl.h>
#include "jpeg.hpp"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <string_view>
#include <array>
#include <cmath>
using Microsoft::WRL::ComPtr;
namespace fs=std::filesystem;
void hr(HRESULT code){if(FAILED(code))throw std::runtime_error("WIC JPEG error "+std::to_string(static_cast<unsigned long>(code)));}
struct ComScope{ComScope(){hr(CoInitializeEx(nullptr,COINIT_MULTITHREADED));}~ComScope(){CoUninitialize();}};
struct Case{unsigned w,h,sub;float quality;bool gray,noise;};
void property(IPropertyBag2* bag,const wchar_t* name,VARIANT value){
    PROPBAG2 p{};p.pstrName=const_cast<wchar_t*>(name);hr(bag->Write(1,&p,&value));
}
unsigned sampling(const std::vector<std::uint8_t>& b,unsigned components){
    std::size_t i=2;
    while(i+4<=b.size()){
        if(b[i++]!=255)throw std::runtime_error("invalid generated marker");
        auto m=b[i++];auto len=unsigned(b[i])*256+b[i+1];
        if(len<2||len>b.size()-i)throw std::runtime_error("invalid generated segment");
        if(m==0xc0){
            if(len<11||b[i+7]!=components)throw std::runtime_error("unexpected generated SOF");
            return b[i+9];
        }
        i+=len;
    }
    throw std::runtime_error("missing generated SOF0");
}
int wmain(int argc,wchar_t** argv){try{
    if(argc<2||argc>3)throw std::runtime_error("usage: cpv_verify_jpeg_wic <directory> [large]");
    const bool large=argc==3;
    if(large&&std::wstring_view(argv[2])!=L"large")throw std::runtime_error("invalid WIC mode");
    ComScope com;ComPtr<IWICImagingFactory> factory;
    hr(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(factory.GetAddressOf())));
    fs::path dir(argv[1]);fs::create_directories(dir);
    std::ofstream report(dir/"report.tsv");if(!report)throw std::runtime_error("report open");
    report<<"case\twidth\theight\tsampling\tmax\tmean\tmax_limit\tmean_limit\tresult\n";
    // Smooth chroma for subsampled WIC cases: WIC interpolation kernel may
    // differ from centered bilinear. Textured 4:4:4 isolates entropy/IDCT/color.
    constexpr Case cases[]={{1,1,3,.9f,true,false},{37,25,3,.35f,true,true},{81,67,3,.95f,true,true},
        {31,29,3,.95f,false,true},{64,48,3,.4f,false,true},{129,97,3,.85f,false,false},
        {33,19,2,.9f,false,false},{65,49,2,.5f,false,false},{31,33,1,.95f,false,false},
        {97,73,1,.75f,false,false},{1,19,1,.85f,false,false},{19,1,1,.85f,false,false}};
    constexpr Case largeCases[]={{1025,769,3,.90f,true,true},{1921,1081,3,.95f,false,true},
        {2561,1441,2,.90f,false,false},{4033,3025,1,.92f,false,false}};
    const std::span<const Case> selected=large?std::span<const Case>(largeCases):std::span<const Case>(cases);
    unsigned passed=0,index=0;
    std::uint32_t random=20261209u;
    auto next=[&](){random=random*1664525u+1013904223u;return static_cast<std::uint8_t>(random>>24);};
    for(const auto& c:selected){
        const unsigned bpp=c.gray?1:3;
        std::vector<std::uint8_t> pixels(std::size_t(c.w)*c.h*bpp);
        for(unsigned y=0;y<c.h;++y)for(unsigned x=0;x<c.w;++x){
            auto* d=pixels.data()+(std::size_t(y)*c.w+x)*bpp;
            if(c.noise){for(unsigned k=0;k<bpp;++k)d[k]=next();}
            else if(c.gray)d[0]=73;
            else{
                d[2]=static_cast<std::uint8_t>(40+120*x/std::max(1u,c.w-1));
                d[1]=static_cast<std::uint8_t>(50+140*y/std::max(1u,c.h-1));
                d[0]=static_cast<std::uint8_t>(180-60*x/std::max(1u,c.w-1));
            }
        }
        auto path=dir/(std::to_string(index)+".jpg");
        {
            ComPtr<IWICStream> stream;hr(factory->CreateStream(stream.GetAddressOf()));
            hr(stream->InitializeFromFilename(path.c_str(),GENERIC_WRITE));
            ComPtr<IWICBitmapEncoder> encoder;hr(factory->CreateEncoder(GUID_ContainerFormatJpeg,nullptr,encoder.GetAddressOf()));
            hr(encoder->Initialize(stream.Get(),WICBitmapEncoderNoCache));
            ComPtr<IWICBitmapFrameEncode> frame;ComPtr<IPropertyBag2> bag;
            hr(encoder->CreateNewFrame(frame.GetAddressOf(),bag.GetAddressOf()));
            VARIANT quality{};quality.vt=VT_R4;quality.fltVal=c.quality;property(bag.Get(),L"ImageQuality",quality);
            if(!c.gray){VARIANT sub{};sub.vt=VT_UI1;sub.bVal=static_cast<BYTE>(c.sub);property(bag.Get(),L"JpegYCrCbSubsampling",sub);}
            hr(frame->Initialize(bag.Get()));hr(frame->SetSize(c.w,c.h));
            GUID format=c.gray?GUID_WICPixelFormat8bppGray:GUID_WICPixelFormat24bppBGR;
            const GUID wanted=format;
            hr(frame->SetPixelFormat(&format));if(!IsEqualGUID(format,wanted))throw std::runtime_error("WIC changed encode format");
            hr(frame->WritePixels(c.h,c.w*bpp,static_cast<UINT>(pixels.size()),pixels.data()));
            hr(frame->Commit());hr(encoder->Commit());
        }
        std::ifstream f(path,std::ios::binary);if(!f)throw std::runtime_error("read WIC JPEG");
        std::vector<std::uint8_t> bytes(std::istreambuf_iterator<char>(f),{});f.close();
        auto actual=cpv::decode_jpeg(bytes);
        unsigned samp=sampling(bytes,c.gray?1:3),wanted=c.gray||c.sub==3?0x11:c.sub==2?0x21:0x22;
        if(samp!=wanted)throw std::runtime_error("WIC did not generate requested sampling: "+std::to_string(samp));
        ComPtr<IWICBitmapDecoder> dec;
        hr(factory->CreateDecoderFromFilename(path.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnLoad,dec.GetAddressOf()));
        ComPtr<IWICBitmapFrameDecode> frame;hr(dec->GetFrame(0,frame.GetAddressOf()));
        UINT w=0,h=0;hr(frame->GetSize(&w,&h));
        if(w!=c.w||h!=c.h||actual.width!=w||actual.height!=h||actual.pixels.size()!=std::size_t(w)*h*4)throw std::runtime_error("JPEG dimensions");
        ComPtr<IWICFormatConverter> conv;hr(factory->CreateFormatConverter(conv.GetAddressOf()));
        hr(conv->Initialize(frame.Get(),GUID_WICPixelFormat32bppBGRA,WICBitmapDitherTypeNone,nullptr,0.0,WICBitmapPaletteTypeCustom));
        std::vector<std::uint8_t> expected(actual.pixels.size());
        hr(conv->CopyPixels(nullptr,w*4,static_cast<UINT>(expected.size()),expected.data()));
        unsigned maximum=0;std::uint64_t sum=0;
        for(std::size_t i=0;i<expected.size();++i){
            if(i%4==3){if(actual.pixels[i]!=255||expected[i]!=255)throw std::runtime_error("JPEG alpha");continue;}
            auto error=static_cast<unsigned>(std::abs(int(actual.pixels[i])-int(expected[i])));
            maximum=std::max(maximum,error);sum+=error;
        }
        double mean=double(sum)/(std::uint64_t(w)*h*3);
        // Different chroma kernels can diverge at the edge of a small image.
        // Fixed preliminary gates, recorded before CI; no auto-adjustment.
        const unsigned limit=c.gray||c.sub==3?4u:18u;
        const double meanLimit=c.gray||c.sub==3?1.0:4.0;
        bool ok=maximum<=limit&&mean<=meanLimit;
        std::cout<<"WIC JPEG "<<index<<" "<<w<<"x"<<h<<" sampling="<<samp<<" max="<<maximum<<" mean="<<mean<<" "<<(ok?"PASS":"FAIL")<<"\n";
        report<<index++<<'\t'<<w<<'\t'<<h<<'\t'<<samp<<'\t'<<maximum<<'\t'<<mean<<'\t'<<limit<<'\t'<<meanLimit<<'\t'<<(ok?"PASS":"FAIL")<<'\n';report.flush();
        if(ok)++passed;
    }
    std::cout<<(large?"Independent WIC large JPEG oracle: ":"Independent WIC JPEG oracle: ")<<passed<<"/"<<index<<" PASS\n";
    return passed==index?0:2;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
