#include "viewer_playback.hpp"
#include "svg.hpp"
#include "image_decode.hpp"
#include "thumbnail_decode.hpp"
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <string>
using namespace cpv;
namespace {
using Bytes=std::vector<std::uint8_t>;
Bytes bytes(const std::string& text){return {text.begin(),text.end()};}
void check(bool ok,const char* name){if(!ok)throw std::runtime_error(name);}
void vectors(){
    auto draw=[](std::string content){
        return decode_image(bytes("<svg width='8' height='8'>"+content+"</svg>"));
    };
    auto eyes=draw("<style>svg {background-color:black} .eyes {visibility:visible}</style>"
                   "<g visibility='hidden'><rect class='eyes' width='1' height='1' fill='white'/></g>"
                   "<g display='none'><rect class='eyes' x='1' width='1' height='1' fill='white'/></g>");
    check(eyes.pixels[0]==255&&eyes.pixels[3]==255&&eyes.pixels[4]==0&&eyes.pixels[7]==255,
          "SVG inherited visibility and root backdrop");
    auto link=draw("<a href='https://example.invalid'><rect width='8' height='8' fill='pOwDeRbLuE'/></a>");
    check(link.pixels[0]==230&&link.pixels[1]==224&&link.pixels[2]==176,"passive SVG link");
    auto hsl=draw("<rect width='8' height='8' fill='hsl(120 100% 50% / 50%)'/>");
    check(hsl.pixels[1]==255&&hsl.pixels[3]==128,"HSL alpha");
    auto light=draw("<filter id='s'><feSpecularLighting lighting-color='red' specularExponent='8'>"
                    "<feDistantLight elevation='90'/></feSpecularLighting></filter>"
                    "<rect width='8' height='8' filter='url(#s)'/>");
    check(light.pixels[0]==0&&light.pixels[2]==255&&light.pixels[3]==255,"normal incidence");
    auto hue=draw("<filter id='h'><feColorMatrix type='hueRotate' values='180'/></filter>"
                  "<rect width='8' height='8' fill='red' filter='url(#h)'/>");
    check(hue.pixels[0]==109&&hue.pixels[1]==109&&hue.pixels[2]==0,"hue rotation");
    auto motion=bytes("<svg width='4' height='1'><rect width='1' height='1'>"
                      "<animate attributeName='x' from='0' to='2' dur='80ms' fill='freeze'/></rect></svg>");
    SvgPlayback anim(motion,decode_image(motion));
    check(anim.advance()&&anim.image().pixels[7]==255&&anim.advance()&&
          anim.image().pixels[11]==255&&anim.finished()&&!anim.advance(),"SVG terminal sample");
}
void tracks(){
    for(unsigned mode=1;mode<=4;++mode){
        auto data=bytes(R"({"w":8,"h":4,"ip":0,"op":4,"fr":30,"layers":[{"ind":1,"ty":1,"td":1,"sw":4,"sh":4,"sc":"#ff0000"},{"ty":1,"tt":)"+
            std::to_string(mode)+R"(,"sw":8,"sh":4,"sc":"#00ff00"}]})");
        ScenePlayback scene(data);
        const auto& im=scene.image();
        unsigned left=mode<=2?255:54,right=0;
        if(mode%2==0){left=255-left;right=255;}
        check(im.pixels[3]==left&&im.pixels[31]==right,"matte alpha");
        check(decode_thumbnail(data,4).bitmap.width==4,"matte thumbnail");
        check(scene.presentation_ns()==33333333&&scene.advance()&&scene.presentation_ns()==33333333,
              "unrounded Lottie interval");
    }
    // Fifty small translucent siblings used to consume 50 full canvases
    // from the work budget. Overlaps need the original straight-alpha math.
    std::string small=R"({"w":1024,"h":1024,"ip":0,"op":2,"fr":25,"layers":[)";
    for(unsigned i=0;i<50;++i){
        if(i)small+=",";
        small+=R"({"ty":1,"sw":3,"sh":2,"sc":"#ff0000","ks":{"o":{"k":50},"p":{"k":[)"+
            std::to_string(i*2)+",0]}}}";
    }
    auto siblings=decode_image(bytes(small+"]}"));
    check(siblings.pixels[3]==128 && siblings.pixels[11]==192 &&
          siblings.pixels[4*100+3]==128 && siblings.pixels[4*101+3]==0 &&
          siblings.pixels[4*2048+3]==0,"isolated sparse layer bounds");
    for(auto sigma:{"0.4","1.8","3.2 1.3","8"}){
        auto doc=bytes(std::string("<svg width='128' height='96'><filter id='b' filterUnits='userSpaceOnUse'"
            " x='0' y='0' width='128' height='96'><feGaussianBlur stdDeviation='")+sigma+
            "'/></filter><g filter='url(#b)'><rect fill='red' x='36' y='29' width='12' height='9'/></g></svg>");
        SvgAssets local;
        local.lottie=true;
        Image cropped,reference;
        read_svg(doc,&reference,0);
        read_svg(doc,&cropped,0,0,nullptr,&local);
        check(reference.pixels==cropped.pixels && cropped.pixels[4*(33*128+40)+3]>0,
              "local blur and full canvas must agree");
    }
    auto hold=bytes(R"({"w":8,"h":4,"ip":0,"op":4,"fr":30,"layers":[{"ty":1,"ip":0,"op":2,"sw":8,"sh":4,"sc":"#ff0000"},{"ty":1,"ip":2,"op":4,"sw":8,"sh":4,"sc":"#00ff00"}]})");
    ScenePlayback playback(hold);
    auto direct=parse_scene(hold);
    for(unsigned i=0;i<8;++i){
        auto previous=playback.image().pixels.data();
        if(i)check(playback.advance(),"held frame advance");
        check(playback.index()==i%4 && playback.image().pixels==direct.draw(i%4,0).pixels,
              "held frame pixels and loop");
        if(i%2)check(previous==playback.image().pixels.data(),"reuse held surface");
        check(playback.image().pixels[(i%4<2)?2:1]==255,"change after hold");
    }
    auto path=bytes(R"({"w":12,"h":12,"ip":0,"op":3,"fr":25,"layers":[{"ty":1,"sw":2,"sh":2,"sc":"#ffffff","ks":{"p":{"k":[{"t":0,"s":[0,0],"to":[0,8],"ti":[0,8]},{"t":2,"s":[8,0]}]}}}]})");
    ScenePlayback curve(path);
    check(curve.advance()&&curve.image().pixels[(6*12+4)*4+3]==255,"cubic position");
    check(curve.advance()&&curve.image().pixels[8*4+3]==255,"cubic endpoint");
}
void animation(){
    auto gif=Bytes{'G','I','F','8','9','a',8,0,2,0,128,0,0,12,22,32,0,0,0,
                   44,0,0,0,0,8,0,2,0,0,2,1,4};
    bool partial=false;
    auto first=decode_gif_for_display(gif,partial);
    check(partial&&first.width==1&&first.height==1&&first.frames.front().image.pixels==Bytes{32,22,12,255},
          "partial scanline");
    check(decode_thumbnail(gif,16).bitmap.width==1,"partial GIF thumbnail");
    ApngCanvas canvas(3,1);
    ApngFrame patch;
    patch.image={3,1,{0,0,255,255,0,0,255,255,0,0,255,255}};
    canvas.show(patch);
    patch.x=1;patch.image={1,1,{255,0,0,255}};patch.dispose=ApngDispose::previous;
    canvas.show(patch);patch.image.pixels={0,255,0,255};canvas.show(patch);
    patch.blend=ApngBlend::over;patch.image.pixels={0,0,0,0};
    check(canvas.show(patch).pixels[6]==255,"repeated previous restores original");
    using namespace std::chrono;
    auto start=steady_clock::time_point{};
    check(frame_deadline(start,start+4ms,17ms)==start+17ms,"compensate latency");
    check(frame_deadline(start,start+1s,17ms)==start+1017ms,"restart after stall");
}
}
int main(){
    try{vectors();tracks();animation();std::cout<<"Stage 28 animation checks passed\n";}
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
