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
    saoMerge=235,saoType=236,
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
    {60,0},{13,4}, // SAO merge and type (tables 57, 58)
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
    unsigned width,height,depth,minQt{},ctu,chromaQt{};
    int qp{};
    unsigned chroma;
    bool dual{},dependent{},hidden{},saoY{},saoC{};
    int q[3]{};
    std::optional<HevcVui> vui;
    // H.274 video usability parameters share the colour signalling of
    // the HEIF renderer. Do not fall back to default SDR for tagged HDR.
    void readVui(Bits& s){
        const unsigned size=1+s.ue();
        check(size<=1024);
        s.align();
        std::array<std::uint8_t,1024> payload;
        for(unsigned i=0;i<size;++i)payload[i]=std::uint8_t(s.read(8));
        // The enclosing RBSP has already been de-escaped.
        Bits b{{Bytes(payload).first(size)},0,0,0,true};
        auto& v=vui.emplace();
        const bool progressive=b.read()!=0;
        check(!b.read()); // interlaced
        b.read(2);
        if((v.aspect_present=b.read()!=0)){
            b.read();
            v.aspect_idc=b.read(8);
            if(v.aspect_idc==255){
                v.sar_width=b.read(16);v.sar_height=b.read(16);
                check(v.sar_width&&v.sar_height);
            }
        }
        if((v.overscan_present=b.read()!=0))v.overscan_appropriate=b.read()!=0;
        if((v.color_present=b.read()!=0)){
            v.signal_present=true;
            v.primaries=b.read(8);v.transfer=b.read(8);v.matrix=b.read(8);
            v.full_range=b.read()!=0;
        }
        if((v.chroma_location_present=b.read()!=0)){
            check(chroma==1);
            v.chroma_top=b.ue();v.chroma_bottom=progressive?v.chroma_top:b.ue();
            check(v.chroma_top<=5&&v.chroma_top==v.chroma_bottom);
        }
        if(b.left||!b.r.data.empty())b.stop();
    }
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
        width(p.maxWidth),height(p.maxHeight),depth(p.info.depth),ctu(p.ctu),chroma(p.info.chroma){
        check(p.layers==1&&p.info.slices==1&&!p.inter&&
              (depth==8||depth==10)&&
              (((p.info.profile==1||p.info.profile==65)&&chroma<=1)||
               ((p.info.profile==33||p.info.profile==97)&&chroma!=2)));
        check(width==p.info.width+p.left+p.right&&height==p.info.height+p.top+p.bottom&&
              width%8==0&&height%8==0&&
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
        dual=chroma&&s.read();
        if(dual){
            chromaQt=cbLog+s.ue();
            check(ctu<=6&&chromaQt<=ctu&&!s.ue());
        }
        check(cbLog+s.ue()<=ctu);
        if(s.ue()){s.ue();s.ue();} // inter partition constraints
        bool large=ctu>5&&s.read();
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
        if(chroma)check(!s.read()); // no cross-component prediction
        if(chroma==1)s.read(2);
        check(!s.read()); // palette
        if(chroma==3&&!large)check(!s.read());
        check(!s.read(3)); // IBC, LADF, explicit scaling lists
        bool dep=s.read()!=0,sign=s.read()!=0;
        check(!s.read()&&(!p.ptl||!s.read())&&!s.read()); // boundaries, HRD, field
        if(s.read())readVui(s);
        check(!s.read()); // extension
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
        auto& ph=p.separate?p.ph:b;
        ph.read(poc);
        if(p.separate)ph.stop();
        b.read(); // no_output_of_prior_pics_flag
        if(alf)check(!b.read());
        qp+=b.se();
        check(qp>=-6*int(depth-8)&&qp<=63);
        q[0]=qp+offset;
        if(chroma)for(unsigned i=0;i<2;++i){
            if(sliceOffsets)adjust[i]+=b.se();
            check(adjust[i]>=-12&&adjust[i]<=12);
            q[i+1]=std::clamp(mapping[i].values[q[0]]+adjust[i],-offset,63)+offset;
        }
        if(sao){saoY=b.read()!=0;saoC=chroma&&b.read();}
        dependent=dep&&b.read();
        hidden=!dependent&&sign&&b.read();
        check(b.read());b.align();
    }
};

// H.266 8.4.2. The two angular neighbours wrap through 64 directions.
// The planar candidate is signalled separately from these five.
unsigned lumaMode(Cabac& code,unsigned a,unsigned b){
    const bool listed=code.bin(mpm)!=0;
    if(listed&&!code.bin(nonPlanar+1))return 0;
    std::array<unsigned,5> m{1,50,18,46,54};
    unsigned lo=std::min(a,b),hi=std::max(a,b);
    auto step=[](unsigned x,int d){return 2u+unsigned((int(x)+62+d)%64);};
    if(lo>1&&lo!=hi){
        unsigned dist=hi-lo;
        if(dist==1)m={a,b,step(lo,-1),step(hi,1),step(lo,-2)};
        else if(dist>=62)m={a,b,step(lo,1),step(hi,-1),step(lo,2)};
        else if(dist==2)m={a,b,step(lo,1),step(lo,-1),step(hi,1)};
        else m={a,b,step(lo,-1),step(lo,1),step(hi,-1)};
    }else if(hi>1)m={hi,step(hi,-1),step(hi,1),step(hi,-2),step(hi,2)};
    if(listed){
        unsigned k=0;
        while(k<4&&code.bypass())++k;
        return m[k];
    }
    unsigned v=code.bypass(5);
    if(v>=3)v=2*v-3+code.bypass();
    ++v;
    std::sort(m.begin(),m.end());
    for(auto skip:m)if(v>=skip)++v;
    check(v<=66);
    return v;
}

// Square transform blocks, H.266 8.4.5.2.13. Horizontal modes exchange
// axes. Keep the inverted edge in the same local array as the forward line.
struct Angular {
    int storage[100]{},side[65]{};
    bool vertical,gaussian,colour;
    int angle,inverse,scale,peak;
    Angular(const int* ref,unsigned mode,unsigned log,bool chromatic,int maximum):
        vertical(mode>=34),colour(chromatic),peak(maximum){
        constexpr int slope[]{0,1,2,3,4,6,8,10,12,14,16,18,20,23,26,29,32};
        constexpr int threshold[]{0,0,24,14,2,0};
        int d=vertical?int(mode)-50:18-int(mode);
        gaussian=std::abs(d)!=16&&std::abs(d)>threshold[log];
        angle=d<0?-slope[-d]:slope[d];
        inverse=angle?(16384+std::abs(angle)/2)/std::abs(angle):0;
        int n=1<<log;
        auto line=storage+32;
        for(int k=0;k<=2*n;++k){
            line[k]=ref[vertical?k:-k];side[k]=ref[vertical?-k:k];
        }
        line[2*n+1]=line[2*n+2]=line[2*n];
        if(angle<0)for(int k=1;k<=n;++k)line[-k]=side[std::min(n,(k*inverse+256)>>9)];
        scale=angle>0?std::min(2,int(log)+9-int(std::bit_width(unsigned(3*inverse-2)))):int((log-1)/2);
    }
    int predict(unsigned i,unsigned j)const{
        int x=int(vertical?i:j),y=int(vertical?j:i);
        int pos=angle*(y+1),f=pos&31;
        auto p=storage+32+x+(pos>>5);
        int v=p[1];
        if(f||(!colour&&gaussian)){
            if(colour)v=((32-f)*p[1]+f*p[2]+16)>>5;
            else if(gaussian){
                int a=f>>1;
                v=((16-a)*p[0]+(32-a)*p[1]+(16+a)*p[2]+a*p[3]+32)>>6;
            }else{
                // Table 25 is symmetric about half sample.
                static constexpr int cubic[][4]{
                    {0,64,0,0},{-1,63,2,0},{-2,62,4,0},{-2,60,7,-1},
                    {-2,58,10,-2},{-3,57,12,-2},{-4,56,14,-2},{-4,55,15,-2},
                    {-4,54,16,-2},{-5,53,18,-2},{-6,52,20,-2},{-6,49,24,-3},
                    {-6,46,28,-4},{-5,44,29,-4},{-4,42,30,-4},{-4,39,33,-4},{-4,36,36,-4}};
                int sum=32;
                for(int k=0;k<4;++k)sum+=p[k]*(f<=16?cubic[f][k]:cubic[32-f][3-k]);
                v=std::clamp(sum>>6,0,peak);
            }
        }
        if(angle>=0&&scale>=0&&x<(3<<scale)){
            int w=32>>((2*x)>>scale);
            int delta=angle?side[y+1+(((x+1)*inverse+256)>>9)]-v:side[y+1]-side[0];
            v=std::clamp(v+((delta*w+32)>>6),0,peak);
        }
        return v;
    }
};

// SAO is applied after prediction. Edge classification always uses original
// reconstructed samples, including those across a CTU boundary.
struct Offset {
    unsigned type{},index{};
    int values[4]{};
    void read(Cabac& code,unsigned depth,const Offset* shared){
        type=shared?shared->type:code.bin(saoType)?1+code.bypass():0;
        if(!type)return;
        const int maximum=(1<<(depth-5))-1;
        for(int& a:values)while(a<maximum&&code.bypass())++a;
        if(type==1){
            for(int& a:values)if(a&&code.bypass())a=-a;
            index=code.bypass(5);
        }else{
            values[2]*=-1;values[3]*=-1;
            index=shared?shared->index:code.bypass(2);
        }
    }
    template<class Plane>
    void apply(Plane& p,const std::vector<std::uint16_t>& src,unsigned x,unsigned y,unsigned n,unsigned depth)const{
        if(!type)return;
        constexpr int dx[]{1,0,1,1},dy[]{0,1,1,-1};
        int peak=(1<<depth)-1;
        for(unsigned j=y;j<std::min(y+n,p.height);++j)for(unsigned i=x;i<std::min(x+n,p.width);++i){
            unsigned k=j*p.width+i,v=src[k],bin;
            if(type==1){
                bin=((v>>(depth-5))-index)&31;
                if(bin>=4)continue;
            }else{
                if((dx[index]&&(!i||i+1==p.width))||(dy[index]&&(!j||j+1==p.height)))continue;
                int delta=dx[index]+dy[index]*int(p.width);
                auto sign=[&](unsigned t){return int(v>t)-int(v<t);};
                int cls=sign(src[k-delta])+sign(src[k+delta]);
                if(!cls)continue;
                bin=unsigned(cls<0?cls+2:cls+1);
            }
            p.samples[k]=std::uint16_t(std::clamp(int(v)+values[bin],0,peak));
        }
    }
};

struct Picture {
    const Intra& cfg;
    Cabac code;
    HevcVisiblePicture out{};
    struct Block {std::uint8_t log{},mode{};};
    std::vector<Block> blocks,colour;
    std::vector<std::array<Offset,3>> offsets;
    unsigned sub,cols;
    Picture(const Intra& s,Bits b):cfg(s),code(b,s.qp),blocks((s.width/4)*(s.height/4)),
        colour(s.dual?blocks.size():0),sub(s.chroma==1),cols(((s.width-1)>>s.ctu)+1){
        out.bit_depth=s.depth;out.chroma=s.chroma;out.vui=s.vui;
        if(s.saoY||s.saoC)offsets.resize(cols*(((s.height-1)>>s.ctu)+1));
        for(unsigned c=0;c<(s.chroma?3u:1u);++c){
            auto& p=out.planes[c];
            p.width=s.width>>(c?sub:0);p.height=s.height>>(c?sub:0);
            p.samples.resize(std::size_t(p.width)*p.height);
        }
    }
    Block prior(unsigned x,unsigned y,bool uv=false)const{
        if(x>=cfg.width||y>=cfg.height)return {};
        return (uv?colour:blocks)[(y/4)*(cfg.width/4)+x/4];
    }
    void reconstructBlock(unsigned x,unsigned y,unsigned log,unsigned c,unsigned mode,bool coded){
        unsigned shift=c?sub:0;
        x>>=shift;y>>=shift;log-=shift;
        const unsigned n=1u<<log;
        auto& p=out.planes[c];
        std::vector<int> residual;
        if(coded){
            Residual r{.code=code,.log=log,.channel=c,.dependent=cfg.dependent,.hidden=cfg.hidden};
            residual=r.decode(unsigned(cfg.q[c]),cfg.depth);
        }
        auto pixel=[&](unsigned a,unsigned b)->std::uint16_t&{return p.samples[b*p.width+a];};
        int refs[129];
        auto* corner=refs+64;
        bool have=false;
        int last=1<<(cfg.depth-1);
        const int length=2*int(n);
        for(int i=-length;i<=length;++i){
            unsigned a=x-1+std::max(0,i),b=y-1+std::max(0,-i);
            if(prior(a<<shift,b<<shift,c&&cfg.dual).log){
                last=pixel(a,b);
                if(!have)std::fill(corner-length,corner+i,last);
                have=true;
            }
            corner[i]=last;
        }
        if(!c&&n>=8&&(mode==0||mode==2||mode==34||mode==66)){
            int previous=corner[-length];
            for(int i=1-length;i<length;++i){
                int sample=corner[i];
                corner[i]=(previous+2*sample+corner[i+1]+2)>>2;
                previous=sample;
            }
        }
        const int peak=(1<<cfg.depth)-1;
        auto store=[&](unsigned i,unsigned j,int base){
            if(coded)base+=residual[j*n+i];
            pixel(x+i,y+j)=std::uint16_t(std::clamp(base,0,peak));
        };
        if(mode>1){
            Angular predictor(corner,mode,log,c!=0,peak);
            for(unsigned j=0;j<n;++j)for(unsigned i=0;i<n;++i)store(i,j,predictor.predict(i,j));
            return;
        }
        int sum=0;
        for(int i=1;i<=int(n);++i)sum+=corner[-i]+corner[i];
        int average=(sum+int(n))>>(log+1);
        unsigned scale=(log-1)/2;
        auto weight=[&](unsigned pos){return 32>>std::min(6u,(pos*2)>>scale);};
        for(unsigned j=0;j<n;++j)for(unsigned i=0;i<n;++i){
            int base=average,left=corner[-1-int(j)],top=corner[1+i];
            if(!mode){
                int h=int(n-1-i)*left+int(i+1)*corner[1+n];
                int v=int(n-1-j)*top+int(j+1)*corner[-1-int(n)];
                base=(h+v+int(n))>>(log+1);
            }
            store(i,j,base+(((left-base)*weight(i)+(top-base)*weight(j)+32)>>6));
        }
    }
    void tree(unsigned x,unsigned y,unsigned log,bool uv){
        if(x>=cfg.width||y>=cfg.height)return;
        unsigned n=1u<<log,minLog=uv?cfg.chromaQt:cfg.minQt;
        bool divide=x+n>cfg.width||y+n>cfg.height;
        if(!divide&&log>minLog){
            auto smaller=[&](Block b){return b.log&&b.log<log;};
            auto ctx=unsigned(smaller(prior(x-1,y,uv)))+smaller(prior(x,y-1,uv));
            divide=code.bin(split+ctx)!=0;
        }
        if(divide){
            check(log>minLog&&log>2);
            for(unsigned i=0;i<4;++i)tree(x+(i%2)*(n/2),y+(i/2)*(n/2),log-1,uv);
            return;
        }
        bool hasColour=cfg.chroma&&(!cfg.dual||uv);
        check(log>=2+(hasColour?sub:0)&&log<=5);
        unsigned mode=uv?prior(x+n/2,y+n/2).mode:
            lumaMode(code,prior(x-1,y+n-1).mode,(y&((1u<<cfg.ctu)-1))?prior(x+n-1,y-1).mode:0);
        unsigned cm=mode;
        bool u=false,v=false;
        if(hasColour){
            if(code.bin(chromaMode)){
                constexpr unsigned choices[]{0,50,18,1};
                cm=choices[code.bypass(2)];
                if(cm==mode)cm=66;
            }
            u=code.bin(cb)!=0;v=code.bin(cr+u)!=0;
        }
        if(!uv)reconstructBlock(x,y,log,0,mode,code.bin(luma)!=0);
        if(hasColour){
            reconstructBlock(x,y,log,1,cm,u);
            reconstructBlock(x,y,log,2,cm,v);
        }
        for(unsigned j=y;j<y+n;j+=4)
            std::fill_n((uv?colour:blocks).data()+(j/4)*(cfg.width/4)+x/4,n/4,
                        Block{std::uint8_t(log),std::uint8_t(mode)});
    }
    void unit(unsigned x,unsigned y){
        if(!offsets.empty()){
            unsigned i=(y>>cfg.ctu)*cols+(x>>cfg.ctu);
            auto& o=offsets[i];
            if(x&&code.bin(saoMerge))o=offsets[i-1];
            else if(y&&code.bin(saoMerge))o=offsets[i-cols];
            else{
                if(cfg.saoY)o[0].read(code,cfg.depth,nullptr);
                if(cfg.saoC){
                    o[1].read(code,cfg.depth,nullptr);o[2].read(code,cfg.depth,&o[1]);
                }
            }
        }
        tree(x,y,cfg.ctu,false);
        if(cfg.dual)tree(x,y,cfg.ctu,true);
    }
    void finish(const Parser& p){
        code.end();
        for(unsigned c=0;c<(cfg.chroma?3u:1u);++c){
            auto& plane=out.planes[c];
            unsigned shift=c?sub:0;
            if(c?cfg.saoC:cfg.saoY){
                auto source=plane.samples;
                unsigned size=1u<<(cfg.ctu-shift);
                for(unsigned i=0;i<offsets.size();++i)
                    offsets[i][c].apply(plane,source,(i%cols)*size,(i/cols)*size,size,cfg.depth);
            }
            if(p.left||p.right||p.top||p.bottom){
                unsigned w=p.info.width>>shift,h=p.info.height>>shift;
                for(unsigned j=0;j<h;++j){
                    auto src=plane.samples.data()+(j+(p.top>>shift))*plane.width+(p.left>>shift);
                    auto dst=plane.samples.data()+j*w;
                    if(dst!=src)std::copy_n(src,w,dst);
                }
                plane.width=w;plane.height=h;plane.samples.resize(w*h);
            }
        }
    }
};
HevcVisiblePicture reconstruct(Parser p,std::uint64_t limit){
    Intra s(p,limit);
    Picture pic(s,p.slice);
    for(unsigned y=0;y<s.height;y+=1u<<s.ctu)
        for(unsigned x=0;x<s.width;x+=1u<<s.ctu)
            pic.unit(x,y);
    pic.finish(p);
    return std::move(pic.out);
}
