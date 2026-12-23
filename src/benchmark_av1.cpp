#include "benchmark_encode.hpp"
#include "av1_dequant.hpp"
#include "av1_coeff_signs.hpp"
#include "av1_intra_prefix.hpp"
#include "av1_partition.hpp"
#include <cstdlib>

namespace cpv::bench::encode {
namespace {
constexpr unsigned q=32;
struct Tile:Interval {
    const Source& s;
    int y0,y1,scale,step;
    Av1PartitionCdfs partitions;
    Av1IntraModeCdfs modes;
    Av1ResidualCdfs model{q};
    Av1EobCdfs points{q};
    struct Edge{int color[3]{},sign[3]{};};
    std::vector<Edge> above,left;
    Tile(const Source& input,int start,int stop,bool ten):
        Interval(16,32768),s(input),y0(start),y1(stop),scale(ten?4:1),
        step(int(av1_quant_step(ten?10:8,true,q))),above(s.w/8),left(s.h/8){}
    // A forward interval corresponds to the decoder's inverted 15-bit value.
    // Disable adaptation in the frame header and share normative CDFs.
    void sym(std::span<const std::uint16_t> row,unsigned k){
        auto bound=[&](unsigned i){
            return (((width>>8)*((32768u-row[i])>>6))>>1)+4u*(unsigned(row.size())-2-i);
        };
        auto u=k?bound(k-1):width;
        select(width-u,u-bound(k));
    }
    void bit(bool b){
        unsigned split=((width>>8)<<7)+4;
        select(b?width-split:0,b?split:width-split);
    }
    void residual(unsigned component,int v,int top,int side){
        unsigned p=component!=0,sz=p?0:1;
        unsigned ctx=p?7+(top!=0)+(side!=0):0;
        sym(model.prefix.zero_rows()[sz][ctx],v==0);
        if(!v)return;
        if(!p)sym(model.prefix.set2_rows()[sz][0],1);
        unsigned group=p?0:2;
        sym(std::span(points.points()[group*4+2*p]).first(group+6),0);
        unsigned n=unsigned(std::abs(v));
        sym(model.levels.eob_rows()[sz][p][0],std::min(n-1,2u));
        if(n>=3){
            for(unsigned i=3;i<15;i+=3){
                auto k=std::min(n-i,3u);
                sym(model.levels.br_rows()[sz][p][0],k);
                if(k<3)break;
            }
        }
        sym(model.signs.dc_rows()[p][top+side<0?1:top+side>0?2:0],v<0);
        if(n>=15){
            unsigned u=n-14,b=std::bit_width(u);
            for(unsigned j=1;j<b;++j)bit(false);
            while(b)bit((u>>--b)&1);
        }
    }
    void block(int x,int y){
        static constexpr std::uint16_t skip[]={31671,32768,0};
        sym(skip,0);sym(modes.y[0],0);sym(modes.uv1[0],0);
        auto c=s.yuv(x+4,y+4);
        auto& a=above[x/8];auto& l=left[y/8];
        for(unsigned i=0;i<3;++i){
            int pred=x&&y>y0?(a.color[i]+l.color[i]+1)/2:x?l.color[i]:y>y0?a.color[i]:128*scale;
            int d=c[i]*scale-pred,unit=i?32:64;
            int level=(d*unit+(d<0?-step/2:step/2))/step;
            residual(i,level,a.sign[i],l.sign[i]);
            a.color[i]=l.color[i]=pred+((level*step+unit/2)/unit);
            a.sign[i]=l.sign[i]=(level>0)-(level<0);
        }
    }
    void tree(int x,int y,int n){
        if(x>=s.w||y>=y1)return;
        auto h=n/2;
        auto row=partitions.row(std::bit_width(unsigned(n))-3,n==8?0:(y>y0)+2*(x!=0));
        bool rows=y+h<y1,cols=x+h<s.w;
        if(rows&&cols)sym(row,n==8?0:3);
        else if(rows||cols){
            auto prob=[&](int k){return row[k]-row[k-1];};
            int sum=prob(3)+prob(4)+prob(6)+(cols?prob(2)+prob(7)+prob(9):prob(1)+prob(5)+prob(8));
            std::uint16_t edge[]={std::uint16_t(32768-sum),32768,0};
            sym(edge,1);
        }
        if(n==8)block(x,y);
        else{tree(x,y,h);tree(x+h,y,h);tree(x,y+h,h);tree(x+h,y+h,h);}
    }
    Bytes write(){
        for(int y=y0;y<y1;y+=64){
            poll(s.stop);
            for(int x=0;x<s.w;x+=64)tree(x,y,64);
        }
        // Pick the interval point with the mandatory trailing one and all
        // subsequent bits zero. The leading implicit zero is not transmitted.
        offset((16384u-low)&32767u);
        bits.msb(low>>15);bits.msb(1);
        auto n=(bits.b.size()-1)*8+(bits.used?bits.used:8)-1;
        for(std::size_t i=0;i<bits.b.size();++i)
            bits.b[i]=std::uint8_t((bits.b[i]<<1)|(i+1<bits.b.size()?bits.b[i+1]>>7:0));
        bits.b.resize((n+7)/8);
        return std::move(bits.b);
    }
};
void obu(Bytes& out,unsigned type,View payload){
    out.push_back(std::uint8_t(type*8+2));
    auto n=payload.size();
    do{out.push_back(std::uint8_t((n&127)|(n>=128?128:0)));n>>=7;}while(n);
    append(out,payload);
}
}
void encode_av1(const Source& s,bool ten,Bytes& config,Bytes& data){
    Bits seq,frame;
    constexpr int level=16;
    seq.msb(3,5);seq.msb(level,5);seq.msb(0xbb,8);
    seq.msb(s.w-1,12);seq.msb(s.h-1,12);
    seq.msb(0,6);seq.msb(ten);seq.msb(0,7);seq.trail();
    config={129,level,std::uint8_t(ten?76:12),0};
    obu(data,1,seq.b);
    frame.msb(4,3); // disable CDF updates, no screen tools, display coded size
    frame.msb(4,3); // uniform tiles, minimum columns and rows
    bool split=s.w>3000;
    if(split)frame.msb(2,3); // first tile context, three-byte tile lengths
    frame.msb(q,8);frame.msb(0,6);frame.msb(0,16);frame.msb(1,2);frame.align();
    if(split)frame.msb(0,8);
    int boundary=split?((s.h+127)/128)*64:s.h;
    for(int y=0;y<s.h;y+=boundary){
        auto bytes=Tile(s,y,std::min(s.h,y+boundary),ten).write();
        if(split&&!y)le(frame.b,unsigned(bytes.size()-1),3);
        append(frame.b,bytes);
    }
    obu(data,6,frame.b);
}
}
