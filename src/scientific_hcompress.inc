// FITS tiled-image convention, HCOMPRESS_1. Each quadrant is coded
// independently, high bits first. The sign bits follow all four quadrants.
namespace hcompress {
using I=std::int64_t;
struct Input {
    B data;
    std::size_t pos=25*8;
    U take(U n){
        check(pos+n<=8*data.size());
        U a=0;
        while(n--){
            a=a*2+((data[pos/8]>>(7-pos%8))&1);
            ++pos;
        }
        return a;
    }
    U pattern(){
        // Four single-child codes, then progressively longer masks.
        auto k=take(3);
        if(k<4)return 1u<<k;
        k=2*k+take(1);
        if(k<13)return std::array<U,5>{3,5,10,12,15}[k-8];
        k=2*k+take(1);
        if(k<31)return std::array<U,5>{6,7,9,11,13}[k-26];
        return take(1)?14:0;
    }
    void quadrant(std::vector<I>& a,U stride,U offset,U w,U h,U planes){
        const U cols=(w+1)/2,rows=(h+1)/2;
        V mask(std::size_t(cols)*rows);
        while(planes--){
            auto method=take(4);
            if(method==0){
                for(auto& v:mask)v=std::uint8_t(take(4));
            }else{
                check(method==15);
                mask[0]=std::uint8_t(pattern());
                // A child always lies at or after its parent in the
                // expanded grid. Walk backwards in wire order.
                for(U level=std::bit_width(std::max(cols,rows)-1);level;--level){
                    U x1=((cols-1)>>(level-1))+1,y1=((rows-1)>>(level-1))+1;
                    for(U y=y1;y--;)for(U x=x1;x--;){
                        const auto parent=mask[(y/2)*((x1+1)/2)+x/2];
                        const auto flag=8u>>(2*(y%2)+x%2);
                        mask[y*x1+x]=std::uint8_t((parent&flag)?pattern():0);
                    }
                }
            }
            for(U y=0;y<rows;++y)for(U x=0;x<cols;++x){
                const U m=mask[y*cols+x];
                if(!m)continue;
                auto j=offset+2*y*stride+2*x;
                if(m&8)a[j]|=I(1)<<planes;
                if((m&4)&&2*x+1<w)a[j+1]|=I(1)<<planes;
                if((m&2)&&2*y+1<h)a[j+stride]|=I(1)<<planes;
                if((m&1)&&2*x+1<w&&2*y+1<h)a[j+stride+1]|=I(1)<<planes;
            }
        }
    }
};
std::vector<I> coefficients(B data,U w,U h){
    check(w>=2&&h>=2&&Size(w)*h<=(16u<<20)&&data.size()>=26&&bits(data,0,2,true)==0xdd99);
    check(bits(data,2,4,true)==h&&bits(data,6,4,true)==w);
    Input stream{data};
    std::vector<I> a(std::size_t(w)*h);
    U x=(w+1)/2,y=(h+1)/2;
    for(auto n:data.subspan(22,3))check(n<=40);
    stream.quadrant(a,w,0,x,y,data[22]);
    stream.quadrant(a,w,x,w-x,y,data[23]);
    stream.quadrant(a,w,y*w,x,h-y,data[23]);
    stream.quadrant(a,w,y*w+x,w-x,h-y,data[24]);
    check(stream.take(4)==0);
    stream.pos=(stream.pos+7)&~std::size_t(7);
    for(auto& v:a)if(v&&stream.take(1))v=-v;
    check((stream.pos+7)/8==data.size());
    a[0]=std::bit_cast<I>(bits(data,14,8,true));
    return a;
}
V unpack(B data,U w,U h,U bytes){
    auto a=coefficients(data,w,h);
    const auto scale=std::max<I>(1,bits(data,10,4,true));
    check(bytes==1||bytes==2||bytes==4);
    // Reserve headroom for signed butterflies. After expansion every
    // coefficient is bounded by the scaled DC plus three detail bands.
    for(auto& v:a){
        constexpr I bound=I(1)<<49;
        check(v>=-bound/scale&&v<=bound/scale);
        v*=scale;
    }
    auto rounded=[](I x,I step){
        return (x+(step>>1)-(x<0&&step>1))&-step;
    };
    const U levels=std::bit_width(std::max(w,h)-1);
    a[0]=rounded(a[0],I(2)<<levels);
    std::vector<I> tmp(a.size());
    for(U n=levels;n--;){
        const U cols=((w-1)>>n)+1,rows=((h-1)>>n)+1;
        const U right=(cols+1)/2,lower=(rows+1)/2;
        const I unit=I(1)<<n;
        const U shift=n?1:2;
        for(U y=0;y<lower;++y)for(U x=0;x<right;++x){
            const U src=y*w+x,dst=2*src;
            bool pairX=2*x+1<cols,pairY=2*y+1<rows;
            I dx=pairX?rounded(a[src+right],unit*2):0;
            I dy=pairY?rounded(a[src+lower*w],unit*2):0;
            I cross=pairX&&pairY?rounded(a[src+lower*w+right],unit):0;
            // The omitted low bit of both differences is the parity
            // of the diagonal band. Recover the nearest compatible sum.
            if(cross&unit){
                dx+=dx<0?unit:-unit;
                dy+=dy<0?unit:-unit;
            }
            I sum=a[src],delta=(-(dx+dy+cross))&(4*unit-1);
            if(delta>2*unit||(delta==2*unit&&sum>=0))delta-=4*unit;
            sum+=delta;
            tmp[dst]=(sum-dx-dy+cross)>>shift;
            if(pairX)tmp[dst+1]=(sum+dx-dy-cross)>>shift;
            if(pairY)tmp[dst+w]=(sum-dx+dy-cross)>>shift;
            if(pairX&&pairY)tmp[dst+w+1]=(sum+dx+dy+cross)>>shift;
        }
        for(U y=0;y<rows;++y)std::copy_n(tmp.data()+y*w,cols,a.data()+y*w);
    }
    V out(a.size()*bytes);
    auto p=out.begin();
    for(auto v:a)for(U j=bytes;j--;) *p++=std::uint8_t(v>>(8*j));
    return out;
}
} // namespace hcompress
