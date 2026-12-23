#include "benchmark.hpp"
#include "benchmark_reference.hpp"
#include "benchmark_data.hpp"
#include "decode_policy.hpp"
#include "heif_parallel.hpp"
#include "pixel_ops.hpp"
#include <cmath>
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace cpv::bench;
void require(bool ok){if(!ok)throw std::runtime_error("Benchmark contract");}
template<class F> void rejected(F f){
    try{f();}catch(const std::exception&){return;}
    throw std::runtime_error("Invalid data accepted");
}
int main(int argc,char** argv)try{
    if(argc<2||(argc>3&&argc!=6))return 2;
    std::ifstream file(argv[1],std::ios::binary);
    Bytes pack(std::istreambuf_iterator<char>(file),{});
    verify_pack(pack);
    require(pack.size()==pack_size());
    pack[7]^=17;
    rejected([&]{verify_pack(pack);});
    pack[7]^=17;
    rejected([&]{verify_pack(View(pack).first(pack.size()-1));});
    Report ref;
    ref.complete=true;ref.machine=system_info();ref.version="0.7.1";
    for(auto op:{photo,thumb,animation})for(unsigned i=0;i<cases.size();++i){
        const auto& c=cases[i];
        if(op==thumb?!c.thumbnail:(op==photo)!=(c.frames==1))continue;
        const auto ms=detail::reference[i][op==thumb].ms;
        double units=op==photo?double(c.w)*c.h/1e6:op==thumb?1.:double(c.frames);
        ref.rows.push_back({i,op,1,5,0,ms,ms,units*1000/ms});
    }
    ref.scores=score(ref.rows);
    require(ref.rows.size()==28&&std::abs(ref.scores.overall-10000)<1e-7);
    auto copy=ref.rows;
    for(auto& row:copy)row.rate*=2;
    require(std::abs(score(copy).overall-20000)<1e-7);
    copy.pop_back();require(score(copy).overall==0);
    copy.push_back(copy[0]);require(score(copy).overall==0);
    auto text=serialize(ref,Output::json);
    auto read=read_comparison(text,ref);
    require(std::abs(read.scores.overall-10000)<1e-6);
    require(serialize(ref,Output::text).find("thumb/s")!=std::string::npos);
    require(serialize(ref,Output::csv).find("FPS")!=std::string::npos);
    rejected([&]{read_comparison(text+"!",ref);});
    rejected([&]{read_comparison(text.substr(0,40),ref);});
    rejected([&]{read_comparison(text.replace(text.find(pack_sha),1,"0"),ref);});
    auto row=ref.rows[0];row.rate=1000;
    require(performance(row)=="1.000 GPix/s");
    row.rate=999;
    require(performance(row)=="999.00 MPix/s");
    std::stop_source source;
    source.request_stop();
    bool stopped=false;
    try{run(pack,{},source.get_token());}catch(Cancelled&){stopped=true;}
    require(stopped);
    Config cfg{Mode::custom,Threads::single,Simd::scalar,1u<<7,animation};
    auto old=cpv::pixel_ops::best();
    {
        cpv::ScopedDecodePolicy scope({true,true,true});
        require(cpv::pixel_ops::best()==cpv::pixel_ops::Isa::scalar&&cpv::DecodeLanes(6).count()==1);
    }
    require(cpv::pixel_ops::best()==old);
    std::stop_source during;
    stopped=false;
    try{run(pack,cfg,during.get_token(),[&](const Progress& p){if(p.done==1)during.request_stop();});}
    catch(Cancelled&){stopped=true;}
    require(stopped&&cpv::pixel_ops::best()==old);
    cfg.selected=1u<<6;cfg.tasks=thumb;
    auto local=run({},cfg);
    require(local.complete&&local.rows.size()==1&&!local.scores.overall&&local.rows[0].workers==1);
    cfg.execution=Threads::multi;
    auto parallel=run({},cfg);
    require(parallel.complete&&parallel.rows[0].samples==5*parallel.rows[0].workers);
    cfg.selected=0;rejected([&]{run(pack,cfg);});
    if(argc>2){
        Config full;
        if(argc>3){
            full.isa=Simd(std::stoi(argv[3]));
            full.execution=Threads(std::stoi(argv[4]));
            full.mode=Mode(std::stoi(argv[5]));
            full.minutes=1;
        }
        auto r=run(pack,full,{},[](const Progress& p){
            if(!p.rows.empty()&&p.rows.back().rate>0&&p.activity==label(p.rows.back()))
                std::cout<<p.done<<"/"<<p.total<<" "<<p.activity<<" "<<performance(p.rows.back())<<std::endl;
        });
        if(full.mode!=Mode::stress){
            require(r.complete&&r.rows.size()==28&&r.scores.overall>0);
            auto comparison=read_comparison(serialize(r,Output::json),r);
            require(comparison.rows.size()==r.rows.size());
        }else require(!r.scores.overall&&!r.rows.empty());
        std::ofstream out(argv[2]);
        out<<serialize(r,Output::json);require(out.good());
    }
    std::cout<<"CPV-1 benchmark PASS\n";
}catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 1;}
