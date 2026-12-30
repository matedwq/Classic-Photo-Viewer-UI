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
    q=h;q.graph.references.push_back({fourcc('p','r','e','m'),1,{2}});
    if(select_heif_alpha(q,1)!=2)return 1;
    auto duplicate=q;duplicate.graph.references.push_back(q.graph.references.back());reject(duplicate,true);
    q.graph.references.back().to={3};reject(q,true);
    q.graph.references.back().to={1};q.graph.references.back().from=2;reject(q,true);
    q.graph.references.back().from=1;q.graph.references.back().to={2,3};reject(q,true);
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
    // A second, smaller Apple grid. The SDR path reads its descriptor and
    // structural metadata, never the monochrome sample data.
    const std::vector<std::uint8_t> bytes{0,0,3,2,4,110,7,224,1};
    const auto grid=fourcc('g','r','i','d'),dimg=fourcc('d','i','m','g');
    auto g=q;
    auto& map=g.graph.items.items[1];
    map.type=grid;map.total_size=8;map.extents={{0,8}};
    g.values[3]=HeifSpatial{1134,2016};
    g.values.push_back(HeifSpatial{512,512});
    g.values.push_back(HeifPixelInfo{{8}});
    g.graph.properties.resize(g.values.size());
    g.graph.associations={{2,1,true},{3,2,true},{2,4,true},{2,6,false}};
    g.graph.references.push_back({dimg,2,{}});
    for(unsigned id=4;id<16;++id){
        HeifItem t;t.id=id;t.type=fourcc('h','v','c','1');t.located=true;
        t.extents={{8,1}};t.total_size=1;
        g.graph.items.items.push_back(t);
        g.graph.associations.push_back({id,5,true});
        g.graph.associations.push_back({id,3,true});
        g.graph.references.back().to.push_back(id);
    }
    HeifItem meta;meta.id=16;meta.type=fourcc('m','i','m','e');
    g.graph.items.items.push_back(meta);
    g.graph.references.push_back({fourcc('c','d','s','c'),16,{2}});
    if(select_heif_alpha(g,1,bytes))return 1;
    auto view=g;
    project_heif_sdr(view,1,bytes);
    if(view.graph.references.size()!=2||view.graph.references.front().type!=dimg)return 1;
    view=g;view.graph.references.push_back({fourcc('a','u','x','l'),3,{1}});
    project_heif_sdr(view,1,bytes);
    if(select_heif_alpha(view,1)!=3)return 1;
    view=g;std::get<HevcConfig>(view.values[2]).luma_depth=10;view.values[5]=HeifPixelInfo{{10}};
    project_heif_sdr(view,1,bytes);
    unsigned rejected=0;
    auto must_fail=[&](HeifTyped v){
        const auto count=v.graph.references.size();
        try{project_heif_sdr(v,1,bytes);}
        catch(const std::runtime_error&){
            if(v.graph.references.size()!=count)throw;
            ++rejected;return;
        }
        throw std::runtime_error("Invalid Apple gain grid accepted");
    };
    auto iso=g;
    HeifItem tone;tone.id=17;tone.type=fourcc('t','m','a','p');tone.located=true;tone.total_size=1;
    tone.extents={{8,1}};iso.graph.items.items.push_back(tone);
    iso.graph.references.push_back({dimg,17,{1,2}});
    iso.graph.references.push_back({fourcc('c','d','s','c'),16,{1,17}});
    view=iso;project_heif_sdr(view,1,bytes);
    if(view.graph.references.size()!=3||view.graph.references.back().to.size()!=2||
       view.graph.references[0].from!=2||iso.graph.references.size()!=5)return 1;
    // The auxiliary edges can precede their ISO tone map. Depth and
    // editing mattes may describe both renditions, in either order.
    auto portrait=iso;
    const auto auxl=fourcc('a','u','x','l');
    auto add_mask=[&](unsigned id,const char* type){
        HeifItem t;t.type=fourcc('h','v','c','1');t.id=id;t.total_size=1;
        t.located=true;t.extents={{8,1}};
        portrait.graph.items.items.push_back(t);
        portrait.values.push_back(HeifAux{type,{}});
        portrait.graph.properties.resize(portrait.values.size());
        auto& props=portrait.graph.associations;
        props.push_back({id,std::uint16_t(portrait.values.size()),true});
        props.push_back({id,3,true});props.push_back({id,5,true});
        portrait.graph.references.insert(portrait.graph.references.begin(),{auxl,id,{1,17}});
    };
    add_mask(18,"urn:mpeg:hevc:2015:auxid:2");
    add_mask(19,"urn:com:apple:photo:2018:aux:portraiteffectsmatte");
    add_mask(20,"urn:com:apple:photo:2019:aux:semantichairmatte");
    portrait.graph.references[1].to={17,1};
    portrait.graph.references.push_back({fourcc('c','d','s','c'),16,{18}});
    view=portrait;project_heif_sdr(view,1,bytes);
    if(view.graph.references.size()!=4||select_heif_alpha(view,1,bytes))return 1;
    view=portrait;
    auto& stripped=view.graph.items.items.back();
    stripped.located=false;stripped.total_size=0;stripped.extents.clear();
    auto strippedView=view;
    project_heif_sdr(strippedView,1,bytes);
    if(select_heif_alpha(strippedView,1,bytes))return 1;
    view.values.back()=HeifAux{"urn:mpeg:hevc:2015:auxid:1",{}};
    must_fail(view);
    view=portrait;view.graph.references[0].to={1,1};must_fail(view);
    view=portrait;view.graph.references[0].to={1,4};must_fail(view);
    view=portrait;view.graph.references[0].to={1,17,17};must_fail(view);
    view=portrait;view.graph.references.push_back({dimg,1,{18}});must_fail(view);
    view=portrait;view.graph.references.push_back({auxl,20,{3}});must_fail(view);
    view=portrait;view.graph.references.push_back({auxl,3,{1,17}});must_fail(view);
    view=portrait;view.graph.references.erase(view.graph.references.begin()+6);must_fail(view);
    view=portrait;view.graph.associations.pop_back();must_fail(view);
    view=portrait;view.values.back()=HeifAux{"urn:unknown",{}};must_fail(view);
    view=portrait;view.values.back()=HeifAux{"urn:mpeg:hevc:2015:auxid:2",{}};must_fail(view);
    view=iso;view.graph.references[3].to={2,1};must_fail(view);
    view=iso;view.graph.references[3].to={3,2};must_fail(view);
    view=iso;view.graph.references[3].to.push_back(3);must_fail(view);
    view=iso;view.graph.references.push_back(iso.graph.references[3]);must_fail(view);
    view=iso;view.graph.references.push_back({dimg,17,{1}});must_fail(view);
    view=iso;view.graph.references.push_back({dimg,1,{17}});must_fail(view);
    view=iso;view.graph.items.items.back().type=grid;must_fail(view);
    view=iso;view.graph.items.items.back().located=false;must_fail(view);
    view=iso;view.graph.items.items.back().total_size=0;must_fail(view);
    view=iso;view.graph.associations.push_back({17,1,true});must_fail(view);
    view=g;view.graph.references[1].to.pop_back();must_fail(view);
    view=g;view.graph.references[1].to[0]=2;must_fail(view);
    view=g;view.graph.references[1].to[0]=1;must_fail(view);
    view=g;view.graph.references.push_back({dimg,1,{4}});must_fail(view);
    view=g;view.graph.references.push_back(view.graph.references[1]);must_fail(view);
    view=g;view.graph.references.push_back(view.graph.references[0]);must_fail(view);
    view=g;view.graph.items.items[1].extents={{2,8}};must_fail(view);
    view=g;view.graph.items.items[3].located=false;must_fail(view);
    view=g;view.graph.items.items[3].type=grid;must_fail(view);
    view=g;view.values[3]=HeifSpatial{1135,2016};must_fail(view);
    view=g;view.values[4]=HeifSpatial{256,256};must_fail(view);
    view=g;view.values[5]=HeifPixelInfo{{8,8,8}};must_fail(view);
    view=g;std::get<HevcConfig>(view.values[2]).chroma_format=1;must_fail(view);
    view=g;std::get<HeifAux>(view.values[0]).type="urn:unknown";must_fail(view);
    view=g;view.graph.references.push_back({fourcc('p','r','e','m'),4,{3}});must_fail(view);
    view=g;cfg.luma_depth=10;view.values.push_back(cfg);view.graph.properties.resize(7);
    view.graph.associations.back().property_index=7;must_fail(view);
    std::cout<<"Apple HEIC gain grid: SDR, alpha, 8/10-bit and "<<rejected<<" rejection cases PASS\n";
    std::cout<<"HEIF alpha graph: 7 positive / "<<invalid<<" malformed / "<<unsupported<<" unsupported rejected PASS\n";
    return invalid==8&&unsupported==12?0:1;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
