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
    if(argc>2&&argc!=5)return 2;
    Config invalid{};
    invalid.jobs=2;
    rejected([&]{run(invalid);});
    invalid.execution=Threads::multi;
    for(unsigned n:{1,3,65,128}){
        invalid.jobs=n;
        rejected([&]{run(invalid);});
    }
    Report ref;
    ref.complete=true;ref.machine=system_info();ref.version="0.8.0";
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
    require(selected_instructions(Simd::automatic)==ref.machine.features);
    require(selected_instructions(Simd::scalar)=="Scalar");
    if(supported(Simd::avx2)){
        auto allowed=selected_instructions(Simd::avx2);
        require(allowed.contains("AVX2")&&!allowed.contains("AVX-512"));
    }
    auto legacy=text;
    std::size_t at=0;
    for(const auto& row:ref.rows){
        at=legacy.find("\"rate\":",at);
        const auto end=legacy.find(",\"performance\"",at);
        const auto unit=row.task==photo?"MPix/s":row.task==thumb?"thumb/s":"FPS";
        legacy.replace(at,end-at,"\"rate\":"+std::to_string(row.rate)+",\"unit\":\""+unit+"\"");
        ++at;
    }
    require(std::abs(read_comparison(legacy,ref).scores.overall-10000)<.01);
    for(auto fmt:{Output::csv,Output::json,Output::text}){
        auto report=serialize(ref,fmt);
        require(report.contains("GPix/s")&&!report.contains("MPix/s")&&!report.contains("thumb/s")&&!report.contains("FPS"));
        require(report.contains("Instructions")||report.contains("instructions"));
    }
    rejected([&]{read_comparison(text+"!",ref);});
    rejected([&]{read_comparison(text.substr(0,40),ref);});
    for(auto key:{"CPV-2","Auto (Viewer)","\"requested_jobs\":0","\"workers\":1"}){
        auto other=text;
        other[other.find(key)+std::string_view(key).size()-1]='x';
        rejected([&]{read_comparison(other,ref);});
    }
    auto incompatible=ref;
    incompatible.config.execution=Threads::single;
    rejected([&]{read_comparison(text,incompatible);});
    incompatible=ref;
    incompatible.config.execution=Threads::multi;
    incompatible.config.jobs=2;
    auto batch=serialize(incompatible,Output::json);
    incompatible.rows[0].workers=2;
    rejected([&]{read_comparison(batch,incompatible);});
    incompatible.rows[0].workers=1;
    incompatible.config.jobs=4;
    rejected([&]{read_comparison(batch,incompatible);});
    auto row=ref.rows[0];row.rate=1000;
    require(performance(row)=="1.000 GPix/s");
    row.rate=999;
    require(performance(row)=="0.9990 GPix/s");
    std::stop_source source;
    source.request_stop();
    bool stopped=false;
    try{run({},source.get_token());}catch(Cancelled&){stopped=true;}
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
    try{run(cfg,during.get_token(),[&](const Progress& p){if(p.done==1)during.request_stop();});}
    catch(Cancelled&){stopped=true;}
    require(stopped&&cpv::pixel_ops::best()==old);
    std::stop_source timed;
    stopped=false;
    try{run(cfg,timed.get_token(),[&](const Progress& p){if(p.pass&&p.done==1)timed.request_stop();});}
    catch(Cancelled&){stopped=true;}
    require(stopped&&cpv::pixel_ops::best()==old);
    cfg.selected=1u<<6;cfg.tasks=thumb;
    unsigned prepared=0;
    auto local=run(cfg,{},[&](const Progress& p){
        if(!p.pass){require(p.total==1);prepared=p.done;}
    });
    require(prepared==1&&local.preparation_ms>0);
    require(local.complete&&local.rows.size()==1&&!local.scores.overall&&local.rows[0].workers==1);
    cfg.execution=Threads::multi;
    cfg.jobs=2;
    auto parallel=run(cfg);
    require(parallel.complete&&parallel.rows[0].workers<=2&&parallel.rows[0].samples==5*parallel.rows[0].workers);
    cfg.selected=0;rejected([&]{run(cfg);});
    if(argc>1){
        Config full;
        if(argc>2){
            full.isa=Simd(std::stoi(argv[2]));
            full.execution=Threads(std::stoi(argv[3]));
            full.mode=Mode(std::stoi(argv[4]));
            full.minutes=1;
        }
        auto r=run(full,{},[](const Progress& p){
            if(!p.rows.empty()&&p.rows.back().rate>0&&p.activity==label(p.rows.back()))
                std::cout<<p.done<<"/"<<p.total<<" "<<p.activity<<" "<<performance(p.rows.back())<<std::endl;
        });
        if(full.mode!=Mode::stress){
            require(r.complete&&r.rows.size()==28&&r.scores.overall>0);
            auto comparison=read_comparison(serialize(r,Output::json),r);
            require(comparison.rows.size()==r.rows.size());
        }else require(!r.scores.overall&&!r.rows.empty());
        std::ofstream out(argv[1]);
        out<<serialize(r,Output::json);require(out.good());
    }
    std::cout<<"CPV-2 benchmark PASS\n";
}catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 1;}
