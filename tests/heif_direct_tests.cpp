#include "heif_direct.hpp"
#include <iostream>
int main(){try{
    using namespace cpv;
    HeifTyped h;HeifItem item;item.id=1;item.type=fourcc('h','v','c','1');item.located=true;
    h.graph.items.items.push_back(item);h.graph.items.primary_id=1;
    HevcConfig cfg;cfg.chroma_format=1;cfg.luma_depth=cfg.chroma_depth=10;
    h.values={cfg,HeifSpatial{66,70},HeifPixelInfo{{10,10,10}},HeifRotation{1},
              HeifMirror{0},HeifAperture{64,1,62,1,0,1,0,1},std::monostate{}};
    h.graph.properties.resize(h.values.size());
    h.graph.associations={{1,1,true},{1,2,true},{1,3,false},{1,4,true},{1,5,true},{1,6,true},{1,7,false}};
    auto p=select_heif_direct(h,1);
    if(p.transforms.size()!=3||p.transforms[0]!=&h.values[3]||p.transforms[1]!=&h.values[4]||p.transforms[2]!=&h.values[5])return 1;
    HevcSpsPrefix s;s.chroma=1;s.luma_depth=s.chroma_depth=10;s.display_width=66;s.display_height=70;
    validate_heif_direct_geometry(p,s);
    HeifColor n;n.type=fourcc('n','c','l','x');n.matrix=1;n.primaries=1;n.transfer=1;n.full_range=true;
    auto c=resolve_heif_color({},&n);
    if(c.matrix!=1||c.primaries!=1||c.transfer!=1||!c.full_range||c.location)return 1;
    HevcVui v;v.signal_present=v.color_present=v.full_range=true;v.matrix=v.primaries=v.transfer=1;
    v.chroma_location_present=true;v.chroma_top=v.chroma_bottom=4;
    c=resolve_heif_color(v,&n);if(c.location!=4||c.matrix!=1)return 1;
    n.matrix=n.primaries=n.transfer=2;
    c=resolve_heif_color(v,&n);if(c.matrix!=1||c.primaries!=1||c.transfer!=1)return 1;
    unsigned bad=0,uns=0;
    auto reject=[&](auto fn,bool expect_unsupported){
        try{fn();}catch(const HeifUnsupported&){if(!expect_unsupported)throw;++uns;return;}
        catch(const std::runtime_error&){if(expect_unsupported)throw;++bad;return;}
        throw std::runtime_error("invalid direct property accepted");
    };
    reject([&]{auto q=h;q.graph.associations.push_back({1,1,true});select_heif_direct(q,1);},false);
    reject([&]{auto q=h;q.graph.associations.erase(q.graph.associations.begin());select_heif_direct(q,1);},false);
    reject([&]{auto q=h;q.graph.associations.back().essential=true;select_heif_direct(q,1);},true);
    reject([&]{auto q=h;q.graph.associations.push_back({1,99,false});select_heif_direct(q,1);},false);
    reject([&]{auto q=h;q.graph.associations.push_back({1,4,false});select_heif_direct(q,1);},false);
    reject([&]{auto q=h;q.graph.references.push_back({fourcc('a','u','x','l'),2,{1}});select_heif_direct(q,1);},true);
    reject([&]{auto q=h;q.graph.references.push_back({fourcc('d','i','m','g'),1,{2}});select_heif_direct(q,1);},true);
    reject([&]{auto q=s;q.display_width++;validate_heif_direct_geometry(p,q);},true);
    reject([&]{auto q=s;q.luma_depth=8;validate_heif_direct_geometry(p,q);},false);
    reject([&]{auto q=h;std::get<HeifPixelInfo>(q.values[2]).depths={8,8,8};validate_heif_direct_geometry(select_heif_direct(q,1),s);},false);
    reject([&]{auto q=n;q.matrix=6;resolve_heif_color(v,&q);},true);
    reject([&]{auto q=n;q.full_range=false;resolve_heif_color(v,&q);},true);
    reject([&]{auto q=n;q.type=fourcc('p','r','o','f');resolve_heif_color(v,&q);},true);
    reject([&]{auto q=h;q.values[6]=HeifAspect{2,1};select_heif_direct(q,1);},true);
    std::cout<<"HEIF direct properties: "<<bad<<" malformed / "<<uns<<" unsupported rejected PASS\n";
    return bad==6&&uns==8?0:1;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
