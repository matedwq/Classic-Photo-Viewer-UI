#include "heif_alpha.hpp"
#include <iostream>
int main(){try{
    using namespace cpv;
    HeifTyped h;
    for(unsigned id:{1u,2u,3u}){
        HeifItem i;i.id=id;i.located=true;i.type=fourcc('h','v','c','1');h.graph.items.items.push_back(i);
    }
    h.graph.items.primary_id=1;
    h.values={HeifAux{"urn:mpeg:hevc:2015:auxid:1",{}},HeifAux{"urn:mpeg:mpegB:cicp:systems:auxiliary:alpha",{}}};
    h.graph.properties.resize(2);h.graph.associations={{2,1,true},{3,2,true}};
    if(select_heif_alpha(h,1)!=0)return 1;
    h.graph.references={{fourcc('a','u','x','l'),2,{1}}};
    if(select_heif_alpha(h,1)!=2)return 1;
    auto q=h;q.graph.associations[0].property_index=2;
    if(select_heif_alpha(q,1)!=2)return 1;
    unsigned invalid=0,unsupported=0;
    auto reject=[&](HeifTyped v,bool uns){
        try{select_heif_alpha(v,1);}catch(const HeifUnsupported&){if(!uns)throw;++unsupported;return;}
        catch(const std::runtime_error&){if(uns)throw;++invalid;return;}
        throw std::runtime_error("bad alpha accepted");
    };
    q=h;q.graph.references.push_back({fourcc('a','u','x','l'),3,{1}});reject(q,false);
    q=h;q.graph.references.push_back(q.graph.references[0]);reject(q,false);
    q=h;q.graph.references[0].to={1,1};reject(q,true);
    q=h;q.graph.references[0].from=1;reject(q,false);
    q=h;q.graph.references[0].from=99;reject(q,false);
    q=h;q.graph.items.items[1].located=false;reject(q,false);
    q=h;q.graph.associations.erase(q.graph.associations.begin());reject(q,false);
    q=h;q.graph.associations.push_back({2,2,false});reject(q,false);
    q=h;std::get<HeifAux>(q.values[0]).type="urn:unknown";reject(q,true);
    q=h;std::get<HeifAux>(q.values[0]).subtype.size=1;reject(q,true);
    q=h;q.graph.references.push_back({fourcc('p','r','e','m'),1,{2}});reject(q,true);
    q=h;q.graph.references.push_back({fourcc('a','u','x','l'),3,{2}});reject(q,false);
    q=h;q.graph.references.push_back({fourcc('d','i','m','g'),3,{2}});reject(q,true);
    q=h;q.graph.items.items[1].type=fourcc('i','o','v','l');reject(q,true);
    q=h;std::get<HeifAux>(q.values[0]).type="urn:com:apple:photo:2020:aux:hdrgainmap";
    q.graph.items.items[1].total_size=900;
    HevcConfig cfg;cfg.chroma_format=0;cfg.luma_depth=8;
    q.values.push_back(cfg);q.values.push_back(HeifSpatial{250,120});
    q.graph.properties.resize(4);q.graph.associations.push_back({2,3,true});q.graph.associations.push_back({2,4,true});
    if(select_heif_alpha(q,1))return 1;
    auto projected=q;project_heif_sdr(projected,1);
    if(!projected.graph.references.empty()||q.graph.references.size()!=1)return 1;
    auto other=q;other.graph.references.push_back({fourcc('a','u','x','l'),2,{3}});reject(other,true);
    other=q;std::get<HevcConfig>(other.values[2]).chroma_format=1;reject(other,true);
    other=q;std::get<HeifAux>(other.values[0]).subtype.size=1;reject(other,true);
    other=q;other.graph.references.push_back({fourcc('a','u','x','l'),3,{1}});
    if(select_heif_alpha(other,1)!=3)return 1;
    std::cout<<"HEIF alpha graph: 6 positive / "<<invalid<<" malformed / "<<unsupported<<" unsupported rejected PASS\n";
    return invalid==8&&unsupported==9?0:1;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
