#include "benchmark_encode.hpp"

namespace cpv::bench::encode {
namespace {
// A single context cluster, two prefix symbols (0 and 1).
void binary(Bits& b){
    b.put(0);b.put(1,3);b.put(1);b.put(0,4);b.put(1);b.put(0,4);
    b.put(1,2);b.put(1,2);b.put(0);b.put(1);
}
void west(Bits& b){
    binary(b);b.put(2,5); // one leaf, West, unscaled residual
    b.put(0);b.put(1);b.put(0,4);
    b.put(1);b.put(4,4);b.put(0,4);
    // Lengths 1,5,...,5 for the 17 hybrid integer tokens.
    b.put(0,2);b.put(7,4);b.put(0,8);b.put(7,4);
    b.put(0);b.put(65535,16);
}
void difference(Bits& b,int d){
    unsigned v=d<0?unsigned(-2*d-1):unsigned(d*2);
    b.put(v!=0);
    if(!v)return;
    unsigned n=std::bit_width(v)-1;
    for(int j=3;j>=0;--j)b.put(n>>j);
    b.put(v,n);
}
void plane(Bits& b,const Source& s,int ox,int oy,int w,int h,bool modular){
    b.put(3,4);
    for(int k=0;k<3;++k){
        int top=0;
        for(int y=0;y<h;++y){
            poll(s.stop);
            int prior=top;
            for(int x=0;x<w;++x){
                int value;
                if(modular){
                    auto p=s.pixel(ox+x,oy+y);
                    value=k==0?p.r:k==1?p.g:p.b;
                }else{
                    auto p=s.yuv(8*(ox+x)+4,8*(oy+y)+4);
                    value=k==0?p[0]-128:k==1?8*(p[1]-128):(p[2]-128)/2;
                }
                difference(b,value-prior);
                if(!x)top=value;
                prior=value;
            }
        }
    }
}
}
Bytes jxl(const Source& s,bool modular){
    Bits b;
    b.put(0xaff,16);b.put(0);b.put(1,2);b.put(s.h-1,13);
    b.put(0,3);b.put(1,2);b.put(s.w-1,13);
    b.put(0,5);b.put(1);b.put(0,2);b.put(0);b.put(1);b.put(0,2);b.put(1);b.align();
    b.put(0,3);b.put(modular);
    if(modular)b.put(0,2);
    else{b.put(2,2);b.put(111,8);}
    b.put(!modular);if(!modular)b.put(0,6);
    b.put(0,2);if(modular)b.put(1,2);
    b.put(0,5);b.put(1);b.put(0,2);b.put(0,6);b.put(0,2);b.put(0);b.align();
    unsigned gx=(s.w+255)/256,gy=(s.h+255)/256,lx=(gx+7)/8,ly=(gy+7)/8;
    std::vector<Bits> parts(2+lx*ly+gx*gy);
    auto& lf=parts[0];
    lf.put(1);
    if(modular){
        lf.put(1);west(lf);lf.put(3,4);
    }else{
        lf.put(0,2);lf.put(2047,11);lf.put(0,2);lf.put(1);
        lf.put(0);lf.put(0,2);lf.put(0,32);lf.put(128,8);lf.put(128,8);
        lf.put(1);west(lf);
        for(unsigned g=0;g<lx*ly;++g){
            auto& p=parts[1+g];p.put(0,2);
            int x=g%lx*256,y=g/lx*256;
            unsigned w=std::min(256,s.w/8-x),h=std::min(256,s.h/8-y);
            plane(p,s,x,y,w,h,false);
            p.put(w*h-1,std::bit_width(w*h-1));p.put(3,4);
            for(unsigned n=2*((w+7)/8)*((h+7)/8)+3*w*h;n;--n)p.put(0);
        }
        auto& hf=parts[1+lx*ly];hf.put(1);hf.put(0,std::bit_width(gx*gy-1));
        hf.put(2,2);binary(hf);
    }
    for(unsigned g=0;g<gx*gy;++g){
        auto& p=parts[2+lx*ly+g];
        int x=g%gx*256,y=g/gx*256;
        int w=std::min(256,s.w-x),h=std::min(256,s.h-y);
        if(modular)plane(p,s,x,y,w,h,true);
        else for(int j=0;j<h;j+=8)for(int i=0;i<w;i+=8){
            bool ac=s.pixel(x+i,y+j).g>s.pixel(x+i+7,y+j).g;
            p.put(ac);if(ac)p.put(1);p.put(0,2);
        }
    }
    for(auto& p:parts){
        auto z=unsigned(p.b.size());
        if(z<1024){b.put(0,2);b.put(z,10);}
        else if(z<17408){b.put(1,2);b.put(z-1024,14);}
        else{b.put(2,2);b.put(z-17408,22);}
    }
    b.align();
    for(auto& p:parts)append(b.b,p.b);
    return std::move(b.b);
}
}
