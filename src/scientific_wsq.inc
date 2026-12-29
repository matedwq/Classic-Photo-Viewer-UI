// WSQ 3.1 (IAFIS-IC-0110), Annexes A-C. The odd-length WSS filter
// bank is supplied by each stream. Only image data is interpreted.
namespace wsq {
bool matches(B b){
    return b.size()>=6&&b[0]==255&&b[1]==0xa0&&b[2]==255&&b[3]>=0xa2&&b[3]<=0xa8;
}
struct Cursor{
    B bytes;
    B take(size_t n){
        check(n<=bytes.size());
        auto a=bytes.first(n);bytes=bytes.subspan(n);
        return a;
    }
    U get(unsigned n=1){return U(bits(take(n),0,n,true));}
    double decimal(U n=2){
        const U exponent=get();
        return double(get(n))/std::pow(10.,double(exponent));
    }
};
struct Huffman{
    std::array<U,17> start{},count{},base{};
    B symbols;
    void read(Cursor& in){
        U total=0,code=0;
        for(U i=1;i<=16;++i){
            count[i]=in.get();base[i]=total;start[i]=code;
            code+=count[i];total+=count[i];
            check(code<(1u<<i)&&total<=256);
            code*=2;
        }
        check(total);
        symbols=in.take(total);
    }
};
struct BitStream{
    Cursor& in;
    U word=0,left=0;
    U get(U n){
        while(left<n){
            U v=in.get();
            if(v==255)check(in.get()==0);
            word=(word<<8)|v;left+=8;
        }
        left-=n;
        return (word>>left)&((1u<<n)-1);
    }
    U symbol(const Huffman& h){
        U code=0;
        for(U i=1;i<=16;++i){
            code=(code<<1)|get(1);
            if(code-h.start[i]<h.count[i])return h.symbols[h.base[i]+code-h.start[i]];
        }
        check(false);return 0;
    }
};
struct Box{U x,y,w,h;};
struct Decoder{
    std::array<Huffman,8> tables{};
    std::array<double,64> quant{},zero{};
    std::array<Box,64> bands{};
    std::vector<Box> joins;
    std::vector<float> raster;
    std::array<std::vector<float>,2> filters;
    double mean{},scale{},center{};
    U w{},h{},part{};
    bool transform{},steps{};
    // Paths from Figure A.5. The order of child bands reverses in
    // high-pass parents, independently on each axis.
    void split(Box area,U first,U level,U phase){
        joins.push_back(area);
        const U mx=(area.w+1)/2,my=(area.h+1)/2;
        for(U i=0;i<4;++i){
            const U f=i^phase;
            Box b{area.x+(f&1?mx:0),area.y+(f&2?my:0),
                  f&1?area.w-mx:mx,f&2?area.h-my:my};
            if(level==0)bands[first+i]=b;
            else if(level==4){
                if(!i)split(b,0,3,0);
                else split(b,52+(i-1)*4,0,i);
            }else if(level==3){
                if(!i)split(b,0,2,0);
                else if(i==3)bands[51]=b;
                else split(b,19+(i-1)*16,1,i);
            }else if(level==2){
                if(!i)split(b,0,5,0);
                else split(b,7+(i-1)*4,0,i);
            }else if(level==5){
                if(!i)split(b,0,0,0);
                else bands[3+i]=b;
            }else split(b,first+i*4,0,i);
        }
    }
    void read_transform(Cursor& c){
        U low=c.get(),high=c.get();
        check(!transform&&(low&1)&&(high&1)&&low>=3&&high>=3&&low<=15&&high<=15);
        for(U i:{1u,0u}){
            auto& dst=filters[i];
            for(U j=0;j<=(i?low:high)/2;++j){
                bool negative=c.get()!=0;
                auto v=c.decimal(4);check(v<=8);
                dst.push_back(float(negative!=bool(j&1)?-v:v));
            }
        }
        transform=true;
    }
    void block(Cursor& in,U id){
        check(transform&&steps&&w&&id<tables.size()&&part<3&&!tables[id].symbols.empty());
        constexpr U cut[]={0,19,52,64};
        BitStream stream{in};
        U run=0;
        for(U k=cut[part];k<cut[part+1];++k){
            if(!quant[k])continue;
            const auto b=bands[k];
            for(U y=0;y<b.h;++y){
                auto dst=raster.data()+(y+b.y)*w+b.x;
                for(U x=0;x<b.w;){
                    if(run){
                        auto n=std::min(b.w-x,run);run-=n;x+=n;continue;
                    }
                    auto symbol=stream.symbol(tables[id]);check(symbol);
                    if(symbol<=100){run=symbol;continue;}
                    if(symbol==105||symbol==106){run=stream.get(symbol==105?8:16);check(run);continue;}
                    int value=int(symbol)-180;
                    if(symbol<=104)value=(symbol&1?1:-1)*int(stream.get(symbol<=102?8:16));
                    if(value){
                        auto v=(std::abs(value)-center)*quant[k]+zero[k]*.5;
                        dst[x]=float(value<0?-v:v);
                    }
                    ++x;
                }
            }
        }
        check(!run);++part;
    }
    // Interleave even/odd samples on their original lattice. Reflect the
    // lattice around both endpoints before applying the two synthesis FIRs.
    void synthesize(){
        const U longest=std::max(w,h);
        std::vector<float> line(longest+32);
        auto a=line.data()+16;
        auto merge=[&](float* p,U n,U stride){
            if(n<2)return;
            for(U i=0;i<n;++i)a[i]=p[(i/2+(i&1?((n+1)/2):0))*stride];
            for(int j=1;j<=15;++j){
                a[-j]=a[j];
                a[int(n)-1+j]=a[int(n)-1-j];
            }
            for(U x=0;x<n;++x){
                auto in=a+x;
                float v=filters[x&1][0]*in[0];
                for(U side=0;side<2;++side){
                    auto& weights=filters[side];
                    for(int k=(side==(x&1)?2:1);k<int(weights.size());k+=2)
                        v+=(in[k]+in[-k])*weights[k];
                }
                p[x*stride]=v;
            }
        };
        for(auto i=joins.rbegin();i!=joins.rend();++i){
            const auto b=*i;
            auto origin=raster.data()+b.y*w+b.x;
            for(U x=0;x<b.w;++x)merge(origin+x,b.h,w);
            for(U y=0;y<b.h;++y)merge(origin+y*w,b.w,1);
        }
    }
    Image decode(B data,U edge){
        Cursor in{data.subspan(2)};
        for(U markers=0;;++markers){
            check(markers<4096);
            auto tag=in.get(2);
            if(tag==0xffa1)break;
            auto size=in.get(2);check(size>=2);
            Cursor c{in.take(size-2)};
            if(tag==0xffa8)continue;
            if(tag==0xffa2){
                check(!w);c.take(2);h=c.get(2);w=c.get(2);
                check(w>=32&&h>=32&&Size(w)*h<=16u<<20);
                mean=c.decimal();scale=c.decimal();check(scale>0);
                c.take(3);split({0,0,w,h},0,4,0);
                raster.resize(w*h);
            }else if(tag==0xffa4)read_transform(c);
            else if(tag==0xffa5){
                check(!steps);center=c.decimal();check(center<=1);
                for(U i=0;i<64;++i){quant[i]=c.decimal();zero[i]=c.decimal();}
                steps=true;
            }else if(tag==0xffa6){
                while(!c.bytes.empty()){
                    auto id=c.get();check(id<tables.size());tables[id].read(c);
                }
            }else if(tag==0xffa3)block(in,c.get());
            else check(false);
            check(c.bytes.empty());
        }
        check(part==3);
        synthesize();
        V gray(raster.size());
        for(size_t i=0;i<gray.size();++i)gray[i]=byte(scale*raster[i]+mean);
        Plane p;p.w=w;p.h=h;p.lo=0;p.hi=255;
        return render(p,gray,edge);
    }
};
Scene open(TiffInput input){
    V tmp;
    Cursor header{fetch(input,0,std::min<Size>(input.length,1u<<20),tmp)};
    check(header.get(2)==0xffa0);
    for(U i=0;i<4096;++i){
        auto tag=header.get(2),n=header.get(2);check(n>=2);
        auto field=header.take(n-2);
        if(tag!=0xffa2)continue;
        Header h{field,true};
        Scene s{{"WSQ",h.u16(4),h.u16(2)}};
        s.draw=[input](U,U edge){
            V storage;
            return Decoder{}.decode(fetch(input,0,input.length,storage),edge);
        };
        return s;
    }
    check(false);return {};
}
}
