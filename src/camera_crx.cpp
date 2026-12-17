#include "camera_codec.hpp"
#include "raw_parallel.hpp"

namespace cpv::raw::camera {
namespace {
unsigned rice(Bits& bits,unsigned k){
    auto prefix=bits.zeros(21);
    if(prefix==21){
        prefix+=bits.zeros(21);
        require(prefix<=41);
        if(prefix==41)return bits.read(21);
    }
    return (prefix<<k)|bits.read(k);
}
unsigned run(Bits& bits,unsigned left,unsigned& state){
    constexpr unsigned shifts[]{0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,5,5,6,6,7,7,8,9,10,11,12,13,14,15};
    if(!bits.read(1))return 0;
    unsigned n=1;
    while(n<left&&bits.read(1)){
        n+=1u<<shifts[state];
        if(n<=left&&state<31)++state;
    }
    if(n>=left)return left;
    n+=bits.read(shifts[state]);
    if(state)--state;
    require(n<=left);
    return n;
}
// One lossless CRX component, independent predictor state per tile.
// The line buffers contain signed, midpoint-relative sensor samples.
void plane(Sensor& s,Bytes input,unsigned offset,unsigned width,unsigned channel){
    Bits bits(input);
    const int center=1<<(s.depth-1);
    std::vector<int> previous(width),current(width);
    unsigned k=0,state=0;
    for(unsigned y=0;y<s.height/2;++y){
        unsigned x=0;
        while(x<width){
            int west=x?current[x-1]:previous[0];
            int predictor=west;
            if(x+1<width&&(y?west==previous[x]&&west==previous[x+1]:!west)){
                auto length=run(bits,width-x,state);
                std::fill_n(current.data()+x,length,west);
                x+=length;
                if(x==width)break;
                predictor=previous[x];
            }else if(y&&x){
                auto north=previous[x],corner=previous[x-1];
                predictor=std::clamp(west+north-corner,std::min(west,north),std::max(west,north));
            }
            unsigned code=rice(bits,k);
            int value=predictor+int(code>>1)*(code&1?-1:1)-int(code&1);
            require(value>=-center&&value<center);
            current[x]=value;
            unsigned metric=code;
            if(y&&x+1<width)metric=(code>>1)+unsigned(std::abs(previous[x+1]-previous[x]));
            if(2*metric<(1u<<k)){if(k)--k;}
            else k=std::min(15u,k+unsigned(metric>=(3u<<k))+unsigned(metric>=(6u<<k)));
            ++x;
        }
        auto dest=s.samples.data()+(2*y+channel/2)*s.width+offset+(channel&1);
        for(unsigned i=0;i<width;++i)dest[2*i]=static_cast<std::uint16_t>(current[i]+center);
        previous.swap(current);
    }
}
}
void crx(Sensor& s,const Payload& p){
    if(p.version||p.packing!=0x40||s.depth!=14)unsupported();
    require(p.tile_width>=2&&!(p.tile_width%2)&&!(s.height%2)&&!(s.width%2));
    Data headers{part(p.stream,0,p.header)};
    std::size_t at=0,body=p.header;
    for(unsigned left=0;left<s.width;left+=p.tile_width){
        auto w=std::min(p.tile_width,s.width-left);
        require(headers.get(at)==0xff010008&&headers.word(at+8)==left/p.tile_width);
        auto end=body+headers.get(at+4);
        require(end<=p.stream.size());
        at+=12;
        std::array<Bytes,4> planes{};
        for(unsigned c=0;c<4;++c){
            require(headers.get(at)==0xff020008&&headers.get(at+12)==0xff030008);
            auto length=headers.get(at+4),padding=headers.get(at+20)&0x7ffff;
            require(headers.get(at+16)==length&&length>padding&&length<=end-body);
            require(headers.get(at+8)>>28==c);
            planes[c]=part(p.stream,body,length-padding);
            body+=length;at+=24;
        }
        require(body==end);
        rows(4,w*s.height/4,[&](unsigned first,unsigned last){
            for(unsigned c=first;c<last;++c)plane(s,planes[c],left,w/2,c);
        });
    }
    require(body==p.stream.size()&&at<=p.header&&p.header-at<8);
}
}
