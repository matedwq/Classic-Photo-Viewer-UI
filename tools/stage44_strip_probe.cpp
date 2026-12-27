// Offline regression for non-contiguous sensor strips. All pixel data here
// comes from deterministic arithmetic patterns. No camera files are needed.
#include "camera_raw.hpp"
#include "thumbnail_decode.hpp"
#include "image_decode.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <vector>
namespace {
using U=unsigned;
using B=std::vector<std::uint8_t>;
using S=std::string_view;
void check(bool v){if(!v)throw std::runtime_error("Strip comparison failed");}
struct Reader:cpv::ThumbnailInputStream {
    B& b;size_t pos{},total{};
    explicit Reader(B &file):b(file){}
    bool length(std::uint64_t& n)override{n=b.size();return true;}
    bool seek(std::uint64_t offset)override{if(offset>b.size())return false;pos=size_t(offset);return true;}
    void rewind()override{pos=0;}
    cpv::ThumbnailReadResult read(std::span<std::uint8_t> target)override{
        size_t n=std::min(b.size()-pos,target.size());
        std::copy_n(b.data()+pos,n,target.data());pos+=n;total+=n;
        return {n,pos==b.size()};
    }
};
void run(S format,S make,S model,U width,U height,U depth,bool little){
    bool erf=format=="ERF",mef=format=="MEF";
    U row=erf?width/10*16:mef?width*3/2:width*2;
    U chunk=height/2*row;
    B b(1024+2*chunk+64);
    auto put=[&](U at,U v,U n=4){
        for(U i=0;i<n;++i)b[at+(little?i:n-i-1)]=std::uint8_t(v>>(i*8));
    };
    auto tag=[&](U at,U code,U type,U count,U entry){
        put(at,code,2);put(at+2,type,2);put(at+4,count);
        put(at+8,entry,type==3&&count==1?2:4);
    };
    b[0]=b[1]=little?'I':'M';put(2,42,2);put(4,8);put(8,make=="Hasselblad"?4:3,2);
    tag(10,271,2,U(make.size()+1),96);tag(22,272,2,U(model.size()+1),144);tag(34,330,4,1,192);
    if(make=="Hasselblad")tag(46,50708,2,U(model.size()+1),144);
    std::copy(make.begin(),make.end(),b.begin()+96);
    std::copy(model.begin(),model.end(),b.begin()+144);
    put(192,8,2);
    tag(194,256,4,1,width);tag(206,257,4,1,height);
    tag(218,258,3,mef?3:1,mef?400:depth);
    if(mef)for(U i=0;i<3;++i)put(400+2*i,12,2);
    tag(230,259,3,1,erf?32769:1);tag(242,262,3,1,32803);
    tag(254,273,4,2,312);tag(266,278,4,1,height/2);tag(278,279,4,2,320);
    put(312,1024+chunk+64);put(316,1024);put(320,chunk);put(324,chunk);
    auto value=[](size_t i){return U((i*73+i/7+37)&4095);};
    for(U y=0;y<height;++y){
        U base=(y<height/2?1024+chunk+64:1024)+y%(height/2)*row;
        for(U x=0;x<width;x+=2){
            U a=value(y*width+x),c=value(y*width+x+1);
            if(mef||erf){
                U off=base+x/2*3+(erf?x/10:0);
                b[off]=std::uint8_t(a>>4);b[off+1]=std::uint8_t(a*16+(c>>8));b[off+2]=std::uint8_t(c);
            }else{
                put(base+2*x,a,2);put(base+2*x+2,c,2);
            }
        }
    }
    check(cpv::camera_signature(b)==format);
    auto raw=cpv::raw::unpack_camera(b);
    check(raw.samples.size()==size_t(width)*height);
    for(size_t i=0;i<raw.samples.size();++i)check(raw.samples[i]==value(i));
    std::cout<<format<<" "<<raw.samples.size()<<" exact"<<std::flush;
    if(format=="FFF"){
        // A full H4D-40 strip exceeds the ordinary shell stream budget.
        // Include a contact sheet as in production files. All sensor
        // comparisons above deliberately used the version without it.
        constexpr unsigned preview=512;
        auto n=U(b.size());
        b.resize(n+preview*384*3,147);
        put(4,512);put(512,12,2);
        tag(514,256,4,1,preview);tag(526,257,4,1,384);tag(538,258,3,3,800);
        for(U j=0;j<3;++j)put(800+2*j,8,2);
        tag(550,259,3,1,1);tag(562,262,3,1,2);
        tag(574,271,2,U(make.size()+1),96);tag(586,272,2,U(model.size()+1),144);
        tag(598,273,4,1,n);tag(610,277,3,1,3);tag(622,279,4,1,preview*384*3);
        tag(634,330,4,1,192);tag(646,50708,2,U(model.size()+1),144);
    }
    Reader stream(b);
    auto thumb=cpv::decode_thumbnail_stream(stream,256).bitmap;
    if(format=="FFF")check(stream.total<b.size()/10);
    check(std::max(thumb.width,thumb.height)==256);
    auto image=cpv::decode_image(b);
    check(image.width && image.height);
    std::cout<<" "<<image.width<<"x"<<image.height<<" thumb "<<thumb.width<<"x"<<thumb.height<<std::endl;
    put(316,1024+chunk);
    try{cpv::raw::unpack_camera(b);}
    catch(const std::runtime_error&){return;}
    throw std::runtime_error("Overlapping strips accepted");
}
}
int main(){
    int failures=0;
    auto probe=[&](auto... args){
        try{run(args...);}
        catch(std::exception& e){std::cerr<<e.what()<<'\n';++failures;}
    };
    probe("ERF","SEIKO EPSON CORP.","R-D1",3040,2024,12,true);
    probe("MEF","Mamiya-OP Co.,Ltd.","MAMIYA ZD",4016,5344,12,true);
    probe("SR2","SONY","DSC-R1",3984,2608,14,false);
    probe("3FR","Hasselblad","Hasselblad96",4096,4096,16,true);
    probe("FFF","Hasselblad","Hasselblad H4D-40",7410,5586,16,false);
    return failures;
}
