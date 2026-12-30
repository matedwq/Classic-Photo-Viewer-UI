#include "avc.hpp"
#include "avc_codes.hpp"
#include <algorithm>
#include <bit>
#include <cstdlib>
#include <limits>

namespace cpv::avc {
namespace {
using B=std::span<const std::uint8_t>;
void need(bool ok){if(!ok)throw HeifUnsupported("AVC intra syntax or unsupported profile");}
unsigned take(B& b,unsigned n){
    need(n&&n<=4&&b.size()>=n);
    unsigned v=0;
    for(auto c:b.first(n))v=(v<<8)|c;
    b=b.subspan(n);
    return v;
}
B nal(B& b,unsigned length){
    const auto n=take(b,length);
    need(n>1&&n<=b.size()&&!(b.front()&128));
    auto v=b.first(n);b=b.subspan(n);
    return v;
}
struct Bits {
    std::vector<std::uint8_t> bytes;
    std::size_t pos{},end{};
    Bits(B packet,unsigned type){
        need(!packet.empty()&&(packet[0]&31)==type&&packet.size()<=(64u<<20));
        bytes.reserve(packet.size());
        unsigned run=0;
        for(std::size_t i=1;i<packet.size();++i){
            auto c=packet[i];
            if(run==2){
                need(c>=3);
                if(c==3){need(i+1<packet.size()&&packet[i+1]<=3);run=0;continue;}
            }
            run=c?0:run+1;
            bytes.push_back(c);
        }
        need(!bytes.empty()&&bytes.back());
        end=bytes.size()*8-1-std::countr_zero(unsigned(bytes.back()));
    }
    unsigned bit(){
        need(pos<end);auto i=pos++;
        return (bytes[i>>3]>>(7-(i&7)))&1;
    }
    unsigned read(unsigned n){
        need(n<=32&&n<=end-pos);
        unsigned v=0;
        while(n){auto k=std::min(n,8u-unsigned(pos&7));v=(v<<k)|((bytes[pos>>3]>>(8-(pos&7)-k))&((1u<<k)-1));pos+=k;n-=k;}
        return v;
    }
    unsigned ue(unsigned max=65535){
        unsigned k=0;while(!bit())need(++k<=30);
        const unsigned v=(1u<<k)-1+read(k);need(v<=max);return v;
    }
    int se(unsigned max=32767){
        const auto x=ue(max*2);return x&1?int((x+1)/2):-int(x/2);
    }
};
// Expand the normative prefix codes once at compile time. An invalid edge
// stops immediately, without lookahead into alignment bits or the next NAL.
template<unsigned N> struct Tree {
    int edge[2*N][2]{};
    constexpr Tree(const unsigned (&codes)[N]){
        unsigned nodes=1;
        for(unsigned i=0;i<N;++i)if(codes[i]){
            int p=0;
            for(int j=int(std::bit_width(codes[i]))-2;j>=0;--j){
                auto& q=edge[p][(codes[i]>>j)&1];
                if(!j)q=-1-int(i);
                else {if(!q)q=int(nodes++);p=q;}
            }
        }
    }
    int decode(Bits& b)const{
        int p=0;
        do{p=edge[p][b.bit()];need(p!=0);}while(p>0);
        return -1-p;
    }
};
template<std::size_t N,std::size_t M,std::size_t... I>
constexpr auto trees(const unsigned (&c)[N][M],std::index_sequence<I...>){
    return std::array{Tree<M>(c[I])...};
}
template<std::size_t N,std::size_t M>
constexpr auto trees(const unsigned (&c)[N][M]){
    return trees(c,std::make_index_sequence<N>{});
}
constexpr auto coeffTree=trees(tokens);
constexpr auto zeroTree=trees(zeros);
constexpr auto dcTree=trees(chromaZeros);
constexpr auto runTree=trees(runs);
using Block=std::array<int,16>;
constexpr int zig[]={0,1,4,8,5,2,3,6,9,12,13,10,7,11,14,15};
int residual(Bits& b,int nc,int capacity,Block& out){
    int token=coeffTree[nc<0?4:nc<2?0:nc<4?1:nc<8?2:3].decode(b);
    const int count=token/4,ones=token%4;
    need(count<=capacity&&ones<=count);
    if(!count)return 0;
    int levels[16]{};
    for(int i=0;i<ones;++i)levels[i]=b.bit()?-1:1;
    unsigned suffix=count>10&&ones<3;
    for(int i=ones;i<count;++i){
        unsigned prefix=0;
        while(!b.bit())need(++prefix<=19);
        unsigned size=(prefix==14&&!suffix)?4:prefix>=15?prefix-3:suffix;
        unsigned code=(std::min(prefix,15u)<<suffix)+b.read(size);
        if(prefix>=15&&!suffix)code+=15;
        if(prefix>=16)code+=(1u<<(prefix-3))-4096;
        if(i==ones&&ones<3)code+=2;
        need(code<=65535);
        levels[i]=(code&1)?-int((code+1)/2):int((code+2)/2);
        if(!suffix)suffix=1;
        if(suffix<6&&std::abs(levels[i])>(3<<(suffix-1)))++suffix;
    }
    int left=0;
    if(count<capacity)left=capacity==4?dcTree[count-1].decode(b):zeroTree[count-1].decode(b);
    need(left<=capacity-count);
    for(int i=0;i<count;++i){
        int pos=count-i-1+left;
        out[capacity==4?pos:zig[pos+(capacity==15)]]=levels[i];
        if(left&&i+1<count){
            int run=runTree[std::min(left,7)-1].decode(b);
            need(run<=left);left-=run;
        }
    }
    return count;
}
void hrd(Bits& b){
    unsigned n=b.ue(31)+1;b.read(8);
    for(unsigned i=0;i<n;++i){b.ue(0x7ffffffe);b.ue(0x7ffffffe);b.bit();}
    b.read(20);
}
HevcVui vui(Bits& b){
    HevcVui v;
    if(b.bit()){
        unsigned a=b.read(8);
        if(a==255){const auto w=b.read(16);need(w&&b.read(16)==w);}
        else need(a<=1);
    }
    if(b.bit())b.bit();
    if(b.bit()){
        v.signal_present=true;v.video_format=b.read(3);v.full_range=b.bit();
        if(b.bit()){
            v.color_present=true;v.primaries=b.read(8);v.transfer=b.read(8);v.matrix=b.read(8);
        }
    }
    if(b.bit()){
        v.chroma_location_present=true;v.chroma_top=b.ue(5);v.chroma_bottom=b.ue(5);
        need(v.chroma_top==v.chroma_bottom);
    }
    if(b.bit()){b.read(32);b.read(32);b.bit();}
    bool a=b.bit();if(a)hrd(b);
    bool d=b.bit();if(d)hrd(b);
    if(a||d)b.bit();
    b.bit();
    if(b.bit()){b.bit();for(int i=0;i<6;++i)b.ue();}
    return v;
}
struct Parameters {
    unsigned num{},poc{},order{},cols{},rows{},left{},top{},pid{};
    bool bottom{},filter{},constant{},redundant{};
    int start{},offset[2]{};
    std::optional<HevcVui> color;
    Parameters(B seq,B pic,unsigned w,unsigned h,std::uint64_t limit){
        Bits b(seq,7);
        auto profile=b.read(8);
        need((profile==66||profile==77||profile==100)&&!(b.read(8)&3));
        b.read(8);
        auto id=b.ue(31);
        if(profile==100)need(b.ue(3)==1&&!b.ue()&&!b.ue()&&!b.bit()&&!b.bit());
        num=b.ue(12)+4;poc=b.ue(2);
        if(poc==0)order=b.ue(12)+4;
        if(poc==1){
            constant=b.bit();b.se();b.se();auto n=b.ue(255);while(n--)b.se();
        }
        b.ue(16);b.bit();
        cols=b.ue(2047)+1;rows=b.ue(2047)+1;
        need(b.bit()&&std::uint64_t(cols)*rows*256<=std::min(limit,std::uint64_t(32u<<20)));
        b.bit();
        unsigned right=0,bottomCrop=0;
        if(b.bit()){left=b.ue()*2;right=b.ue()*2;top=b.ue()*2;bottomCrop=b.ue()*2;}
        need(w&&h&&left+right<cols*16&&top+bottomCrop<rows*16&&
             w==cols*16-left-right&&h==rows*16-top-bottomCrop);
        if(b.bit())color=vui(b);
        need(b.pos==b.end);
        Bits p(pic,8);pid=p.ue(255);
        need(p.ue(31)==id&&!p.bit());
        bottom=p.bit();need(!p.ue());
        p.ue(31);p.ue(31);p.read(3);
        start=26+p.se(26);need(start<=51);
        p.se(26);offset[0]=offset[1]=p.se(12);
        filter=p.bit();p.bit();redundant=p.bit();
        if(p.pos<p.end){
            need(!p.bit()&&!p.bit());
            offset[1]=p.se(12);
        }
        need(p.pos==p.end);
    }
};
constexpr int scale[][3]={{10,13,16},{11,14,18},{13,16,20},{14,18,23},{16,20,25},{18,23,29}};
void dc4(Block& v,int qp){
    auto row=[](int* p,int n){
        int a=p[0]+p[3*n],b=p[n]+p[2*n],c=p[0]-p[3*n],d=p[n]-p[2*n];
        p[0]=a+b;p[n]=c+d;p[2*n]=a-b;p[3*n]=c-d;
    };
    for(int i=0;i<4;++i)row(&v[4*i],1);
    for(int i=0;i<4;++i)row(&v[i],4);
    for(auto& x:v){
        auto y=(std::int64_t(x)*(scale[qp%6][0]<<(qp/6))+2)>>2;
        need(y>=-67108864&&y<=67108864);x=int(y);
    }
}
void dc2(Block& v,int qp){
    const int a=v[0]+v[1],b=v[0]-v[1],c=v[2]+v[3],d=v[2]-v[3];
    v[0]=a+c;v[1]=b+d;v[2]=a-c;v[3]=b-d;
    for(int i=0;i<4;++i)v[i]=(v[i]*(scale[qp%6][0]<<(qp/6)))>>1;
}
int chromaQ(int q){
    constexpr int table[]={29,30,31,32,32,33,34,34,35,35,36,36,37,37,37,38,38,38,39,39,39,39};
    return q<30?std::max(0,q):table[std::min(51,q)-30];
}
int clip(int v){return std::clamp(v,0,255);}
void reconstruct(std::uint8_t* dst,int pitch,Block& v,int qp,bool dc){
    for(int k=dc;k<16;++k){
        const auto mul=scale[qp%6][(k&1)+((k>>2)&1)]<<(qp/6);
        v[k]*=mul;
        need(v[k]>=-67108864&&v[k]<=67108864);
    }
    auto row=[](int* p,int n){
        const int a=p[0]+p[2*n],b=p[0]-p[2*n],c=(p[n]>>1)-p[3*n],d=p[n]+(p[3*n]>>1);
        p[0]=a+d;p[n]=b+c;p[2*n]=b-c;p[3*n]=a-d;
    };
    for(int i=0;i<4;++i)row(&v[i*4],1);
    for(int i=0;i<4;++i)row(&v[i],4);
    for(int i=0;i<16;++i){
        auto& px=dst[(i/4)*pitch+(i%4)];
        px=std::uint8_t(clip(px+((v[i]+32)>>6)));
    }
}

using Byte=std::uint8_t;
struct Plane {
    int pitch;
    std::vector<Byte> pixels,counts;
    Plane(int w,int h):pitch(w),pixels(w*h),counts(w*h/16){}
    int index(int x,int y)const{return (y/4)*(pitch/4)+x/4;}
    int context(int x,int y)const{
        int i=index(x,y),a=x?counts[i-1]:0,c=y?counts[i-pitch/4]:0;
        return x&&y?(a+c+1)>>1:a+c;
    }
    Byte* at(int x,int y){return pixels.data()+y*pitch+x;}

    void predict(int x,int y,int mode,bool chroma){
        const int n=chroma?8:16,h=n/2;
        Byte* p=at(x,y);
        if(chroma)mode=mode==2?0:mode==0?2:mode;
        if(!mode){
            need(y);for(int j=0;j<n;++j)std::copy_n(p-pitch,n,p+j*pitch);
        }else if(mode==1){
            need(x);for(int j=0;j<n;++j)std::fill_n(p+j*pitch,n,p[j*pitch-1]);
        }else if(mode==2){
            const int side=chroma?4:16;
            for(int j=0;j<n;j+=side)for(int i=0;i<n;i+=side){
                const bool above=y&&(!x||i>=j),left=x&&(!y||i<=j);
                const int count=side*(int(above)+int(left));
                int s=0;
                for(int k=0;k<side;++k){
                    if(above)s+=p[i+k-pitch];
                    if(left)s+=p[(j+k)*pitch-1];
                }
                for(int k=0;k<side;++k)std::fill_n(p+(j+k)*pitch+i,side,count?(s+count/2)/count:128);
            }
        }else{
            need(x&&y);
            int H=0,V=0;
            for(int i=1;i<=h;++i){
                H+=i*(p[h-1+i-pitch]-p[h-1-i-pitch]);
                V+=i*(p[(h-1+i)*pitch-1]-p[(h-1-i)*pitch-1]);
            }
            auto slope=[chroma](int s){return chroma?(17*s+16)>>5:(5*s+32)>>6;};
            int a=16*(p[n-1-pitch]+p[(n-1)*pitch-1]),b=slope(H),c=slope(V);
            for(int j=0;j<n;++j)for(int i=0;i<n;++i)
                p[j*pitch+i]=Byte(clip((a+b*(i+1-h)+c*(j+1-h)+16)>>5));
        }
    }
    void predict4(int x,int y,int index4,int mode){
        Byte* p=at(x,y);
        need((x||mode==0||mode==2||mode==3||mode==7)&&(y||mode==1||mode==2||mode==8));
        int t[10]{},l[10]{},sum=0;
        if(x&&y)t[0]=l[0]=p[-pitch-1];
        for(int i=1;i<=4;++i){
            if(y)sum+=t[i]=p[i-1-pitch];
            if(x)sum+=l[i]=p[(i-1)*pitch-1];
        }
        bool extend=x+4==pitch||index4==3||index4==7||index4==11||index4==13||index4==15;
        for(int i=5;i<=9;++i){
            t[i]=i==9?t[8]:y&&!extend?p[i-1-pitch]:t[4];l[i]=l[4];
        }
        const int count=(int(x>0)+int(y>0))*4;
        const int dc=count?(sum+count/2)/count:128;
        const bool swap=mode==6||mode==8;
        auto ref=[&](int q){return (swap!=(q<0)?l:t)[std::abs(q)];};
        auto avg=[&](int q){return (ref(q-1)+2*ref(q)+ref(q+1)+2)>>2;};
        auto half=[&](int q){return (ref(q)+ref(q+1)+1)>>1;};
        for(int j=0;j<4;++j)for(int i=0;i<4;++i){
            int a=swap?j:i,b=swap?i:j,v=dc;
            switch(mode){
                case 0:v=t[i+1];break;
                case 1:v=l[j+1];break;
                case 3:v=avg(i+j+2);break;
                case 4:v=avg(i-j);break;
                case 5:case 6:{
                    int z=2*a-b;
                    v=z<0?avg(z+1):z&1?avg((z+1)/2):half(z/2);
                    break;
                }
                case 7:case 8:v=b&1?avg(a+b/2+2):half(a+b/2+1);break;
            }
            p[j*pitch+i]=Byte(v);
        }
    }
    // ITU-T H.264 section 8.7. All neighbours of an intra macroblock
    // have boundary strength 4 externally and 3 on the internal edges.
    void edge(Byte* q,int step,int across,int n,int qp,int da,int db,bool strong,bool chroma){
        const int indexA=std::clamp(qp+da,0,51),alpha=alphaThreshold[indexA];
        const int beta=betaThreshold[std::clamp(qp+db,0,51)];
        if(!alpha||!beta)return;
        for(int i=0;i<n;++i){
            if(i)q+=across;
            const int p0=q[-step],p1=q[-2*step],q0=q[0],q1=q[step];
            if(std::abs(p0-q0)>=alpha||std::abs(p1-p0)>=beta||std::abs(q1-q0)>=beta)continue;
            int p2=q[-3*step],q2=q[2*step];
            const bool a=!chroma&&std::abs(p2-p0)<beta,b=!chroma&&std::abs(q2-q0)<beta;
            if(strong){
                bool close=std::abs(p0-q0)<(alpha/4+2);
                if(a&&close){
                    q[-step]=Byte((p2+2*p1+2*p0+2*q0+q1+4)>>3);
                    q[-2*step]=Byte((p2+p1+p0+q0+2)>>2);
                    q[-3*step]=Byte((2*q[-4*step]+3*p2+p1+p0+q0+4)>>3);
                }else q[-step]=Byte((2*p1+p0+q1+2)>>2);
                if(b&&close){
                    q[0]=Byte((q2+2*q1+2*q0+2*p0+p1+4)>>3);
                    q[step]=Byte((q2+q1+q0+p0+2)>>2);
                    q[2*step]=Byte((2*q[3*step]+3*q2+q1+q0+p0+4)>>3);
                }else q[0]=Byte((2*q1+q0+p1+2)>>2);
            }else{
                int c=clip3[indexA],max=c+(chroma?1:int(a)+int(b));
                int d=std::clamp((4*(q0-p0)+p1-q1+4)>>3,-max,max);
                q[-step]=Byte(clip(p0+d));q[0]=Byte(clip(q0-d));
                int mid=(p0+q0+1)>>1;
                if(a)q[-2*step]=Byte(p1+std::clamp((p2+mid-2*p1)>>1,-c,c));
                if(b)q[step]=Byte(q1+std::clamp((q2+mid-2*q1)>>1,-c,c));
            }
        }
    }
};

constexpr int dx(int i){return 4*((i&1)+((i>>1)&2));}
constexpr int dy(int i){return 4*(((i>>1)&1)+((i>>2)&2));}
HevcVisiblePicture picture(const Parameters& s,B packet,unsigned w,unsigned h){
    Bits b(packet,5);
    need((packet[0]&96)&&!b.ue()&&b.ue(9)%5==2&&b.ue(255)==s.pid&&!b.read(s.num));
    b.ue();
    if(!s.poc){b.read(s.order);if(s.bottom)b.se();}
    if(s.poc==1&&!s.constant){b.se();if(s.bottom)b.se();}
    if(s.redundant)need(!b.ue());
    b.read(2);
    int qp=s.start+b.se(51);
    need(qp>=0&&qp<=51);
    bool filter=!s.filter||b.ue(2)!=1;
    int da=0,db=0;
    if(s.filter&&filter){da=b.se(6)*2;db=b.se(6)*2;}
    const int cols=int(s.cols),rows=int(s.rows);
    Plane planes[]={{cols*16,rows*16},{cols*8,rows*8},{cols*8,rows*8}};
    auto& luma=planes[0];
    std::vector<Byte> modes(luma.counts.size(),2),quality(cols*rows);
    for(int my=0;my<rows;++my)for(int mx=0;mx<cols;++mx){
        const int x=mx*16,y=my*16;
        const int type=int(b.ue(25));
        if(type==25){
            while(b.pos&7)need(!b.bit());
            for(int c=0;c<3;++c){
                auto& plane=planes[c];
                int n=c?8:16;
                for(int j=0;j<n;++j){
                    auto dst=plane.at(mx*n,my*n+j);
                    for(int i=0;i<n;++i)dst[i]=Byte(b.read(8));
                    if(!(j&3))std::fill_n(&plane.counts[plane.index(mx*n,my*n+j)],n/4,16);
                }
            }
            continue;
        }
        if(!type)for(int i=0;i<16;++i){
            int u=x+dx(i),v=y+dy(i),k=luma.index(u,v);
            int pred=u&&v?std::min(modes[k-1],modes[k-luma.pitch/4]):2;
            if(b.bit())modes[k]=Byte(pred);
            else {int rem=int(b.read(3));modes[k]=Byte(rem+(rem>=pred));}
        }
        int cm=int(b.ue(3));
        int cbp=type?16*(((type-1)/4)%3)+(type>=13?15:0):intraCBP[b.ue(47)];
        if(type||cbp){int change=b.se(26);need(change<=25);qp=(qp+change+52)%52;}
        quality[my*cols+mx]=Byte(qp);
        Block dc{};
        if(type){
            luma.predict(x,y,(type-1)&3,false);
            residual(b,luma.context(x,y),16,dc);dc4(dc,qp);
        }
        for(int i=0;i<16;++i){
            int u=x+dx(i),v=y+dy(i),k=luma.index(u,v);
            if(!type)luma.predict4(u,v,i,modes[k]);
            Block block{};
            if(cbp&(1<<(i/4)))luma.counts[k]=Byte(residual(b,luma.context(u,v),type?15:16,block));
            if(type)block[0]=dc[dy(i)+dx(i)/4];
            if(luma.counts[k]||block[0])reconstruct(luma.at(u,v),luma.pitch,block,qp,type!=0);
        }
        Block uv[2]{};
        if(cbp>=16)for(auto& planeDC:uv)residual(b,-1,4,planeDC);
        for(int c=0;c<2;++c){
            auto& plane=planes[1+c];
            plane.predict(x/2,y/2,cm,true);
            if(cbp<16)continue;
            int q=chromaQ(qp+s.offset[c]);
            dc2(uv[c],q);
            for(int i=0;i<4;++i){
                int u=x/2+dx(i),v=y/2+dy(i),k=plane.index(u,v);
                Block block{};
                if(cbp>=32)plane.counts[k]=Byte(residual(b,plane.context(u,v),15,block));
                block[0]=uv[c][i];
                if(block[0]||plane.counts[k])reconstruct(plane.at(u,v),plane.pitch,block,q,true);
            }
        }
    }
    need(b.pos==b.end);
    HevcVisiblePicture pic;
    pic.bit_depth=8;pic.chroma=1;pic.vui=s.color;
    for(int c=0;c<3;++c){
        auto& p=planes[c];int n=c?8:16;
        auto q=[&](int k){return c?chromaQ(quality[k]+s.offset[c-1]):int(quality[k]);};
        if(filter)for(int y=0;y<rows;++y)for(int x=0;x<cols;++x){
            int k=y*cols+x,here=q(k);
            for(int i=x?0:4;i<n;i+=4)
                p.edge(p.at(x*n+i,y*n),1,p.pitch,n,i?here:(here+q(k-1)+1)/2,da,db,!i,c!=0);
            for(int i=y?0:4;i<n;i+=4)
                p.edge(p.at(x*n,y*n+i),p.pitch,1,n,i?here:(here+q(k-cols)+1)/2,da,db,!i,c!=0);
        }
        auto& out=pic.planes[c];
        out.width=w>>(c!=0);out.height=h>>(c!=0);
        out.samples.reserve(out.width*out.height);
        for(unsigned y=0;y<out.height;++y){
            auto row=p.at(int(s.left>>(c!=0)),int((s.top>>(c!=0))+y));
            out.samples.insert(out.samples.end(),row,row+out.width);
        }
    }
    return pic;
}
} // namespace
} // namespace cpv::avc

namespace cpv {
HevcVisiblePicture decode_avc_intra(std::span<const std::uint8_t> config,
        std::span<const std::uint8_t> sample,unsigned width,unsigned height,std::uint64_t limit){
    using namespace avc;
    need(config.size()>=7&&config[0]==1&&(config[4]&252)==252&&config[5]==225);
    unsigned length=1+(config[4]&3);
    need(length!=3);
    auto fields=config.subspan(6);
    auto seq=nal(fields,2);
    need(seq.size()>=4&&std::equal(seq.begin()+1,seq.begin()+4,config.begin()+1)&&take(fields,1)==1);
    auto pic=nal(fields,2);
    if(!fields.empty())need(config[1]==100&&take(fields,4)==0xfdf8f800);
    need(fields.empty());
    Parameters s(seq,pic,width,height,limit);
    B slice;
    unsigned units=0;
    while(!sample.empty()){
        need(++units<=256);
        auto packet=nal(sample,length);
        switch(packet[0]&31){
            case 5:need(slice.empty());slice=packet;break;
            case 6:case 9:case 12:break; // SEI, access unit delimiter, filler
            default:need(false);
        }
    }
    need(!slice.empty());
    return picture(s,slice,width,height);
}
} // namespace cpv
