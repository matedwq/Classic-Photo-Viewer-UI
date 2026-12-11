// Test-only full-container decode using independent libheif/libde265.
#include <libheif/heif.h>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
void check(heif_error e){
    if(e.code!=heif_error_Ok)throw std::runtime_error(e.message?e.message:"libheif");
}
int main(int argc,char**argv){try{
    if(argc!=3)throw std::runtime_error("usage: oracle file rgba|planes|raw");
    const std::string mode=argv[2];
    if(mode!="rgba"&&mode!="planes"&&mode!="raw")throw std::runtime_error("mode");
    check(heif_init(nullptr));struct Finish{~Finish(){heif_deinit();}} finish;
    std::unique_ptr<heif_context,decltype(&heif_context_free)> ctx(heif_context_alloc(),heif_context_free);
    if(!ctx)throw std::runtime_error("context");
    check(heif_context_read_from_file(ctx.get(),argv[1],nullptr));
    heif_image_handle* h=nullptr;check(heif_context_get_primary_image_handle(ctx.get(),&h));
    std::unique_ptr<heif_image_handle,decltype(&heif_image_handle_release)> handle(h,heif_image_handle_release);
    const int w=heif_image_handle_get_width(h),height=heif_image_handle_get_height(h);
    if(w<=0||height<=0||w>2048||height>2048)throw std::runtime_error("test geometry");
    const bool alpha=heif_image_handle_has_alpha_channel(h);
    std::unique_ptr<heif_decoding_options,decltype(&heif_decoding_options_free)> opts(heif_decoding_options_alloc(),heif_decoding_options_free);
    if(!opts)throw std::runtime_error("options");
    opts->ignore_transformations=mode!="rgba";
    heif_image* im=nullptr;
    check(heif_decode_image(h,&im,mode=="rgba"?heif_colorspace_RGB:(mode=="raw"?heif_colorspace_undefined:heif_colorspace_YCbCr),
          mode=="rgba"?heif_chroma_interleaved_RGBA:(mode=="raw"?heif_chroma_undefined:heif_chroma_420),opts.get()));
    std::unique_ptr<heif_image,decltype(&heif_image_release)> image(im,heif_image_release);
    if(mode=="rgba"){
        int stride=0;auto p=heif_image_get_plane_readonly(im,heif_channel_interleaved,&stride);
        int iw=heif_image_get_width(im,heif_channel_interleaved),ih=heif_image_get_height(im,heif_channel_interleaved);
        if(!p||iw!=w||ih!=height||stride<4*w)throw std::runtime_error("RGBA geometry");
        std::cout<<w<<' '<<height<<' '<<alpha;
        for(int y=0;y<height;++y)for(int x=0;x<w;++x){
            auto q=p+y*stride+4*x;std::cout<<' '<<unsigned(q[2])<<' '<<unsigned(q[1])<<' '<<unsigned(q[0])<<' '<<unsigned(q[3]);
        }
        std::cout<<'\n';
    }else{
        if(heif_image_get_colorspace(im)!=heif_colorspace_YCbCr||heif_image_get_chroma_format(im)!=heif_chroma_420)throw std::runtime_error("reference native format is not YCbCr420: colorspace="+std::to_string(heif_image_get_colorspace(im))+" chroma="+std::to_string(heif_image_get_chroma_format(im)));
        const heif_channel channels[]={heif_channel_Y,heif_channel_Cb,heif_channel_Cr,heif_channel_Alpha};
        for(int c=0;c<4;++c){
            if(c==3&&!alpha)continue;
            auto ch=channels[c];int stride=0;auto p=heif_image_get_plane_readonly(im,ch,&stride);
            int pw=heif_image_get_width(im,ch),ph=heif_image_get_height(im,ch);
            int bits=heif_image_get_bits_per_pixel_range(im,ch),storage=heif_image_get_bits_per_pixel(im,ch);
            if(!p||pw<=0||ph<=0||pw>2048||ph>2048||(bits!=8&&bits!=10)||(storage!=8&&storage!=16)||bits>storage||stride<pw*(storage/8))
                throw std::runtime_error("plane geometry/depth");
            std::cout<<c<<' '<<pw<<' '<<ph<<' '<<bits;
            for(int y=0;y<ph;++y)for(int x=0;x<pw;++x){
                auto q=p+y*stride+x*(storage/8);std::uint16_t v=*q;
                if(storage==16)std::memcpy(&v,q,2);
                if(v>=(1u<<bits))throw std::runtime_error("sample range");
                std::cout<<' '<<v;
            }
            std::cout<<'\n';
        }
    }
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
