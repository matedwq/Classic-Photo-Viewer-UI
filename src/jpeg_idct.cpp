#include "jpeg_idct.hpp"
#include "pixel_ops.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>
namespace cpv::jpeg_idct {
const Basis& basis(){
    static const auto t=[]{
        Basis a{};
        for(unsigned x=0;x<8;++x)for(unsigned u=0;u<8;++u)
            a[u][x]=(u?1.0:std::sqrt(0.5))*std::cos((2*x+1)*u*std::numbers::pi/16.0);
        return a;
    }();
    return t;
}
namespace {
std::uint8_t sample(double v){return static_cast<std::uint8_t>(std::lround(std::clamp(v,0.0,255.0)));}
bool dc_only(const Block& c){return std::all_of(c.begin()+1,c.end(),[](int v){return v==0;});}
Samples dc(const Block& c){Samples r{};r.fill(sample(128.0+c[0]/8.0));return r;}
}
bool avx2_available() noexcept{
#ifdef CPV_JPEG_FORCE_SCALAR
    return false;
#else
    return pixel_ops::features().avx2;
#endif
}
Samples scalar(const Block& c){
    if(dc_only(c))return dc(c);
    const auto& a=basis();Samples result{};
    std::array<std::array<double,8>,8> tmp{};
    for(unsigned v=0;v<8;++v)for(unsigned x=0;x<8;++x)
        for(unsigned u=0;u<8;++u)tmp[v][x]+=a[u][x]*c[v*8+u];
    for(unsigned y=0;y<8;++y)for(unsigned x=0;x<8;++x){
        double sum=0;for(unsigned v=0;v<8;++v)sum+=a[v][y]*tmp[v][x];
        result[y*8+x]=sample(128.0+sum*0.25);
    }
    return result;
}
Samples transform(const Block& c){
    if(dc_only(c))return dc(c);
#ifndef CPV_JPEG_FORCE_SCALAR
#if defined(CPV_ARM64)
    if(pixel_ops::features().neon)return neon_kernel(c,basis());
#else
    if(pixel_ops::best()==pixel_ops::Isa::avx512)return avx512_kernel(c,basis());
    if(avx2_available())return avx2_kernel(c,basis());
#endif
#endif
    return scalar(c);
}
Samples reduced(const Block& c,unsigned denominator){
    if(denominator==1)return transform(c);
    if(denominator!=2&&denominator!=4&&denominator!=8)
        throw std::invalid_argument("JPEG reduced IDCT denominator");
    const unsigned side=8/denominator;
    if(side==1){Samples result{};result[0]=sample(128.0+c[0]/8.0);return result;}
    // These are averages of the original cosine basis, not a second
    // decoder or downsampling of an allocated/clipped full-size block.
    static const auto tables=[]{
        std::array<Basis,2> result{};
        for(unsigned index=0;index<2;++index){
            const unsigned divisor=2u<<index,n=8/divisor;
            for(unsigned u=0;u<8;++u)for(unsigned x=0;x<n;++x){
                // Frequencies at multiples of n have exactly zero average.
                if(u&&u%n==0)continue;
                for(unsigned k=0;k<divisor;++k)
                    result[index][u][x]+=basis()[u][x*divisor+k]/divisor;
            }
        }
        return result;
    }();
    const auto& a=tables[denominator==2?0:1];
    // Keep the accumulation order, but specialize the two output sizes.
    // This lets the compiler vectorize adjacent samples without FMA.
    auto project=[&]<unsigned extent>(){
        std::array<std::array<double,extent>,8> tmp{};
        // The averaged basis is identically zero at nonzero multiples
        // of the output extent. Keep the remaining terms in scalar order.
        // Accumulate adjacent output samples together for SSE2 / NEON.
        for(unsigned v=0;v<8;++v){
            if(v&&v%extent==0)continue;
            for(unsigned u=0;u<8;++u){
                if(u&&u%extent==0)continue;
                double value=c[v*8+u];
                for(unsigned x=0;x<extent;++x)tmp[v][x]+=a[u][x]*value;
            }
        }
        Samples result{};
        for(unsigned y=0;y<extent;++y)for(unsigned x=0;x<extent;++x){
            double sum=0;for(unsigned v=0;v<8;++v)if(!v||v%extent)sum+=a[v][y]*tmp[v][x];
            result[y*extent+x]=sample(128.0+sum*0.25);
        }
        return result;
    };
    return side==2?project.template operator()<2>():project.template operator()<4>();
}
}
