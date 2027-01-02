// H.266 (01/2026), tables 59–125, intra contexts for this syntax subset.
// The probability initializer and adaptation rate are distinct values.
enum Context : unsigned {
    split=0,
    mpm=9,
    nonPlanar=10,
    chromaMode=12,
    luma=13,
    cb=17,
    cr=19,
    lastX=22,
    lastY=45,
    group=68,
    significant=75,
    parity=138,
    greater=171,
};
struct Model { unsigned init,rate; };
constexpr Model models[]{
    // split (table 59)
    {19,12},{28,13},{38,8},{27,8},{29,13},{38,12},{20,5},{30,9},{31,9},
    // mpm (table 75)
    {45,6},
    // nonPlanar (table 76)
    {13,1},{28,5},
    // chromaMode (table 81)
    {34,5},
    // luma (table 112)
    {15,5},{12,1},{5,8},{7,9},
    // cb (table 113)
    {12,5},{21,0},
    // cr (table 114)
    {33,2},{28,1},{36,0},
    // lastX (table 120)
    {13,8},{5,5},{4,4},{21,5},{14,4},{4,4},{6,5},{14,4},{21,1},{11,0},
    {14,4},{7,1},{14,0},{5,0},{11,0},{21,0},{30,1},{22,0},{13,0},{42,0},
    {12,5},{4,4},{3,4},
    // lastY (table 121)
    {13,8},{5,5},{4,8},{6,5},{13,5},{11,4},{14,5},{6,5},{5,4},{3,0},
    {14,5},{22,4},{6,1},{4,0},{3,0},{6,1},{22,4},{29,0},{20,0},{34,0},
    {12,6},{4,5},{3,5},
    // group (table 122)
    {18,8},{31,5},{25,5},{15,8},{18,5},{20,8},{38,8},
    // significant (table 123)
    {25,12},{19,9},{28,9},{14,10},{25,9},{20,9},{29,9},{30,10},{19,8},{37,8},
    {30,8},{38,10},{11,9},{38,13},{46,8},{54,8},{27,8},{39,8},{39,8},{39,5},
    {44,8},{39,0},{39,0},{39,0},{18,8},{39,8},{39,8},{39,8},{27,8},{39,0},
    {39,4},{39,4},{0,0},{39,0},{39,0},{39,0},{25,12},{27,12},{28,9},{37,13},
    {34,4},{53,5},{53,8},{46,9},{19,8},{46,12},{38,12},{39,8},{52,4},{39,0},
    {39,0},{39,0},{11,8},{39,8},{39,8},{39,8},{19,4},{39,0},{39,0},{39,0},
    {25,13},{28,13},{38,8},
    // parity (table 124)
    {33,8},{25,9},{18,12},{26,13},{34,13},{27,13},{25,10},{26,13},{19,13},{42,13},
    {35,13},{33,13},{19,13},{27,13},{35,13},{35,13},{34,10},{42,13},{20,13},{43,13},
    {20,13},{33,8},{25,12},{26,12},{42,12},{19,13},{27,13},{26,13},{50,13},{35,13},
    {20,13},{43,13},{11,6},
    // greater (table 125)
    {25,9},{25,5},{11,10},{27,13},{20,13},{21,10},{33,9},{12,10},{28,13},{21,13},
    {22,13},{34,9},{28,10},{29,10},{29,10},{30,13},{36,8},{29,9},{45,10},{30,10},
    {23,13},{40,8},{33,8},{27,9},{28,12},{21,12},{37,10},{36,5},{37,9},{45,9},
    {38,9},{46,13},{25,1},{1,5},{40,9},{25,9},{33,9},{11,6},{17,5},{25,9},
    {25,10},{18,10},{4,9},{17,9},{33,9},{26,9},{19,9},{13,9},{33,6},{19,8},
    {20,9},{28,9},{22,10},{40,1},{9,5},{25,8},{18,8},{26,9},{35,6},{25,6},
    {26,9},{35,8},{28,8},{37,9},
};

// Arithmetic decoder, H.266 §9.3.4. A context carries two independent
// estimates. Bypass bits leave both estimates and the range unchanged.
class Cabac {
    struct State {unsigned fast,slow,s,t;};
    State states[std::size(models)];
    Bits bits;
    unsigned range=510,value;
public:
    Cabac(Bits b,int qp):bits(b),value(bits.read(9)){
        check(value<range);
        for(unsigned i=0;i<std::size(models);++i){
            auto [init,rate]=models[i];
            int slope=int(init>>3)-4;
            unsigned p=unsigned(std::clamp(((slope*(std::max(0,qp)-16))>>1)+int(init%8)*18+1,1,127));
            unsigned s=2+(rate>>2);
            states[i]={p<<3,p<<7,s,s+3+(rate&3)};
        }
    }
    unsigned bin(unsigned index){
        check(index<std::size(models));
        auto& m=states[index];
        unsigned p=m.slow+16*m.fast;
        unsigned bit=p>>14;
        unsigned lps=4+(((range>>5)*(std::min(p,32767-p)>>9))>>1);
        range-=lps;
        if(value>=range){value-=range;range=lps;bit^=1;}
        while(range<256){range*=2;value=value*2+bits.read();}
        m.fast=m.fast-(m.fast>>m.s)+((1023*bit)>>m.s);
        m.slow=m.slow-(m.slow>>m.t)+((16383*bit)>>m.t);
        return bit;
    }
    unsigned bypass(unsigned count=1){
        unsigned v=0;
        while(count--){
            value=value*2+bits.read();
            v*=2;
            if(value>=range){value-=range;++v;}
        }
        return v;
    }
    void end(){
        check(value>=range-2&&((bits.current>>bits.left)&1));
        bits.align();
        // Optional cabac_zero_word pairs follow the alignment bits.
        while(!bits.r.data.empty())check(!bits.read(16));
    }
    unsigned rice(int sum){
        const unsigned k=sum<7?0:sum<14?1:sum<28?2:3;
        for(unsigned i=0;i<6;++i)if(!bypass())return (i<<k)+bypass(k);
        unsigned n=k+1;
        while(n<15&&bypass())++n;
        return (4u<<k)+(1u<<n)+bypass(n);
    }
};

// Diagonal scan of the 4x4 groups and of coefficients inside each group.
// A constant stride with two zero guard columns and rows lets all five
// spatial neighbours use the same expression even at the picture edge.
struct Residual {
    static constexpr unsigned pitch=34;
    int levels[pitch*pitch]{};
    unsigned partial[pitch*pitch]{};
    bool active[9*9]{};
    Cabac& code;
    unsigned log,channel;
    bool dependent,hidden;
    unsigned prefix(unsigned axis){
        constexpr unsigned offsets[]={0,0,0,3,6,10};
        const unsigned start=axis+(channel?20:offsets[log]);
        const unsigned shift=channel?std::min(2u,(1u<<log)/8):((log+1)>>2);
        unsigned n=0;
        while(n<2*log-1&&code.bin(start+(n>>shift)))++n;
        return n;
    }
    unsigned coordinate(unsigned n){
        if(n<4)return n;
        unsigned shift=n/2-1;
        return ((2+(n&1))<<shift)+code.bypass(shift);
    }
    struct Position {unsigned x,y;};
    static void scan(unsigned size,Position* out){
        for(unsigned d=0;d<=2*(size-1);++d)
            for(unsigned x=d<size?0:d-size+1;x<=d&&x<size;++x)*out++={x,d-x};
    }
    std::vector<int> decode(unsigned qp,unsigned depth){
        const unsigned size=1u<<log;
        unsigned a=prefix(lastX),b=prefix(lastY);
        unsigned lx=coordinate(a),ly=coordinate(b);
        check(lx<size&&ly<size);
        Position groups[64],positions[16];
        scan(size/4,groups);scan(4,positions);
        unsigned state=0,bins=size*size*7/4;
        bool started=false;
        for(int g=int(size*size/16)-1;g>=0;--g){
            auto [gx,gy]=groups[g];
            bool last=!started;
            if(last&&(gx!=lx/4||gy!=ly/4))continue;
            started=true;
            unsigned gi=gy*9+gx;
            bool infer=g!=0&&!last;
            active[gi]=!infer||code.bin(group+(channel?2:0)+(active[gi+1]||active[gi+9]));
            if(!active[gi])continue;
            unsigned base=4*(gy*pitch+gx);
            auto index=[&](int k){return base+pitch*positions[k].y+positions[k].x;};
            auto sum=[&](unsigned p){
                return levels[p+1]+levels[p+2]+levels[p+pitch]+levels[p+pitch+1]+levels[p+2*pitch];
            };
            auto next=[&](unsigned value){
                if(dependent)state=(state>>1)^(((state^value)&1)<<1);
            };
            unsigned initial=state;
            int first=15;
            if(last)while(index(first)!=ly*pitch+lx)--first;
            int i=first;
            for(;i>=0&&bins>=4;--i){
                unsigned p=index(i),d=4*(gx+gy)+positions[i].x+positions[i].y;
                unsigned total=0,nonzero=0;
                for(unsigned delta:{1u,2u,pitch,pitch+1,2*pitch}){
                    total+=partial[p+delta];nonzero+=partial[p+delta]!=0;
                }
                const bool final=last&&i==first;
                if(!final&&(i||!infer)){
                    unsigned ctx=std::min(3u,(total+1)/2);
                    unsigned q=state?state-1:0;
                    ctx+=channel?36+8*q+(d<2?4:0):12*q+(d<2?8:d<5?4:0);
                    --bins;
                    if(!code.bin(significant+ctx)){next(0);continue;}
                }
                infer=false;
                unsigned ctx=channel?21:0;
                if(!final)ctx+=1+std::min(4u,total-nonzero)+(channel?(d?0:5):!d?15:d<3?10:d<10?5:0);
                unsigned v=1;--bins;
                if(code.bin(greater+ctx)){
                    v+=1+code.bin(parity+ctx);
                    v+=2*code.bin(greater+32+ctx);
                    bins-=2;
                }
                partial[p]=v;next(v);
            }
            for(int j=first;j>i;--j){
                unsigned p=index(j),v=partial[p];
                if(v>=4)v+=2*code.rice(sum(p)-20);
                levels[p]=int(v);
            }
            for(;i>=0;--i){
                unsigned p=index(i);
                int s=sum(p);
                unsigned zero=(state<2?1u:2u)<<(s<7?0:s<14?1:s<28?2:3);
                unsigned v=code.rice(s);
                levels[p]=int(v==zero?0:v+(v<zero));next(unsigned(levels[p]));
            }
            int hi=-1,lo=16,absSum=0;
            for(int j=first;j>=0;--j)if(auto m=levels[index(j)]){
                hi=std::max(j,hi);lo=j;absSum+=m;
            }
            // Keep absolute levels intact for neighbouring Rice contexts.
            state=initial;
            for(int j=first;j>=0;--j){
                unsigned p=index(j);
                int mag=levels[p];
                if(mag){
                    bool neg=hidden&&hi-lo>3&&j==lo?(absSum&1):code.bypass();
                    int v=dependent?2*mag-int(state>1):mag;
                    check(v<=32767+int(neg));
                    coeff[(4*gy+positions[j].y)*size+4*gx+positions[j].x]=neg?-v:v;
                }
                next(unsigned(mag));
            }
        }
        constexpr unsigned scale[]={40,45,51,57,64,72};
        qp+=dependent;
        const auto multiplier=std::int64_t(16*scale[qp%6])<<(qp/6);
        const unsigned shift=depth+log-5+dependent;
        const std::int64_t rounding=std::int64_t(1)<<(shift-1);
        for(unsigned i=0;i<size*size;++i)
            coeff[i]=int(std::clamp<std::int64_t>((coeff[i]*multiplier+rounding)>>shift,-32768,32767));
        return hevc_inverse_transform({coeff,size*size},log,depth,false);
    }
    int coeff[1024]{};
};

// Single-layer IDR, one slice and tile. Do not infer defaults for tools
// that change coding-tree syntax, prediction, quantization or in-loop output.
struct Intra {
    unsigned width,height,depth,minQt{},ctu;
    int qp{};
    bool chroma,dependent{},hidden{};
    int q[3]{};
    // Piecewise chroma QP mapping, including the extrapolated endpoints.
    struct Mapping {
        int values[76]{};
        void init(Bits& bits,int offset){
            int x=26+bits.se(),y=x;
            check(x>=-offset&&x<=62);
            for(int i=-offset;i<=x;++i)values[i+offset]=i;
            unsigned count=bits.ue()+1;check(count<=unsigned(63-x));
            while(count--){
                int delta=int(bits.ue());
                int step=delta+1,rise=delta^int(bits.ue());
                check(x+step<=63&&y+rise<=63);
                for(int k=1;k<=step;++k)values[x+k+offset]=y+(k*rise+step/2)/step;
                x+=step;y+=rise;
            }
            while(x<63){++x;values[x+offset]=std::min(63,++y);}
        }
    };
    explicit Intra(Parser& p,std::uint64_t limit):
        width(p.info.width),height(p.info.height),depth(p.info.depth),ctu(p.ctu),chroma(p.info.chroma==1){
        check(p.layers==1&&p.info.slices==1&&!p.separate&&!p.inter&&!p.cropped&&
              (p.info.profile==1||p.info.profile==65)&&p.info.chroma<=1&&(depth==8||depth==10));
        check(width==p.maxWidth&&height==p.maxHeight&&width%8==0&&height%8==0&&
              std::uint64_t(width)*height<=std::min<std::uint64_t>(limit,64u<<20));
        auto s=p.seq;
        check(!s.read()); // no wavefront synchronization
        s.read(); // no entry points in one tile
        unsigned poc=4+s.read(4);
        check(poc<=16&&!s.read(5)); // no MSB cycle, extra PH or SH bits
        if(p.ptl){
            unsigned buffer=s.ue();
            check(buffer<16&&s.ue()<=buffer);s.ue();
        }
        unsigned cbLog=2+s.ue();check(cbLog<=5&&!s.read());
        minQt=cbLog+s.ue();
        check(minQt<=ctu&&!s.ue()); // quadtree only
        if(chroma)check(!s.read()); // single tree
        check(cbLog+s.ue()<=ctu);
        if(s.ue()){s.ue();s.ue();} // inter partition constraints
        if(ctu>5)s.read();
        check(!s.read(3)); // transform skip, MTS, LFNST
        Mapping mapping[2];
        int offset=6*int(depth-8);
        if(chroma){
            check(!s.read()); // no joint CbCr
            bool shared=s.read()!=0;
            mapping[0].init(s,offset);
            if(shared)mapping[1]=mapping[0];
            else mapping[1].init(s,offset);
        }
        bool sao=s.read()!=0,alf=s.read()!=0;
        if(alf&&chroma)s.read();
        check(!s.read()); // LMCS
        s.read(4); // weighted prediction, long-term references, IDR lists
        bool same=s.read()!=0;
        check(!s.ue()&&(same||!s.ue()));
        s.read();
        if(s.read())s.read();
        bool amvr=s.read()!=0;
        if(s.read())s.read();
        s.read();
        if(s.read())s.read();
        if(s.read())s.read();
        unsigned fewer=s.ue();check(fewer<=5);
        s.read();
        if(s.read()){
            check(s.ue()<=5);s.read();
            if(amvr)s.read();
            if(s.read())s.read();
        }
        s.read(2);
        if(fewer<=4&&s.read()&&fewer<=3)s.ue();
        check(s.ue()<=ctu-2&&!s.read(3)); // ISP, MRL, MIP
        if(chroma){check(!s.read());s.read(2);}
        check(!s.read(4)); // palette, IBC, LADF, explicit scaling lists
        bool dep=s.read()!=0,sign=s.read()!=0;
        check(!s.read()&&(!p.ptl||!s.read())&&!s.read(3)); // boundaries, HRD, field, VUI, extension
        s.stop();
        auto t=p.pic;
        check(!t.read(2)&&t.read()&&!t.read()); // default window, no partition
        t.read();check(t.ue()<=14&&t.ue()<=14);
        check(!t.read(4));
        qp=26+t.se();
        check(!t.read()); // fixed QP
        int adjust[2]{};
        bool sliceOffsets=false;
        if(t.read()){
            check(chroma);
            for(int& v:adjust){v=t.se();check(v>=-12&&v<=12);}
            check(!t.read());
            sliceOffsets=t.read()!=0;
            check(!t.read());
        }
        check(t.read()&&!t.read()&&t.read()); // deblocking explicitly disabled
        check(!t.read(3));t.stop();
        auto& b=p.slice;
        b.read(poc);b.read(); // POC and no_output_of_prior_pics_flag
        if(alf)check(!b.read());
        qp+=b.se();
        check(qp>=-6*int(depth-8)&&qp<=63);
        q[0]=qp+offset;
        if(chroma)for(unsigned i=0;i<2;++i){
            if(sliceOffsets)adjust[i]+=b.se();
            check(adjust[i]>=-12&&adjust[i]<=12);
            q[i+1]=std::clamp(mapping[i].values[q[0]]+adjust[i],-offset,63)+offset;
        }
        if(sao)check(!b.read(chroma?2:1));
        dependent=dep&&b.read();
        hidden=!dependent&&sign&&b.read();
        check(b.read());b.align();
    }
};

// Only reconstructed neighbours may extend the top and left prediction
// lines. luma and chroma share availability because the tree is shared.
struct Picture {
    const Intra& cfg;
    Cabac code;
    HevcVisiblePicture out{};
    std::vector<std::uint8_t> blocks;
    Picture(const Intra& s,Bits b):cfg(s),code(b,s.qp),blocks((s.width/8)*(s.height/8)){
        out.bit_depth=s.depth;out.chroma=s.chroma?1:0;
        for(unsigned c=0;c<(s.chroma?3u:1u);++c){
            auto& p=out.planes[c];
            p.width=s.width>>bool(c);p.height=s.height>>bool(c);
            p.samples.resize(std::size_t(p.width)*p.height);
        }
    }
    unsigned prior(unsigned x,unsigned y)const{
        return x<cfg.width&&y<cfg.height?blocks[(y/8)*(cfg.width/8)+x/8]:0;
    }
    void reconstructBlock(unsigned x,unsigned y,unsigned log,unsigned c,bool dc,bool coded){
        unsigned shift=c!=0;
        x>>=shift;y>>=shift;log-=shift;
        const unsigned n=1u<<log;
        auto& p=out.planes[c];
        std::vector<int> residual;
        if(coded){
            Residual r{.code=code,.log=log,.channel=c,.dependent=cfg.dependent,.hidden=cfg.hidden};
            residual=r.decode(unsigned(cfg.q[c]),cfg.depth);
        }
        auto pixel=[&](unsigned a,unsigned b)->std::uint16_t&{return p.samples[b*p.width+a];};
        int refs[69]{};
        auto* corner=refs+34;
        bool have=false;
        int last=1<<(cfg.depth-1);
        // Walk from bottom-left through the corner to top-right. The
        // first available sample fills any missing leading positions.
        for(int i=-int(n)-2;i<=int(n)+2;++i){
            unsigned a=x-1+std::max(0,i),b=y-1+std::max(0,-i);
            if(prior(a<<shift,b<<shift)){
                last=pixel(a,b);
                if(!have)std::fill(corner-int(n)-2,corner+i,last);
                have=true;
            }
            corner[i]=last;
        }
        int left[33],top[33],sum=0;
        auto ref=[&](int t){
            return !c&&!dc&&n>=8?(corner[t-1]+2*corner[t]+corner[t+1]+2)>>2:corner[t];
        };
        for(unsigned i=0;i<=n;++i){
            left[i]=ref(-1-int(i));top[i]=ref(1+int(i));
            if(i<n)sum+=left[i]+top[i];
        }
        int average=(sum+int(n))>>(log+1);
        unsigned scale=(log-1)/2;
        auto weight=[&](unsigned pos){return 32>>std::min(6u,(pos*2)>>scale);};
        const int peak=(1<<cfg.depth)-1;
        for(unsigned j=0;j<n;++j)for(unsigned i=0;i<n;++i){
            int base=average;
            if(!dc){
                int h=int(n-1-i)*left[j]+int(i+1)*top[n];
                int v=int(n-1-j)*top[i]+int(j+1)*left[n];
                base=(h+v+int(n))>>(log+1);
            }
            base+=((left[j]-base)*weight(i)+(top[i]-base)*weight(j)+32)>>6;
            if(coded)base+=residual[j*n+i];
            pixel(x+i,y+j)=std::uint16_t(std::clamp(base,0,peak));
        }
    }
    void tree(unsigned x,unsigned y,unsigned log){
        if(x>=cfg.width||y>=cfg.height)return;
        unsigned n=1u<<log;
        bool divide=x+n>cfg.width||y+n>cfg.height;
        if(!divide&&log>cfg.minQt){
            auto smaller=[&](unsigned s){return s&&s<log;};
            auto ctx=unsigned(smaller(prior(x-1,y)))+smaller(prior(x,y-1));
            divide=code.bin(split+ctx)!=0;
        }
        if(divide){
            check(log>cfg.minQt&&log>3);
            for(unsigned i=0;i<4;++i)tree(x+(i%2)*(n/2),y+(i/2)*(n/2),log-1);
            return;
        }
        check(log>=3&&log<=5);
        // With only PLANAR/DC neighbours, DC is the first non-planar MPM.
        check(code.bin(mpm));
        bool dc=code.bin(nonPlanar+1)!=0;
        if(dc)check(!code.bypass());
        bool dcChroma=dc,u=false,v=false;
        if(cfg.chroma){
            if(code.bin(chromaMode)){
                unsigned mode=code.bypass(2);
                check((mode==3&&!dc)||(mode==0&&dc));
                dcChroma=mode==3;
            }
            u=code.bin(cb)!=0;v=code.bin(cr+u)!=0;
        }
        bool coded=code.bin(luma)!=0;
        reconstructBlock(x,y,log,0,dc,coded);
        if(cfg.chroma){
            reconstructBlock(x,y,log,1,dcChroma,u);
            reconstructBlock(x,y,log,2,dcChroma,v);
        }
        for(unsigned j=y;j<y+n;j+=8)
            std::fill_n(blocks.data()+(j/8)*(cfg.width/8)+x/8,n/8,std::uint8_t(log));
    }
};
HevcVisiblePicture reconstruct(Parser p,std::uint64_t limit){
    Intra s(p,limit);
    Picture pic(s,p.slice);
    for(unsigned y=0;y<s.height;y+=1u<<s.ctu)
        for(unsigned x=0;x<s.width;x+=1u<<s.ctu)
            pic.tree(x,y,s.ctu);
    pic.code.end();
    return std::move(pic.out);
}
