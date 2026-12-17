// Test-only encoder and independent reference output. Not a CMake target.
#include <jxl/encode.h>
#include <jxl/decode.h>
#include <cstdint>
#include <iostream>
#include <filesystem>
#include <fstream>
#include <vector>
#include <stdexcept>
using Data=std::vector<uint8_t>;
void check(bool ok){if(!ok)throw std::runtime_error("Independent JXL fixture failed");}
void save(std::string name,const Data& v){
    std::ofstream out(name,std::ios::binary);out.write(reinterpret_cast<const char*>(v.data()),v.size());check(bool(out));
}
void reference(std::string name,Data& bytes){
    auto dec=JxlDecoderCreate(nullptr);check(dec!=nullptr);
    check(JxlDecoderSubscribeEvents(dec,JXL_DEC_BASIC_INFO|JXL_DEC_FULL_IMAGE)==JXL_DEC_SUCCESS);
    check(JxlDecoderSetInput(dec,bytes.data(),bytes.size())==JXL_DEC_SUCCESS);
    JxlDecoderCloseInput(dec);
    JxlPixelFormat fmt{4,JXL_TYPE_UINT8,JXL_NATIVE_ENDIAN,0};
    JxlBasicInfo info{};
    Data pixels;
    unsigned frames=0;
    for(;;){
        auto st=JxlDecoderProcessInput(dec);
        if(st==JXL_DEC_SUCCESS)break;
        if(st==JXL_DEC_BASIC_INFO){
            check(JxlDecoderGetBasicInfo(dec,&info)==JXL_DEC_SUCCESS);
            pixels.resize(info.xsize*info.ysize*4);
        }else if(st==JXL_DEC_NEED_IMAGE_OUT_BUFFER){
            check(JxlDecoderSetImageOutBuffer(dec,&fmt,pixels.data(),pixels.size())==JXL_DEC_SUCCESS);
        }else if(st==JXL_DEC_FULL_IMAGE){
            save(name+"-"+std::to_string(frames++)+".rgba",pixels);
        }else check(false);
    }
    check(frames>0);
    std::ofstream("manifest.txt",std::ios::app)<<name<<" "<<info.xsize<<" "<<info.ysize<<" "<<frames<<"\n";
    JxlDecoderDestroy(dec);
}
void make(unsigned id,unsigned w,unsigned h,bool lossless,int effort,int depth,unsigned colors,bool alpha,unsigned orientation,unsigned frames,int transfer=13){
    auto name=std::string(lossless?"mod":"dct")+std::to_string(id);
    if(transfer!=13)name="tf"+std::to_string(transfer);
    auto enc=JxlEncoderCreate(nullptr);check(enc!=nullptr);
    auto ok=[](JxlEncoderStatus rc){check(rc==JXL_ENC_SUCCESS);};
    JxlBasicInfo info{};JxlEncoderInitBasicInfo(&info);
    info.xsize=w;info.ysize=h;info.bits_per_sample=depth;
    info.num_color_channels=colors;info.uses_original_profile=lossless;
    info.orientation=static_cast<JxlOrientation>(orientation);
    if(alpha){info.alpha_bits=depth;info.num_extra_channels=1;}
    if(frames>1){info.have_animation=JXL_TRUE;info.animation.tps_numerator=100;info.animation.tps_denominator=1;info.animation.num_loops=2;}
    ok(JxlEncoderSetBasicInfo(enc,&info));
    JxlColorEncoding color{};JxlColorEncodingSetToSRGB(&color,colors==1);
    color.transfer_function=static_cast<JxlTransferFunction>(transfer);
    ok(JxlEncoderSetColorEncoding(enc,&color));
    if(id%3==1)ok(JxlEncoderUseContainer(enc,JXL_TRUE));
    auto settings=JxlEncoderFrameSettingsCreate(enc,nullptr);
    ok(JxlEncoderFrameSettingsSetOption(settings,JXL_ENC_FRAME_SETTING_EFFORT,effort));
    if(id==35||id==36)ok(JxlEncoderFrameSettingsSetOption(settings,JXL_ENC_FRAME_SETTING_PROGRESSIVE_AC,1));
    if(lossless)ok(JxlEncoderSetFrameLossless(settings,JXL_TRUE));
    else ok(JxlEncoderSetFrameDistance(settings,1.f));
    JxlPixelFormat pixel{colors+alpha,depth==8?JXL_TYPE_UINT8:JXL_TYPE_UINT16,JXL_LITTLE_ENDIAN,0};
    for(unsigned t=0;t<frames;t++){
        if(frames>1){
            JxlFrameHeader frame;JxlEncoderInitFrameHeader(&frame);frame.duration=7+3*t;
            ok(JxlEncoderSetFrameHeader(settings,&frame));
        }
        Data raw;
        unsigned seed=20017+47*t;
        for(unsigned y=0;y<h;y++)for(unsigned x=0;x<w;x++)for(unsigned c=0;c<colors+alpha;c++){
            seed=1664525u*seed+1013904223u;
            unsigned value=(x*(13+c*7)+y*(3+c*11)+t*900+(seed>>26))%65536;
            if(id%3==0)value=(seed>>16);
            if(id%3==1)value=(x*137+y*231+t*3000+c*4197)%65536;
            if(c==colors)value=257*(1+(x*11+y*13)%255);
            if(transfer!=13)value=(x%17)*3855;
            if(depth>8)raw.push_back(uint8_t(value));
            raw.push_back(uint8_t(value>>8));
        }
        ok(JxlEncoderAddImageFrame(settings,&pixel,raw.data(),raw.size()));
    }
    JxlEncoderCloseInput(enc);
    Data data(2*w*h*pixel.num_channels+65536);
    auto dst=data.data();size_t avail=data.size();
    ok(JxlEncoderProcessOutput(enc,&dst,&avail));data.resize(data.size()-avail);
    JxlEncoderDestroy(enc);
    save(name+".jxl",data);reference(name,data);
}
void recompress(const std::string& name){
    std::ifstream input(name+".jpg",std::ios::binary);
    Data jpeg((std::istreambuf_iterator<char>(input)),{});
    check(!jpeg.empty());
    auto enc=JxlEncoderCreate(nullptr);check(enc!=nullptr);
    check(JxlEncoderStoreJPEGMetadata(enc,JXL_TRUE)==JXL_ENC_SUCCESS);
    auto cfg=JxlEncoderFrameSettingsCreate(enc,nullptr);
    check(JxlEncoderAddJPEGFrame(cfg,jpeg.data(),jpeg.size())==JXL_ENC_SUCCESS);
    JxlEncoderCloseInput(enc);
    Data data(jpeg.size()*3+65536);
    auto ptr=data.data();size_t remaining=data.size();
    check(JxlEncoderProcessOutput(enc,&ptr,&remaining)==JXL_ENC_SUCCESS);
    data.resize(data.size()-remaining);JxlEncoderDestroy(enc);
    save(name+".jxl",data);reference(name,data);
}
int main(int argc,char** argv){
    check(argc==2);std::filesystem::create_directories(argv[1]);std::filesystem::current_path(argv[1]);
    std::ofstream("manifest.txt")<<"";
    std::cout<<"Independent encoder "<<JxlEncoderVersion()<<" and decoder "<<JxlDecoderVersion()<<"\n";
    for(unsigned i=0;i<32;i++){
        unsigned w=i==30?2147:i%4==0?367:63+i,h=i==30?25:25+i;
        for(bool lossless:{true,false})make(i,w,h,lossless,3+int(i%5),i&2?16:8,i%5==4?1:3,i%4==1||i%4==2,i%8+1,1);
    }
    make(32,37,19,true,5,8,3,false,1,3);
    make(33,23,57,false,5,8,3,true,1,3);
    make(35,83,105,false,6,8,3,false,1,1);
    make(36,529,316,false,7,8,3,false,1,1);
    for(unsigned j=0;j<4;j++)recompress("repack"+std::to_string(j));
    for(int tf:{8,16,18})make(34,17,5,true,4,16,3,false,1,1,tf);
}
