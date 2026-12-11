// Test-only independent HEIC encoder and decoder via public libheif API.
#include <libheif/heif.h>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
void ok(heif_error e){if(e.code!=heif_error_Ok)throw std::runtime_error(e.message?e.message:"libheif error");}
int main(int argc,char** argv){try{
    if(argc!=7&&argc!=8)throw std::runtime_error("usage: oracle output w h depth alpha pattern [qp]");
    const int w=std::stoi(argv[2]),h=std::stoi(argv[3]),depth=std::stoi(argv[4]),alpha=std::stoi(argv[5]),pattern=std::stoi(argv[6]);
    if(w<64||h<64||w>512||h>512||w%2||h%2||(depth!=8&&depth!=10)||(alpha!=0&&alpha!=1))throw std::runtime_error("fixture geometry");
    const int qp=argc==8?std::stoi(argv[7]):-1;
    if(argc==8&&(qp<0||qp>51||alpha||pattern<2||pattern>3))throw std::runtime_error("filter fixture configuration");
    ok(heif_init(nullptr));struct Finish{~Finish(){heif_deinit();}} finish;
    using Context=std::unique_ptr<heif_context,decltype(&heif_context_free)>;
    using Image=std::unique_ptr<heif_image,decltype(&heif_image_release)>;
    using Handle=std::unique_ptr<heif_image_handle,decltype(&heif_image_handle_release)>;
    Context ctx(heif_context_alloc(),heif_context_free);
    if(!ctx)throw std::runtime_error("context");
    heif_encoder* enc=nullptr;ok(heif_context_get_encoder_for_format(ctx.get(),heif_compression_HEVC,&enc));
    std::unique_ptr<heif_encoder,decltype(&heif_encoder_release)> encoder(enc,heif_encoder_release);
    ok(heif_encoder_set_lossy_quality(enc,72));
    // Optional encoder tuning; no change to the required codec/format.
    (void)heif_encoder_set_parameter_string(enc,"preset","ultrafast");
    (void)heif_encoder_set_parameter(enc,"x265:pools","none");
    // Explicit test-only CQP and non-lossless encoder mode; failure is fatal.
    // Do not change the previously qualified original fixture generation.
    if(qp>=0){
        ok(heif_encoder_set_lossless(enc,0));
        ok(heif_encoder_set_lossy_quality(enc,30));
        ok(heif_encoder_set_parameter(enc,"x265:qp",std::to_string(qp).c_str()));
        ok(heif_encoder_set_parameter(enc,"x265:aq-mode","0"));
        ok(heif_encoder_set_parameter(enc,"x265:cutree","0"));
        ok(heif_encoder_set_parameter(enc,"x265:deblock","0:0"));
        // x265 CQP normally biases I pictures by -6*log2(ipFactor).
        // Set it explicitly so the requested luma QP is the actual I QP.
        ok(heif_encoder_set_parameter(enc,"x265:ipratio","1.0"));
        if(depth==10){
            // libheif 1.17.6 applies main10-intra and totalFrames=1.
            // x265 3.5 chooses RExt when either intra-only constraint applies.
            // Override both signaling inputs, not the emitted headers.
            // Still supply exactly one picture; no inter frames are generated.
            ok(heif_encoder_set_parameter(enc,"x265:total-frames","2"));
            ok(heif_encoder_set_parameter(enc,"x265:keyint","2"));
            ok(heif_encoder_set_parameter(enc,"x265:min-keyint","1"));
            ok(heif_encoder_set_parameter(enc,"x265:bframes","0"));
            ok(heif_encoder_set_parameter(enc,"x265:rc-lookahead","0"));
            ok(heif_encoder_set_parameter(enc,"x265:open-gop","0"));
            ok(heif_encoder_set_parameter(enc,"x265:scenecut","0"));
        }
    }
    heif_image* im=nullptr;ok(heif_image_create(w,h,heif_colorspace_YCbCr,heif_chroma_420,&im));
    Image image(im,heif_image_release);
    for(int k=0;k<3+alpha;++k){
        const auto ch=k==0?heif_channel_Y:k==1?heif_channel_Cb:k==2?heif_channel_Cr:heif_channel_Alpha;
        const int pw=(k==1||k==2)?w/2:w,ph=(k==1||k==2)?h/2:h;
        ok(heif_image_add_plane(im,ch,pw,ph,depth));
        int stride=0;auto* dst=heif_image_get_plane(im,ch,&stride);
        if(!dst||stride<pw*(depth>8?2:1))throw std::runtime_error("plane");
        for(int y=0;y<ph;++y)for(int x=0;x<pw;++x){
            // The added patterns have gentle discontinuities and low-amplitude
            // texture rather than only sharp edges (which deblock must preserve).
            unsigned value;
            if(qp<0)value=(x*(pattern?19:3)+y*(pattern?7:5)+k*67+((x^y)&15)*pattern)&((1<<depth)-1);
            else{
                int v=72+k*35;
                if(pattern==2)v+=(x/8%4)*5+(y/8%4)*4+(x+y)%5;
                else v+=(x/16%3)*11+(y/16%3)*7+(x*3+y*5+x*y%11)%13;
                value=static_cast<unsigned>(v)<<(depth-8);
            }
            const auto v=static_cast<std::uint16_t>(value);
            auto* p=dst+y*stride+x*(depth>8?2:1);
            if(depth==8)*p=static_cast<std::uint8_t>(v);else std::memcpy(p,&v,2);
        }
    }
    heif_image_handle* encoded=nullptr;ok(heif_context_encode_image(ctx.get(),im,enc,nullptr,&encoded));
    Handle eh(encoded,heif_image_handle_release);ok(heif_context_write_to_file(ctx.get(),argv[1]));
    Context read(heif_context_alloc(),heif_context_free);
    if(!read)throw std::runtime_error("read context");
    ok(heif_context_read_from_file(read.get(),argv[1],nullptr));
    heif_item_id id=0;ok(heif_context_get_primary_image_ID(read.get(),&id));
    heif_image_handle* handle=nullptr;ok(heif_context_get_primary_image_handle(read.get(),&handle));
    Handle rh(handle,heif_image_handle_release);
    if(heif_image_handle_get_width(handle)!=w||heif_image_handle_get_height(handle)!=h||
       heif_image_handle_get_luma_bits_per_pixel(handle)!=depth||bool(heif_image_handle_has_alpha_channel(handle))!=bool(alpha))
        throw std::runtime_error("reference profile mismatch");
    heif_image* decoded=nullptr;
    ok(heif_decode_image(handle,&decoded,heif_colorspace_YCbCr,heif_chroma_420,nullptr));
    Image di(decoded,heif_image_release);
    if(heif_image_get_width(decoded,heif_channel_Y)!=w||heif_image_get_height(decoded,heif_channel_Y)!=h)
        throw std::runtime_error("reference decoded geometry");
    std::cout<<id<<' '<<heif_image_handle_get_ispe_width(handle)<<' '<<heif_image_handle_get_ispe_height(handle)<<' '
        <<heif_image_handle_get_luma_bits_per_pixel(handle)<<' '<<heif_image_handle_get_chroma_bits_per_pixel(handle)<<' '
        <<heif_image_handle_has_alpha_channel(handle)<<'\n';
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
