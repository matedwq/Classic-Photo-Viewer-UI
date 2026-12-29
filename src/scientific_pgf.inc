// Progressive Graphics File 6/7, non-ROI. Read the coarse resolution
// first, stopping the inverse transform at the requested thumbnail level.
// Macroblocks can cross both level boundaries and colour components.
namespace pgf {
bool matches(S s){return s.size()>=8&&s.starts_with("PGF")&&(uint8_t(s[3])&32);}
struct Bits{
    B b;
    U pos=0;
    U get(U n=1){
        check(n<=16&&pos+n<=b.size()*8);
        U v=0;
        auto p=pos/8;
        // LSB first within each 32-bit word, including unaligned codes.
        if(p+4<=b.size())std::memcpy(&v,b.data()+p,4);
        else if(p<b.size())std::memcpy(&v,b.data()+p,b.size()-p);
        v>>=pos&7;pos+=n;
        return v&((1u<<n)-1);
    }
    void align(){pos=(pos+31)&~31u;check(pos<=b.size()*8);}
};
using Codes=std::vector<int>;
struct Coefficients{
    static constexpr U length=16384;
    B bytes;
    Codes block=Codes(length);
    V significance=V(length),negative=V(length);
    U index=length;
    // Alternate runs of the more common bit with a Rice-coded remainder.
    // A terminating symbol may fall immediately beyond the padded plane.
    static U runs(Bits& src,U n,V& output,U limit,bool signs){
        check(n&&src.pos+n<=src.b.size()*8);
        auto end=src.pos+n;
        U written=0,k=signs?0:3;
        while(src.pos<end){
            check(k<=15&&written<=limit);
            bool full=src.get()==U(signs);
            auto count=full?1u<<k:src.get(k);
            check(count<=limit-written);
            std::fill_n(output.data()+written,count,uint8_t(signs));
            written+=count;
            if(full)++k;
            else{
                if(written<limit)output[written]=signs?0:uint8_t(1+src.get());
                else if(!signs)src.get();
                ++written;
                if(k)--k;
            }
        }
        check(src.pos==end);
        src.align();
        return written;
    }
    void unpack(){
        U words=U(bits(bytes,0,2));check(words&&4*words<=bytes.size()-2);
        Bits src{bytes.subspan(2,4*words)};bytes=bytes.subspan(2+4*words);
        auto planes=src.get(5);
        check(planes&&planes<=20);
        std::fill(block.begin(),block.end(),0);
        U unknown=length;
        while(planes){
            --planes;
            int value=1<<planes;
            bool packed=src.get()!=0;
            auto count=src.get(15);
            if(packed)check(runs(src,count,significance,unknown,false)>=unknown);
            else{
                check(count==unknown);
                auto coded=src.get(),num=src.get(15);
                U total=0;
                if(coded)total=runs(src,num,negative,unknown,true);
                else{
                    src.align();check(num<=unknown);
                    for(;total<num;++total)negative[total]=uint8_t(src.get());
                    src.align();
                }
                U j=0;
                for(U i=0;i<count;++i){
                    significance[i]=uint8_t(src.get());
                    if(significance[i]){
                        check(j<total&&j<unknown);
                        significance[i]+=negative[j++];
                    }
                }
                check(total==j||(coded&&total==j+1));
                src.align();
            }
            U i=0;
            for(auto& x:block){
                if(x){
                    if(src.get())x+=x<0?-value:value;
                }else{
                    auto code=significance[i++];
                    if(code){x=code==2?-value:value;--unknown;}
                }
            }
            src.align();
        }
        check(src.pos==words*32);
        index=0;
    }
    int next(){
        if(index==length)unpack();
        return block[index++];
    }
};
struct Band{
    U w{},h{};
    Codes data;
    void read(Coefficients& stream,U width,U height,int exponent){
        w=width;h=height;data.resize(Size(w)*h);
        int factor=1<<std::max(0,exponent);
        for(U y=0;y<h;y+=8)for(U x=0;x<w;x+=8){
            for(U row=y;row<std::min(y+8,h);++row){
                for(U col=x;col<std::min(x+8,w);++col){
                    auto v=stream.next();
                    check(std::abs(v)<=(1<<20)/factor);
                    data[row*w+col]=v*factor;
                }
            }
        }
    }
};
// Undo update, then prediction. Endpoints use symmetric extension.
// A bound at the output of each lifting step prevents signed overflow
// even on a hostile coefficient field.
void lift(int* out,U n,U stride,const int* low,const int* high,U step){
    const U half=n/2;
    check(n>=2);
    for(U i=0;i<(n+1)/2;++i){
        auto a=high[(i?i-1:0)*step],b=high[std::min(half-1,i)*step];
        out[2*i*stride]=low[i*step]-((a+b+2)>>2);
    }
    for(U i=0;i<half;++i){
        auto k=2*i*stride;
        auto a=out[k],b=2*i+2<n?out[k+2*stride]:a;
        out[k+stride]=high[i*step]+((a+b+1)>>1);
    }
}
void restore(Band& ll,U w,U h,int q,Coefficients& stream){
    Band x,y,z;
    x.read(stream,w/2,ll.h,q);
    y.read(stream,ll.w,h/2,q);
    z.read(stream,w/2,h/2,q+1);
    Codes rows(Size(w)*h);
    for(U col=0;col<w;++col){
        const auto& low=col<ll.w?ll:x;
        const auto& high=col<ll.w?y:z;
        const auto at=col<ll.w?col:col-ll.w;
        lift(rows.data()+col,h,w,low.data.data()+at,high.data.data()+at,low.w);
    }
    ll.data.resize(Size(w)*h);
    for(U row=0;row<h;++row){
        auto base=rows.data()+row*w;
        lift(ll.data.data()+row*w,w,1,base,base+ll.w,1);
    }
    for(auto v:ll.data)check(v>=-(1<<24)&&v<=(1<<24));
    ll.w=w;ll.h=h;
}
Scene open(TiffInput input){
    V tmp;
    Header header{fetch(input,0,24,tmp)};
    const U flags=header.b[3],size=header.u32(4);
    const U w=header.u32(8),h=header.u32(12),levels=header.b[16],quality=header.b[17];
    const U depth=header.b[18],channels=header.b[19],mode=header.b[20];
    check((flags&0x88)==0&&size>=16&&size<=input.length-8&&w&&h&&w<=65536&&h<=65536);
    check(levels<=16&&quality<=12&&Size(w)*h*channels<=48u<<20&&Size(w)*h<=32u<<20);
    check((mode==1&&depth==8&&channels==1)||(mode==3&&depth==24&&channels==3));
    const bool reduced=channels>1&&quality>3;
    const auto start=8+Size(size)+4*levels;
    check(start<=input.length);
    auto directory=fetch(input,8+Size(size),4*levels,tmp);
    std::vector<Size> end;
    Size bytes=0;
    for(U i=0;i<levels;++i){
        bytes+=bits(directory,4*i,4);
        check(bytes<=input.length-start);
        end.push_back(bytes);
    }
    if(levels)check(bytes==input.length-start);
    Scene s{{"PGF",w,h}};
    s.draw=[=](U,U edge){
        std::array<Band,3> planes;
        auto extent=[](U n,U l){return ((n-1)>>l)+1;};
        U stop=0;
        while(edge&&stop+1<levels&&extent(std::max(w,h),stop+1)>=edge)++stop;
        V store;
        if(levels){
            Coefficients stream{fetch(input,start,end[levels-stop-1],store)};
            for(U lev=levels;lev>stop;--lev){
                for(U k=0;k<channels;++k){
                    const U shift=lev+(reduced&&k?1:0);
                    auto& plane=planes[k];
                    const int q=int(quality)-int(reduced)-int(lev);
                    if(lev==levels)plane.read(stream,extent(w,shift),extent(h,shift),q-1);
                    restore(plane,extent(w,shift-1),extent(h,shift-1),q,stream);
                }
            }
        }else{
            const U unit=(flags&4)?4:2;
            auto raw=fetch(input,start,input.length-start,store);
            for(U k=0;k<channels;++k){
                auto& t=planes[k];
                t.w=extent(w,reduced&&k);t.h=extent(h,reduced&&k);
                t.data.resize(Size(t.w)*t.h);
                for(auto& v:t.data){
                    auto u=bits(raw,0,unit);
                    v=unit==4?int(int32_t(u)):int(int16_t(u));
                    check(v>=-65536&&v<=65535);
                    raw=raw.subspan(unit);
                }
            }
            check(raw.empty());
        }
        auto& luma=planes[0];
        Image im{luma.w,luma.h,V(luma.data.size()*4,255)};
        auto clip=[](int v){return uint8_t(std::clamp(v,0,255));};
        for(U y=0;y<im.height;++y)for(U x=0;x<im.width;++x){
            auto i=y*im.width+x;
            auto j=reduced?(y/2)*planes[1].w+x/2:i;
            int u=channels>1?planes[1].data[j]:0,v=channels>1?planes[2].data[j]:0;
            int green=clip(128+luma.data[i]-((u+v)>>2));
            auto p=im.pixels.data()+i*4;
            p[0]=clip(green+v);p[1]=uint8_t(green);p[2]=clip(green+u);
        }
        return im;
    };
    return s;
}
}
