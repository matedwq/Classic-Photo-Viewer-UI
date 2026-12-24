#include "camera_codec.hpp"
#include "raw_parallel.hpp"
#include <array>

namespace cpv::raw::camera {
namespace {
// Sony compression 32766. Bitstream descriptions and the independent
// reference measurements used for qualification are listed in STAGE_20.md.
using Plane=std::vector<int>;
constexpr std::array<std::uint16_t,4096> response{
#include "arw6_response.inc"
};
unsigned raise(Bits& input,unsigned k){
    auto zeros=input.zeros(20);
    require(k+zeros<19);
    return k+zeros+1;
}
unsigned update(Bits& input,unsigned k){
    if(!input.read(1))return k;
    if(!input.read(1))return raise(input,k);
    require(k!=0);
    return k==1?0:k-1-input.zeros(k-1);
}

void line(Bits& input,int* dst,unsigned step,unsigned width,unsigned q,bool differential){
    unsigned groups=(width+3)/4,k=update(input,0);
    for(unsigned x=0;x<groups;){
        if(!k){
            // Truncated gamma. The remaining groups cap both the
            // prefix and the bits that can still change the run.
            if(groups-x==1)break;
            unsigned n=input.zeros(std::bit_width(groups-x-1));
            require(n<15);
            unsigned run=std::min(groups-x,1u<<n);
            if(run<groups-x)run+=input.read(n);
            require(run<=groups-x);
            x+=run;
            if(x<groups)k=raise(input,0);
            continue;
        }
        unsigned v[4];
        for(auto& m:v)m=input.read(k);
        if(x+1<groups)k=update(input,k);
        for(unsigned i=0;i<4;++i)if(auto m=v[i]){
            const auto value=q?((2ull*m+1)<<(q-1))-(m&1):m;
            require(value<=65535);
            int signedValue=input.read(1)?-int(value):int(value);
            if(4*x+i<width)dst[(4*x+i)*step]=signedValue;
        }
        ++x;
    }
    if(differential){
        int sum=0;
        for(unsigned i=0;i<width;++i){
            auto& v=dst[i*step];
            sum=((sum+v+16384)&32767)-16384;
            v=sum;
        }
    }
}

struct Grid {
    unsigned w,h,top;
    void decode(Plane& plane,Bytes partData,unsigned level){
        Data dir{partData};
        const unsigned header=16*(1+dir.word(0)),count=dir.word(7);
        const unsigned bands=level==0||level==4?1:3;
        require(count==(top+h-4+7)/8&&partData.size()==header+16*dir.get(2,3)&&
                dir.get(6,1)/64==bands&&dir.get(5,1)==64);
        Bits table(part(partData,16,header-16));
        unsigned pos=header;
        const unsigned period=level==0?8:16u>>level;
        for(unsigned j=0;j<count;++j){
            const auto size=table.read(16);
            Bits input(part(partData,pos,size));
            pos+=size;
            for(unsigned band=0;band<bands;++band){
                auto q=table.read(4);
                const unsigned dx=bands==3&&band!=1?period/2:0;
                const unsigned dy=band?period/2:0;
                const unsigned end=std::min(12+8*j,top+h);
                for(unsigned r=std::max(top,4+8*j);r<end;++r)if(r%period==dy)
                    line(input,plane.data()+(r-top)*w+dx,period,w/period,q,level==0);
            }
        }
    }
    void invert(Plane& plane)const{
        for(unsigned stride:{4u,2u,1u}){
            unsigned start=(stride-top%stride)%stride;
            for(unsigned pass=0;pass<2;++pass){
                for(unsigned y=start;y<h;y+=stride){
                    if(((y+top)/stride)%2!=pass)continue;
                    auto p=plane.data()+y*w;
                    auto before=y>=stride?p-stride*w:p+stride*w;
                    auto after=y+stride<h?p+stride*w:before;
                    for(unsigned x=0;x<w;x+=stride){
                        int sum=before[x]+after[x];
                        p[x]+=pass?sum>>1:-((sum+2)>>2);
                    }
                }
            }
            for(unsigned y=start;y<h;y+=stride){
                auto row=plane.data()+y*w;
                for(unsigned x=0;x<w;x+=stride*2)
                    row[x]-=(row[x?x-stride:stride]+row[x+stride]+2)>>2;
                for(unsigned x=stride;x<w;x+=stride*2)
                    row[x]+=(row[x-stride]+row[x+stride<w?x+stride:x-stride])>>1;
            }
        }
    }
};

void tile(Sensor& s,Bytes b,unsigned x,unsigned y,unsigned width,unsigned height){
    Data dir{b};
    require(dir.word(8)==width&&dir.word(10)==height/2&&dir.word(12)==0x3d00&&dir.word(14)==0x6e00);
    auto w=width/2,h=height/2;
    unsigned chunks=dir.word(135);
    require(chunks>=1&&chunks*8>=h&&chunks*8-h<=16);
    Grid grid{w,h,4+(chunks*8-h)/2};
    std::array<Plane,4> planes;
    for(auto& p:planes)p.resize(w*h);
    std::array<std::array<Bytes,4>,5> streams{};
    unsigned pos=128;
    for(unsigned j=0;j<5;++j){
        unsigned off=48+j*16,channels=j==4?1:3;
        require(dir.get(off,1)==channels);
        auto total=16*dir.get(16+3*j,3);
        auto region=part(b,pos,total);
        pos+=total;
        for(unsigned c=0;c<channels;++c){
            auto n=16*dir.get(off+1+c*3,3);
            require(n>=16);
            streams[j][j==4?3:c]=part(region,0,n);
            region=region.subspan(n);
        }
    }
    rows(4,w*h,[&](unsigned begin,unsigned end){
        for(unsigned c=begin;c<end;++c){
            for(unsigned j=0;j<5;++j)if(!streams[j][c].empty())grid.decode(planes[c],streams[j][c],j);
            if(c<3)grid.invert(planes[c]);
        }
    });
    // Separate lifting passes, with edge replication on the diamond.
    auto& [a,r,blue,d]=planes;
    rows(h,w,[&](unsigned first,unsigned last){
        for(unsigned j=first;j<last;++j)for(unsigned i=0;i<w;++i){
            unsigned k=j*w+i,l=k+(i+1<w),u=j?w:0;
            a[k]-=(d[k]+d[l]+d[k-u]+d[l-u]+4)>>3;
        }
    });
    rows(h,w,[&](unsigned first,unsigned last){
        for(unsigned j=first;j<last;++j)for(unsigned i=0;i<w;++i){
            unsigned k=j*w+i,l=k-(i!=0),u=j+1<h?w:0;
            int g0=std::clamp(a[k]+2048,0,4095);
            int g1=std::clamp(d[k]+((a[k]+a[l]+a[k+u]+a[l+u])>>2)+2048,0,4095);
            int mid=(g0+g1)/2;
            auto out=s.samples.data()+(y+2*j)*s.width+x+2*i;
            out[0]=response[std::clamp(mid+2*r[k],0,4095)];
            out[1]=response[g0];out[s.width]=response[g1];
            out[s.width+1]=response[std::clamp(mid+2*blue[k],0,4095)];
        }
    });
}
}
void sony_wavelet(Sensor& s,Bytes stream){
    Data d{stream,true};
    auto count=d.get(0);
    require((count==1||count==4)&&!d.get(4));
    std::uint64_t area=0;
    for(unsigned i=0;i<count;++i){
        unsigned p=8+24*i,offset=d.get(p);
        unsigned x=d.get(p+8),y=d.get(p+12),w=d.get(p+16),h=d.get(p+20);
        require(!d.get(p+4)&&offset>=8+24*count&&offset<stream.size()&&
                x<=s.width&&y<=s.height&&w<=s.width-x&&h<=s.height-y&&
                w>=32&&h>=32&&w%16==0&&!((x|y|h)&1));
        unsigned next=i+1<count?d.get(p+24):unsigned(stream.size());
        require(offset<next);
        for(unsigned j=0;j<i;++j){
            unsigned q=16+24*j,l=d.get(q),t=d.get(q+4);
            require(x+w<=l||y+h<=t||x>=l+d.get(q+8)||y>=t+d.get(q+12));
        }
        area+=w*h;
        tile(s,part(stream,offset,next-offset),x,y,w,h);
    }
    require(area==std::uint64_t(s.width)*s.height);
}
}

