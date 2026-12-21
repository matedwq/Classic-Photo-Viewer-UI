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
using Band=std::vector<int>;
void adapt(unsigned& k,unsigned metric){
    if(2*metric<(1u<<k)){if(k)--k;}
    else k=std::min(15u,k+unsigned(metric>=(3u<<k))+unsigned(metric>=(6u<<k)));
}
Band coefficients(Bytes input,unsigned w,unsigned h,bool low){
    Bits bits(input);
    Band plane(std::size_t(w)*h);
    std::vector<unsigned> history(w);
    unsigned k=0,state=0;
    for(unsigned y=0;y<h;++y){
        auto row=plane.data()+y*w;
        auto north=y?row-w:nullptr;
        unsigned x=0;
        while(x<w){
            int west=x?row[x-1]:low&&north?north[0]:0;
            bool flat=x+1<w&&(low?(north?west==north[x]&&west==north[x+1]:!west):
                !west&&(!north||(!north[x]&&!north[x+1])));
            int predictor=low?west:0;
            if(flat){
                auto length=run(bits,w-x,state);
                std::fill_n(row+x,length,predictor);
                std::fill_n(history.data()+x,length,0);
                x+=length;
                if(x==w)break;
                if(low&&north)predictor=north[x];
            }else if(low&&north&&x){
                int n=north[x];
                predictor=std::clamp(west+n-north[x-1],std::min(west,n),std::max(west,n));
            }
            unsigned code=rice(bits,k),delta=code+unsigned(!low&&flat);
            int value=predictor+(int(delta>>1)^-int(delta&1));
            require(value>=-131072&&value<131072);
            row[x]=value;
            if(low&&north&&x+1<w)code=(code>>1)+unsigned(std::abs(north[x+1]-north[x]));
            adapt(k,code);
            if(!low&&north&&x+1<w&&history[x+1]>k+1)++k;
            history[x++]=k;
        }
    }
    require(bits.remaining_whole_bytes()==0);
    return plane;
}
// Canon compact RAW: a three-level reversible 5/3 transform after
// dequantization. A band is low or high independently on each axis.
unsigned extent(unsigned n,unsigned band,bool vertical){
    unsigned step=8u>>(band?(band-1)/3:0);
    bool high=band&&(vertical?band%3!=1:band%3!=2);
    return (n+(high?step/2:step)-1)/step;
}
unsigned tile_span(unsigned width,unsigned band,unsigned side){
    // Horizontal extension of the analysis filters across a two-tile seam.
    // Width is in color-plane samples. Offsets depend on its phase at 1/8.
    constexpr unsigned extra[4][2][6]{
        {{1,1,1,1,1,1},{0,1,0,1,0,1}},
        {{2,2,3,2,2,1},{1,1,1,1,0,1}},
        {{2,2,2,1,1,1},{1,1,0,1,0,1}},
        {{2,2,2,2,2,1},{1,2,1,1,0,1}}
    };
    unsigned level=band?(band-1)/3:0;
    return (width>>(3-level))+extra[(width%8)/2][side][2*level+unsigned(band&&band%3!=2)];
}
struct BandData{
    Bytes bytes;
    unsigned factor{},constant{};
};
using Pyramid=std::array<BandData,10>;
struct Quantization{
    unsigned width{},height{};
    Band values;
    void load(Bytes in,unsigned w,unsigned h){
        width=(w+7)/8;height=(h+1)/2;
        values.resize(width*height);
        Bits bits(in);
        unsigned k=0;
        for(unsigned y=0;y<height;++y){
            auto row=values.data()+width*y;
            auto prev=y?row-width:nullptr;
            for(unsigned x=0;x<width;++x){
                unsigned q=bits.zeros(24);
                require(q<=23);
                unsigned code=q==23?bits.read(8):(q<<k)|bits.read(k);
                int pred=x?row[x-1]:prev?prev[0]:0;
                if(x&&prev)pred=std::clamp(pred+prev[x]-prev[x-1],std::min(pred,prev[x]),std::max(pred,prev[x]));
                row[x]=pred+(int(code>>1)^-int(code&1));
                require(row[x]>=-4&&row[x]<=59);
                if(prev&&x+1<width)code=code/2+unsigned(std::abs(prev[x+1]-prev[x]));
                adapt(k,code);k=std::min(7u,k);
            }
        }
        require(bits.remaining_whole_bytes()==0);
    }
    static unsigned step(unsigned qp){
        constexpr unsigned scale[]{40,45,51,57,64,72};
        return (scale[qp%6]<<(qp/6))>>6;
    }
    unsigned scale(BandData data,unsigned band,unsigned x,unsigned y)const{
        if(!data.factor)return data.constant;
        unsigned count=band<7?2:1;
        unsigned pos=x/(4/count)+y*count*width;
        require(pos<values.size());
        int q=values[pos];
        if(count>1&&pos+width<values.size())q=(q+values[pos+width])>>1;
        return data.constant+(step(unsigned(q+4))*data.factor>>3);
    }
};
void synthesis(int* output,unsigned n,unsigned stride,const int* lo,const int* hi,unsigned pitch){
    // Symmetric extension. Undo the update before undoing prediction.
    for(unsigned i=0;i<(n+1)/2;++i){
        int a=hi[(i?i-1:0)*pitch],b=hi[std::min(n/2-1,i)*pitch];
        output[i*2*stride]=lo[i*pitch]-((a+b+2)>>2);
    }
    for(unsigned i=0;i<n/2;++i){
        int a=output[2*i*stride],b=output[2*std::min(i+1,(n-1)/2)*stride];
        output[(2*i+1)*stride]=hi[i*pitch]+((a+b)>>1);
    }
}
void wave_plane(Sensor& s,const std::array<Pyramid,2>& planes,const Quantization& quant,unsigned channel,bool half){
    bool split=!planes[1][0].bytes.empty();
    unsigned w=s.width/(split?4:2),h=s.height/2;
    const unsigned outWidth=half?w/2:w,outHeight=half?h/2:h;
    for(unsigned side=0;side<=unsigned(split);++side){
        auto span=[&](unsigned i){return split?tile_span(w,i,side):extent(w,i,false);};
        auto band=[&](unsigned i){
            unsigned width=span(i),height=extent(h,i,true);
            auto data=planes[side][i];
            auto decoded=coefficients(data.bytes,width,height,i==0);
            for(unsigned y=0;y<height;++y)for(unsigned x=0;x<width;++x){
                unsigned scale=quant.scale(data,i,x,y);
                auto& value=decoded[y*width+x];
                auto product=std::int64_t(value)*scale;
                require(product>=-262144&&product<=262144);
                value=int(product);
            }
            return decoded;
        };
        Band low=band(0);
        unsigned previous=span(0);
        for(unsigned level=0;level<(half?2u:3u);++level){
            unsigned div=4>>level,nx=(w+div-1)/div,ny=(h+div-1)/div;
            unsigned top=(ny+1)/2,index=1+level*3;
            if(level<2)nx=span(index+4);
            unsigned high=span(index),lowWidth=span(index+1);
            require(previous==lowWidth);
            Band rows(nx*ny);
            auto join=[&](const Band& a,const Band& b,unsigned y0,unsigned count){
                require(a.size()==lowWidth*count&&b.size()==high*count);
                for(unsigned y=0;y<count;++y){
                    auto dest=rows.data()+nx*(y0+y);
                    auto even=a.data()+lowWidth*y,odd=b.data()+high*y;
                    // Tile 0 has lookahead on the right. Tile 1 restarts
                    // even phase and supplies a preceding high coefficient.
                    unsigned pairs=nx/2;
                    require(lowWidth>=(nx+1)/2&&high>=pairs+side);
                    auto sample=[&](unsigned i){
                        unsigned left=i+side;
                        int before=odd[left?left-1:0],after=odd[std::min(left,high-1)];
                        return even[i]-((before+after+2)>>2);
                    };
                    int first=sample(0);
                    for(unsigned i=0;i<pairs;++i){
                        int next=i+1<lowWidth?sample(i+1):first;
                        dest[2*i]=first;
                        dest[2*i+1]=odd[i+side]+((first+next)>>1);
                        first=next;
                    }
                    if(nx&1)dest[nx-1]=first;
                }
            };
            join(low,band(index),0,top);
            join(band(index+1),band(index+2),top,ny/2);
            low.resize(rows.size());
            for(unsigned x=0;x<nx;++x)synthesis(low.data()+x,ny,nx,rows.data()+x,rows.data()+top*nx+x,nx);
            previous=nx;
        }
        require(low.size()==std::size_t(outWidth)*outHeight);
        for(unsigned y=0;y<outHeight;++y){
            auto dest=s.samples.data()+(y*2+channel/2)*(half?s.width/2:s.width)+(channel&1)+2*side*outWidth;
            for(unsigned x=0;x<outWidth;++x)dest[2*x]=static_cast<std::uint16_t>(std::clamp(low[y*outWidth+x]+8192,0,16383));
        }
    }
}
void wavelet(Sensor& s,const Payload& p,bool half){
    Data headers{part(p.stream,0,p.header)};
    bool modern=headers.word(0)==0xff11;
    // First-generation CRX can also use a single full-width tile.
    unsigned tiles=modern||p.tile_width==s.width?1:2;
    require(s.width>=64&&s.height>=64&&s.width%4==0&&s.height%2==0&&p.tile_width==s.width/tiles);
    if(tiles==2)require(p.tile_width%4==0);
    std::array<std::array<Pyramid,2>,4> planes{};
    Quantization quant;
    std::size_t at=0,body=p.header;
    for(unsigned tile=0;tile<tiles;++tile){
        require(headers.get(at)==(modern?0xff110010u:0xff010008u)&&headers.word(at+8)==tile);
        auto tileSize=headers.get(at+4);auto start=body;
        if(modern){
            auto size=headers.get(at+12);
            quant.load(part(p.stream,body,size),s.width/2,s.height/2);
            body+=size+headers.word(at+16);
        }
        at+=modern?20:12;
        for(unsigned c=0;c<4;++c){
            require(headers.get(at)==(modern?0xff120008u:0xff020008u)&&headers.get(at+8)>>28==c);
            auto end=body+headers.get(at+4);
            at+=12;
            for(unsigned i=0;i<10;++i){
                require(headers.get(at)==(modern?0xff130010u:0xff030008u));
                auto n=headers.get(at+4),flags=headers.get(at+8);
                auto& entry=planes[c][tile][i];
                require(flags>>28==i);
                auto padding=modern?headers.word(at+16):flags&0x7ffff;
                require(n>padding&&padding<=7);
                entry.bytes=part(p.stream,body,n-padding);
                body+=n;
                if(modern){
                    entry.factor=flags&0xffff;entry.constant=headers.get(at+12);
                    require(entry.factor<=16&&entry.constant<=1&&(!entry.factor||i>=4));
                }else entry.constant=Quantization::step((flags>>19)&63);
                at+=modern?20:12;
            }
            require(body==end);
        }
        require(body-start==tileSize);
    }
    require(body==p.stream.size()&&at<=p.header&&p.header-at<8);
    // The low bands are already a filtered half-size mosaic. Omit
    // the final three detail bands only for small thumbnail requests.
    require(!half||(modern&&s.height%4==0));
    const unsigned jobs=half?4:2;
    rows(jobs,half?1500000:s.width*s.height/2,[&](unsigned begin,unsigned end){
        for(unsigned c=4*begin/jobs;c<4*end/jobs;++c)wave_plane(s,planes[c],quant,c,half);
    });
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
void crx(Sensor& s,const Payload& p,bool half){
    if(p.packing!=0x40||s.depth!=14)unsupported();
    if(p.version==3)return wavelet(s,p,half);
    require(!half);
    if(p.version)unsupported();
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
