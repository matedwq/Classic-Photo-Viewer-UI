// ISO/IEC 10918-1 (ITU-T T.81), Annexes D, F and G.
// All probability states are scan-local. Only the DAC settings survive a restart.
struct JpegArithmetic {
    struct State { unsigned short qe; Byte lps, mps, flip; };
    // Probability estimates and next-state indices from T.81 Table D.3.
    static constexpr State states[] = {
#include "qm_states.inc"
    };
    std::array<std::array<Byte,64>,16> dc{};
    std::array<std::array<Byte,256>,16> ac{};
    std::array<unsigned,4> history{};
    Cursor& input;
    unsigned width=65536, offset=0, available=0, buffer=0, fill=0;

    explicit JpegArithmetic(Cursor& c):input(c){ prime(); }
    unsigned octet(){
        if(input.done())fail("JPEG arithmetic truncated");
        if(input.data[input.p]!=255)return input.byte();
        if(input.p+1<input.data.size() && input.data[input.p+1]==0){
            input.p+=2;
            return 255;
        }
        // Discarded terminal zero bytes may be supplied by a marker.
        if(++fill>4)fail("JPEG arithmetic early marker");
        return 0;
    }
    void prime(){
        const unsigned hi=octet();
        offset=hi*256+octet();
    }
    void restart(){
        dc={}; ac={}; history={};
        width=65536; available=fill=0;
        prime();
    }
    bool decision(Byte& context){
        const auto& q=states[context&127];
        bool value=(context&128)!=0;
        width-=q.qe;
        const bool upper=offset>=width;
        if(!upper && width>=32768)return value;
        const bool rare=upper!=(width<q.qe);
        if(upper){offset-=width;width=q.qe;}
        const auto sense=(context&128)^(rare && q.flip ? 128:0);
        context=Byte(sense|(rare?q.lps:q.mps));
        while(width<32768){
            if(!available){buffer=octet();available=8;}
            offset=offset*2+((buffer>>--available)&1u);
            width*=2;
        }
        return value!=rare;
    }
    bool fixed(){Byte fresh=0;return decision(fresh);}

    // Decode the leading magnitude category, then its binary suffix.
    unsigned magnitude(Byte* model,unsigned index,unsigned power){
        while(decision(model[index])){
            if(power>=16384)fail("JPEG arithmetic magnitude");
            power*=2;
            ++index;
        }
        unsigned value=power;
        while(power>>=1)if(decision(model[index+14]))value+=power;
        return value+1;
    }
    int difference(unsigned table,unsigned component,unsigned condition){
        auto& base=history[component];
        auto* bins=dc[table].data();
        if(!decision(bins[base])){base=0;return 0;}
        const unsigned sign=decision(bins[base+1]);
        unsigned value=decision(bins[base+2+sign])?magnitude(bins,20,1):1;
        const auto lo=1u<<(condition&15), hi=1u<<(condition>>4);
        base=value<=lo/2?0:(value>hi?12:4)+4*sign;
        return sign?-int(value):int(value);
    }
    void firstAC(Progressive& block,unsigned table,unsigned k,unsigned end,unsigned shift,unsigned pivot){
        auto* bins=ac[table].data();
        while(k<=end){
            if(decision(bins[3*(k-1)]))break;
            while(!decision(bins[3*(k-1)+1]))
                if(++k>end)fail("JPEG arithmetic run");
            const bool negative=fixed();
            unsigned value=1;
            auto& category=bins[3*(k-1)+2];
            if(decision(category))value=decision(category)?magnitude(bins,k<=pivot?189:217,2):2;
            if(value>(32767u>>shift))fail("JPEG arithmetic AC range");
            const int scaled=int(value<<shift);
            block[zigzag[k++]]=std::int16_t(negative?-scaled:scaled);
        }
    }
    void refineAC(Progressive& block,unsigned table,unsigned k,unsigned end,unsigned shift){
        auto& bins=ac[table];
        unsigned last=end;
        while(last>=k && !block[zigzag[last]])--last;
        const int step=1<<shift;
        while(k<=end){
            if(k>last && decision(bins[3*(k-1)]))break;
            for(;;){
                auto& old=block[zigzag[k]];
                if(old){
                    if(decision(bins[3*(k-1)+2])){
                        const int value=old+(old<0?-step:step);
                        if(value < -32768 || value>32767)fail("JPEG arithmetic refinement");
                        old=std::int16_t(value);
                    }
                    break;
                }
                if(decision(bins[3*(k-1)+1])){
                    old=std::int16_t(fixed()?-step:step);
                    break;
                }
                if(++k>end)fail("JPEG arithmetic refinement run");
            }
            ++k;
        }
    }
};
