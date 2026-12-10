#include "hevc_cabac.hpp"
#include <iostream>
#include <string>
#include <vector>
#include <stdexcept>
int main(int argc,char** argv){try{
    using namespace cpv;
    if(argc!=2)throw std::runtime_error("mode");
    if(std::string(argv[1])=="init"){
        unsigned v;int qp;
        while(std::cin>>v>>qp){auto c=init_hevc_cabac(v,qp);std::cout<<c.state<<' '<<c.mps<<'\n';}
        if(!std::cin.eof())return 1;
    }else if(std::string(argv[1])=="decode"){
        unsigned state,mps;std::string hex,ops;
        if(!(std::cin>>state>>mps>>hex>>ops)||state>63||mps>1||hex.size()%2||hex.size()>65536||ops.size()>65536)
            throw std::runtime_error("fixture");
        auto digit=[](char x)->unsigned{if(x>='0'&&x<='9')return x-'0';if(x>='a'&&x<='f')return x-'a'+10;throw std::runtime_error("hex");};
        std::vector<std::uint8_t> data;
        for(std::size_t i=0;i<hex.size();i+=2)data.push_back(static_cast<std::uint8_t>(digit(hex[i])*16+digit(hex[i+1])));
        HevcCabac a(data);HevcCabacContext c{state,mps!=0};
        for(char op:ops){
            bool bin;
            if(op=='r')bin=a.regular(c);else if(op=='b')bin=a.bypass();else if(op=='t')bin=a.terminate();else throw std::runtime_error("operation");
            std::cout<<bin<<' '<<c.state<<' '<<c.mps<<' '<<a.range()<<' '<<a.bits_read()<<' '<<a.finished()<<'\n';
        }
        if(!a.finished())throw std::runtime_error("missing termination");
    }else throw std::runtime_error("mode");
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
