#include "benchmark_v3.hpp"
#include "benchmark_encode.hpp"
#include "decode_policy.hpp"
#include "jxl.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>

using namespace cpv::bench;
namespace {
void affirm(bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);}
void reject(std::string_view json,const Report& report){
    try{read_comparison(json,report);}
    catch(const std::exception&){return;}
    throw std::runtime_error("Incompatible results accepted");
}
}
int main()try{
    // Odd edges cross both axes of the 256-pixel modular group grid.
    const auto encoded=encode::jxl({513,259,Scene::city,{}},true);
    auto fast=cpv::decode_jxl(encoded);
    {
        cpv::ScopedDecodePolicy scalar({true,true,false});
        auto general=cpv::decode_jxl(encoded);
        affirm(general.width==513&&general.height==259&&general.pixels==fast.pixels,
               "Modular west predictor at row and group boundaries");
    }
    Config cfg;
    affirm(cfg.suite==Suite::cpv2,"Default suite");
    cfg.suite=Suite::cpv3;
    std::vector<Result> rows;
    for(unsigned i=0;i<v3::tests.size();++i){
        auto& w=v3::tests[i];
        auto& row=rows.emplace_back();
        row.index=i;row.task=workload;
        row.rate=v3::latency(w)?w.ms:1000*v3::units(w)/w.ms;
        affirm(performance(row).ends_with(" GPix/s"),"Performance unit");
    }
    affirm(std::abs(score(rows).overall-10000)<1e-6,"Reference score");
    rows.back().rate*=2;
    affirm(score(rows).overall<10000,"Latency direction");
    rows.back()=rows.front();
    affirm(!score(rows).overall,"Duplicate workload");
    rows.back().task=photo;
    affirm(!score(rows).overall,"Mixed suites");
    std::stop_source stop;
    bool cancelled=false;
    try{run(cfg,stop.get_token(),[&](const Progress&){stop.request_stop();});}
    catch(const Cancelled&){cancelled=true;}
    affirm(cancelled,"Cancel during preparation");
    for(auto isa:{Simd::automatic,Simd::scalar}){
        cfg.isa=isa;
        auto r=run(cfg);
        affirm(r.complete&&r.rows.size()==10&&r.scores.overall>0,"Incomplete run");
        auto json=serialize(r,Output::json);
        std::cout<<json<<"\n";
        auto restored=read_comparison(json,r);
        affirm(restored.rows.size()==10&&std::abs(restored.scores.overall-r.scores.overall)<1e-6,"JSON round trip");
        auto legacy=json;
        std::size_t at=0;
        for(auto& row:r.rows){
            const auto& w=v3::tests[row.index];
            at=legacy.find("\"rate\":",at);
            const auto end=legacy.find(",\"performance\"",at);
            auto ms=legacy.find("\"median_ms\":",legacy.rfind('{',at))+12;
            auto old=v3::latency(w)?legacy.substr(ms,legacy.find(',',ms)-ms):std::to_string(row.rate);
            legacy.replace(at,end-at,"\"rate\":"+old+",\"unit\":\""+v3::legacy_unit(w)+"\"");
            ++at;
        }
        affirm(read_comparison(legacy,r).rows.size()==10,"Legacy CPV-3");
        auto wrong=json;
        wrong.replace(wrong.find("GPix/s"),6,"FPS");
        reject(wrong,r);
        if(isa==Simd::scalar)affirm(json.contains("\"instructions\":\"Scalar\""),"Selected instructions");
        for(auto fmt:{Output::text,Output::csv})
            affirm(serialize(r,fmt).find("CPV-3")!=std::string::npos,"Export suite");
        auto other=r;
        other.config.suite=Suite::cpv2;
        reject(json,other);
        other=r;other.config.execution=Threads::multi;
        reject(json,other);
        auto tampered=json;
        tampered.at(tampered.find(v3::profile)+4)='4';
        reject(tampered,r);
    }
    cfg.mode=Mode::custom;cfg.execution=Threads::multi;cfg.jobs=2;
    cfg.selected=1u<<5;
    auto r=run(cfg);
    affirm(r.complete&&r.rows.size()==1&&r.rows.front().index==5&&!r.scores.overall,"Custom batch");
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
catch(...){return 2;}
