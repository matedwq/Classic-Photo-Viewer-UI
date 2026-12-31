// H.264 9.3. A slice starts with its own probabilities and bit cursor.
// Keep the RBSP stop-bit position for the final termination check.
class Arithmetic {
    Bits& b;
    unsigned range{},offset{};
    struct Model {unsigned state,mps;};
    std::array<Model,276> models{};
    unsigned next(){
        need(b.pos<b.bytes.size()*8);
        const auto pos=b.pos++;
        return (b.bytes[pos/8]>>(7-pos%8))&1;
    }
    void renorm(){
        while(range<256){range*=2;offset=offset*2+next();}
    }
public:
    explicit Arithmetic(Bits& bits):b(bits){}
    void restart(){
        range=510;offset=0;
        for(unsigned i=0;i<9;++i)offset=offset*2+next();
        need(offset<range);
    }
    void start(unsigned table,int qp){
        while(b.pos&7)need(b.bit()==1);
        for(unsigned i=0;i<models.size();++i){
            auto mn=initMN[table][i];
            int n=std::clamp(((mn[0]*qp)>>4)+mn[1],1,126);
            models[i]={unsigned(n>63?n-64:63-n),unsigned(n>63)};
        }
        restart();
    }
    unsigned bin(unsigned index){
        need(index<models.size());
        auto& c=models[index];
        auto v=c.mps;
        unsigned diff=lpsRange[c.state][(range>>6)&3];
        range-=diff;
        if(offset<range){
            if(c.state<62)++c.state;
        }else{
            v^=1;
            if(!c.state)c.mps=v;
            c.state=nextLps[c.state];
            offset-=range;range=diff;
        }
        renorm();
        return v;
    }
    unsigned bypass(){
        offset=2*offset+next();
        if(offset<range)return 0;
        offset-=range;return 1;
    }
    unsigned escape(unsigned order,unsigned max){
        unsigned v=0;
        while(bypass()){
            need(order<16);
            v+=1u<<order++;
        }
        while(order--)v+=bypass()<<order;
        need(v<=max);
        return v;
    }
    bool terminate(){
        range-=2;
        if(offset>=range)return true;
        renorm();return false;
    }
    unsigned intra(unsigned context,bool predictive){
        const unsigned first=predictive?17:3;
        if(!bin(first+(predictive?0:context)))return 0;
        if(terminate())return 25;
        const unsigned base=predictive?18:6;
        unsigned type=1+12*bin(base);
        if(bin(base+1))type+=4+4*bin(base+(predictive?1:2));
        type+=2*bin(base+(predictive?2:3));
        return type+bin(base+(predictive?2:4));
    }
    unsigned chroma(unsigned context){
        if(!bin(64+context))return 0;
        return bin(67)?2+bin(67):1;
    }
    unsigned pattern(unsigned left,unsigned top){
        // Neighbours contribute one for a missing coded luma group.
        unsigned v=0;
        for(unsigned i=0;i<4;++i){
            auto a=i&1?v>>(i-1):left>>(i+1);
            auto t=i&2?v>>(i-2):top>>(i+2);
            v|=bin(73+(!(a&1))+2*(!(t&1)))<<i;
        }
        if(bin(77+(left>=16)+2*(top>=16)))
            v+=16+16*bin(81+(left>=32)+2*(top>=32));
        return v;
    }
    int delta(bool previous){
        if(!bin(60+previous))return 0;
        int code=1;
        while(bin(code==1?62:63))need(++code<=52);
        return code&1?(code+1)/2:-code/2;
    }
    int difference(unsigned base,int neighbours){
        if(!bin(base+(neighbours>=3)+(neighbours>32)))return 0;
        int v=1;
        while(v<9&&bin(base+std::min(6,2+v)))++v;
        if(v==9)v+=int(escape(3,32758));
        return bypass()?-v:v;
    }
    unsigned block(unsigned category,unsigned context,Block& out){
        constexpr unsigned coded[]={85,89,93,97,101};
        constexpr unsigned significant[]={105,120,134,149,152};
        constexpr unsigned last[]={166,181,195,210,213};
        constexpr unsigned magnitude[]={227,237,247,257,266};
        if(!bin(coded[category]+context))return 0;
        const unsigned skip=category==1||category==4;
        const unsigned capacity=category==3?4:16-skip;
        unsigned positions[16],count=0;
        for(unsigned i=0;i<capacity;++i){
            if(i+1<capacity&&!bin(significant[category]+i))continue;
            positions[count++]=category==3?i:zig[skip+i];
            if(i+1==capacity||bin(last[category]+i))break;
        }
        unsigned ones=0,larger=0;
        const auto base=magnitude[category];
        for(unsigned i=count;i;--i){
            int v=1;
            if(bin(base+(larger?0:std::min(ones+1,4u)))){
                const auto k=base+5+std::min(larger,category==3?3u:4u);
                ++larger;v=2;
                while(v<15&&bin(k))++v;
                if(v==15)v+=int(escape(0,32752));
            }else ++ones;
            out[positions[i-1]]=bypass()?-v:v;
        }
        return count;
    }
};
