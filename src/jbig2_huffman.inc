// ITU-T T.88 Annex B. Each row carries prefix length, prefix, extra
// bits (negative for a lower range) and the range endpoint.
struct PrefixInput {
    B data;
    size_t pos{};
    U take(U n) {
        check(n<=32 && pos+n<=data.size()*8);
        U v=0;
        while(n--){
            v=v*2+((data[pos/8]>>(7-pos%8))&1);
            ++pos;
        }
        return v;
    }
    B aligned(size_t n){
        size_t p=(pos+7)/8;
        auto b=slice(data,p,n);
        pos=(p+n)*8;
        return b;
    }
    struct Row {U length,code;int bits,base;};
    static constexpr Row rows[]={
        // B.1
        {1,0,4,0},{2,2,8,16},{3,6,16,272},{3,7,32,65808},
        {},
        // B.2
        {1,0,0,0},{2,2,0,1},{3,6,0,2},{4,14,3,3},
        {5,30,6,11},{6,62,32,75},{6,63,0,Arithmetic::stop},
        {},
        // B.3
        {1,0,0,0},{2,2,0,1},{3,6,0,2},{4,14,3,3},
        {5,30,6,11},{6,62,0,Arithmetic::stop},{7,126,32,75},{8,254,8,-256},
        {8,255,-32,-257},
        {},
        // B.4
        {1,0,0,1},{2,2,0,2},{3,6,0,3},{4,14,3,4},
        {5,30,6,12},{5,31,32,76},
        {},
        // B.5
        {1,0,0,1},{2,2,0,2},{3,6,0,3},{4,14,3,4},
        {5,30,6,12},{6,62,32,76},{7,126,8,-255},{7,127,-32,-256},
        {},
        // B.6
        {2,0,7,0},{3,2,7,128},{3,3,8,256},{4,8,9,-1024},
        {4,9,8,-512},{4,10,7,-256},{4,11,5,-32},{4,12,9,512},
        {4,13,10,1024},{5,28,10,-2048},{5,29,6,-128},{5,30,5,-64},
        {6,62,-32,-2049},{6,63,32,2048},
        {},
        // B.7
        {3,0,8,-512},{3,1,8,256},{3,2,9,512},{3,3,10,1024},
        {4,8,9,-1024},{4,9,7,-256},{4,10,5,-32},{4,11,5,0},
        {4,12,7,128},{5,26,6,-128},{5,27,5,-64},{5,28,5,32},
        {5,29,6,64},{5,30,-32,-1025},{5,31,32,2048},
        {},
        // B.8
        {2,0,1,0},{2,1,0,Arithmetic::stop},{3,4,4,4},{4,10,0,-1},
        {4,11,4,22},{4,12,5,38},{5,26,0,2},{5,27,6,70},
        {5,28,7,134},{6,58,0,3},{6,59,1,20},{6,60,7,262},
        {6,61,10,646},{7,124,0,-2},{7,125,8,390},{8,252,3,-15},
        {8,253,1,-5},{9,508,1,-7},{9,509,0,-3},{9,510,-32,-16},
        {9,511,32,1670},
        {},
        // B.9
        {2,0,0,Arithmetic::stop},{3,2,1,-1},{3,3,1,1},{3,4,5,7},
        {4,10,1,-3},{4,11,5,43},{4,12,6,75},{5,26,1,3},
        {5,27,7,139},{5,28,8,267},{6,58,1,5},{6,59,2,39},
        {6,60,8,523},{6,61,11,1291},{7,124,1,-5},{7,125,9,779},
        {8,252,4,-31},{8,253,2,-11},{9,508,2,-15},{9,509,1,-7},
        {9,510,-32,-32},{9,511,32,3339},
        {},
        // B.10
        {2,0,2,-2},{2,1,6,6},{2,2,0,Arithmetic::stop},{5,24,0,-3},
        {5,25,0,2},{5,26,5,70},{6,54,0,3},{6,55,5,102},
        {6,56,6,134},{6,57,7,198},{6,58,8,326},{6,59,9,582},
        {6,60,10,1094},{7,122,4,-21},{7,123,0,-4},{7,124,0,4},
        {7,125,11,2118},{8,252,0,-5},{8,253,0,5},{8,254,-32,-22},
        {8,255,32,4166},
        {},
        // B.11
        {1,0,0,1},{2,2,1,2},{4,12,0,4},{4,13,1,5},
        {5,28,1,7},{5,29,2,9},{6,60,2,13},{7,122,2,17},
        {7,123,3,21},{7,124,4,29},{7,125,5,45},{7,126,6,77},
        {7,127,32,141},
        {},
        // B.12
        {1,0,0,1},{2,2,0,2},{3,6,1,3},{5,28,0,5},
        {5,29,1,6},{6,60,1,8},{7,122,0,10},{7,123,1,11},
        {7,124,2,13},{7,125,3,17},{7,126,4,25},{8,254,5,41},
        {8,255,32,73},
        {},
        // B.13
        {1,0,0,1},{3,4,0,2},{3,5,3,7},{4,12,0,3},
        {4,13,1,5},{5,28,0,4},{6,58,1,15},{6,59,2,17},
        {6,60,3,21},{6,61,4,29},{6,62,5,45},{7,126,6,77},
        {7,127,32,141},
        {},
        // B.14
        {1,0,0,0},{3,4,0,-2},{3,5,0,-1},{3,6,0,1},
        {3,7,0,2},
        {},
        // B.15
        {1,0,0,0},{3,4,0,-1},{3,5,0,1},{4,12,0,-2},
        {4,13,0,2},{5,28,1,-4},{5,29,1,3},{6,60,2,-8},
        {6,61,2,5},{7,124,4,-24},{7,125,4,9},{7,126,-32,-25},
        {7,127,32,25},
        {},    };
    int number(U table){
        static constexpr auto offsets=[]{
            std::array<U,16> starts{};
            for(U i=0,n=1;i<std::size(rows);++i)
                if(!rows[i].length && n<15) starts[++n]=i+1;
            return starts;
        }();
        check(table && table<=15);
        U code=0,len=0;
        for(auto p=rows+offsets[table];p->length;++p){
            while(len<p->length){code=code*2+take(1);++len;}
            if(code!=p->code)continue;
            U tail=take(U(std::abs(p->bits)));
            check(tail<(1u<<26));
            return p->base+(p->bits<0?-int(tail):int(tail));
        }
        check(false);
        return 0;
    }
    // Canonical variable-length symbol IDs, including zero-length holes.
    struct Codes {
        std::array<U,33> first{},count{},offset{};
        std::vector<U> ids;
        explicit Codes(const V &lengths){
            for(auto n:lengths) if(n)++count[n];
            for(U i=1;i<=32;++i){
                first[i]=(first[i-1]+count[i-1])*2;
                check(uint64_t(first[i])+count[i]<=(1ull<<i));
                offset[i]=U(ids.size());
                for(U j=0;j<lengths.size();++j)if(lengths[j]==i)ids.push_back(j);
            }
        }
        U read(PrefixInput& stream) const{
            U prefix=0;
            for(U n=1;n<=32;++n){
                prefix=prefix*2+stream.take(1);
                if(prefix-first[n]<count[n])return ids[offset[n]+prefix-first[n]];
            }
            check(false);
            return 0;
        }
    };
    Codes symbolCodes(size_t n){
        V run(35),lengths;
        for(auto &x:run)x=byte(take(4));
        Codes codes(run);
        while(lengths.size()<n){
            U k=codes.read(*this);
            check(k!=32 || !lengths.empty());
            U count=k<32?1:k==32?3+take(2):k==33?3+take(3):11+take(7);
            check(count<=n-lengths.size());
            byte v=k==32?lengths.back():k>=33?0:byte(k);
            lengths.insert(lengths.end(),count,v);
        }
        aligned(0);
        return Codes(lengths);
    }
};
static Dictionary collective(Cursor &r,U flags,Dictionary input,Budget &budget){
    check(!(flags&0x3ea));
    U exported=r.word(4),total=r.word(4);
    check(total<=65536 && exported<=input.size()+total);
    budget.symbols+=total;
    check(budget.symbols<=131072);
    PrefixInput bits{r.b.subspan(r.pos)};
    int height=0;
    for(U done=0;done<total;){
        height+=bits.number(4+((flags>>2)&1));
        check(height>0 && height<=65536);
        std::vector<U> widths;
        int width=0;
        U sum=0;
        for(;;){
            int delta=bits.number(2+((flags>>4)&1));
            if(delta==Arithmetic::stop)break;
            width+=delta;
            check(width>0 && width<=65536 && done<total);
            widths.push_back(U(width));
            sum+=U(width);
            check(sum<=65536);
            ++done;
        }
        check(sum);
        budget.area+=size_t(sum)*height;
        check(budget.area<=48u<<20);
        U length=U(bits.number(1)),stride=(sum+7)/8;
        V storage;
        B raster;
        if(length){
            storage=decode_tiff_fax(bits.aligned(length),sum,U(height),4,0,1,true);
            raster=storage;
        }else raster=bits.aligned(size_t(stride)*height);
        U left=0;
        for(auto w:widths){
            auto image=std::make_shared<Bitmap>(w,U(height));
            for(U y=0;y<image->h;++y)
                for(U x=0;x<w;++x)
                    image->bits[size_t(y)*w+x]=(raster[size_t(y)*stride+(x+left)/8]>>(7-(x+left)%8))&1;
            input.push_back(std::move(image));
            left+=w;
        }
    }
    Dictionary result;
    for(size_t i=0,j=0;i<input.size();++j){
        check(j<=input.size()*2);
        U n=U(bits.number(1));
        check(n<=input.size()-i);
        if(j&1)result.insert(result.end(),input.begin()+i,input.begin()+i+n);
        i+=n;
    }
    check(result.size()==exported);
    return result;
}
