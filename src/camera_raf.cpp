#include "camera_codec.hpp"
#include "raw_parallel.hpp"
#include <cmath>

namespace cpv::raw::camera {
namespace {
// 14- and 16-bit RAF uses independent 768-column strips. Within each strip two
// colour planes are coded together, with odd samples lagging by four pairs.
struct RiceState {
    unsigned sum,count;
    int residual(Bits& input,unsigned escapeBits,unsigned limit){
        unsigned prefix=input.zeros(24);
        if(prefix==24){
            auto more=input.zeros(24);
            // At Q=64 the seven-bit escape has 48 leading zeroes.
            if(more==24){
                auto tail=input.zeros(limit-48);
                require(tail<limit-48&&48+tail+escapeBits==limit);
                more+=tail;
            }
            prefix+=more;
        }
        unsigned code;
        if(prefix+escapeBits>=limit)code=1+input.read(escapeBits);
        else{
            unsigned n=0;
            while((count<<n)<sum&&n<15)++n;
            code=(prefix<<n)|input.read(n);
        }
        int delta=int(code>>1)^-int(code&1);
        sum+=unsigned(std::abs(delta));
        if(count==64){sum>>=1;count=32;}
        ++count;
        return delta;
    }
};
struct Model {
    int q=-1,step{},range{},maximum=16383;
    unsigned bits{};
    std::array<std::array<RiceState,41>,6> history{};
    void reset(int level){
        if(level==q)return;
        q=level;step=2*q+1;
        range=1+(maximum+2*q)/step;
        bits=std::bit_width(unsigned(range-1));
        for(auto& context:history)context.fill({unsigned(std::max(2,(range+32)/64)),1});
    }
    int quantize(int gradient)const{
        int v=std::abs(gradient);
        int rank=(v>q)+(v>=3*q+18)+(v>=5*q+67)+(v>=7*q+276);
        return gradient<0?-rank:rank;
    }
};
struct Strip {
    Bits input;
    Model base,fine[3];
    using Line=std::array<int,514>;
    std::array<Line,18> lines{};
    unsigned width;
    explicit Strip(Bytes b,bool xtrans,unsigned depth):input(b),width(xtrans?512:384){
        base.maximum=(1<<depth)-1;
        for(auto& m:fine)m.maximum=base.maximum;
        for(int i=0;i<3;++i)fine[i].reset(i);
    }
    void sample(unsigned line,unsigned x,unsigned phase,bool coded){
        auto& dst=lines[line];
        auto& above=lines[line-1];
        int n=above[x],l=above[x-1],r=above[x+1];
        int prediction,d1,d2;
        if(x&1){
            // Even zero-based position. Discard the strongest edge.
            int far=lines[line-2][x];
            d1=n-far;d2=l-n;
            int dl=std::abs(d2),dr=std::abs(r-n),df=std::abs(d1);
            int drop=dl>dr&&dl>df?l:dr>dl&&dr>df?r:far;
            prediction=(2*n+l+r+far-drop)/4;
        }else{
            int left=dst[x-1],right=dst[x+1];
            d1=n-l;d2=l-left;
            prediction=(n<std::min(l,r)||n>std::max(l,r))?(2*n+left+right)/4:(left+right)/2;
        }
        if(coded){
            int activity=std::abs(d1)+std::abs(d2);
            int index=std::max(0,activity-5);
            bool local=index<3&&index<base.q;
            auto& model=local?fine[index]:base;
            int direction=(local?3:9)*model.quantize(d1)+model.quantize(d2);
            auto& state=model.history[phase][std::abs(direction)];
            int delta=state.residual(input,model.bits,model.maximum==65535?63:55);
            require(std::abs(delta)*2<=model.range);
            int span=model.range*model.step;
            prediction+=(direction<0?-delta:delta)*model.step;
            if(prediction < -model.q)prediction+=span;
            else if(prediction>model.maximum+model.q)prediction-=span;
        }
        dst[x]=std::clamp(prediction,0,base.maximum);
    }
    void group(Sensor& s,unsigned y,unsigned start,int level){
        base.reset(level);
        // Two reference lines precede each channel's new lines.
        // X-Trans leaves specific even slots implicit in each four-column cycle.
        constexpr unsigned mask[][2]={{0,3},{3,0},{2,0},{3,1},{1,3},{0,2}};
        for(unsigned row=0;row<6;++row){
            unsigned first=row%2?7+row:2+row/2;
            unsigned second=row%2?15+row/2:7+row;
            unsigned context=2*(row%3);
            for(auto line:{first,second}){
                lines[line][0]=lines[line-1][1];
                lines[line][width+1]=lines[line-1][width];
            }
            for(unsigned pair=0;pair<width/2+4;++pair){
                if(pair<width/2){
                    auto bit=1u<<(pair%2);
                    sample(first,2*pair+1,context,!s.xtrans||(mask[row][0]&bit));
                    sample(second,2*pair+1,context,!s.xtrans||(mask[row][1]&bit));
                }
                if(pair>=4){
                    sample(first,2*pair-6,context+1,true);
                    sample(second,2*pair-6,context+1,true);
                }
            }
        }
        const auto active=std::min(768u,s.width-start);
        for(unsigned row=0;row<6;++row){
            auto out=s.samples.data()+(y+row)*s.width+start;
            unsigned plane[]{2+row/2,7+row,15+row/2};
            for(unsigned x=0;x<active;++x){
                unsigned color=s.xtrans?s.mosaic6[6*row+x%6]:s.pattern[2*(row%2)+x%2];
                unsigned col=s.xtrans?2*(x/3)+unsigned(x%3!=0):x/2;
                out[x]=static_cast<std::uint16_t>(lines[plane[color]][1+col]);
            }
        }
        for(unsigned p:{0u,5u,13u}){
            auto last=p+(p==5?6:3);
            lines[p]=lines[last];lines[p+1]=lines[last+1];
        }
    }
};
}
void compressed_raf(Sensor& s,Bytes data){
    Data d{data};
    require(data.size()>=16&&d.word(0)==0x4953&&data[2]<=1&&data[3]==(s.xtrans?16:0));
    const auto count=(s.width+767)/768;
    require(count&&count<=32&&data[13]==count&&(s.depth==14||s.depth==16)&&data[4]==s.depth&&
            d.word(5)==s.height&&d.word(7)==count*768&&d.word(9)==s.width&&
            d.word(11)==768&&d.word(14)*6==s.height&&s.bayer);
    unsigned pitch=data[2]?0:((s.height/6+15)&~15u);
    std::size_t pos=16+((4*count+15)&~15u);
    auto levels=part(data,pos,count*pitch);
    pos+=levels.size();
    std::array<Bytes,32> strips{};
    for(unsigned i=0;i<count;++i){
        strips[i]=part(data,pos,d.get(16+4*i));
        pos+=strips[i].size();
    }
    require(pos==data.size());
    rows(count,s.height*768,[&](unsigned begin,unsigned end){
        for(unsigned i=begin;i<end;++i){
            Strip strip(strips[i],s.xtrans,s.depth);
            for(unsigned y=0;y<s.height;y+=6)
                strip.group(s,y,768*i,pitch?levels[i*pitch+y/6]:0);
        }
    });
}
}
