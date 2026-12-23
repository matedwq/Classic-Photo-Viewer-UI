#include "pixel_ops.hpp"
#include "decode_policy.hpp"
#include <iostream>
#include <vector>
#include <chrono>
using namespace cpv::pixel_ops;
int main(int argc,char**){
    using namespace std::chrono;
    std::vector<std::uint8_t> in(4*65536+9);
    for(unsigned i=0;i<65536;++i){
        auto p=in.data()+3+i*4;
        p[0]=i>>8;p[1]=255-p[0];p[2]=i*157+p[0];p[3]=i;
    }
#ifdef CPV_ARM64
    if(best()!=Isa::neon)return 3;
    for(unsigned n=0;n<260;++n){
        for(unsigned kind=0;kind<9;++kind){
            const unsigned steps[]{1,2,3,4,6,8};
            auto run=[&](std::uint8_t* dst){
                auto p=in.data()+5;
                if(kind<6)sub_filter(p,dst,n,steps[kind]);
                else if(kind==6)expand_mono(p,dst,n);
                else expand24(p,dst,n,kind==7);
            };
            std::vector<std::uint8_t> expected(4*n+9,0xa5),actual=expected;
            {
                cpv::ScopedDecodePolicy scope({false,true});
                if(best()!=Isa::scalar)return 4;
                run(expected.data()+3);
            }
            run(actual.data()+3);
            if(actual!=expected)return 5;
        }
    }
#endif
    for(auto op:{Op::premultiply,Op::swap_rb,Op::white_canvas,Op::black_canvas}){
        for(auto isa:{Isa::scalar,Isa::ssse3,Isa::avx2,Isa::avx512,Isa::neon}){
            if(isa>best()||(best()==Isa::neon&&isa!=Isa::neon&&isa!=Isa::scalar))continue;
            for(unsigned n=0;n<=33;++n){
                auto want=in,got=in;
                auto count=n==33?65536:n;
                convert(in.data()+3,want.data()+3,count,op,Isa::scalar);
                convert(got.data()+3,got.data()+3,count,op,isa);
                if(got!=want)return 1;
                got=in;convert(in.data()+3,got.data()+3,count,op,isa);
                if(got!=want)return 2;
            }
            if(argc>1){
                auto out=in;auto start=steady_clock::now();
                for(unsigned n=0;n<1000;++n)convert(in.data()+3,out.data()+3,65536,op,isa);
                std::cout<<int(op)<<' '<<int(isa)<<' '<<duration<double,std::milli>(steady_clock::now()-start).count()<<" ms\n";
            }
        }
    }
}
