#include "heif_grid.hpp"
#include <iostream>
int main(){try{
    using namespace cpv;
    const std::vector<std::uint8_t> bytes{0,0,1,1,0,125,0,127};
    HeifTyped h;
    HeifItem item;item.id=1;item.type=fourcc('g','r','i','d');item.located=true;
    item.total_size=8;item.extents={{0,3},{3,5}};
    h.graph.items.primary_id=1;h.graph.items.items.push_back(item);
    for(unsigned id:{2u,3u,4u}){
        HeifItem t;t.id=id;t.type=fourcc('h','v','c','1');t.located=true;h.graph.items.items.push_back(t);
    }
    HevcConfig cfg;cfg.chroma_format=1;cfg.luma_depth=cfg.chroma_depth=8;
    h.values={HeifSpatial{125,127},HeifSpatial{64,64},cfg,HeifPixelInfo{{8,8,8}},HeifRotation{1},std::monostate{}};
    h.graph.properties.resize(h.values.size());
    h.graph.associations={{1,1,true},{1,4,false},{1,5,true},{1,6,false},
                          {2,2,true},{2,3,true},{3,2,true},{3,3,true},{4,2,true},{4,3,true}};
    h.graph.references={{fourcc('d','i','m','g'),1,{4,2,3,2}}};
    auto p=select_heif_grid(bytes,h,1);
    if(p.tiles!=std::vector<std::uint32_t>{4,2,3,2}||p.grid.width!=125||p.grid.height!=127||
       p.grid.rows!=2||p.grid.columns!=2||p.properties.transforms.size()!=1)return 1;
    unsigned invalid=0,unsupported=0;
    auto reject=[&](HeifTyped q,bool uns){
        try{select_heif_grid(bytes,q,1);}catch(const HeifUnsupported&){if(!uns)throw;++unsupported;return;}
        catch(const std::runtime_error&){if(uns)throw;++invalid;return;}
        throw std::runtime_error("invalid grid accepted");
    };
    auto q=h;q.graph.references.clear();reject(q,false);
    q=h;q.graph.references[0].to.pop_back();reject(q,false);
    q=h;q.graph.references.push_back(q.graph.references[0]);reject(q,false);
    q=h;q.graph.references[0].to[0]=1;reject(q,false);
    q=h;q.graph.references[0].to[0]=99;reject(q,false);
    q=h;q.graph.items.items[1].located=false;reject(q,false);
    q=h;q.graph.items.items[1].type=fourcc('g','r','i','d');reject(q,true);
    q=h;q.graph.references.push_back({fourcc('d','i','m','g'),2,{3}});reject(q,false);
    q=h;q.graph.references.push_back({fourcc('a','u','x','l'),2,{1}});reject(q,true);
    q=h;q.graph.references.push_back({fourcc('p','r','e','m'),1,{2}});reject(q,true);
    q=h;q.graph.associations.push_back({2,5,true});reject(q,true);
    q=h;q.graph.associations[3].essential=true;reject(q,true);
    q=h;std::get<HeifSpatial>(q.values[0]).height=126;reject(q,false);
    q=h;std::get<HeifSpatial>(q.values[1]).width=32;reject(q,false);
    q=h;std::get<HeifSpatial>(q.values[1]).width=30000;std::get<HeifSpatial>(q.values[1]).height=30000;reject(q,false);
    q=h;q.graph.items.items[0].extents[1].offset=99;reject(q,false);
    std::cout<<"HEIF grid graph: ordered repeated tiles / "<<invalid<<" malformed / "<<unsupported<<" unsupported rejected PASS\n";
    return invalid==11&&unsupported==5?0:1;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
