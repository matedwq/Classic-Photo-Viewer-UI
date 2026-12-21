#include "j2k.hpp"
#include "heif_icc.hpp"
#include "heif_direct.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <stdexcept>

namespace cpv {
namespace {
using Byte=std::uint8_t;
using View=std::span<const Byte>;
using Bytes=std::vector<Byte>;
[[noreturn]] void bad(){throw std::runtime_error("Invalid or unsupported JPEG 2000");}
struct Cursor{
    View data;
    View take(std::size_t n){
        if(n>data.size())bad();
        auto v=data.first(n);data=data.subspan(n);return v;
    }
    unsigned byte(){return take(1)[0];}
    unsigned word(){auto a=byte();return a*256+byte();}
    unsigned big(){auto a=word();return a*65536+word();}
    Cursor box(unsigned& tag){
        auto n=big();tag=big();
        if(n==1){if(big()!=0)bad();n=big();if(n<16)bad();return {take(n-16)};}
        if(n&&n<8)bad();
        return {take(n?n-8:data.size())};
    }
};
struct Header{
    Cursor& src;
    unsigned bits=0,v=0;
    unsigned read(unsigned n=1){
        unsigned result=0;
        while(n--){
            if(!bits){bits=v==255?7:8;v=src.byte();if(bits==7&&v>=128)bad();}
            result=result*2+((v>>--bits)&1);
        }
        return result;
    }
    void align(){if(v==255&&src.byte()!=0)bad();}
    unsigned passes(){
        if(!read())return 1;
        if(!read())return 2;
        auto a=read(2);if(a<3)return 3+a;
        a=read(5);return a<31?6+a:37+read(7);
    }
};
// Tag trees persist across quality layers. A parent supplies a lower
// bound for the first inclusion layer (or the number of zero planes).
struct Tree{
    struct Node{unsigned low=0,value=256;};
    std::vector<Node> nodes;
    unsigned w,h;
    Tree(unsigned x,unsigned y):w(x),h(y){
        for(;;){
            nodes.resize(nodes.size()+x*y);
            if(x*y<=1)break;
            x=(x+1)/2;y=(y+1)/2;
        }
    }
    unsigned decode(Header& bits,unsigned index,unsigned limit){
        unsigned x=index%w,y=index/w,a=w,b=h,n=0,offset=0;
        unsigned path[20];
        for(;;){
            path[n++]=offset+y*a+x;
            if(a*b==1)break;
            offset+=a*b;a=(a+1)/2;b=(b+1)/2;x/=2;y/=2;
        }
        unsigned low=0;
        while(n){
            auto& node=nodes[path[--n]];
            node.low=std::max(node.low,low);
            while(node.low<limit&&node.low<node.value){
                if(bits.read())node.value=node.low;
                else ++node.low;
            }
            low=node.low;
        }
        return low;
    }
};
// Binary arithmetic decoder, ISO/IEC 15444-1 Annex C.
struct MQ{
    struct State{unsigned qe,mps,lps;};
    static constexpr State states[]={
        {0x5601,1,1},{0x3401,2,6},{0x1801,3,9},{0xac1,4,12},{0x521,5,29},{0x221,38,33},
        {0x5601,7,6},{0x5401,8,14},{0x4801,9,14},{0x3801,10,14},{0x3001,11,17},
        {0x2401,12,18},{0x1c01,13,20},{0x1601,29,21},{0x5601,15,14},{0x5401,16,14},
        {0x5101,17,15},{0x4801,18,16},{0x3801,19,17},{0x3401,20,18},{0x3001,21,19},
        {0x2801,22,19},{0x2401,23,20},{0x2201,24,21},{0x1c01,25,22},{0x1801,26,23},
        {0x1601,27,24},{0x1401,28,25},{0x1201,29,26},{0x1101,30,27},{0xac1,31,28},
        {0x9c1,32,29},{0x8a1,33,30},{0x521,34,31},{0x441,35,32},{0x2a1,36,33},
        {0x221,37,34},{0x141,38,35},{0x111,39,36},{0x85,40,37},{0x49,41,38},
        {0x25,42,39},{0x15,43,40},{9,44,41},{5,45,42},{1,45,43},{0x5601,46,46}};
    unsigned state[19]{},sign[19]{},a=32768,c,count=0,last,padding=0;
    View data;
    unsigned next(){
        if(data.empty()){if(++padding>64)bad();return 255;}
        auto v=data.front();data=data.subspan(1);return v;
    }
    void load(){
        auto b=next();
        count=last==255&&b<=143?7:8;
        if(last==255&&b>143&&b!=255)bad();
        c+=b<<(16-count);last=b;
    }
    explicit MQ(View src):data(src){
        state[0]=4;state[17]=3;state[18]=46;
        last=next();c=last<<16;load();c<<=7;count-=7;
    }
    unsigned bit(unsigned context){
        auto& s=state[context];
        const auto t=states[s];
        unsigned result=sign[context];
        a-=t.qe;
        bool lps;
        if((c>>16)<t.qe){
            lps=a>=t.qe;a=t.qe;
        }else{
            c-=t.qe<<16;
            if(a>=32768)return result;
            lps=a<t.qe;
        }
        if(lps){
            result^=1;
            if(s==0||s==6||s==14)sign[context]^=1;
            s=t.lps;
        }else s=t.mps;
        do{
            if(!count)load();
            a*=2;c*=2;--count;
        }while(a<32768);
        return result;
    }
};
struct Block{
    unsigned passes=0,zero=0,lengthBits=3,bytes=0;
    Bytes stream;
};
struct Band{
    unsigned kind,x,y,w,h,nx,ny;
    Tree inclusion,zero;
    std::vector<Block> blocks;
    Band(unsigned k,unsigned u,unsigned v,unsigned width,unsigned height,unsigned bw,unsigned bh):
        kind(k),x(u),y(v),w(width),h(height),nx((w+bw-1)/bw),ny((h+bh-1)/bh),
        inclusion(nx,ny),zero(nx,ny),blocks(nx*ny){}
    void packet(Header& bits,unsigned layer){
        for(unsigned j=0;j<blocks.size();++j){
            auto& block=blocks[j];
            block.bytes=0;
            if(!block.passes){
                if(inclusion.decode(bits,j,layer+1)>layer)continue;
                block.zero=zero.decode(bits,j,32);if(block.zero>=32)bad();
            }else if(!bits.read())continue;
            auto n=bits.passes();
            block.passes+=n;if(block.passes>64)bad();
            while(bits.read())if(++block.lengthBits>24)bad();
            block.bytes=bits.read(block.lengthBits+std::bit_width(n)-1);
        }
    }
};
// One coefficient border lets the context model use the same stencil
// on both sides of the block, including shortened final stripes.
struct Stripe{
    struct Sample{int sign=0;unsigned value=0;bool visited=false,refined=false;};
    std::array<Sample,66*66> grid{};
    unsigned kind;
    MQ mq;
    static constexpr int stride=66;
    unsigned context(Sample* p)const{
        int a=!!p[-1].sign+!!p[1].sign,b=!!p[-stride].sign+!!p[stride].sign;
        int d=!!p[-stride-1].sign+!!p[-stride+1].sign+!!p[stride-1].sign+!!p[stride+1].sign;
        if(kind==3){
            int t=a+b;
            if(!d)return std::min(2,t);
            if(d==1)return 3+std::min(2,t);
            return d==2?6+!!t:8;
        }
        if(kind==1)std::swap(a,b);
        if(a==2)return 8;
        if(a==1)return b?7:5+!!d;
        return b?2+b:std::min(2,d);
    }
    void significant(Sample* p,unsigned mask){
        int a=std::clamp(p[-1].sign+p[1].sign,-1,1);
        int b=std::clamp(p[-stride].sign+p[stride].sign,-1,1);
        bool flip=a<0||(!a&&b<0);
        if(flip){a=-a;b=-b;}
        p->sign=(mq.bit(a?12+b:9+b)^flip)?-1:1;
        p->value=mask;
    }
    void decode(const Block& block,unsigned planes,unsigned w,unsigned h,float* dst,unsigned pitch,float step,bool reversible){
        if(block.zero>=planes)bad();
        planes-=block.zero;
        if(block.passes>3*planes-2)bad();
        unsigned mask=1u<<(planes-1);
        for(unsigned pass=0;pass<block.passes;++pass){
            auto mode=pass%3;
            if(mode==1)mask>>=1;
            for(unsigned y=0;y<h;y+=4)for(unsigned x=0;x<w;++x){
                auto* start=grid.data()+(y+1)*stride+x+1;
                unsigned n=std::min(4u,h-y),k=0;
                if(!mode&&n==4){
                    bool run=true;
                    for(unsigned j=0;j<4&&run;++j){
                        auto* p=start+j*stride;
                        run=!p->sign&&!p->visited&&!context(p);
                    }
                    if(run){
                        if(!mq.bit(17))continue;
                        k=mq.bit(18)*2;k+=mq.bit(18);
                        significant(start+k*stride,mask);++k;
                    }
                }
                for(;k<n;++k){
                    auto p=start+k*stride;
                    if(mode==1){
                        if(!p->sign)if(auto ctx=context(p)){
                            p->visited=true;
                            if(mq.bit(ctx))significant(p,mask);
                        }
                    }else if(mode==2){
                        if(p->sign&&!p->visited){
                            if(mq.bit(p->refined?16:14+!!context(p)))p->value+=mask;
                            p->refined=true;
                        }
                    }else{
                        if(!p->sign&&!p->visited&&mq.bit(context(p)))significant(p,mask);
                        p->visited=false;
                    }
                }
            }
        }
        for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x){
            auto& p=grid[(y+1)*stride+x+1];
            auto half=(p.visited||block.passes%3!=2)?mask:mask*2;
            dst[y*pitch+x]=p.sign*step*(p.value+(reversible?float(half/2):half*0.5f));
        }
    }
};
void lift(float* data,unsigned n,unsigned stride,float* temp,bool reversible){
    if(n<2)return;
    const auto low=(n+1)/2;
    for(unsigned i=0;i<n;++i)temp[1+i]=data[(i/2+(i%2)*low)*stride];
    auto v=temp+1;
    auto update=[&](unsigned start,float factor){
        v[-1]=v[1];v[n]=v[n-2];
        for(auto i=start;i<n;i+=2){
            float sum=v[int(i)-1]+v[i+1];
            if(!reversible)v[i]-=factor*sum;
            else if(!start)v[i]-=std::floor((sum+2)*0.25f);
            else v[i]+=std::floor(sum*0.5f);
        }
    };
    if(reversible){update(0,0);update(1,0);}
    else{
        for(unsigned i=0;i<n;++i)v[i]*=i%2?1.625732422f:1.230174105f;
        update(0,0.443506852f);update(1,0.882911076f);
        update(0,-0.05298011854f);update(1,-1.586134342f);
    }
    for(unsigned i=0;i<n;++i)data[i*stride]=v[i];
}
unsigned down(unsigned n,unsigned levels){return (n+(1u<<levels)-1)>>levels;}
struct Decoder{
    unsigned width=0,height=0,tw=0,th=0,components=0,levels=0,bw=0,bh=0,order=0,layers=0;
    unsigned guard=0,reduce=0;
    unsigned subX[4]{},subY[4]{},precision=0,opacity=0;
    View profile;
    std::array<unsigned,9> precinct{};
    bool reversible=false,mct=false;
    std::array<unsigned,25> exponent{};
    std::array<float,25> step{};
    View palette;
    Image out;
    void tile(Cursor src,unsigned x,unsigned y){
        unsigned w=std::min(width-x,tw),h=std::min(height-y,th);
        using Bands=std::vector<Band>;
        std::array<std::array<std::vector<Bands>,9>,4> bands;
        unsigned objects=0;
        for(unsigned c=0;c<components;++c)for(unsigned r=0;r<=levels;++r){
            auto a=down(w,levels-r+subX[c]),b=down(h,levels-r+subY[c]);
            unsigned pw=1u<<(precinct[r]&15),ph=1u<<(precinct[r]>>4);
            auto& packets=bands[c][r];
            for(unsigned py=0;py<b;py+=ph)for(unsigned px=0;px<a;px+=pw){
                if(++objects>65536||objects*layers>524288)bad();
                auto& list=packets.emplace_back();
                auto add=[&](unsigned k,unsigned u,unsigned v,unsigned dx,unsigned dy){
                    unsigned ox=px>>(r!=0),oy=py>>(r!=0);
                    if(ox<dx&&oy<dy)list.emplace_back(k,u+ox,v+oy,
                        std::min(dx-ox,pw>>(r!=0)),std::min(dy-oy,ph>>(r!=0)),bw,bh);
                };
                if(!r)add(0,0,0,a,b);
                else{
                    auto u=(a+1)/2,v=(b+1)/2;
                    add(1,u,0,a/2,v);add(2,0,v,u,b/2);add(3,u,v,a/2,b/2);
                }
            }
        }
        for(unsigned i=0;i<layers*(levels+1);++i)for(unsigned c=0;c<components;++c){
            unsigned r=order?i/layers:i%(levels+1),l=order?i%layers:i/(levels+1);
            for(auto& list:bands[c][r]){
            Header bits{src};
            if(bits.read()){
                for(auto& band:list)band.packet(bits,l);
                bits.align();
                for(auto& band:list)for(auto& block:band.blocks)if(block.bytes){
                    auto segment=src.take(block.bytes);
                    if(r<=levels-reduce)block.stream.insert(block.stream.end(),segment.begin(),segment.end());
                }
            }else bits.align();
            }
        }
        if(!src.data.empty())bad();
        const auto pitch=down(w,reduce),rows=down(h,reduce);
        std::vector<float> temp(std::max(pitch,rows)+2);
        std::array<std::vector<float>,4> p;
        for(unsigned c=0;c<components;++c){
            p[c].resize(pitch*rows);
            auto* base=p[c].data();
            for(unsigned r=0;r<=levels-reduce;++r){
                for(auto& list:bands[c][r])for(auto& band:list){
                    unsigned q=r?(r-1)*3+band.kind:0;
                    for(unsigned j=0;j<band.blocks.size();++j){
                        const auto& block=band.blocks[j];
                        if(!block.passes)continue;
                        unsigned u=j%band.nx*bw,v=j/band.nx*bh;
                        auto dst=base+(band.y+v)*pitch+band.x+u;
                        Stripe{{},band.kind,MQ(block.stream)}.decode(block,exponent[q]+guard-1,
                            std::min(bw,band.w-u),std::min(bh,band.h-v),dst,pitch,step[q],reversible);
                    }
                }
                if(!r)continue;
                auto a=down(w,levels-r+subX[c]),b=down(h,levels-r+subY[c]);
                for(unsigned j=0;j<b;++j)lift(base+j*pitch,a,1,temp.data(),reversible);
                for(unsigned j=0;j<a;++j)lift(base+j,b,pitch,temp.data(),reversible);
            }
        }
        const auto mid=1u<<(precision-1),maximum=2*mid-1;
        auto sample=[&](float a){
            const auto code=unsigned(int(std::nearbyint(std::clamp(a,-float(mid),float(mid-1))))+int(mid));
            return Byte((code*255+maximum/2)/maximum);
        };
        for(unsigned v=0;v<rows;++v)for(unsigned u=0;u<pitch;++u){
            auto i=v*pitch+u;
            auto* dst=out.pixels.data()+4*(((y>>reduce)+v)*out.width+(x>>reduce)+u);
            float a=p[0][i],b=a,d=a;
            if(components>=3){
                unsigned ci=(v>>subY[1])*pitch+(u>>subX[1]);
                b=p[1][ci];d=p[2][ci];
                if(subX[1]||subY[1]){
                    a=std::clamp(a,-float(mid),float(mid-1));b=std::clamp(b,-float(mid),float(mid-1));d=std::clamp(d,-float(mid),float(mid-1));
                    float red=a+1.402f*d,green=a-0.344136f*b-0.714136f*d;
                    d=a+1.772f*b;a=red;b=green;
                }
                if(mct){
                    float g=reversible?a-std::floor((b+d)/4):a-0.34413f*b-0.71414f*d;
                    float red=reversible?g+d:a+1.402f*d;
                    d=reversible?g+b:a+1.772f*b;a=red;b=g;
                }
            }
            if(palette.empty()){dst[0]=sample(d);dst[1]=sample(b);dst[2]=sample(a);}
            else{
                unsigned index=sample(a)*3;if(index+3>palette.size())bad();
                for(unsigned j=0;j<3;++j)dst[j]=palette[index+2-j];
            }
            dst[3]=components%2?255:sample(p[components-1][i]);
            if(opacity==2){
                for(unsigned c=0;c<3;++c)
                    dst[c]=dst[3]?Byte(std::min(255,(dst[c]*255+dst[3]/2)/dst[3])):0;
            }
        }
    }
    void parse(Cursor src,unsigned edge,bool sizeOnly=false){
        unsigned alphaIndex=0;
        if(src.data[0]!=255){
            bool map=false;
            unsigned tag=0,count=0;
            while(!src.data.empty()){
                if(++count>1024)bad();
                auto body=src.box(tag);
                if(tag==0x6a703263){src=body;break;}
                if(tag!=0x6a703268)continue;
                while(!body.data.empty()){
                    if(++count>1024)bad();
                    auto box=body.box(tag);
                    if(tag==0x70636c72){
                        unsigned n=box.word();
                        if(!n||n>256||box.big()!=0x03070707)bad();
                        palette=box.take(n*3);
                    }else if(tag==0x636d6170){
                        for(unsigned i=0;i<3;++i)if(box.big()!=256+i)bad();
                        map=true;
                    }else if(tag==0x63646566){
                        // Standard channel order, with optional trailing straight
                        // or premultiplied opacity for the entire image.
                        unsigned n=box.word();
                        if(n>4)bad();
                        while(n--){
                            auto index=box.word(),kind=box.word(),association=box.word();
                            if((kind==1||kind==2)&&!association){
                                if(opacity||index>3)bad();
                                opacity=kind;
                                alphaIndex=index;
                            }
                        }
                    }else if(tag==0x636f6c72){
                        unsigned method=box.byte();
                        if((method==2||method==3)&&box.data.size()>=130&&box.data[18]==82&&box.data[19]==71&&box.data[20]==66){
                            if(profile.empty())profile=box.data.subspan(2);
                            continue;
                        }
                        if(method!=1)bad();
                        box.take(2);auto color=box.big();if(color!=16&&color!=17)bad();
                    }
                }
            }
            if(tag!=0x6a703263||map!=!palette.empty())bad();
        }
        if(src.word()!=0xff4f)bad();
        View quantization,coding;precinct.fill(255);
        auto marker=src.word();
        for(unsigned count=0;marker!=0xff90;marker=src.word()){
            if(++count>1024)bad();
            auto length=src.word();Cursor s{src.take(length-2)};
            if(marker==0xff51){
                if(width)bad();
                s.word();width=s.big();height=s.big();
                if(s.big()||s.big())bad();
                tw=s.big();th=s.big();
                if(s.big()||s.big())bad();
                components=s.word();
                if(!components||components>4||(!palette.empty()&&components!=1)||
                   (opacity&&(components%2||alphaIndex+1!=components)))bad();
                for(unsigned j=0;j<components;++j){
                    unsigned bits=s.byte()+1;
                    if(!j)precision=bits;
                    if(bits!=precision||bits<8||bits>16||(!palette.empty()&&bits!=8))bad();
                    unsigned sx=s.byte(),sy=s.byte();
                    if(!sx||!sy||sx>2||sy>2||(!j&&(sx!=1||sy!=1)))bad();
                    subX[j]=sx-1;subY[j]=sy-1;
                }
                if(subX[1]!=subX[2]||subY[1]!=subY[2]||subX[3]||subY[3])bad();
                if(!width||!height||width>32768||height>32768||!tw||!th||tw>32768||th>32768||
                   width*height>32u*1024*1024)bad();
            }else if(marker==0xff52){
                coding=s.data;auto flags=s.byte();if(!width||layers||flags>1)bad();
                order=s.byte();layers=s.word();auto transform=s.byte();mct=transform==1;
                levels=s.byte();auto a=s.byte(),b=s.byte();
                if(order>1||!layers||layers>64||transform>1||(mct&&components<3)||
                   levels>8||a>4||b>4||s.byte())bad();
                bw=4u<<a;bh=4u<<b;
                auto filter=s.byte();if(filter>1)bad();
                reversible=filter==1;
                if(flags)for(unsigned i=0;i<=levels;i++){
                    unsigned v=s.byte();
                    if(i&&(!(v&15)||!(v>>4)))bad();
                    precinct[i]=v;
                }
            }else if(marker==0xff5c){
                if(!quantization.empty()||s.data.empty())bad();
                quantization=s.data;continue;
            }else if(marker==0xff64)continue;
            else bad();
            if(!s.data.empty())bad();
        }
        if(!layers||quantization.empty()||((subX[1]||subY[1])&&(tw<width||th<height||mct)))bad();
        {
            Cursor s{quantization};
                auto q=s.byte();guard=q>>5;
                if((q&31)!=(reversible?0u:2u))bad();
                for(unsigned i=0;i<=3*levels;++i){
                    auto v=reversible?s.byte()<<8:s.word();
                    exponent[i]=v>>11;
                    if(exponent[i]+guard<2||exponent[i]+guard>20)bad();
                    step[i]=reversible?1.0f:std::ldexp(1+(v&2047)/2048.0f,int(precision)-int(exponent[i]));
                }
            if(!s.data.empty())bad();
        }
        if((tw<width&&tw%(1u<<levels))||(th<height&&th%(1u<<levels)))bad();
        const auto nx=(width+tw-1)/tw,ny=(height+th-1)/th;
        if(nx*ny>4096||nx*ny*layers>32768||
           ((std::min(tw,width)+bw-1)/bw)*((std::min(th,height)+bh-1)/bh)>131072)bad();
        if(sizeOnly)return;
        if(edge&&palette.empty())while(reduce<levels&&down(std::max(width,height),reduce+1)>=edge)++reduce;
        out.width=down(width,reduce);out.height=down(height,reduce);
        if(edge&&out.width*out.height>16u*1024*1024)bad();
        out.pixels.resize(out.width*out.height*4);
        std::vector<Bytes> payload(nx*ny);
        std::vector<unsigned> parts(nx*ny);
        for(unsigned count=0;marker==0xff90;marker=src.word()){
            if(++count>65536||src.word()!=10)bad();
            auto index=src.word(),size=src.big(),part=src.byte(),total=src.byte();
            // Some encoders write the final zero-based part number in TNsot.
            // Require contiguous parts, the complete packet count and EOC.
            if(index>=payload.size()||size<14||parts[index]++!=part||(total&&part>total))bad();
            Cursor partData{src.take(size-12)};
            for(unsigned k=0;;++k){
                auto code=partData.word();if(code==0xff93)break;
                if(k>=32||(code!=0xff53&&code!=0xff5d))bad();
                Cursor body{partData.take(partData.word()-2)};
                if(body.byte()>=components)bad();
                auto ref=code==0xff53?coding.subspan(5):quantization;
                if(code==0xff53&&body.byte()!=coding.front())bad();
                if(!std::equal(ref.begin(),ref.end(),body.data.begin(),body.data.end()))bad();
            }
            auto data=partData.data;
            auto& bytes=payload[index];bytes.insert(bytes.end(),data.begin(),data.end());
        }
        if(marker!=0xffd9)bad();
        for(unsigned i=0;i<payload.size();++i)tile({payload[i]},i%nx*tw,i/nx*th);
    }
};
}
bool has_j2k_signature(View b)noexcept{
    if(b.size()>=24&&b[4]=='j'&&b[5]=='P'&&b[20]=='m'&&b[21]=='j'&&b[22]=='p'&&b[23]=='2')return false;
    constexpr Byte sig[]={0,0,0,12,'j','P',' ',' ',13,10,135,10};
    return (b.size()>=4&&b[0]==255&&b[1]==79&&b[2]==255&&b[3]==81)||
           (b.size()>=sizeof(sig)&&std::equal(std::begin(sig),std::end(sig),b.begin()));
}
std::pair<unsigned,unsigned> j2k_size(View b){
    if(!has_j2k_signature(b)||b.size()>64u*1024*1024)bad();
    Decoder d;d.parse({b},0,true);
    return {d.width,d.height};
}
Image decode_j2k(View b,unsigned edge){
    if(!has_j2k_signature(b)||b.size()>64u*1024*1024)bad();
    Decoder d;d.parse({b},edge);
    if(!d.profile.empty()&&(d.components>=3||!d.palette.empty())){
        HeifColor icc{};icc.profile={0,d.profile.size()};
        try{heif_icc_to_srgb(d.out,d.profile,&icc,2);}
        catch(const HeifUnsupported&){ /* retain the nominal RGB fallback */ }
    }
    return std::move(d.out);
}
}
