#include "ui_vector.hpp"
#include "app_icon.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string_view>

namespace cpv::study {
Image toolbarScene(int width,int height);
}

namespace {
using namespace cpv::vg;
using cpv::Image;
constexpr Color red{255,0,0},blue{0,0,255},clear{0,0,0,0};
int checks=0;
void check(bool ok,const char* label) {
    ++checks;
    if (!ok) throw std::runtime_error(label);
}
template<class F> void rejects(F f) {
    try { f(); } catch (const std::invalid_argument&) { check(true,"reject");return; }
    throw std::runtime_error("invalid input accepted");
}
Color pixel(const Image& im,unsigned x,unsigned y) {
    if (x>=im.width || y>=im.height) throw std::logic_error("bad probe");
    const auto p=im.pixels.data()+4*(y*im.width+x);
    return {p[2],p[1],p[0],p[3]};
}
void near(Color a,Color b,int tolerance) {
    check(std::max({std::abs(a.a-b.a),std::abs(a.r-b.r),std::abs(a.g-b.g),
                    std::abs(a.b-b.b)})<=tolerance,"color mismatch");
}
double area(const Image& im) {
    double n=0;
    for (std::size_t i=3;i<im.pixels.size();i+=4) n+=im.pixels[i];
    return n/255.;
}
void geometry() {
    Canvas c(16,16);
    c.fill(Path{}.rectangle({2,2,14,14}).rectangle({4,4,12,12}),red,Rule::evenOdd);
    check(area(c.resolve())==80,"even-odd hole");
    c.fill(Path{}.rectangle({2,2,14,14}).rectangle({4,4,12,12}),red);
    check(area(c.resolve())==144,"nonzero winding");
    c.clip({4,3,7,8});
    c.fill(Path{}.rectangle({-30000,-25000,28000,32000}),blue);
    auto img=c.resolve();
    check(pixel(img,4,3)==blue && pixel(img,6,7)==blue &&
          pixel(img,7,7)==red && pixel(img,4,8)==red,"half-open clip");
    c.clip({12,12,1,1});
    c.fill(Path{}.circle({5,5},4),red);
    check(c.resolve().pixels==img.pixels,"empty clip");
    c.resetClip();
    c.stroke(Path{}.move({-100,1}).line({100,1}),blue,.5);
    check(pixel(c.resolve(),0,0)==Color{0,0,255,64},"thin stroke");
    Canvas e(64,48,8);
    e.fill(Path{}.ellipse({32,24},{21,10}),red);
    check(std::abs(area(e.resolve())-21*10*3.14159265)<3,"ellipse integral");
    Canvas curves(32,32,8);
    curves.fill(Path{}.move({2,16}).quadratic({16,-8},{30,16})
                      .cubic({30,32},{2,32},{2,16}).close(),red);
    auto mask=curves.resolve();
    check(pixel(mask,16,6)==red && pixel(mask,16,26)==red &&
          pixel(mask,16,1)==clear && pixel(mask,16,29)==clear,"Bezier bounds");
    Path cap;
    cap.move({5,10}).arc({10,10},false,true,{15,10});
    auto bounds=cap.bounds();
    check(bounds.top>8.62 && bounds.top<8.71 && bounds.bottom==10,"minor clockwise arc");
    Path major;
    major.move({5,10}).arc({10,10},true,false,{15,10});
    check(major.bounds().bottom>28.60 && major.bounds().top==10,"major counterclockwise arc");
    Canvas disk(20,20,8);
    disk.fill(Path{}.move({2,10}).arc({2,2},false,true,{18,10})
                    .arc({8,8},false,true,{2,10}).close(),red);
    check(std::abs(area(disk.resolve())-201)<2,"arc radius normalization");
    Canvas r(16,16,4);
    r.fill(Path{}.rectangle({0,0,16,16},4),blue);
    auto round=r.resolve();
    check(pixel(round,0,0)==clear && pixel(round,8,0)==blue &&
          pixel(round,15,15)==clear,"rounded corners");
}
void alphaAndPaint() {
    Canvas c(8,8,4);
    c.fill(Path{}.rectangle({0,0,8,8}),Color{255,0,0,128});
    c.fill(Path{}.rectangle({0,0,8,8}),Color{0,0,255,128});
    near(pixel(c.resolve(),0,0),{85,0,170,192},0);
    Canvas t(3,3,4);
    t.fill(Path{}.rectangle({0,0,.5,1}),red);
    t.fill(Path{}.rectangle({.5,0,1,1}),blue);
    near(pixel(t.resolve(),0,0),{128,0,128,255},0);
    Canvas joint(12,12,4);
    joint.stroke(Path{}.move({1,5}).line({6,5}).line({6,10}).line({6,5}),
                 Color{0,0,255,128},3);
    near(pixel(joint.resolve(),6,5),{0,0,255,128},0);
    const Stop stops[]={{0,red},{.5,blue},{1,{0,255,0,0}}};
    auto line=Paint::linear({0,0},{10,0},stops);
    near(line.sample({-1,2}),red,0);
    near(line.sample({2.5,0}),{128,0,128},0);
    near(line.sample({7.5,1}),{0,0,255,128},0);
    auto radial=Paint::radial({3,2},{4,8},stops);
    check(radial.sample({3,2})==red && radial.sample({3,6})==blue &&
          radial.sample({5,2})==blue && radial.sample({8,3}).a==0,"radial gradient");
}
void triangles() {
    constexpr Color ink{50,90,120,128};
    constexpr Vertex v[]={{{0,0},ink},{{16,0},ink},{{16,16},ink},{{0,16},ink}};
    constexpr Triangle faces[]={{0,1,2},{3,2,0},{1,1,1}};
    constexpr Triangle reverse[]={{2,3,0},{2,1,0}};
    for (int n:{1,4,8}) {
        Canvas a(16,16,n),b(16,16,n);
        a.mesh(v,faces); b.mesh(v,reverse);
        const auto im=a.resolve();
        check(im.pixels==b.resolve().pixels,"edge ownership");
        for (unsigned i=0;i<16;++i) near(pixel(im,i,i),ink,0);
    }
    constexpr Vertex colors[]={{{0,0},red},{{4,0},blue},{{0,4},clear}};
    Canvas c(4,4,1);
    c.mesh(colors,std::span(faces).first(1));
    near(pixel(c.resolve(),0,0),{219,0,36,223},1);
    check(pixel(c.resolve(),3,3)==clear,"triangle coverage");
    const Triangle invalid[]={{0,1,2},{0,1,3}};
    Canvas d(4,4);
    rejects([&]{d.mesh(colors,invalid);});
    check(area(d.resolve())==0,"all indices validated before draw");
}
void limits() {
    const double nan=std::numeric_limits<double>::quiet_NaN();
    rejects([]{Canvas c(-1,2);});
    rejects([]{Canvas c(10,10,0);});
    rejects([]{Canvas c(4096,4096,10);});
    rejects([]{Path{}.line({2,4});});
    rejects([&]{Path{}.move({nan,1});});
    rejects([]{Path{}.move({1,2}).arc({-1,4},false,true,{3,2});});
    rejects([]{Path{}.rectangle({8,2,4,3});});
    rejects([]{Path{}.move({1,2}).line({1e100,1});});
    rejects([]{Path p; p.move({0,0}); for (int i=0;i<16384;++i) p.line({2,3});});
    rejects([&]{Canvas(1,1).stroke(Path{},red,nan);});
    rejects([]{Paint::linear({0,0},{1,0},{});});
    rejects([]{const Stop s[]={{.2,red},{.1,blue}}; Paint::radial({0,0},{1,1},s);});
}
void scenes() {
    constexpr std::array expected{16,18,20,22,24,26,27,28,30,32,33,35,36,39,40,42,43,44,45,48,51,52,54,56,59,60,64,66,68,72,76,78,80,84,88,90,96,102,104,108,112,114,120,128,136,144,152,160,192,256};
    static_assert(cpv::app_icon::sizes==expected);
    rejects([]{cpv::app_icon::render(15);});
    rejects([]{cpv::app_icon::render(1025);});
    rejects([]{cpv::app_icon::render(std::numeric_limits<int>::max());});
    auto covered=[&](int dpi) {
        for(int base:{16,24,32})
            check(std::binary_search(expected.begin(),expected.end(),(base*dpi+48)/96),"DPI coverage");
    };
    for(int dpi=96;dpi<=480;dpi+=24) covered(dpi);
    for(int dpi:{106,130,154,178}) covered(dpi);
    for (int n:expected) {
        auto icon=cpv::app_icon::render(n);
        check(icon.width==unsigned(n) && icon.height==unsigned(n) &&
              pixel(icon,0,0)==clear && pixel(icon,n/2,n/2).a==255,"icon size and alpha");
        check(icon.pixels.size()==std::size_t(n)*n*4,"BGRA stride");
        for (int y=0;y<n;++y) for(int x=0;x<n;++x) {
            const auto p=pixel(icon,x,y);
            if (!p.a && p!=clear) throw std::runtime_error("RGB in transparent pixel");
            if (x>=n/5 && x<n-n/5 && y>=n/4 && y<n-n/4 && p.a!=255)
                throw std::runtime_error("hole in landscape");
        }
        check(pixel(icon,n/2,0)==clear && pixel(icon,n/2,n-1)==clear,"top/bottom clear");
        check(cpv::app_icon::render(n).pixels==icon.pixels,"deterministic icon");
        if (n<64) {
            const int pad=(std::max(0,n-30)+4)/8;
            const int inset=1+(std::max(0,n-24)+2)/5;
            for (int x:{pad,n-pad-1}) for (int y:{inset,n-inset-1}) {
                const auto p=pixel(icon,x,y);
                check(p.a==255 && p.b>p.g && p.g>p.r && p.b-p.r>70,"blue corner contrast");
            }
            for (int y=0;y<n;++y) for (int x=0;x<n;++x) {
                const auto a=pixel(icon,x,y).a;
                if (a!=pixel(icon,n-x-1,y).a || a!=pixel(icon,x,n-y-1).a)
                    throw std::runtime_error("asymmetric optical silhouette");
            }
            const auto sky=pixel(icon,n/2,n/3),lake=pixel(icon,n/2,n*2/3);
            check(sky.b>sky.r && sky.g>lake.g+25,"sky and water separation");
        }
        if (n==256) {
            near(pixel(icon,86,85),{118,179,255},2);
            near(pixel(icon,66,135),{59,109,68},2);
            near(pixel(icon,150,168),{95,146,182},2);
            near(pixel(icon,44,51),{106,162,221},2);
            near(pixel(icon,175,150),{89,157,108},3);
        }
    }
    for (int n:{17,19,21,23,25,29,31,34,37,38,41,55,57,63,65,79,81,121,129,161,257,512,1024}) {
        auto im=cpv::app_icon::render(n);
        check(im.width==unsigned(n) && pixel(im,0,0)==clear &&
              pixel(im,n/2,n/2).a==255,"custom size");
    }
    for (int dpi:{96,106,120,130,144,154,168,178,192,216,240,288,336,384,432,480}) {
        int w=(386*dpi+60)/120,h=(64*dpi+60)/120;
        if (dpi==96) {w=310;h=51;}
        auto bar=cpv::study::toolbarScene(w,h);
        check(bar.width==unsigned(w) && bar.height==unsigned(h) &&
              pixel(bar,0,0)==clear && pixel(bar,w/2,h/2).a==255,"toolbar bounds");
        check(pixel(bar,w/3,0)==clear && pixel(bar,2*w/3,h-1)==clear,"arc overshoot");
        if (dpi==288) {
            near(pixel(bar,91,73),{9,87,186},3);
            near(pixel(bar,76,90),{26,64,159},3);
            near(pixel(bar,484,100),{204,202,199},4);
            near(pixel(bar,519,91),{14,69,178},4);
            check(bar.pixels==cpv::study::toolbarScene(w,h).pixels,"repeatable toolbar");
        }
    }
}
}
int main() {
    try {
        geometry(); alphaAndPaint(); triangles(); limits(); scenes();
        std::cout<<"P9.4 PASS: "<<checks<<" checks, 50 standard and 23 additional icon sizes, 16 toolbar scales\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr<<"P9.4 failure after "<<checks<<" checks: "<<e.what()<<"\n";
        return 1;
    }
}
