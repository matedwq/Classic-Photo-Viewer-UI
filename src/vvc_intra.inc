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
    saoMerge=235,saoType=236,alfFlag=237,alfAps=246,alfAlt=247,
    splitQt=249,skipI=255,copyI=256,bdY=257,bdC=258,matrix=259,refLine=263,ispFlag=264,
    linearC=265,deltaQ=266,jointFlag=268,skipTx=271,lowFreq=273,orientation=276,binarySplit=281,refMore=285,linearMode=286,mtsIndex=287,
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
    {62,0},{39,0},{39,0},{54,4},{39,0},{39,0},{31,1},{39,0},{39,0},
    {46,0},{11,0},{11,0}, // ALF (tables 52, 53 and 56)
    {27,0},{6,8},{15,8},{25,12},{19,12},{37,8}, // 60
    {0,5},{17,1},{19,1},{1,1}, // 64, 65, 69, 77
    {33,9},{49,10},{50,9},{25,6},{25,5},{33,9},{59,4}, // 71-73, 79
    {35,8},{35,8},{12,1},{21,1},{35,0},{25,1},{9,1}, // 115, 119, 118
    {28,9},{52,9},{42,10}, // 97
    {43,9},{42,8},{29,9},{27,8},{44,5},{36,12},{45,13},{36,12},{45,13}, // 61 and 62
    {60,8}, // second bin of intra_luma_ref_idx
    {27,9}, // cclm_mode_idx, table 80
    {29,8},{0,0},{28,9},{0,0}, // mts_idx, table 98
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
#include "vvc_transform.inc"
#include "vvc_low_frequency.inc"
static int wideMode(int mode,unsigned log,unsigned rows){
    int ratio=std::abs(int(log)-int(rows));
    int gap=ratio>1?8+2*ratio:8;
    if(log>rows&&mode>=2&&mode<gap)return mode+65;
    if(rows>log&&mode<=66&&mode>68-gap)return mode-67;
    return mode;
}
static void lowTransform(int* input,unsigned w,unsigned h,int mode,unsigned index){
    unsigned set=mode>=0&&mode<2?0:mode<13||mode>=56?1:mode<24||mode>=45?2:3;
    unsigned n=std::min(w,h)>=8?8:4;
    unsigned k=2*set+index-1;
    unsigned start=n==4?k:8+3*k;
    int values[16];unsigned count=0;
    for(unsigned d=0;d<7;++d)for(unsigned x=d<4?0:d-3;x<=d&&x<4;++x)
        values[count++]=input[(d-x)*w+x];
    if(w==h&&w<=8)count=8;
    for(unsigned i=0;i<(n==8?48u:16u);++i){
        int v=64;
        for(unsigned j=0;j<count;++j)v+=values[j]*lowMatrices[start+i/16][j][i%16];
        unsigned x=i<32?i%n:i%4,y=i<32?i/n:4+(i-32)/4;
        if(mode>34)std::swap(x,y);
        input[y*w+x]=std::clamp(v>>7,-32768,32767);
    }
}
struct Transform {
    std::vector<int> levels;
    bool ac{},outside{},highBand{};
    unsigned mts{};
    std::vector<int> inverse(unsigned log,unsigned rows,unsigned depth,bool sine,int mode,unsigned low){
        if(levels.empty())return {};
        unsigned w=1u<<log,h=1u<<rows;
        if(low)lowTransform(levels.data(),w,h,mode,low);
        // Table 39. In implicit mode each axis selects its own kernel.
        unsigned horizontal=mts?1+((mts-1)&1):unsigned(sine&&!low&&w<=16);
        unsigned vertical=mts?1+((mts-1)>>1):unsigned(sine&&!low&&h<=16);
        if(log!=rows||horizontal||vertical)
            return inverseBlock(levels.data(),w,h,depth,horizontal,vertical);
        return hevc_inverse_transform(levels,log,depth,false);
    }
};
struct Residual {
    static constexpr unsigned pitch=34;
    int levels[pitch*pitch]{};
    unsigned partial[pitch*pitch]{};
    bool active[9*9]{};
    Cabac& code;
    unsigned log,logH,channel;
    bool dependent,hidden;
    bool ac{},outside{},highBand{};
    unsigned prefix(unsigned axis,unsigned length){
        constexpr unsigned offsets[]={0,0,0,3,6,10};
        const unsigned start=axis+(channel?20:offsets[length]);
        const unsigned shift=channel?std::min(2u,(1u<<length)/8):((length+1)>>2);
        unsigned n=0;
        while(n<2*length-1&&code.bin(start+(n>>shift)))++n;
        return n;
    }
    unsigned coordinate(unsigned n){
        if(n<4)return n;
        unsigned shift=n/2-1;
        return ((2+(n&1))<<shift)+code.bypass(shift);
    }
    struct Position {unsigned x,y;};
    static void scan(unsigned w,unsigned h,Position* out){
        for(unsigned d=0;d<w+h-1;++d)
            for(unsigned x=d<h?0:d-h+1;x<=d&&x<w;++x)*out++={x,d-x};
    }
    Transform decode(unsigned qp,unsigned depth){
        const unsigned size=1u<<log,rows=1u<<logH;
        unsigned a=prefix(lastX,log),b=prefix(lastY,logH);
        unsigned lx=coordinate(a),ly=coordinate(b);
        check(lx<size&&ly<rows);
        Position groups[64],positions[16];
        scan(size/4,rows/4,groups);scan(4,4,positions);
        unsigned state=0,bins=size*rows*7/4;
        bool started=false;
        for(int g=int(size*rows/16)-1;g>=0;--g){
            auto [gx,gy]=groups[g];
            bool last=!started;
            if(last&&(gx!=lx/4||gy!=ly/4))continue;
            started=true;
            unsigned gi=gy*9+gx;
            bool infer=g!=0&&!last;
            active[gi]=!infer||code.bin(group+(channel?2:0)+(active[gi+1]||active[gi+9]));
            if(!active[gi])continue;
            highBand|=gx>3||gy>3;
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
            if(last){
                ac=first>0||g>0;
                outside=g>0||(first>7&&log==logH&&log<=3);
            }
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
        constexpr unsigned scale[][6]{{40,45,51,57,64,72},{57,64,72,80,90,102}};
        unsigned odd=(log+logH)&1;
        qp+=dependent;
        const auto multiplier=std::int64_t(16*scale[odd][qp%6])<<(qp/6);
        const unsigned shift=depth+odd+(log+logH)/2-5+dependent;
        const std::int64_t rounding=std::int64_t(1)<<(shift-1);
        for(unsigned i=0;i<size*rows;++i)
            coeff[i]=int(std::clamp<std::int64_t>((coeff[i]*multiplier+rounding)>>shift,-32768,32767));
        return {{coeff,coeff+size*rows},ac,outside,highBand};
    }
    int coeff[1024]{};
};

// Single-layer IDR, one slice and tile. Do not infer defaults for tools
// that change coding-tree syntax, prediction, quantization or in-loop output.
#include "vvc_alf.inc"
struct Intra {
    Alf adaptive;
    unsigned width,height,depth,minQt{},ctu,chromaQt{};
    int qp{};
    unsigned chroma;
    bool dual{},dependent{},hidden{},saoY{},saoC{};
    // QP values include the bit depth offset. Store the adjusted chroma
    // maps once, including the independent joint CbCr column.
    int chromaTable[3][76]{};
    int quant(unsigned y,unsigned component)const{
        return component?chromaTable[component-1][y]:int(y);
    }
    int q[4]{},beta[3]{},tc[3]{};
    bool deblock=true,ibc{},bdpcm{},mip{},mrl{},isp{},cclm{},verticalChroma{},lfnst{},joint{},delta{},jointSign{};
    unsigned ts{},subdiv{},minCb{};bool mts{},explicitMts{};
    struct Limits {
        unsigned depth{},binary{},ternary{};
        void read(Bits& bits,unsigned minimum,unsigned ctu){
            depth=bits.ue();check(depth<=2*(ctu-2));
            if(depth){
                binary=minimum+bits.ue();ternary=minimum+bits.ue();
                check(binary<=ctu&&ternary<=std::max(6u,minimum));
            }
        }
    } limits[2];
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
        width(p.info.width+p.left+p.right),height(p.info.height+p.top+p.bottom),depth(p.info.depth),ctu(p.ctu),chroma(p.info.chroma){
        check(p.info.slices==1&&!p.inter&&
              (depth==8||depth==10)&&
              (((p.info.profile==1||p.info.profile==65)&&chroma<=1)||
               ((p.info.profile==33||p.info.profile==97)&&chroma!=2)));
        check(width<=p.maxWidth&&height<=p.maxHeight&&
              width%8==0&&height%8==0&&
              std::uint64_t(width)*height<=std::min<std::uint64_t>(limit,64u<<20));
        auto s=p.seq;
        check(!s.read()); // no wavefront synchronization
        s.read(); // no entry points in one tile
        unsigned poc=4+s.read(4);
        check(poc<=16&&!s.read(5)); // no MSB cycle, extra PH or SH bits
        if(p.ptl){
            unsigned count=p.layers>1&&s.read()?p.layers:1;
            while(count--){
                unsigned buffer=s.ue();
                check(buffer<16&&s.ue()<=buffer);s.ue();
            }
        }
        unsigned cbLog=minCb=2+s.ue();check(cbLog<=5);
        bool overrideTree=s.read()!=0;
        minQt=cbLog+s.ue();
        check(minQt<=ctu);limits[0].read(s,minQt,ctu);
        dual=chroma&&s.read();
        if(dual){
            chromaQt=cbLog+s.ue();
            check(chromaQt<=ctu);limits[1].read(s,chromaQt,ctu);
        }
        check(cbLog+s.ue()<=ctu);
        if(s.ue()){s.ue();s.ue();} // inter partition constraints
        bool large=ctu>5&&s.read();
        if(s.read()){ts=2+s.ue();check(ts<=5);bdpcm=s.read()!=0;}
        mts=s.read()!=0;
        if(mts){explicitMts=s.read()!=0;s.read();}
        lfnst=s.read()!=0;
        Mapping mapping[3];
        int offset=6*int(depth-8);
        if(chroma){
            joint=s.read()!=0;
            bool shared=s.read()!=0;
            mapping[0].init(s,offset);
            if(shared)mapping[2]=mapping[1]=mapping[0];
            else{mapping[1].init(s,offset);if(joint)mapping[2].init(s,offset);}
        }
        bool sao=s.read()!=0,alf=s.read()!=0;
        bool cc=alf&&chroma&&s.read();
        bool lmcs=s.read()!=0,weighted=s.read(2)!=0,longTerm=s.read()!=0;
        check(!s.read()); // no IDR reference lists
        unsigned lists=s.read()?1:2;
        while(lists--){
            auto n=s.ue();check(n<=64);
            while(n--){
                unsigned entries=s.ue();check(entries<=29);
                bool later=longTerm&&entries&&s.read();
                for(unsigned j=0;j<entries;++j){
                    if(!longTerm||s.read()){
                        if(s.ue()||!j||!weighted)s.read();
                    }else if(!later)s.read(poc);
                }
            }
        }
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
        check(s.ue()<=ctu-2);
        isp=s.read()!=0;mrl=s.read()!=0;mip=s.read()!=0;
        cclm=chroma&&s.read();
        if(chroma==1){s.read();verticalChroma=s.read()!=0;}
        check(!s.read()); // palette
        if(chroma==3&&!large)check(!s.read());
        if(ts)check(s.ue()<=8);
        ibc=s.read()!=0;
        if(ibc)check(s.ue()<=5);
        check(!s.read(2)); // LADF, explicit scaling lists
        bool dep=s.read()!=0,sign=s.read()!=0;
        check(!s.read()); // virtual boundaries
        if(p.ptl&&s.read()){
            check(s.read(32)&&s.read(32)&&!s.read(2)); // timing without CPB models
            unsigned count=p.layers>1&&s.read()?p.layers:1;
            while(count--)if(s.read()||s.read())s.ue();
        }
        check(!s.read()); // field sequence
        if(s.read())readVui(s);
        check(!s.read()); // extension
        s.stop(true);
        auto t=p.pic;
        check(!t.read(2)&&t.read()&&!t.read()); // default window, no partition
        t.read();check(t.ue()<=14&&t.ue()<=14);
        check(!t.read(4));
        qp=26+t.se();
        delta=t.read()!=0;
        bool jointOffsets=false;int jointAdjust{};
        int adjust[2]{};
        bool sliceOffsets=false;
        bool chromaOffsets=t.read()!=0;
        if(chromaOffsets){
            check(chroma);
            for(int& v:adjust){v=t.se();check(v>=-12&&v<=12);}
            jointOffsets=t.read()!=0;
            if(jointOffsets){jointAdjust=t.se();check(jointAdjust>=-12&&jointAdjust<=12);}
            sliceOffsets=t.read()!=0;
            check(!t.read());
        }
        auto offsets=[&](Bits& bits){
            for(unsigned c=0;c<3;++c){
                if(!c||chromaOffsets){
                    beta[c]=2*bits.se();tc[c]=2*bits.se();
                    check(std::abs(beta[c])<=24&&std::abs(tc[c])<=24);
                }else{beta[c]=beta[0];tc[c]=tc[0];}
            }
        };
        bool filterOverride=false;
        if(t.read()){
            filterOverride=t.read()!=0;
            deblock=!t.read();
            if(deblock)offsets(t);
        }
        check(!t.read(3));t.stop(true);
        auto& b=p.slice;
        auto& ph=p.separate?p.ph:b;
        ph.read(poc);
        if(lmcs)check(!ph.read());
        if(overrideTree&&ph.read()){
            minQt=cbLog+ph.ue();check(minQt<=ctu);limits[0].read(ph,minQt,ctu);
            if(dual){chromaQt=cbLog+ph.ue();check(chromaQt<=ctu);limits[1].read(ph,chromaQt,ctu);}
        }
        if(delta){subdiv=ph.ue();check(subdiv<=2*(ctu-2));}
        jointSign=joint&&ph.read();
        if(p.separate)ph.stop();
        b.read(); // no_output_of_prior_pics_flag
        if(alf&&b.read())adaptive.header(p,b,cc);
        qp+=b.se();
        check(qp>=-6*int(depth-8)&&qp<=63);
        q[0]=qp+offset;
        if(chroma)for(unsigned i=0;i<2;++i){
            if(sliceOffsets)adjust[i]+=b.se();
            check(adjust[i]>=-12&&adjust[i]<=12);
            for(int j=0;j<=63+offset;++j)
                chromaTable[i][j]=std::clamp(mapping[i].values[j]+adjust[i],-offset,63)+offset;
            q[i+1]=quant(q[0],i+1);
        }
        if(jointOffsets&&sliceOffsets)jointAdjust+=b.se();
        check(jointAdjust>=-12&&jointAdjust<=12);
        if(joint){
            for(int j=0;j<=63+offset;++j)
                chromaTable[2][j]=std::clamp(mapping[2].values[j]+jointAdjust,-offset,63)+offset;
            q[3]=quant(q[0],3);
        }
        if(sao){saoY=b.read()!=0;saoC=chroma&&b.read();}
        if(filterOverride&&b.read()){
            deblock=!deblock||!b.read();
            if(deblock)offsets(b);
        }
        dependent=dep&&b.read();
        hidden=!dependent&&sign&&b.read();
        if(ts&&!dependent&&!hidden)b.read();
        check(b.read());b.align();
    }
};

// H.266 8.4.2. The two angular neighbours wrap through 64 directions.
// The planar candidate is signalled separately from these five.
unsigned lumaMode(Cabac& code,unsigned a,unsigned b,bool distant){
    const bool listed=distant||code.bin(mpm)!=0;
    if(listed&&!distant&&!code.bin(nonPlanar+1))return 0;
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
    int storage[164]{},side[129]{};
    bool vertical,gaussian,colour;
    int angle,inverse,scale,peak,ref;
    Angular(const int* boundary,int mode,unsigned log,unsigned rows,bool chromatic,int maximum,unsigned offset):
        vertical(mode>=34),colour(chromatic),peak(maximum),ref(int(offset)){
        constexpr int slope[]{0,1,2,3,4,6,8,10,12,14,16,18,20,23,26,29,32,
                              35,39,45,51,57,64,73,86,102,128,171,256,341,512};
        constexpr int threshold[]{0,0,24,14,2,0};
        int d=vertical?mode-50:18-mode;
        check(std::abs(d)<=30);
        angle=d<0?-slope[-d]:slope[d];
        gaussian=!ref&&angle%32&&std::abs(d)>threshold[(log+rows)/2];
        inverse=angle?(16384+std::abs(angle)/2)/std::abs(angle):0;
        int n=1<<(vertical?log:rows),other=1<<(vertical?rows:log);
        auto line=storage+32;
        for(int k=0;k<=2*n+ref;++k)line[k]=boundary[vertical?k:-k];
        for(int k=0;k<=2*other+ref;++k)side[k]=boundary[vertical?-k:k];
        std::fill(line+2*n+ref+1,line+132,line[2*n+ref]);
        std::fill(side+2*other+ref+1,side+129,side[2*other+ref]);
        if(angle<0)for(int k=1;k<=other;++k)line[-k]=side[std::min(other,(k*inverse+256)>>9)];
        scale=angle>0?std::min(2,int(vertical?rows:log)+9-int(std::bit_width(unsigned(3*inverse-2)))):int((log+rows-2)/4);
    }
    int predict(unsigned i,unsigned j)const{
        int x=int(vertical?i:j),y=int(vertical?j:i);
        int pos=angle*(y+1+ref),f=pos&31;
        int z=32+ref+x+(pos>>5);check(z>=0&&z<=160);
        auto p=storage+z;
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
        if(!ref&&angle>=0&&scale>=0&&x<(3<<scale)){
            int w=32>>((2*x)>>scale);
            int at=y+1+(((x+1)*inverse+256)>>9);
            check(at<=128);
            int delta=angle?side[at]-v:side[y+1]-side[0];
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

#include "vvc_matrix.inc"
#include "vvc_edges.inc"
struct Picture {
    const Intra& cfg;
    Cabac code;
    HevcVisiblePicture out{};
    bool deltaRead{},groupStart{};
    unsigned groupQ{};
    int readDelta(){
        int magnitude=0;
        while(magnitude<5&&code.bin(deltaQ+unsigned(magnitude!=0)))++magnitude;
        if(magnitude==5){
            unsigned order=0;
            while(code.bypass())check(++order<=5);
            magnitude+=int((1u<<order)-1+code.bypass(order));
        }
        int value=magnitude&&code.bypass()?-magnitude:magnitude;
        int half=32+3*int(cfg.depth-8);
        check(value>=-half&&value<half);
        return value;
    }
    struct Block {std::uint8_t log{},rows{},qt{},mode{},lumaQ{};bool mip{},jointPair{};};
    std::vector<Block> blocks,colour;
    std::vector<Alf::Unit> filters;
    std::vector<std::array<Offset,3>> offsets;
    unsigned sub,cols;
    Picture(const Intra& s,Bits b):cfg(s),code(b,s.qp),blocks((s.width/4)*(s.height/4)),
        colour(s.dual?blocks.size():0),sub(s.chroma==1),cols(((s.width-1)>>s.ctu)+1){
        groupQ=s.q[0];
        out.bit_depth=s.depth;out.chroma=s.chroma;out.vui=s.vui;
        if(s.adaptive.enabled[0])filters.resize(cols*(((s.height-1)>>s.ctu)+1));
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
    // H.266 8.4.5.2, equations 359-404. Reference availability follows
    // reconstruction order, including separate trees and CTU boundaries.
    template<class Put>
    void linearPredict(unsigned x,unsigned y,unsigned n,unsigned h,unsigned c,unsigned mode,Put put)const{
        const auto& lumaPlane=out.planes[0];
        const auto& sample=out.planes[c];
        const int peak=(1<<cfg.depth)-1;
        auto present=[&](unsigned i,unsigned j){return prior(i<<sub,j<<sub,cfg.dual).log!=0;};
        bool left=present(x-1,y),top=present(x,y-1);
        unsigned up=top&&mode!=82?n:0,side=left&&mode!=83?h:0;
        if(up&&mode==83)while(up<n+h&&present(x+up,y-1))++up;
        if(side&&mode==82)while(side<h+n&&present(x-1,y+side))++side;
        if(!up&&!side){
            for(unsigned j=0;j<h;++j)for(unsigned i=0;i<n;++i)put(i,j,1<<(cfg.depth-1));
            return;
        }
        auto l=[&](int a,int b)->int{
            if(!left&&a<0)a=0;
            if(!top&&b<0)b=0;
            return lumaPlane.samples[std::size_t(int(y<<sub)+b)*lumaPlane.width+(int(x<<sub)+a)];
        };
        auto down=[&](int i,int j){
            if(!sub)return l(i,j);
            int a=2*i,b=2*j;
            auto horizontal=[&](int v){return l(a-1,v)+2*l(a,v)+l(a+1,v);};
            if(j<0&&!((y<<sub)% (1u<<cfg.ctu)))return (horizontal(-1)+2)>>2;
            if(cfg.verticalChroma)
                return (l(a,b-1)+l(a-1,b)+4*l(a,b)+l(a+1,b)+l(a,b+1)+4)>>3;
            return (horizontal(b)+horizontal(b+1)+4)>>3;
        };
        struct Pair {int y,c;};
        Pair v[4]{};
        unsigned count=0;
        auto select=[&](bool above,unsigned size){
            unsigned extra=!(side&&up),first=size>>(2+extra),step=std::max(1u,size>>(1+extra));
            for(unsigned i=0;i<std::min(size,2u<<extra);++i){
                int pos=int(first+i*step);
                int a=above?pos:-1,b=above?-1:pos;
                v[count++]={down(a,b),sample.samples[std::size_t(int(y)+b)*sample.width+(int(x)+a)]};
            }
        };
        select(true,up);select(false,side);
        check(count==4);
        // Preserve tie order for equal luma with unequal chroma.
        if(v[0].y>v[2].y)std::swap(v[0],v[2]);
        if(v[1].y>v[3].y)std::swap(v[1],v[3]);
        if(v[0].y>v[3].y){std::swap(v[0],v[1]);std::swap(v[2],v[3]);}
        if(v[2].y>v[1].y)std::swap(v[2],v[1]);
        auto mean=[&](int i){return Pair{(v[i].y+v[i+2].y+1)>>1,(v[i].c+v[i+2].c+1)>>1};};
        auto lo=mean(0),hi=mean(1);
        int slope=0,base=lo.c,k=0;
        if(int dy=hi.y-lo.y;dy>0){
            constexpr int reciprocal[]{8,15,14,13,13,12,12,11,11,10,10,9,9,9,9,8};
            int dc=hi.c-lo.c,bits=int(std::bit_width(unsigned(std::abs(dc))));
            int scale=int(std::bit_width(unsigned(dy)))-1;
            int norm=((dy<<4)>>scale)&15;
            slope=(dc*reciprocal[norm]+((1<<bits)>>1))>>bits;
            k=3+scale+int(norm!=0)-bits;
            if(k<1){k=1;slope=slope<0?-15:15;}
            base-=(lo.y*slope)>>k;
        }
        for(unsigned j=0;j<h;++j)for(unsigned i=0;i<n;++i)
            put(i,j,std::clamp(base+((slope*down(int(i),int(j)))>>k),0,peak));
    }
    void reconstructBlock(unsigned x,unsigned y,unsigned log,unsigned rows,unsigned c,unsigned mode,Transform& tx,unsigned low,unsigned matrixId=0,unsigned ref=0,const std::vector<int>* jointData=nullptr){
        unsigned shift=c?sub:0;
        x>>=shift;y>>=shift;log-=shift;rows-=shift;
        const unsigned n=1u<<log,h=1u<<rows;
        auto& p=out.planes[c];
        int angle=mode>=81?0:wideMode(int(mode),log,rows);
        auto ordinary=jointData?std::vector<int>{}:tx.inverse(log,rows,cfg.depth,cfg.mts&&!cfg.explicitMts&&!c&&!matrixId,angle,low);
        const auto& residual=jointData?*jointData:ordinary;
        bool coded=!residual.empty();
        auto pixel=[&](unsigned a,unsigned b)->std::uint16_t&{return p.samples[b*p.width+a];};
        if(mode>=81){
            linearPredict(x,y,n,h,c,mode,[&](unsigned i,unsigned j,int prediction){
                if(coded)prediction+=residual[j*n+i];
                pixel(x+i,y+j)=std::uint16_t(std::clamp(prediction,0,(1<<cfg.depth)-1));
            });
            return;
        }
        int refs[135];
        auto* corner=refs+67;
        bool have=false;
        int last=1<<(cfg.depth-1);
        const int length=matrixId?int(h)+1:2*int(h)+int(ref),width=matrixId?int(n)+1:2*int(n)+int(ref);
        for(int i=-length;i<=width;++i){
            unsigned a=x-1-ref+std::max(0,i),b=y-1-ref+std::max(0,-i);
            if(prior(a<<shift,b<<shift,c&&cfg.dual).log){
                last=pixel(a,b);
                if(!have)std::fill(corner-length,corner+i,last);
                have=true;
            }
            corner[i]=last;
        }
        // All directional interpolation kernels preserve a constant field.
        // Keep matrix prediction separate because it applies learned offsets.
        if(!coded&&!matrixId&&std::all_of(corner-length,corner+width,[last](int v){return v==last;})){
            for(unsigned j=0;j<h;++j)std::fill_n(&pixel(x,y+j),n,std::uint16_t(last));
            return;
        }
        bool smooth=angle==0||angle==2||angle==34||angle==66||angle==-12||angle==-10||
                    angle==-6||angle==72||angle==76||angle==78||angle==80||angle==-14;
        if(!ref&&!matrixId&&!c&&n*h>32&&smooth){
            int previous=corner[-length];
            for(int i=1-length;i<width;++i){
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
        if(matrixId){
            matrixPredict((matrixId-1)/2,(matrixId-1)%2,n,h,corner,peak,store);
            return;
        }
        if(mode>1){
            Angular predictor(corner,angle,log,rows,c!=0,peak,ref);
            for(unsigned j=0;j<h;++j)for(unsigned i=0;i<n;++i)store(i,j,predictor.predict(i,j));
            return;
        }
        int sum=0;
        if(n>=h)for(int i=1;i<=int(n);++i)sum+=corner[i+int(ref)];
        if(h>=n)for(int i=1;i<=int(h);++i)sum+=corner[-i-int(ref)];
        unsigned dcShift=std::max(log,rows)+unsigned(n==h);
        int average=(sum+(1<<(dcShift-1)))>>dcShift;
        unsigned scale=(log+rows-2)/4;
        // Planar and DC correction weights depend only on the geometry and
        // the reference line. Keep that work out of the sample loop.
        int weights[64];
        for(unsigned i=0;i<std::max(n,h);++i)
            weights[i]=ref?0:32>>std::min(6u,(i*2)>>scale);
        const int right=corner[n+1],bottom=corner[-1-int(h)];
        for(unsigned j=0;j<h;++j){
            const int left=corner[-1-int(j)],wy=weights[j];
            auto* dst=&pixel(x,y+j);
            auto row=[&]<bool planar,bool add>(){
                for(unsigned i=0;i<n;++i){
                    const int top=corner[1+i];
                    int base=average;
                    if constexpr(planar){
                        int hor=int(n)*left+int(i+1)*(right-left);
                        int ver=int(h-1-j)*top+int(j+1)*bottom;
                        base=((hor<<rows)+(ver<<log)+int(n*h))>>(log+rows+1);
                    }
                    int value=base+(((left-base)*weights[i]+(top-base)*wy+32)>>6);
                    if constexpr(add)value+=residual[j*n+i];
                    dst[i]=std::uint16_t(std::clamp(value,0,peak));
                }
            };
            if(mode){
                if(coded)row.operator()<false,true>();else row.operator()<false,false>();
            }else{
                if(coded)row.operator()<true,true>();else row.operator()<true,false>();
            }
        }
    }
    void tree(unsigned x,unsigned y,unsigned log,unsigned rows,bool uv,
              unsigned qtDepth,unsigned depth=0,unsigned forbidden=0){
        if(x>=cfg.width||y>=cfg.height)return;
        const unsigned n=1u<<log,h=1u<<rows,minLog=uv?cfg.chromaQt:cfg.minQt;
        const auto& bounds=cfg.limits[uv];
        bool divide=x+n>cfg.width||y+h>cfg.height;
        bool qt=!depth&&log>minLog;
        bool binary=depth<bounds.depth&&std::max(log,rows)<=bounds.binary;
        bool ternary=depth<bounds.depth&&std::max(log,rows)<=std::min(6u,bounds.ternary);
        if(uv&&n*h<=(16u<<(2*sub)))binary=false;
        if(uv&&n*h<=(32u<<(2*sub)))ternary=false;
        bool bv=binary&&log>cfg.minCb&&forbidden!=1&&(!uv||log>2+sub);
        bool bh=binary&&rows>cfg.minCb&&forbidden!=2;
        bool tv=ternary&&log>cfg.minCb+1&&(!uv||log>3+sub);
        bool th=ternary&&rows>cfg.minCb+1;
        unsigned options=bv+bh+tv+th+2*qt;
        auto left=prior(x-1,y,uv),top=prior(x,y-1,uv);
        bool quad=qt;
        if(divide)check(qt&&(!(bv||bh)||(x+n>cfg.width&&y+h>cfg.height)));
        else if(options){
            auto ctx=unsigned(left.rows&&left.rows<rows)+(top.log&&top.log<log);
            divide=code.bin(split+ctx+3*((options-1)/2))!=0;
            if(divide&&qt&&(bv||bh||tv||th)){
                unsigned neighbours=(left.qt>qtDepth)+(top.qt>qtDepth);
                quad=code.bin(splitQt+neighbours+3*(qtDepth>=2))!=0;
            }
        }
        if(cfg.delta&&!uv&&2*cfg.ctu-log-rows<=cfg.subdiv)groupStart=true;
        if(divide&&quad){
            check(log>2&&rows==log);
            for(unsigned i=0;i<4;++i)
                tree(x+(i%2)*(n/2),y+(i/2)*(h/2),log-1,rows-1,uv,qtDepth+1);
            return;
        }
        if(divide){
            unsigned hor=bh+th,ver=bv+tv;
            bool vertical=ver!=0;
            if(ver&&hor){
                unsigned a=n>>top.log,l=h>>left.rows;
                unsigned ctx=ver>hor?4:ver<hor?3:!left.rows||!top.log||a==l?0:a<l?1:2;
                vertical=code.bin(orientation+ctx)!=0;
            }
            bool half=vertical?bv:bh;
            if(half&&(vertical?tv:th))half=code.bin(binarySplit+2*vertical+(depth<=1))!=0;
            for(unsigned i=0;i<(half?2u:3u);++i){
                unsigned part=half||i==1?1:2;
                unsigned offset=(vertical?n:h)*(half?i*2:i==2?3:i)/4;
                tree(x+(vertical?offset:0),y+(vertical?0:offset),log-(vertical?part:0),
                     rows-(vertical?0:part),uv,qtDepth,depth+1,!half&&i==1?(vertical?1:2):0);
            }
            return;
        }
        bool hasColour=cfg.chroma&&(!cfg.dual||uv);
        check(std::min(log,rows)>=2+(hasColour?sub:0)&&std::max(log,rows)<=5);
        unsigned matrixId=0,ref=0;
        if(!uv){
            if(cfg.ibc)check(!code.bin(skipI)&&!code.bin(copyI));
            if(cfg.bdpcm&&std::max(log,rows)<=cfg.ts)check(!code.bin(bdY));
            if(cfg.mip&&code.bin(matrix+(std::abs(int(log)-int(rows))>1?3:prior(x-1,y).mip+prior(x,y-1).mip))){
                unsigned flip=code.bypass();
                unsigned bits=n*h==16?4:(n==4||h==4||n*h==64)?3:2;
                unsigned id=code.bypass(bits);
                if(bits==2&&id>=2)id=2*id-2+code.bypass();
                matrixId=2*id+flip+1;
            }else{
                if(cfg.mrl&&(y% (1u<<cfg.ctu))&&code.bin(refLine))ref=1+code.bin(refMore);
                if(!ref&&cfg.isp&&n*h>16)check(!code.bin(ispFlag));
            }
        }
        unsigned mode=matrixId?0:uv?prior(x+n/2,y+h/2).mode:
            lumaMode(code,prior(x-1,y+h-1).mode,(y&((1u<<cfg.ctu)-1))?prior(x+n-1,y-1).mode:0,ref!=0);
        unsigned cm=mode;
        bool u=false,v=false;
        if(hasColour){
            if(cfg.bdpcm&&std::max(log,rows)-sub<=cfg.ts)check(!code.bin(bdC));
            if(cfg.cclm&&code.bin(linearC))cm=81+(code.bin(linearMode)?1+code.bypass(1):0);
            else if(code.bin(chromaMode)){
                constexpr unsigned choices[]{0,50,18,1};
                cm=choices[code.bypass(2)];
                if(cm==mode)cm=66;
            }
            u=code.bin(cb)!=0;v=code.bin(cr+u)!=0;
        }
        bool coded=!uv&&code.bin(luma);
        // H.266 8.7.1. Derive a predictor once at the first leaf of
        // each quantization group. Earlier zero-CBF units keep their
        // predicted value even when a later unit signals the delta.
        if(cfg.delta&&!uv){
            if(groupStart){
                const unsigned mask=(1u<<cfg.ctu)-1;
                const auto leftQ=(x&mask)?prior(x-1,y).lumaQ:groupQ;
                const auto topQ=(y&mask)?prior(x,y-1).lumaQ:groupQ;
                groupQ=!x&&y&&!(y&mask)?prior(x,y-1).lumaQ:(leftQ+topQ+1)/2;
                deltaRead=groupStart=false;
            }
            if(!deltaRead&&(coded||u||v)){
                const int range=64+6*int(cfg.depth-8);
                groupQ=unsigned((int(groupQ)+range+readDelta())%range);
                deltaRead=true;
            }
        }
        const auto qY=uv?prior(x+n/2,y+h/2).lumaQ:groupQ;
        const bool joint=cfg.joint&&(u||v)&&code.bin(jointFlag+2*unsigned(u)+v-1);
        const bool pair=joint&&u&&v;
        Transform blocksTx[3];
        bool hasAc=false,lowOnly=true;
        for(unsigned c=0;c<3;++c){
            if(!(c==0?coded:c==1?u:v&&!pair))continue;
            unsigned w=log-(c?sub:0),height=rows-(c?sub:0);
            if(std::max(w,height)<=cfg.ts)check(!code.bin(skipTx+unsigned(c!=0)));
            Residual r{.code=code,.log=w,.logH=height,.channel=c,.dependent=cfg.dependent,.hidden=cfg.hidden};
            blocksTx[c]=r.decode(unsigned(cfg.quant(qY,c&&pair?3:c)),cfg.depth);
            hasAc|=r.ac;lowOnly&=!r.outside;
        }
        unsigned low=0;
        if(cfg.lfnst&&hasAc&&lowOnly&&(!matrixId||std::min(log,rows)>=4)&&code.bin(lowFreq+cfg.dual))
            low=1+code.bin(lowFreq+2);
        auto& yTx=blocksTx[0];
        if(cfg.explicitMts&&!low&&yTx.ac&&!yTx.highBand){
            while(yTx.mts<4&&code.bin(mtsIndex+yTx.mts))++yTx.mts;
        }
        if(!uv)reconstructBlock(x,y,log,rows,0,mode,blocksTx[0],low,matrixId,ref);
        if(joint){
            // Only one transform is coded. Derive the other residual before
            // prediction and clipping, preserving signed half-step rounding.
            const unsigned src=u?1:2;
            const int angle=cm>=81?0:wideMode(int(cm),log-sub,rows-sub);
            auto common=blocksTx[src].inverse(log-sub,rows-sub,cfg.depth,false,angle,uv?low:0);
            reconstructBlock(x,y,log,rows,src,cm,blocksTx[src],0,0,0,&common);
            for(int& v0:common)v0=((cfg.jointSign?-v0:v0)>>unsigned(!pair));
            reconstructBlock(x,y,log,rows,3-src,cm,blocksTx[3-src],0,0,0,&common);
        }else if(hasColour){
            reconstructBlock(x,y,log,rows,1,cm,blocksTx[1],uv?low:0);
            reconstructBlock(x,y,log,rows,2,cm,blocksTx[2],uv?low:0);
        }
        for(unsigned j=y;j<y+h;j+=4)
            std::fill_n((uv?colour:blocks).data()+(j/4)*(cfg.width/4)+x/4,n/4,
                        Block{std::uint8_t(log),std::uint8_t(rows),std::uint8_t(qtDepth),std::uint8_t(mode),std::uint8_t(qY),matrixId!=0,pair});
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
        if(!filters.empty())cfg.adaptive.read(code,filters,(y>>cfg.ctu)*cols+(x>>cfg.ctu),cols);
        if(cfg.dual&&cfg.ctu==7){
            for(unsigned i=0;i<4;++i){
                unsigned a=x+64*(i%2),b=y+64*(i/2);
                tree(a,b,6,6,false,1);tree(a,b,6,6,true,1);
            }
        }else{
            tree(x,y,cfg.ctu,cfg.ctu,false,0);
            if(cfg.dual)tree(x,y,cfg.ctu,cfg.ctu,true,0);
        }
    }
    void edges(unsigned c){
        auto& plane=out.planes[c];
        unsigned s=c?sub:0;
        bool uv=c&&cfg.dual;
        EdgeFilter filter(cfg,c);
        const bool adjust=cfg.delta||(c&&cfg.joint&&cfg.q[3]!=cfg.q[c]);
        if(!filter.tc&&!adjust)return;
        for(bool horizontal:{false,true}){
            unsigned limit=horizontal?plane.height:plane.width;
            unsigned extent=horizontal?plane.width:plane.height;
            for(unsigned pos=c?8:4;pos<limit;pos+=c?8:4){
                bool top=horizontal&&!((pos<<s)% (1u<<cfg.ctu));
                for(unsigned i=0;i<extent;i+=4>>s){
                    unsigned x=horizontal?i:pos,y=horizontal?pos:i;
                    auto size=[&](Block v){return horizontal?v.rows:v.log;};
                    const auto after=prior(x<<s,y<<s,uv);
                    unsigned right=size(after);
                    check(right>=2+s);
                    if(pos% (1u<<(right-s)))continue;
                    const auto before=prior((x<<s)-!horizontal,(y<<s)-horizontal,uv);
                    unsigned left=size(before);
                    check(left>=2+s);
                    if(adjust){
                        auto q=[&](const Block& k){return cfg.quant(k.lumaQ,c&&k.jointPair?3:c);};
                        filter=EdgeFilter(cfg,c,(q(before)+q(after)+1)>>1);
                    }
                    if(!filter.tc)continue;
                    filter.apply(plane.samples.data()+y*plane.width+x,horizontal?int(plane.width):1,
                                 horizontal?1:int(plane.width),4>>s,1<<(left-s),1<<(right-s),top);
                }
            }
        }
    }
    void finish(const Parser& p){
        code.end();
        for(unsigned c=0;c<(cfg.chroma?3u:1u);++c){
            auto& plane=out.planes[c];
            unsigned shift=c?sub:0;
            if(cfg.deblock)edges(c);
            if(c?cfg.saoC:cfg.saoY){
                auto source=plane.samples;
                unsigned size=1u<<(cfg.ctu-shift);
                for(unsigned i=0;i<offsets.size();++i)
                    offsets[i][c].apply(plane,source,(i%cols)*size,(i/cols)*size,size,cfg.depth);
            }
            cfg.adaptive.apply(plane,filters,cols,c,shift,cfg.depth,cfg.ctu);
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
