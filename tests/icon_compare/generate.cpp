#include "hybrid.hpp"
#include "encode.hpp"
#include "sizes.hpp"
#include <chrono>
#include <cstring>
#include <iomanip>

namespace {
using namespace comparison;
using Clock=std::chrono::steady_clock;
double us(Clock::time_point start) {
    return std::chrono::duration<double,std::micro>(Clock::now()-start).count();
}
template<class Render> void measure(int variant,Render render) {
    using Times=std::array<double,15>;
    std::map<int,Bytes> standard,expanded;
    const auto base=sizes(false),full=sizes(true);
    std::size_t rawBase=0,rawFull=0;
    double sum=0;
    for(int n:full) {
        const auto firstStart=Clock::now();
        const auto ref=render(n);
        const double first=us(firstStart);
        require(ref.width==unsigned(n) && ref.height==unsigned(n));
        expanded.emplace(n,png(ref));
        rawFull+=ref.pixels.size();
        if(!base.contains(n)) continue;
        rawBase+=ref.pixels.size();
        standard[n]=expanded.at(n);
        std::vector<Byte> dest(ref.pixels.size());
        Times rebuild{},copy{};
        for(auto& t:rebuild) {
            const auto start=Clock::now();
            auto result=render(n);
            t=us(start);
            require(result.pixels==ref.pixels);
        }
        for(auto& t:copy) {
            const auto start=Clock::now();
            std::memcpy(dest.data(),ref.pixels.data(),dest.size());
            t=us(start);
            require(dest==ref.pixels);
        }
        std::sort(rebuild.begin(),rebuild.end());
        std::sort(copy.begin(),copy.end());
        sum+=rebuild[7];
        std::cout<<"GEN "<<variant<<" "<<n<<" "<<first<<" "<<rebuild[7]<<" "<<copy[7]<<"\n";
    }
    require(standard.size()==19 && expanded.size()==50);
    const auto label="design"+std::to_string(variant);
    auto bytes19=writeIco(label+"_19.ico",standard);
    auto bytes50=writeIco(label+"_50.ico",expanded);
    std::cout<<"PACK "<<variant<<" raw19="<<rawBase<<" raw50="<<rawFull
             <<" ico19="<<bytes19<<" ico50="<<bytes50<<" sum19_us="<<sum<<"\n";
}
}
int main() {
    std::cout<<std::fixed<<std::setprecision(3);
    const auto init=Clock::now();
    const auto original=cpv::hybrid_study::originals();
    auto first=us(init);
    std::array<double,15> prep{};
    for(auto& t:prep) {
        const auto start=Clock::now();
        auto images=cpv::hybrid_study::originals();
        t=us(start);
        comparison::require(images.at(256).pixels==original.at(256).pixels);
    }
    std::sort(prep.begin(),prep.end());
    std::size_t retained=0;
    for(const auto& [n,im]:original) {
        comparison::require(cpv::hybrid_study::render(original,n).pixels==im.pixels);
        retained+=im.pixels.size();
    }
    std::cout<<"SOURCE2 packed="<<sizeof(cpv::packed_app_icon::data)<<" raw="<<retained
             <<" first_us="<<first<<" median_us="<<prep[7]<<"\n";
    measure(2,[&](int n){return cpv::hybrid_study::render(original,n);});
    measure(3,cpv::app_icon::render);
    std::cout<<"PASS 6 original frames, 100 lossless PNG round trips\n";
}
