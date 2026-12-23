#include "benchmark_encode.hpp"
#include "webp_vp8_tables.hpp"
#include <cstdlib>

namespace cpv::bench::encode {
namespace {
void riff(Bytes& b,const char* type,View payload){
    tag(b,type);le(b,unsigned(payload.size()));append(b,payload);
    if(payload.size()%2)b.push_back(0);
}
Bytes lossless(const Source& s,int frame){
    Bits a;
    a.put(47,8);a.put(s.w-1,14);a.put(s.h-1,14);a.put(s.scene==Scene::motion);a.put(0,3);
    a.put(0,3); // no transforms, color cache or spatial map
    // Canonical trees. 232 short and 48 long codes in green, uniform
    // literals in the other planes. Every match copies the left pixel.
    for(int plane=0;plane<4;++plane){
        a.put(0);a.put(10,4);
        for(int k=0;k<14;++k)a.put(k==11||k==12?1:0,3);
        a.put(0);
        for(int k=0;k<(plane?256:280);++k)a.put(!plane&&k>=232);
    }
    a.put(9,4); // one simple distance code, symbol 1
    auto code=[&](unsigned n,bool green=false){
        if(green&&n>=232)a.put((n+232)>>8);
        if(green&&n>=232)n+=232;
        n=((n&0x55)<<1)|((n>>1)&0x55);
        n=((n&0x33)<<2)|((n>>2)&0x33);
        a.put((n<<4)|(n>>4),8);
    };
    for(int y=0;y<s.h;++y){
        poll(s.stop);
        for(int x=0;x<s.w;){
            auto c=s.pixel(x++,y,frame);
            code(c.g,true);code(c.r);code(c.b);code(c.a);
            unsigned n=0;
            while(x<s.w&&n<4096){
                auto d=s.pixel(x,y,frame);
                if(d.r!=c.r||d.g!=c.g||d.b!=c.b||d.a!=c.a)break;
                ++x;++n;
            }
            if(n){
                if(n<=4)code(255+n,true);
                else{
                    unsigned k=std::bit_width(n-1)-2;
                    code(256+2*k+((n-1)>>k),true);a.put(n-1,k);
                }
            }
        }
    }
    return std::move(a.b);
}
struct Partition:Interval {
    Partition():Interval(8,255){}
    void bit(bool b,unsigned p=128){
        auto split=1+((width-1)*p>>8);
        select(b?split:0,b?width-split:split);
    }
    void coeff(unsigned type,int value,unsigned context){
        auto base=vp8_tables::coefficient_defaults.data()+type*8*3*11;
        unsigned start=type==0;
        auto p=base+(start*3+context)*11;
        bit(value!=0,p[0]);if(!value)return;
        unsigned n=unsigned(std::abs(value));
        bit(true,p[1]);bit(n>1,p[2]);
        if(n>1){
            bit(n>=5,p[3]);
            if(n<5){bit(n!=2,p[4]);if(n>2)bit(n==4,p[5]);}
            else{
                constexpr unsigned minval[]={5,7,11,19,35,67};
                constexpr unsigned probs[][11]={{159},{165,145},{173,148,140},{176,155,140,135},
                    {180,157,141,134,130},{254,254,243,230,196,177,153,140,133,130,129}};
                unsigned cat=0;while(cat<5&&n>=minval[cat+1])++cat;
                bit(cat>=2,p[6]);if(cat>=2)bit(cat>=4,p[8]);
                bit(cat%2,p[cat<2?7:cat<4?9:10]);
                auto count=cat==5?11:cat+1;
                for(unsigned k=0;k<count;++k)bit(((n-minval[cat])>>(count-k-1))&1,probs[cat][k]);
            }
        }
        bit(value<0);
        bit(false,base[((start+1)*3+(n==1?1:2))*11]);
    }
};
Bytes lossy(const Source& s){
    Partition control,data;
    for(unsigned i=0;i<29;++i)control.bit(false); // key frame, filter off, Q0
    for(unsigned p:vp8_tables::coefficient_updates)control.bit(false,p);
    control.bit(false);
    struct Edge {int sample[3]{};bool dc{},nz[3][4]{};};
    std::vector<Edge> above((s.w+15)/16);
    for(int y=0;y<s.h;y+=16){
        poll(s.stop);
        Edge left{};
        for(int x=0;x<s.w;x+=16){
            auto& top=above[x/16];
            control.bit(true,145);control.bit(false,156);control.bit(false,163);control.bit(false,142);
            auto color=s.yuv(x+8,std::min(s.h-1,y+8));
            for(int plane=0;plane<3;++plane){
                int pred=x&&y?(top.sample[plane]+left.sample[plane]+1)/2:
                    x?left.sample[plane]:y?top.sample[plane]:128;
                int delta=color[plane]-pred;
                top.sample[plane]=left.sample[plane]=color[plane];
                if(!plane){
                    data.coeff(1,delta*8,unsigned(top.dc)+left.dc);
                    left.dc=top.dc=delta!=0;
                }
                int count=plane?2:4;
                for(int row=0;row<count;++row)for(int col=0;col<count;++col){
                    auto& u=top.nz[plane][col];auto& l=left.nz[plane][row];
                    int value=plane?delta*2:int(noise(x+col,y+row)%7)-3;
                    data.coeff(plane?2:0,value,unsigned(u)+l);
                    l=u=value!=0;
                }
            }
        }
    }
    auto a=control.finish(),b=data.finish();
    a.push_back(0);b.push_back(0);
    Bytes out;le(out,16+unsigned(a.size())*32,3);out.insert(out.end(),{157,1,42});
    le(out,s.w,2);le(out,s.h,2);append(out,a);append(out,b);
    return out;
}
}
Bytes webp(const Source& s,bool vp8,unsigned frames){
    Bytes body;tag(body,"WEBP");
    if(vp8)riff(body,"VP8 ",lossy(s));
    else if(frames==1)riff(body,"VP8L",lossless(s,0));
    else{
        Bytes header{18,0,0,0};le(header,s.w-1,3);le(header,s.h-1,3);
        riff(body,"VP8X",header);riff(body,"ANIM",Bytes(6));
        for(unsigned i=0;i<frames;++i){
            Bytes frame(6);le(frame,s.w-1,3);le(frame,s.h-1,3);le(frame,50,3);frame.push_back(2);
            riff(frame,"VP8L",lossless(s,i));riff(body,"ANMF",frame);
        }
    }
    Bytes out;tag(out,"RIFF");le(out,unsigned(body.size()));append(out,body);
    return out;
}
}
