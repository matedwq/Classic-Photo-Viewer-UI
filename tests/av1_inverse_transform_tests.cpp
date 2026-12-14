#include "av1_inverse_transform.hpp"
#include <algorithm>
#include <iostream>
#include <fstream>
#include <filesystem>
#include <stdexcept>
#include <source_location>
#include <string>
namespace {
using namespace cpv;
using Block=std::array<std::int32_t,16>;
void check(bool v,const std::source_location loc=std::source_location::current()){
    if(!v)throw std::runtime_error("AV1 inverse transform mismatch at line "+std::to_string(loc.line()));
}
template<class F>void reject(F f){bool caught=false;try{f();}catch(const std::runtime_error&){caught=true;}check(caught);}
Block input(unsigned depth,unsigned t,unsigned k,bool loss){
    Block a{};const auto lim=std::int32_t{1}<<(depth+7);
    for(unsigned i=0;i<16;++i){
        if(k==0)continue;
        if(k<=32){if(i==(k-1)%16)a[i]=(k<=16?257:-257)*(loss?4:1);continue;}
        if(k==33){a[i]=loss?4:lim-1;continue;}
        if(k==34){a[i]=loss?-4:-lim;continue;}
        if(k<40){a[i]=((i+k)%2?1:-1)*(loss?4:lim-1);continue;}
        const auto v=static_cast<std::int32_t>((k*7919+i*104729+t*257+depth*31)%2049)-1024;
        a[i]=loss?4*(v%32):v;
    }
    return a;
}
void vectors(){
    // Independent scalar spec model, direct ADST matrix, separate DCT
    // rotations, signed floor rounding and explicit 2D transpose.
    constexpr std::array<std::uint32_t,3> expected{730012750u,3165858520u,2988295760u};
    for(unsigned depth:{8u,10u,12u}){
        std::uint32_t h=2166136261u;
        for(unsigned t=0;t<=16;++t)for(unsigned k=0;k<256;++k){
            const bool loss=t==16;
            const auto a=input(depth,t,k,loss);
            const auto r=av1_inverse_transform4(depth,0,loss?0:t,loss,a);
            for(auto x:r)h=(h^static_cast<std::uint32_t>(x))*16777619u;
        }
        if(h!=expected[(depth-8)/2])
            throw std::runtime_error("AV1 inverse hash depth "+std::to_string(depth)+": "+std::to_string(h));
    }
}
void small_vectors(){
    const auto rnd=[](std::int64_t x,unsigned bits){return (x+(std::int64_t{1}<<(bits-1)))>>bits;};
    for(unsigned depth:{8u,10u,12u})for(unsigned size:{1u,5u,6u}){
        const unsigned w=size==5?4:8,h=size==6?4:8,n=w*h;
        const auto lim=std::int32_t{1}<<(depth+7);
        std::array<std::int32_t,64> a{},b{},c{},d{},e{};
        auto input=std::span<const std::int32_t>(a).first(n);
        auto calc=[&](unsigned type,auto& dest){
            av1_inverse_transform8(depth,size,type,input,std::span<std::int32_t>(dest).first(n));
        };
        for(unsigned type=0;type<16;++type){
            b.fill(99);calc(type,b);
            check(std::all_of(b.begin(),b.begin()+n,[](auto v){return v==0;}));
            check(std::all_of(b.begin()+n,b.end(),[](auto v){return v==99;}));
        }
        for(auto dc:{-512,128,512}){
            a[0]=dc;calc(0,b);
            auto v=std::int64_t{dc};
            if(w!=h)v=rnd(v*2896,12);
            v=rnd(v*2896,12);
            if(w==h)v=rnd(v,1);
            v=rnd(rnd(v*2896,12),4);
            check(std::all_of(b.begin(),b.begin()+n,[&](auto x){return x==v;}));
        }
        for(unsigned k=0;k<2*n+64;++k){
            a.fill(0);
            for(unsigned i=0;i<n;++i){
                if(k<2*n){if(i==k%n)a[i]=k<n?257:-257;}
                else a[i]=static_cast<std::int32_t>((k*7919+i*104729+size*31+depth)%2049)-1024;
            }
            // Identity has an independent pointwise oracle (no cross terms).
            calc(9,b);
            for(unsigned i=0;i<n;++i){
                auto v=std::int64_t{a[i]};
                if(w!=h)v=rnd(v*2896,12);
                v=w==8?2*v:rnd(v*5793,12);
                if(w==h)v=rnd(v,1);
                v=h==8?2*v:rnd(v*5793,12);
                check(b[i]==rnd(v,4));
            }
            // FlipADST is spatial reversal of ADST, not coefficient reversal.
            calc(3,b);calc(7,c);calc(8,d);calc(6,e);
            for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x){
                check(c[y*w+x]==b[y*w+w-1-x]);
                check(d[y*w+x]==b[(h-1-y)*w+x]);
                check(e[y*w+x]==b[(h-1-y)*w+w-1-x]);
            }
            // Check the same property for one-dimensional and mixed types.
            for(const auto pair:std::array<std::array<unsigned,3>,4>{{{1,4,0},{2,5,1},{12,14,0},{13,15,1}}}){
                calc(pair[0],b);calc(pair[1],c);
                for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x)
                    check(c[y*w+x]==b[pair[2]?y*w+w-1-x:(h-1-y)*w+x]);
            }
            // Exercise all types at each signed basis/dense input.
            for(unsigned type=0;type<16;++type)calc(type,b);
        }
        for(unsigned i=0;i<n;++i)a[i]=i%2?lim-1:-lim;
        for(unsigned type=0;type<16;++type)calc(type,b);
        a[0]=lim;reject([&]{calc(0,b);});
        a[0]=0;
        reject([&]{av1_inverse_transform8(depth,2,0,input,std::span<std::int32_t>(b).first(n));});
        reject([&]{av1_inverse_transform8(depth,size,16,input,std::span<std::int32_t>(b).first(n));});
        reject([&]{av1_inverse_transform8(depth,size,0,input.first(n-1),std::span<std::int32_t>(b).first(n));});
        reject([&]{av1_inverse_transform8(depth,size,0,input,std::span<std::int32_t>(b).first(n-1));});
    }
}
void medium_vectors(){
    const auto rnd=[](std::int64_t x,unsigned bits){return (x+(std::int64_t{1}<<(bits-1)))>>bits;};
    const std::array<std::array<unsigned,3>,5> sizes{{{2,16,16},{7,8,16},{8,16,8},{13,4,16},{14,16,4}}};
    unsigned blocks=0;
    for(unsigned depth:{8u,10u,12u})for(auto shape:sizes){
        const unsigned size=shape[0],w=shape[1],h=shape[2],n=w*h,types=size==2?12:16;
        const bool rect2=w==2*h||h==2*w;
        const unsigned shift=size==2?2:1;
        std::array<std::int32_t,256> a{},b{},c{},d{},e{};
        auto input=std::span<const std::int32_t>(a).first(n);
        auto calc=[&](unsigned type,auto& dest){
            av1_inverse_transform16(depth,size,type,input,std::span<std::int32_t>(dest).first(n));
            ++blocks;
        };
        for(unsigned t=0;t<types;++t){
            b.fill(99);calc(t,b);
            check(std::all_of(b.begin(),b.begin()+n,[](auto v){return v==0;}));
            check(std::all_of(b.begin()+n,b.end(),[](auto v){return v==99;}));
        }
        for(auto dc:{-512,128,512}){
            a[0]=dc;calc(0,b);
            auto v=std::int64_t{dc};if(rect2)v=rnd(v*2896,12);
            v=rnd(rnd(v*2896,12),shift);v=rnd(rnd(v*2896,12),4);
            check(std::all_of(b.begin(),b.begin()+n,[&](auto x){return x==v;}));
        }
        auto id=[&](std::int64_t x,unsigned n){return n==4?rnd(x*5793,12):n==8?2*x:rnd(x*11586,12);};
        for(unsigned k=0;k<2*n+64;++k){
            a.fill(0);
            for(unsigned i=0;i<n;++i){
                if(k<2*n){if(i==k%n)a[i]=k<n?257:-257;}
                else a[i]=static_cast<std::int32_t>((k*7919+i*104729+size*31+depth)%2049)-1024;
            }
            calc(9,b);
            for(unsigned i=0;i<n;++i){
                auto v=std::int64_t{a[i]};if(rect2)v=rnd(v*2896,12);
                check(b[i]==rnd(id(rnd(id(v,w),shift),h),4));
            }
            calc(3,b);calc(7,c);calc(8,d);calc(6,e);
            for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x){
                check(c[y*w+x]==b[y*w+w-1-x]);
                check(d[y*w+x]==b[(h-1-y)*w+x]);
                check(e[y*w+x]==b[(h-1-y)*w+w-1-x]);
            }
            for(unsigned type=0;type<types;++type)calc(type,b);
        }
        const auto lim=std::int32_t{1}<<(depth+7);
        for(unsigned i=0;i<n;++i)a[i]=i%2?lim-1:-lim;
        for(unsigned t=0;t<types;++t)calc(t,b);
        a[0]=lim;reject([&]{calc(0,b);});a[0]=0;
        reject([&]{calc(types,b);});
        reject([&]{av1_inverse_transform16(depth,size,0,input.first(n-1),std::span<std::int32_t>(b).first(n));});
        reject([&]{av1_inverse_transform16(depth,size,0,input,std::span<std::int32_t>(b).first(n-1));});
    }
    std::cout<<"AV1 inverse medium: five geometries, legal types, 3 depths, "<<blocks<<" blocks PASS\n";
}
void large_vectors(){
    const auto rnd=[](std::int64_t x,unsigned bits){return (x+(std::int64_t{1}<<(bits-1)))>>bits;};
    constexpr std::array<std::array<unsigned,3>,5> sizes{{{3,32,32},{9,16,32},{10,32,16},{15,8,32},{16,32,8}}};
    unsigned blocks=0;
    for(unsigned depth:{8u,10u,12u})for(auto shape:sizes){
        const unsigned size=shape[0],w=shape[1],h=shape[2],n=w*h;
        const bool rect2=w==2*h||h==2*w;
        const unsigned shift=rect2?1:2;
        std::array<std::int32_t,1024> a{},b{},c{};
        auto input=std::span<const std::int32_t>(a).first(n);
        auto calc=[&](unsigned type,auto& dest){
            av1_inverse_transform32(depth,size,type,input,std::span<std::int32_t>(dest).first(n));
            ++blocks;
        };
        for(unsigned t:{0u,9u}){
            b.fill(99);calc(t,b);
            check(std::all_of(b.begin(),b.begin()+n,[](auto v){return v==0;}));
            check(std::all_of(b.begin()+n,b.end(),[](auto v){return v==99;}));
        }
        for(auto dc:{-512,128,512}){
            a[0]=dc;calc(0,b);
            auto v=std::int64_t{dc};if(rect2)v=rnd(v*2896,12);
            v=rnd(rnd(v*2896,12),shift);v=rnd(rnd(v*2896,12),4);
            check(std::all_of(b.begin(),b.begin()+n,[&](auto x){return x==v;}));
        }
        auto id=[&](std::int64_t x,unsigned m){return m==8?2*x:m==16?rnd(x*11586,12):4*x;};
        for(unsigned k=0;k<2*n+64;++k){
            a.fill(0);
            for(unsigned i=0;i<n;++i){
                if(k<2*n){if(i==k%n)a[i]=k<n?257:-257;}
                else a[i]=static_cast<std::int32_t>((k*7919+i*104729+size*31+depth)%2049)-1024;
            }
            calc(9,b);
            for(unsigned i=0;i<n;++i){
                auto v=std::int64_t{a[i]};if(rect2)v=rnd(v*2896,12);
                check(b[i]==rnd(id(rnd(id(v,w),shift),h),4));
            }
            calc(0,b);
            // Even-frequency-only input must be exactly symmetric.
            for(unsigned y=0;y<h;++y)for(unsigned x=1;x<w;x+=2)a[y*w+x]=0;
            calc(0,c);
            for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x)
                check(c[y*w+x]==c[y*w+w-1-x]);
        }
        const auto lim=std::int32_t{1}<<(depth+7);
        for(unsigned i=0;i<n;++i)a[i]=i%2?lim-1:-lim;
        calc(0,b);calc(9,b);
        a[0]=lim;reject([&]{calc(0,b);});a[0]=0;
        reject([&]{calc(1,b);});
        reject([&]{av1_inverse_transform32(depth,size,0,input.first(n-1),std::span<std::int32_t>(b).first(n));});
        reject([&]{av1_inverse_transform32(depth,size,0,input,std::span<std::int32_t>(b).first(n-1));});
    }
    std::cout<<"AV1 inverse large: five geometries, DCT/IDTX, 3 depths, "<<blocks<<" blocks PASS\n";
}
void full_vectors(){
    const auto rnd=[](std::int64_t x,unsigned bits){return (x+(std::int64_t{1}<<(bits-1)))>>bits;};
    constexpr std::array<std::array<unsigned,3>,5> sizes{{{4,64,64},{11,32,64},{12,64,32},{17,16,64},{18,64,16}}};
    unsigned blocks=0;
    for(unsigned depth:{8u,10u,12u})for(auto shape:sizes){
        const unsigned size=shape[0],w=shape[1],h=shape[2],n=w*h;
        const unsigned cw=std::min(w,32u),ch=std::min(h,32u),coded=cw*ch;
        const bool rect2=w==2*h||h==2*w;
        const unsigned shift=rect2?1:2;
        std::array<std::int32_t,1024> a{};
        std::array<std::int32_t,4097> b{};
        auto input=std::span<const std::int32_t>(a).first(coded);
        auto output=std::span<std::int32_t>(b).first(n);
        auto calc=[&](){av1_inverse_transform64(depth,size,0,input,output);++blocks;};
        b.fill(99);calc();
        check(std::all_of(b.begin(),b.begin()+n,[](auto v){return v==0;}));
        check(std::all_of(b.begin()+n,b.end(),[](auto v){return v==99;}));
        for(auto dc:{-512,128,512}){
            a[0]=dc;calc();
            auto v=std::int64_t{dc};if(rect2)v=rnd(v*2896,12);
            v=rnd(rnd(v*2896,12),shift);v=rnd(rnd(v*2896,12),4);
            check(std::all_of(b.begin(),b.begin()+n,[&](auto x){return x==v;}));
        }
        for(unsigned k=0;k<2*coded+32;++k){
            a.fill(0);
            for(unsigned i=0;i<coded;++i){
                if(k<2*coded){if(i==k%coded)a[i]=k<coded?257:-257;}
                else a[i]=static_cast<std::int32_t>((k*7919+i*104729+size*31+depth)%2049)-1024;
            }
            calc();
            if(k<2*coded){
                const auto x=(k%coded)%cw,y=(k%coded)/cw;
                // Even frequency has exactly symmetric spatial response.
                if(!(x&1))for(unsigned j=0;j<h;++j)for(unsigned i=0;i<w;++i)
                    check(b[j*w+i]==b[j*w+w-1-i]);
                if(!(y&1))for(unsigned j=0;j<h;++j)for(unsigned i=0;i<w;++i)
                    check(b[j*w+i]==b[(h-1-j)*w+i]);
            }
        }
        const auto lim=std::int32_t{1}<<(depth+7);
        for(unsigned i=0;i<coded;++i)a[i]=i%2?lim-1:-lim;
        calc();
        a[0]=lim;reject([&]{calc();});a[0]=0;
        reject([&]{av1_inverse_transform64(depth,size,9,input,output);});
        reject([&]{av1_inverse_transform64(depth,size,0,input.first(coded-1),output);});
        reject([&]{av1_inverse_transform64(depth,size,0,input,output.first(n-1));});
        check(b[n]==99);
    }
    std::cout<<"AV1 inverse full: five 64-side geometries, capped raster, three depths, "<<blocks<<" blocks PASS\n";
}
void boundaries(){
    Block a{};a[0]=128;
    auto r=av1_inverse_transform4(8,0,0,false,a);
    check(std::all_of(r.begin(),r.end(),[](auto x){return x==4;}));
    a[0]=-128;r=av1_inverse_transform4(8,0,0,false,a);
    check(std::all_of(r.begin(),r.end(),[](auto x){return x==-4;}));
    a[0]=64;r=av1_inverse_transform4(8,0,0,true,a);
    check(std::all_of(r.begin(),r.end(),[](auto x){return x==4;}));
    a[0]=128;a[1]=-33;a[6]=91;
    const auto n=av1_inverse_transform4(10,0,3,false,a);
    const auto h=av1_inverse_transform4(10,0,7,false,a);
    const auto v=av1_inverse_transform4(10,0,8,false,a);
    const auto b=av1_inverse_transform4(10,0,6,false,a);
    for(unsigned y=0;y<4;++y)for(unsigned x=0;x<4;++x){
        check(h[4*y+x]==n[4*y+3-x]);
        check(v[4*y+x]==n[4*(3-y)+x]);
        check(b[4*y+x]==n[4*(3-y)+3-x]);
    }
    reject([&]{(void)av1_inverse_transform4(9,0,0,false,a);});
    reject([&]{(void)av1_inverse_transform4(8,1,0,false,a);});
    reject([&]{(void)av1_inverse_transform4(8,0,16,false,a);});
    reject([&]{(void)av1_inverse_transform4(8,0,1,true,a);});
    reject([&]{(void)av1_inverse_transform4(8,0,0,false,std::span<const std::int32_t>(a).first(15));});
    a[0]=32768;reject([&]{(void)av1_inverse_transform4(8,0,0,false,a);});
    a[0]=-32769;reject([&]{(void)av1_inverse_transform4(8,0,0,false,a);});
}

// Test-only transport: exact native residuals, canonical ASCII LF on both OSes.
// Reference inputs are generated independently in Python, not in this kernel.
void external_vectors(const char* input_path,const char* output_path){
    std::ifstream input(std::filesystem::path(input_path),std::ios::binary);
    std::ofstream output(std::filesystem::path(output_path),std::ios::binary|std::ios::trunc);
    if(!input||!output)throw std::runtime_error("AV1 vector file open");
    constexpr unsigned dims[19][2]={{4,4},{8,8},{16,16},{32,32},{64,64},
        {4,8},{8,4},{8,16},{16,8},{16,32},{32,16},{32,64},{64,32},
        {4,16},{16,4},{8,32},{32,8},{16,64},{64,16}};
    unsigned count=0,depth=0,size=0,type=0,loss=0;
    std::array<std::int32_t,1024> coeff{};
    std::array<std::int32_t,4096> residual{};
    while(input>>depth){
        if(!(input>>size>>type>>loss)||size>=19||type>15||loss>1||(loss&&(size||type)))
            throw std::runtime_error("AV1 vector header");
        const unsigned w=dims[size][0],h=dims[size][1],side=std::max(w,h);
        const unsigned n=std::min(w,32u)*std::min(h,32u);
        for(unsigned i=0;i<n;++i)if(!(input>>coeff[i]))throw std::runtime_error("AV1 vector coefficient");
        auto src=std::span<const std::int32_t>(coeff).first(n);
        auto dst=std::span<std::int32_t>(residual).first(w*h);
        switch(side){
            case 4:{const auto a=av1_inverse_transform4(depth,size,type,loss!=0,src);
                    std::copy(a.begin(),a.end(),dst.begin());break;}
            case 8:av1_inverse_transform8(depth,size,type,src,dst);break;
            case 16:av1_inverse_transform16(depth,size,type,src,dst);break;
            case 32:av1_inverse_transform32(depth,size,type,src,dst);break;
            case 64:av1_inverse_transform64(depth,size,type,src,dst);break;
            default:throw std::runtime_error("AV1 vector size");
        }
        output<<"R"<<side;
        if(side==4)output<<' '<<loss;
        for(auto v:dst)output<<' '<<v;
        output<<'\n';
        ++count;
    }
    if(!input.eof()||!output||!count)throw std::runtime_error("AV1 vector stream");
    output.close();
    if(!output)throw std::runtime_error("AV1 vector output");
    std::cout<<"AV1 external inverse vectors: "<<count<<" blocks\n";
}
}
int main(int argc,char** argv){try{
    if(argc==4&&std::string(argv[1])=="--external-vectors"){
        external_vectors(argv[2],argv[3]);return 0;
    }
    if(argc!=1)throw std::runtime_error("AV1 inverse test arguments");
    vectors();boundaries();small_vectors();medium_vectors();large_vectors();full_vectors();
    std::cout<<"AV1 inverse small: 8x8/4x8/8x4, 16 types, three depths, signed basis/dense/identity/flip/bounds PASS\n";
    std::cout<<"AV1 inverse 4x4: 16 types + lossless WHT, 3 depths, 13056 blocks, 208896 residual samples PASS\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
