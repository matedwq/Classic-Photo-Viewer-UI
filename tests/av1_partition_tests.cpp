#include "av1_partition.hpp"
#include <iostream>
#include <algorithm>
namespace {
void check(bool v){if(!v)throw std::runtime_error("AV1 partition mismatch");}
template<class F>void reject(F fn){try{fn();}catch(const std::runtime_error&){return;}throw std::runtime_error("AV1 partition accepted invalid context");}
}
int main(){try{
    cpv::Av1PartitionCdfs bank,other;
    const unsigned first[20]={19132,13928,12522,9896,15597,7925,5414,2662,18462,7689,6015,1394,20137,6732,5945,870,27899,6607,5429,711};
    for(unsigned b=1;b<=5;++b)for(unsigned c=0;c<4;++c){
        auto v=bank.row(b,c);check(v.size()==(b==1?5u:b==5?9u:11u)&&v.front()==first[(b-1)*4+c]&&v.back()==0&&v[v.size()-2]==32768);
        check(std::is_sorted(v.begin(),v.end()-1));
    }
    const std::uint8_t lo[]{0,0,0,0},hi[]{255,255,255,255};
    cpv::Av1RangeDecoder a(lo,true),b(hi,false);
    check(cpv::read_av1_partition(a,bank,4,0,true,true)==cpv::Av1Partition::none);
    check(bank.row(4,0).back()==1&&bank.row(4,0).front()>20137&&other.row(4,0).front()==20137);
    check(cpv::read_av1_partition(b,other,5,0,true,true)==cpv::Av1Partition::vert_b);
    check(other.row(5,0).back()==0);
    cpv::Av1RangeDecoder c(lo,true),d(hi,true),e(lo,true),f(hi,true);
    check(cpv::read_av1_partition(c,other,4,0,false,true)==cpv::Av1Partition::horz);
    check(cpv::read_av1_partition(d,other,4,0,false,true)==cpv::Av1Partition::split);
    check(cpv::read_av1_partition(e,other,5,0,true,false)==cpv::Av1Partition::vert);
    check(cpv::read_av1_partition(f,other,5,0,true,false)==cpv::Av1Partition::split);
    check(other.row(4,0).back()==0&&other.row(5,0).back()==0);
    cpv::Av1RangeDecoder z(lo,true);
    check(cpv::read_av1_partition(z,other,4,0,false,false)==cpv::Av1Partition::split);
    check(cpv::read_av1_partition(z,other,0,0,true,true)==cpv::Av1Partition::none&&z.state().symbols==0);
    reject([&]{other.row(6,0);});reject([&]{other.row(1,4);});
    reject([&]{cpv::read_av1_partition(z,other,1,0,false,true);});
    std::cout<<"AV1 partition: 20 normative CDF rows, tile isolation, adaptive/frozen, folded edges and inferred decisions PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
