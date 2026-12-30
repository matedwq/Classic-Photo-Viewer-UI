// Standalone test oracle for interleaved RGB SOF3 strips. No product headers.
#include <array>
#include <cstdio>
#include <algorithm>
#include <stdexcept>
#include <vector>
#include <cstdint>
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#endif
namespace {
void check(bool pass){if(!pass)throw std::runtime_error("Unsupported or short RGB control strip");}
int byte(){int x=std::getchar();check(x!=EOF);return x;}
int word(){int h=byte();return 256*h+byte();}
unsigned left=0;
int bit(){
    static unsigned bits=0;
    if(!left){bits=byte();if(bits==255)check(!byte());left=8;}
    return (bits>>--left)&1;
}
struct Tree{
    struct Node{int branch[2]{-1,-1};int diff=-1;};
    std::vector<Node> nodes{{}};
    void add(unsigned code,unsigned n,int width){
        int t=0;check(code<(1u<<n)&&width<=16);
        while(n--){
            check(nodes[t].diff<0);
            unsigned s=(code>>n)&1;
            int j=nodes[t].branch[s];
            if(j<0){j=int(nodes.size());nodes[t].branch[s]=j;nodes.emplace_back();}
            t=j;
        }
        check(nodes[t].diff<0);
        nodes[t].diff=width;
    }
    int next()const{
        int p=0;
        while(nodes[p].diff<0){p=nodes[p].branch[bit()];check(p>=0);}
        int width=nodes[p].diff;
        if(!width)return 0;
        if(width==16)return -32768;
        int value=0;
        for(int k=0;k<width;++k)value=2*value+bit();
        if(value<(1<<(width-1)))value-=(1<<width)-1;
        return value;
    }
};
}
int main()try{
#ifdef _WIN32
    _setmode(_fileno(stdin),_O_BINARY);_setmode(_fileno(stdout),_O_BINARY);
#endif
    while(true){
    int first=std::getchar();if(first==EOF)break;
    left=0;
    check(first==255&&byte()==216);
    Tree tables[4];
    std::array<int,3> components{},selection{};
    int w=0,h=0,bits=0,predictor=0,interval=0;
    for(int n=0;n<32&&!predictor;++n){
        int mark=word(),length=word()-2;check(length>=0);
        if(mark==0xffc3){
            check(length==15);bits=byte();h=word();w=word();
            check(bits>=8&&bits<=16&&h>0&&w>0&&std::uint64_t(w)*h<=50000000&&byte()==3);
            for(auto& c:components){c=byte();check(byte()==17&&byte()==0);}
        }else if(mark==0xffc4){
            while(length){
                check(length>=17);int table=byte();check(table<4);
                int arity[16];for(auto& x:arity)x=byte();
                length-=17;unsigned code=0,k=0;
                for(int a:arity){
                    ++k;code*=2;check(length>=a);length-=a;
                    while(a--)tables[table].add(code++,k,byte());
                }
            }
        }else if(mark==0xffdd){
            check(length==2);interval=word();
        }else if(mark==0xffda){
            check(bits&&length==10&&byte()==3);
            for(int j=0;j<3;++j){
                check(byte()==components[j]);int t=byte();check(t<64&&!(t&15));selection[j]=t/16;
            }
            predictor=byte();check(predictor>=1&&predictor<=7&&word()==0);
        }else if(mark==0xfffe||(mark>>4)==0xffe){while(length--)byte();}
        else check(false);
    }
    check(predictor!=0);
    std::fprintf(stderr,"%d %d %d %d\n",w,h,bits,predictor);
    std::vector<int> curr(3*w),prev(3*w);
    std::vector<unsigned char> row(6*w);
    check(interval%w==0);
    int resets=0,wraps=0;
    for(int y=0;y<h;++y){
        const bool restart=interval&&y&&!(y%(interval/w));
        if(restart){left=0;check(word()==0xffd0+resets++%8);}
        for(int x=0;x<w;++x)for(int k=0;k<3;++k){
            const int pos=3*x+k;
            const int l=x?curr[pos-3]:0,u=prev[pos],ul=x?prev[pos-3]:0;
            int v=0;
            if(!y||restart)v=x?l:1<<(bits-1);
            else if(!x)v=u;
            else switch(predictor){
             case 1:v=l;break;
             case 2:v=u;break;
             case 3:v=ul;break;
             case 4:v=l+u-ul;break;
             case 5:v=l+((u-ul)>>1);break;
             case 6:v=u+((l-ul)>>1);break;
             case 7:v=(l+u)>>1;break;
            }
            int result=v+tables[selection[k]].next();
            // The test strip stores finite precision codes. Record all
            // modular wraps separately from malformed marker failures.
            const auto code=result&((1<<bits)-1);
            if(result!=code)++wraps;
            curr[pos]=code;
            row[2*pos]=static_cast<unsigned char>(code);
            row[2*pos+1]=static_cast<unsigned char>(code>>8);
        }
        check(std::fwrite(row.data(),1,row.size(),stdout)==row.size());
        curr.swap(prev);
    }
    check(word()==0xffd9);
    if(wraps)std::fprintf(stderr,"wrapped=%d\n",wraps);
    }
}catch(const std::exception& e){std::fprintf(stderr,"%s\n",e.what());return 1;}
