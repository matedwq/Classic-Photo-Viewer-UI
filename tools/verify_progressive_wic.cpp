// Test-only WIC oracle for independently encoded SOF0/SOF2 pairs.
#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#include "jpeg.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <string_view>
#include <algorithm>
#include <cmath>
using Microsoft::WRL::ComPtr;
namespace fs=std::filesystem;
void hr(HRESULT h){if(FAILED(h))throw std::runtime_error("WIC HRESULT "+std::to_string(static_cast<unsigned long>(h)));}
struct ComScope{ComScope(){hr(CoInitializeEx(nullptr,COINIT_MULTITHREADED));}~ComScope(){CoUninitialize();}};
cpv::Image wic(IWICImagingFactory* f,const fs::path& p){
    ComPtr<IWICBitmapDecoder> d;hr(f->CreateDecoderFromFilename(p.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnLoad,d.GetAddressOf()));
    ComPtr<IWICBitmapFrameDecode> frame;hr(d->GetFrame(0,frame.GetAddressOf()));
    UINT w=0,h=0;hr(frame->GetSize(&w,&h));
    if(!w||!h||std::uint64_t(w)*h>256u*1024u*1024u/4)throw std::runtime_error("oracle dimensions");
    ComPtr<IWICFormatConverter> cv;hr(f->CreateFormatConverter(cv.GetAddressOf()));
    hr(cv->Initialize(frame.Get(),GUID_WICPixelFormat32bppBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom));
    cpv::Image out{w,h,std::vector<std::uint8_t>(std::size_t(w)*h*4)};
    hr(cv->CopyPixels(nullptr,w*4,static_cast<UINT>(out.pixels.size()),out.pixels.data()));return out;
}
std::vector<std::uint8_t> read(const fs::path& p){
    std::ifstream in(p,std::ios::binary);if(!in)throw std::runtime_error("fixture open");
    return {std::istreambuf_iterator<char>(in),std::istreambuf_iterator<char>()};
}
int wmain(int argc,wchar_t** argv){try{
    if(argc<2||argc>3)throw std::runtime_error("usage: cpv_verify_progressive_wic fixture-directory [multiscan]");
    const std::wstring_view mode=argc==3?argv[2]:L"progressive";
    const bool extended=mode==L"extended",multi=mode==L"multiscan"||extended;
    if(!multi&&mode!=L"progressive")throw std::runtime_error("invalid oracle mode");
    const unsigned count=multi?3:4;
    ComScope scope;ComPtr<IWICImagingFactory> factory;
    hr(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(factory.GetAddressOf())));
    fs::path dir(argv[1]);std::ofstream report(dir/(extended?"extended-wic.tsv":multi?"multiscan-wic.tsv":"progressive-wic.tsv"));
    if(!report)throw std::runtime_error("report open");
    report<<"pair\twidth\theight\tmax_error\tmean_error\toracle_pair_exact\tnative_pair_exact\tabsolute_gate\tresult\n";
    unsigned passed=0;
    for(unsigned i=0;i<count;++i){
        auto base=dir/(std::to_string(i)+"-baseline.jpg"),prog=dir/(std::to_string(i)+(extended?"-extended.jpg":multi?"-multiscan.jpg":"-progressive.jpg"));
        auto a=cpv::decode_jpeg(read(base)),b=cpv::decode_jpeg(read(prog));
        auto x=wic(factory.Get(),base),y=wic(factory.Get(),prog);
        if(a.width!=b.width||a.height!=b.height||x.width!=a.width||x.height!=a.height||y.width!=a.width||y.height!=a.height||a.pixels.size()!=x.pixels.size()||b.pixels.size()!=y.pixels.size())
            throw std::runtime_error("dimension mismatch");
        bool nativeExact=a.pixels==b.pixels,oracleExact=x.pixels==y.pixels;
        unsigned maximum=0;std::uint64_t sum=0;
        for(std::size_t k=0;k<b.pixels.size();++k){
            if(k%4==3){if(b.pixels[k]!=255||y.pixels[k]!=255)throw std::runtime_error("alpha");continue;}
            auto error=static_cast<unsigned>(std::abs(int(b.pixels[k])-int(y.pixels[k])));maximum=std::max(maximum,error);sum+=error;
        }
        double mean=double(sum)/(std::uint64_t(b.width)*b.height*3);
        // Noisy 420 is a diagnostic of differing chroma kernels, not an
        // absolute color fidelity gate; both independent decoders must still
        // produce exactly the same pixels across coding modes.
        bool diagnostic=!multi&&i==1;
        bool absolute=diagnostic?true:((multi?i>0:i==3)?maximum<=18&&mean<=4:maximum<=4&&mean<=1);
        bool ok=nativeExact&&oracleExact&&absolute;
        std::cout<<(extended?"Extended WIC pair ":multi?"Multiscan WIC pair ":"Progressive WIC pair ")<<i<<": "<<b.width<<"x"<<b.height<<" max="<<maximum<<" mean="<<mean<<" WIC pair exact="<<oracleExact<<" native pair exact="<<nativeExact<<" absolute gate="<<(diagnostic?"diagnostic":absolute?"PASS":"FAIL")<<" "<<(ok?"PASS":"FAIL")<<"\n";
        report<<i<<'\t'<<b.width<<'\t'<<b.height<<'\t'<<maximum<<'\t'<<mean<<'\t'<<oracleExact<<'\t'<<nativeExact<<'\t'<<(diagnostic?"diagnostic":absolute?"PASS":"FAIL")<<'\t'<<(ok?"PASS":"FAIL")<<'\n';report.flush();
        passed+=ok;
    }
    std::cout<<"Independent WIC "<<(extended?"extended":multi?"multiscan":"progressive")<<" JPEG: "<<passed<<"/"<<count<<" PASS\n";return passed==count?0:2;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
