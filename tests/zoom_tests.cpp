#include "zoom_model.hpp"
#include <iostream>
#include <stdexcept>
using namespace cpv::zoom_model;
void check(bool ok){if(!ok)throw std::runtime_error("zoom model test failed");}
int main(){try{
    for(double f:{0.00001,0.001,0.25,0.75,1.0}){
        check(from_position(0,f)==16.0&&from_position(100,f)==f);
        double previous=17;
        for(int i=0;i<=100;++i){
            auto z=from_position(i,f);check(z<previous&&z>=f&&z<=16);
            check(to_position(z,f)==i);previous=z;
        }
        check(apply_factor(f,0.8,f)==f);
        check(apply_factor(16,1.25,f)==16);
        check(to_position(0,f)==100&&to_position(100,f)==0);
    }
    // Independent coordinate mapping checks at odd and even raster sizes,
    // with both axes oversized and mixed-axis letterboxing.
    unsigned cases=0;
    auto close=[](double a,double b){return std::abs(a-b)<1e-8;};
    for(int vw:{319,800,901})for(int vh:{241,535,600})for(unsigned w:{1001u,1600u})for(unsigned h:{701u,1200u}){
        const double z=std::max(double(vw)/w,double(vh)/h)*2;
        Point p{23,-17};
        auto old=draw_rect(vw,vh,w,h,z,p);
        const Point cursor{vw*0.63,vh*0.39};
        auto next=anchored_pan(vw,vh,w,h,z,z*1.25,p,cursor);
        const auto r=draw_rect(vw,vh,w,h,z*1.25,next);
        check(std::abs(r.left+(cursor.x-old.left)*double(r.right-r.left)/(old.right-old.left)-cursor.x)<=0.51);
        check(std::abs(r.top+(cursor.y-old.top)*double(r.bottom-r.top)/(old.bottom-old.top)-cursor.y)<=0.51);
        auto back=anchored_pan(vw,vh,w,h,z*1.25,z,next,cursor);
        check(close(back.x,p.x)&&close(back.y,p.y));
        for(int i=0;i<100;++i){
            next=anchored_pan(vw,vh,w,h,z,z*1.25,back,cursor);
            back=anchored_pan(vw,vh,w,h,z*1.25,z,next,cursor);
        }
        check(close(back.x,p.x)&&close(back.y,p.y));
        const Point outside{-50,-50};
        auto centre=anchored_pan(vw,vh,w,h,z,z*1.25,p,outside);
        auto fallback=anchored_pan(vw,vh,w,h,z,z*1.25,p);
        check(close(centre.x,fallback.x)&&close(centre.y,fallback.y));
        auto q=draw_rect(vw,vh,w,h,z,Point{1e8,-1e8});
        check(q.left==0&&q.bottom==vh&&q.right>=vw&&q.top<=0);
        ++cases;
    }
    auto mixed=draw_rect(800,500,200,800,1,Point{100,50});
    check(mixed.left==300&&mixed.right==500&&mixed.top==-100&&mixed.bottom==700);
    auto a=choose_anchor(800,500,mixed,Point{100,40});
    check(a.x==400&&a.y==250);
    a=choose_anchor(800,500,mixed,Point{499,499});
    check(a.x==499&&a.y==499);
    a=choose_anchor(800,500,mixed,Point{500,499});
    check(a.x==400&&a.y==250);
    auto small=anchored_pan(800,500,200,800,1,0.5,Point{100,50});
    check(small.x==0&&small.y==0);
    auto portrait=draw_rect(501,801,800,200,1,Point{-100,20});
    check(portrait.top==300&&portrait.bottom==500&&portrait.left<=0&&portrait.right>=501);
    a=choose_anchor(501,801,portrait,Point{100,700});
    check(a.x==250.5&&a.y==400);
    auto unchanged=anchored_pan(800,500,1001,701,16,16,Point{12.25,-17.5},Point{7,8});
    check(unchanged.x==12.25&&unchanged.y==-17.5);
    std::cout<<"Zoom model: endpoints, monotonic scale, 505 inverse mappings, bounds and "<<cases<<" anchored geometry matrices (100 cycles each) PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
