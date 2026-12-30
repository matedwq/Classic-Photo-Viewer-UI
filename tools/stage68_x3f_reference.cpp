// Independent check of the four Quattro controls in stage68-sensors.csv.
// Feed the complete SECi sensor section on stdin. Output is little-endian
// RGB16 in sensor order, with absent red and green sites left at zero.
// No demosaicing, black correction, preview extraction or product headers.
#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <stdexcept>
#include <vector>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

namespace {
void require(bool ok){
    if(!ok)throw std::runtime_error("Unexpected Quattro control data");
}
unsigned number(unsigned bytes){
    unsigned x=0;
    for(unsigned n=0;n<bytes;++n){
        int b=std::getchar();
        require(b!=EOF);
        x|=unsigned(b)<<(8*n);
    }
    return x;
}
struct Codebook {
    struct Node { int next[2]{-1,-1};int value=-1; };
    std::vector<Node> tree{Node{}};
    Codebook(){
        for(int value=0;;++value){
            unsigned length=number(1),prefix=number(1);
            if(!length)return;
            require(value<=16&&length<=8);
            int p=0;
            for(unsigned j=0;j<length;++j){
                require(tree[p].value<0);
                unsigned bit=(prefix>>(7-j))&1;
                if(tree[p].next[bit]<0){
                    tree[p].next[bit]=static_cast<int>(tree.size());
                    tree.emplace_back();
                }
                p=tree[p].next[bit];
            }
            require(tree[p].value==-1&&tree[p].next[0]==-1&&tree[p].next[1]==-1);
            tree[p].value=value;
        }
    }
    template<class Read> int delta(Read& bit)const{
        int p=0;
        while(tree[p].value<0){
            p=tree[p].next[bit()];
            require(p>=0);
        }
        int n=tree[p].value;
        if(!n)return 0;
        int positive=bit();
        int value=positive?1:-1;
        for(int j=1;j<n;++j)value=2*value+bit()-(positive?0:1);
        return value;
    }
};
}

int main()try{
#ifdef _WIN32
    _setmode(_fileno(stdin),_O_BINARY);
    _setmode(_fileno(stdout),_O_BINARY);
#endif
    static_assert(std::endian::native==std::endian::little);
    require(number(4)==0x69434553);
    number(4);
    unsigned type=number(4),format=number(4);
    require((type==1||type==3)&&(format==35||format==37||format==39));
    const unsigned w=number(4),h=number(4);
    require((w==5888&&(h==3672||h==3776))||(w==6656&&h==4480));
    number(4);
    std::array<unsigned,3> width,height,initial,counts;
    for(unsigned i=0;i<3;++i){
        width[i]=number(2);
        height[i]=number(2);
        const unsigned normal=i==2?w:w/2;
        require(height[i]==(i==2?h:h/2));
        require(width[i]==normal||(i==2&&format==35&&width[i]==normal+384));
    }
    for(auto& n:initial)n=number(2);
    number(2);
    Codebook book;
    number(4);
    for(auto& n:counts)n=number(4);
    std::vector<std::uint16_t> rgb(w*h*3u);
    for(unsigned c=0;c<3;++c){
        const auto bytes=counts[c],pitch=width[c];
        require(bytes&&bytes<128u*1024*1024);
        std::vector<unsigned char> data(bytes);
        require(std::fread(data.data(),1,bytes,stdin)==bytes);
        if(c!=2)for(unsigned i=bytes;i%16;++i)number(1);
        std::size_t pos=0;
        auto bit=[&](){
            require(pos/8<bytes);
            int result=(data[pos/8]>>(7-pos%8))&1;
            ++pos;
            return result;
        };
        // First recover all the signed residuals. Then perform four
        // independent prefix sums, one for each row and column parity.
        std::vector<int> plane(pitch*height[c]);
        for(int& v:plane)v=book.delta(bit);
        const unsigned scale=c==2?1:2;
        for(unsigned parity=0;parity<4;++parity){
            int first=initial[c];
            for(unsigned y=parity/2;y<height[c];y+=2){
                int sum=first;
                for(unsigned x=parity%2;x<pitch;x+=2){
                    sum+=plane[y*pitch+x];
                    require(sum>=-32768&&sum<=65535);
                    if(x<2)first=sum;
                    if(x*scale<w)
                        rgb[(y*w+x)*scale*3+c]=std::uint16_t(std::max(0,sum));
                }
            }
        }
        std::fprintf(stderr,"plane %u  %u x %u, consumed %zu bits\n",c,pitch,height[c],pos);
    }
    require(std::fwrite(rgb.data(),sizeof(rgb[0]),rgb.size(),stdout)==rgb.size());
}catch(const std::exception& e){
    std::fprintf(stderr,"%s\n",e.what());
    return 1;
}
