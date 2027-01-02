#include "camera_codec.hpp"
#include "raw_parallel.hpp"

// Nikon High Efficiency JPEG XS profile. Format and test vectors:
// https://github.com/lukaj99/ticoraw/blob/main/docs/FORMAT.md
namespace cpv::raw::camera {
namespace {
struct Subband {
    unsigned size{},gain{},priority{},mode{},floor{},previous{};
    std::vector<unsigned char> lengths;
    void decode(int* dest,Bits& significance,Bits& counts,Bits& data,Bits& signs,bool direct){
        bool skip=false;
        for(unsigned i=0;i<lengths.size();++i){
            if(i%8==0)skip=!direct&&(mode&2)&&significance.read(1);
            unsigned length=floor;
            if(direct)length=counts.read(4);
            else{
                if(mode&1)length=std::max({length,previous,unsigned(lengths[i])});
                if(!skip){
                    unsigned code=0;
                    while(counts.read(1))require(++code<=30);
                    unsigned range=length-floor;
                    if(code>2*range)length=floor+code;
                    else if(code&1)length-=(code+1)/2;
                    else length+=code/2;
                }
            }
            require(length<=15);
            lengths[i]=static_cast<unsigned char>(length);
            if(length<=floor)continue;
            // Transpose four bit-plane lanes into four signed magnitudes.
            // Two planes per lookup. Each lane is at most 15 bits,
            // so shifts never carry across the 16-bit boundaries.
            static constexpr auto spread=[]{
                std::array<std::uint64_t,256> bits{};
                for(unsigned b=0;b<bits.size();++b)
                    for(unsigned j=0;j<4;++j)
                        bits[b]|=std::uint64_t(((b>>(6-j))&2)|((b>>(3-j))&1))<<(16*j);
                return bits;
            }();
            const unsigned planes=length-floor;
            std::uint64_t lanes=planes%2?spread[data.read(4)]:0;
            for(unsigned k=0;k<planes/2;++k)
                lanes=(lanes<<2)|spread[data.read(8)];
            for(unsigned j=0;j<4;++j){
                unsigned v=unsigned(std::uint16_t(lanes>>(16*j)))<<floor;
                if(!v)continue;
                unsigned total=v;
                if(floor)while((v>>=(1+length-floor)))total+=v;
                int value=signs.read(1)?-int(total):int(total);
                if(i*4+j<size)dest[i*4+j]=value*16;
            }
        }
        previous=floor;
    }
};
struct Packet {
    Bytes source;
    Bytes take(unsigned n){
        auto b=part(source,0,n);source=source.subspan(n);return b;
    }
    void decode(std::span<Subband> bands,int* dest){
        Bits header(take(7));
        bool direct=header.read(1)!=0;
        unsigned d=header.read(20),c=header.read(20),s=header.read(15),sig=0;
        if(!direct)for(auto& band:bands)if(band.mode&2)sig+=(band.size+31)/32;
        Bits flags(take((sig+7)/8)),counts(take(c)),values(take(d)),signs(take(s));
        for(auto& band:bands){
            band.decode(dest,flags,counts,values,signs,direct);
            dest+=band.size;
        }
    }
};
// Restore one horizontal low/high pair with symmetric edge extension.
void join(int* line,int* work,unsigned n){
    auto high=line+(n+1)/2;
    for(unsigned i=0;i<(n+1)/2;++i)
        work[i*2]=line[i]-((high[i?i-1:0]+high[std::min(i,n/2-1)]+2)>>2);
    for(unsigned i=0;i<n/2;++i){
        auto a=work[2*i],b=2*i+2<n?work[2*i+2]:a;
        work[i*2+1]=high[i]+((a+b)>>1);
    }
    std::copy_n(work,n,line);
}
}
void nikon_he(Sensor& sensor,Bytes stream){
    Data in{stream};
    unsigned w=sensor.width/2,h=sensor.height/2;
    require(sensor.depth==14&&w>=64&&sensor.width%2==0&&sensor.height%4==0&&h>=2);
    const auto length=in.get(42);
    // Lcod ends at EOC. A TIFF writer can include zero alignment bytes
    // in StripByteCounts. Do not let a packet read them as coded data.
    require(length>=151&&length<=stream.size()&&stream.size()-length<=15);
    for(auto v:stream.subspan(length))require(v==0);
    stream=stream.first(length);in.b=stream;
    const auto precincts=in.word(56);
    require(in.get(0)==0xff10ff50&&in.word(4)==34&&in.get(38)==0xff120027&&
            in.word(50)==sensor.width&&in.word(52)==sensor.height&&
            !in.word(54)&&precincts&&precincts<=64&&in.get(58)==0x04040812&&in.get(62)==0x44105114&&
            in.get(79)==0xff13000e&&in.get(95)==0xff140034);
    for(unsigned k=0;k<4;++k)require(in.get(83+3*k,3)==(k==2?0xe1100u:0xe1151u));
    const int black=in.word(69)&4095,knee=in.word(76);
    const auto gain=in.get(73,3)&0x3ffff;
    require(black==1008&&gain&&knee);
    // Hsl is in precincts, two rows per component in this profile.
    // Each SLH resets the band predictors but not the vertical filter.
    const unsigned sliceRows=2*precincts,slices=(h+sliceRows-1)/sliceRows;
    std::vector<std::size_t> starts;
    starts.reserve(slices);
    std::size_t offset=149;
    for(unsigned comments=0;in.word(offset)==0xff15;++comments){
        auto size=in.word(offset+2);
        require(comments<32&&size>=4&&size<=stream.size()-offset-2);
        offset+=2+size;
    }
    for(unsigned slice=0;slice<slices;++slice){
        require(in.get(offset)==0xff200004&&in.word(offset+4)==slice);
        offset+=6;starts.push_back(offset);
        for(unsigned j=0;j<precincts&&slice*sliceRows+2*j<h;++j){
            offset+=12+in.get(offset,3);
            require(offset<=stream.size());
        }
    }
    require(offset+2==stream.size()&&in.word(offset)==0xff11);
    std::array<std::vector<int>,4> planes;
    for(auto& p:planes)p.resize(w*h);
    // D modes use component order. WGT entries use first packet occurrence.
    constexpr unsigned weights[]{0,1,2,3,4,5,19,20,6,7,8,9,10,11,21,22,12,13,14,15,16,17,18,23,24};
    constexpr unsigned start[]{0,8,16,17,6,14,16,23};
    constexpr unsigned count[]{6,6,1,6,2,2,1,2};
    unsigned sizes[8]{};
    sizes[6]=(w+1)/2;sizes[7]=w/2;
    sizes[0]=w;
    for(unsigned i=5;i>0;--i){
        sizes[i]=sizes[0]/2;sizes[0]-=sizes[i];
    }
    rows(slices,4*sliceRows*w,[&](unsigned begin,unsigned end){
        std::vector<int> work(w);
        for(unsigned slice=begin;slice<end;++slice){
            std::array<Subband,25> bands;
            for(unsigned i=0;i<25;++i){
                auto& b=bands[i];
                b.size=i==16?w:sizes[i<16?i%8:i-17];
                b.gain=stream[99+2*weights[i]];b.priority=stream[100+2*weights[i]];
                b.lengths.resize((b.size+3)/4);
            }
            auto p=starts[slice];
            for(unsigned y=slice*sliceRows;y<std::min(h,sliceRows*(slice+1));y+=2){
                unsigned len=in.get(p,3),q=stream[p+3],refine=stream[p+4];
                Bits modes(part(stream,p+5,7));
                for(auto& b:bands){
                    b.mode=modes.read(2);
                    b.floor=unsigned(std::clamp(int(q)-int(b.gain)-int(b.priority<refine),0,15));
                }
                Packet packet{part(stream,p+12,len)};
                for(unsigned j=0;j<8;++j){
                    auto line=planes[j%4].data()+(y+j/4)*w;
                    packet.decode(std::span(bands).subspan(start[j],count[j]),line);
                    if(j%4==2)continue;
                    if(j<4){
                        unsigned n=sizes[0];
                        for(unsigned k=1;k<6;++k)join(line,work.data(),n+=sizes[k]);
                    }else join(line,work.data(),w);
                }
                p+=12+len;
            }
        }
    });
    // Vertical synthesis crosses precinct and slice boundaries.
    // Each component has its own vertical history. Preserve even/odd
    // dependencies within a component and join before Star-Tetrix.
    rows(3,w*h,[&](unsigned first,unsigned last){
      for(unsigned slot=first;slot<last;++slot){
        auto a=planes[slot==2?3:slot].data();
        for(unsigned y=0;y<h;y+=2){
            auto line=a+y*w;
            auto prev=y?line-w:line+w;
            for(unsigned x=0;x<w;++x)line[x]-=(prev[x]+line[w+x]+2)>>2;
        }
        for(unsigned y=1;y<h;y+=2){
            auto line=a+y*w;
            auto prev=line-w,next=y+1<h?line+w:prev;
            for(unsigned x=0;x<w;++x)line[x]+=(prev[x]+next[x])>>1;
        }
      }
    });
    // Star-Tetrix lifting. Each phase reads only completed neighbours.
    auto& [green,red,delta,blue]=planes;
    std::vector<std::uint16_t> curve(65536);
    for(int i=0;i<65536;++i){
        std::int64_t v=i-knee;
        if(v>=0)v=(v*gain+32768)>>16;
        curve[i]=static_cast<std::uint16_t>(std::clamp<std::int64_t>(black+((v*std::abs(v)+163840)>>18),0,16383));
    }
    for(unsigned phase=0;phase<4;++phase)rows(h,w,[&](unsigned first,unsigned last){
        for(unsigned y=first;y<last;++y){
            for(unsigned x=0;x<w;++x){
                unsigned i=y*w+x,l=x?i-1:i,r=x+1<w?i+1:i;
                unsigned up=y?w:0,down=y+1<h?w:0;
                if(!phase)green[i]-=(delta[i-up]+delta[r-up]+delta[i]+delta[r])>>3;
                else if(phase==1)delta[i]+=(green[i]+green[l]+green[i+down]+green[l+down])>>2;
                else if(phase==2){
                    green[i]-=(red[i]+red[r]+blue[i-up]+blue[i])>>3;
                    delta[i]-=(blue[l]+blue[i]+red[i]+red[i+down])>>3;
                }else{
                    int a=red[i]+((green[l]+green[i]+delta[i-up]+delta[i])>>2);
                    int b=blue[i]+((delta[i]+delta[r]+green[i]+green[i+down])>>2);
                    auto out=sensor.samples.data()+4*y*w+2*x;
                    auto map=[&](int v){return curve[std::clamp(v+32768,0,65535)];};
                    out[0]=map(a);out[1]=map(green[i]);out[2*w]=map(delta[i]);out[2*w+1]=map(b);
                }
            }
        }
    });
    sensor.white.fill(15892);
}
}
