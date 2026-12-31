// Fresh native file-provider process. Only the first thumbnail is timed.
#include "media.hpp"
#include "benchmark_decode.hpp"
#include <iostream>
#include <iomanip>
int main(int argc,char** argv)try{
    using namespace cpv;
    using namespace cpv::bench::detail;
    if(argc!=2)return 2;
    const auto start=now();
    auto result=mac::thumbnail(argv[1],256);
    const double ms=now()-start;
    if(!result.width||!result.height||result.width>256||result.height>256||
       result.pixels.size()!=4ull*result.width*result.height)return 3;
    Digest digest;
    digest.observe(result.pixels);
    std::cout<<std::setprecision(12)<<ms<<' '<<result.width<<' '<<result.height<<' '
             <<result.has_alpha<<' '<<digest.value()<<'\n';
    return 0;
}catch(const std::exception& e){
    std::cerr<<e.what()<<'\n';
    return 1;
}
