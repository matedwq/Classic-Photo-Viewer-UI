#include "av1_grain_header.hpp"
#include "av1_first_tx_size.hpp"
#include "av1_tile_residual.hpp"
#include "av1_raster_prediction.hpp"
#include "av1_palette_prediction.hpp"
#include "av1_cfl_prediction.hpp"
#include "av1_intrabc_prediction.hpp"
#include "av1_reconstruct.hpp"
#include "av1_prefilter_frame.hpp"
#include "av1_deblock_map.hpp"
#include "av1_cdef_map.hpp"
#include <tuple>
#include <algorithm>
#include <string>
#include "av1_coeff_scan.hpp"
#include "av1_dequant.hpp"
#include "av1_inverse_transform.hpp"
#include "av1_restoration.hpp"
#include "av1_tile_group.hpp"
#include "av1_obu.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
int main(int argc,char** argv){try{
    const bool reconstruct=argc==3&&std::string(argv[2])=="--reconstruct";
    const bool prefilter=argc==3&&std::string(argv[2])=="--prefilter-frame";
    const bool deblock_map=argc==3&&std::string(argv[2])=="--deblock-map";
    const bool deblocked=argc==3&&std::string(argv[2])=="--deblocked-frame";
    const bool cdef_map=argc==3&&std::string(argv[2])=="--cdef-map";
    const bool cdef_params=argc==3&&std::string(argv[2])=="--cdef-params";
    const bool cdef_frame=argc==3&&std::string(argv[2])=="--cdef-frame";
    const bool restoration_map=argc==3&&std::string(argv[2])=="--restoration-map";
    const bool wiener_halo=argc==3&&std::string(argv[2])=="--wiener-halo";
    const bool wiener_frame=argc==3&&std::string(argv[2])=="--wiener-frame";
    const bool sgr_map=argc==3&&std::string(argv[2])=="--sgr-map";
    const bool sgr_halo=argc==3&&std::string(argv[2])=="--sgr-halo";
    const bool sgr_frame=argc==3&&std::string(argv[2])=="--sgr-frame";
    const bool restored=argc==3&&std::string(argv[2])=="--restored-frame";
    const bool upscaled_cdef=argc==3&&std::string(argv[2])=="--upscaled-cdef";
    const bool native_raster=argc==3&&std::string(argv[2])=="--native-raster";
    const bool ungrained=argc==3&&std::string(argv[2])=="--native-raster-ungrained";
    if(argc!=2&&!reconstruct&&!prefilter&&!deblock_map&&!deblocked&&!cdef_map&&!cdef_params&&!cdef_frame&&!restoration_map&&!wiener_halo&&!wiener_frame&&!sgr_map&&!sgr_halo&&!sgr_frame&&!restored&&!upscaled_cdef&&!native_raster&&!ungrained)throw std::runtime_error("usage: av1_residual_trace_probe ITEM_OBU [--reconstruct|--prefilter-frame|--deblock-map|--deblocked-frame|--cdef-map|--cdef-params|--cdef-frame|--restoration-map|--wiener-halo|--wiener-frame|--sgr-map|--sgr-halo|--sgr-frame|--restored-frame|--upscaled-cdef|--native-raster|--native-raster-ungrained]");
    std::ifstream f(std::filesystem::path(argv[1]),std::ios::binary|std::ios::ate);
    if(!f)throw std::runtime_error("input open");
    const auto n=f.tellg();
    if(n<=0||n>std::streamoff(256u*1024u*1024u))throw std::runtime_error("input bounds");
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(n));f.seekg(0);
    if(!f.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size())))throw std::runtime_error("input read");
    if(native_raster||ungrained){
        const auto raster=cpv::decode_av1_native_raster(bytes,ungrained?cpv::Av1RasterMode::ungrained_reference:cpv::Av1RasterMode::display);
        const auto& s=raster.sequence;const auto& f=raster.frame;
        std::cout<<"NR "<<raster.grain_pending<<' '<<s.profile<<' '<<s.primaries<<' '<<s.transfer<<' '<<s.matrix<<' '<<s.full_range<<' '<<s.chroma_position<<' '<<f.render_width<<' '<<f.render_height<<'\n';
        std::cout<<"DF "<<s.depth<<' '<<s.mono<<' '<<(s.mono?0:s.sx)<<' '<<(s.mono?0:s.sy)<<' '<<raster.planes[0].width<<' '<<raster.planes[0].height<<' '<<raster.plane_count<<'\n';
        for(unsigned p=0;p<raster.plane_count;++p){
            const auto& a=raster.planes[p];
            for(unsigned y=0;y<a.height;++y){
                std::cout<<"DR "<<p<<' '<<y;
                for(unsigned x=0;x<a.width;++x)std::cout<<' '<<a.samples[std::size_t(y)*a.width+x];
                std::cout<<'\n';
            }
        }
        std::cout<<"DONE\n";return 0;
    }
    if(sgr_halo){
        const auto input=cpv::decode_av1_restoration_input(bytes);
        for(const auto& b:input.sgr){
            const auto halo=cpv::av1_sgr_halo(input,b);
            std::cout<<"SH "<<b.plane<<' '<<b.y<<' '<<b.x<<' '<<b.width<<' '<<b.height<<' '<<b.edges;
            for(auto v:halo)std::cout<<' '<<v;
            std::cout<<'\n';
        }
        std::cout<<"DONE\n";return 0;
    }
    if(wiener_halo){
        const auto input=cpv::decode_av1_restoration_input(bytes);
        for(const auto& b:input.wiener){
            const auto halo=cpv::av1_wiener_halo(input,b);
            std::cout<<"RH "<<b.plane<<' '<<b.y<<' '<<b.x<<' '<<b.width<<' '<<b.height<<' '<<b.edges;
            for(auto v:halo)std::cout<<' '<<v;
            std::cout<<'\n';
        }
        std::cout<<"DONE\n";return 0;
    }
    if(cdef_params){
        const auto input=cpv::decode_av1_cdef_input(bytes);
        const auto& a=input.raster.planes[0];
        for(const auto& b:input.blocks){
            const auto p=cpv::av1_cdef_parameters(b,input.raster.sequence,a.pixels,a.stride,a.padded_height);
            std::cout<<"CA "<<b.y<<' '<<b.x<<' '<<p.direction<<' '<<p.variance<<' '<<p.y_primary<<' '<<p.y_direction<<' '<<p.uv_direction<<' '<<p.edges;
            for(auto v:p.luma)std::cout<<' '<<v;
            std::cout<<'\n';
        }
        std::cout<<"DONE\n";return 0;
    }
    if(deblocked||cdef_frame||wiener_frame||sgr_frame||restored||upscaled_cdef){
        const auto frame=upscaled_cdef?cpv::decode_av1_restoration_input(bytes).cdef:restored?cpv::decode_av1_restored_frame(bytes):sgr_frame?cpv::decode_av1_sgr_frame(bytes):wiener_frame?cpv::decode_av1_wiener_frame(bytes):cdef_frame?cpv::decode_av1_cdef_frame(bytes):cpv::decode_av1_deblocked_frame(bytes);
        const auto& s=frame.sequence;const auto& f=frame.frame;
        std::cout<<"DF "<<s.depth<<' '<<s.mono<<' '<<(s.mono?0:s.sx)<<' '<<(s.mono?0:s.sy)<<' '<<frame.planes[0].width<<' '<<frame.planes[0].height<<' '<<frame.plane_count<<'\n';
        for(unsigned p=0;p<frame.plane_count;++p){
            const auto& a=frame.planes[p];
            for(unsigned y=0;y<a.height;++y){
                std::cout<<"DR "<<p<<' '<<y;
                for(unsigned x=0;x<a.width;++x)std::cout<<' '<<a.pixels[std::size_t(y)*a.stride+x];
                std::cout<<'\n';
            }
        }
        std::cout<<"DONE\n";return 0;
    }
    if(prefilter){
        const auto frame=cpv::decode_av1_prefilter_frame(bytes);
        const auto& s=frame.sequence;const auto& f=frame.frame;
        std::cout<<"PF "<<s.depth<<' '<<s.mono<<' '<<(s.mono?0:s.sx)<<' '<<(s.mono?0:s.sy)<<' '<<f.width<<' '<<f.height<<' '<<frame.plane_count<<'\n';
        for(unsigned p=0;p<frame.plane_count;++p){
            const auto& a=frame.planes[p];
            std::cout<<"PL "<<p<<' '<<a.width<<' '<<a.height<<' '<<a.stride<<' '<<a.padded_height<<'\n';
            for(unsigned y=0;y<a.padded_height;++y){
                std::cout<<"PR "<<p<<' '<<y;
                for(unsigned x=0;x<a.stride;++x)std::cout<<' '<<a.pixels[std::size_t(y)*a.stride+x];
                std::cout<<'\n';
            }
        }
        std::cout<<"DONE\n";return 0;
    }
    const auto obus=cpv::parse_av1_obus(bytes);
    const cpv::Av1Obu* seq=nullptr;const cpv::Av1Obu* frame=nullptr;
    for(const auto& o:obus){
        if(o.type==1){if(seq||frame)throw std::runtime_error("sequence ordering");seq=&o;}
        if(o.type==3||o.type==6){if(!seq||frame)throw std::runtime_error("frame ordering");frame=&o;}
    }
    if(!seq||!frame)throw std::runtime_error("missing sequence/frame");
    if(frame->temporal_id||frame->spatial_id)throw cpv::Av1FrameUnsupported("AV1 layer selection deferred");
    const auto data=std::span<const std::uint8_t>(bytes);
    const auto s=cpv::parse_av1_sequence(data.subspan(seq->payload_offset,seq->payload_size));
    const auto a=cpv::parse_av1_frame_prefix(data.subspan(frame->payload_offset,frame->payload_size),s);
    const auto t=cpv::parse_av1_tile_layout(data.subspan(frame->payload_offset,frame->payload_size),s,a);
    const auto q=cpv::parse_av1_quantization(data.subspan(frame->payload_offset,frame->payload_size),s,a,t);
    const auto fheader=cpv::parse_av1_filter_header(data.subspan(frame->payload_offset,frame->payload_size),s,a,q);
    const auto g=cpv::parse_av1_grain_header(data.subspan(frame->payload_offset,frame->payload_size),s,a,fheader,frame->type);
    const auto groups=cpv::collect_av1_tile_groups(data,t,g.header_bytes);
    if(restoration_map||sgr_map){
        std::vector<cpv::Av1RestorationUnit> units;
        for(const auto& group:groups)for(const auto& v:group.tiles){
            cpv::Av1RangeDecoder decoder(data.subspan(v.offset,v.size),!a.disable_cdf);
            cpv::Av1TileResidualReader reader(decoder,s,a,q,fheader,v.mi_y0,v.mi_y1,v.mi_x0,v.mi_x1);
            while(reader.next([](const cpv::Av1LeafPrefix&,const cpv::Av1ResidualUnit&){},
                [&](unsigned,unsigned,std::span<const cpv::Av1RestorationUnit> u){units.insert(units.end(),u.begin(),u.end());})){}
            decoder.finish();
        }
        std::sort(units.begin(),units.end(),[](const auto& l,const auto& r){
            return std::tuple(l.plane,l.row,l.col)<std::tuple(r.plane,r.row,r.col);});
        const auto all=cpv::av1_restoration_stripes(s,a,fheader,units);
        if(sgr_map){
            // Canonical tag order: RS then SU, each in plane,row,col order.
            for(const auto& v:all.sgr)
                std::cout<<"RS "<<v.plane<<' '<<v.y<<' '<<v.x<<' '<<v.width<<' '<<v.height<<' '<<v.edges<<' '<<v.set<<' '<<v.weights[0]<<' '<<v.weights[1]<<' '<<128-v.weights[0]-v.weights[1]<<'\n';
            for(const auto& u:units)if(u.type==2)
                std::cout<<"SU "<<u.plane<<' '<<u.row<<' '<<u.col<<' '<<u.sgr_set<<' '<<u.sgr[0]<<' '<<u.sgr[1]<<'\n';
            std::cout<<"DONE\n";return 0;
        }
        const auto& stripes=all.wiener;
        for(const auto& u:units){
            std::cout<<"RU "<<u.plane<<' '<<u.row<<' '<<u.col<<' '<<u.type;
            for(auto v:u.wiener)std::cout<<' '<<(u.type==1?v:0);
            std::cout<<'\n';
        }
        for(const auto& v:stripes){
            std::cout<<"RW "<<v.plane<<' '<<v.y<<' '<<v.x<<' '<<v.width<<' '<<v.height<<' '<<v.edges;
            for(auto c:v.coefficients)std::cout<<' '<<c;
            std::cout<<'\n';
        }
        std::cout<<"DONE\n";return 0;
    }
    if(cdef_map){
        cpv::Av1CdefMap map(s,a,q,fheader);
        for(const auto& group:groups)for(const auto& v:group.tiles){
            cpv::Av1RangeDecoder decoder(data.subspan(v.offset,v.size),!a.disable_cdf);
            cpv::Av1TileResidualReader reader(decoder,s,a,q,fheader,v.mi_y0,v.mi_y1,v.mi_x0,v.mi_x1);
            unsigned row=~0u,col=~0u;
            while(reader.next([&](const cpv::Av1LeafPrefix& l,const cpv::Av1ResidualUnit&){
                if(row!=l.geometry.row||col!=l.geometry.col){row=l.geometry.row;col=l.geometry.col;map.add(l);}
            })){}
            decoder.finish();
        }
        for(const auto& e:map.finish())std::cout<<"CM "<<e.y<<' '<<e.x<<' '<<e.index<<' '<<e.y_primary<<' '<<e.y_secondary<<' '<<e.uv_primary<<' '<<e.uv_secondary<<' '<<e.damping<<'\n';
        std::cout<<"DONE\n";return 0;
    }
    if(deblock_map){
        cpv::Av1DeblockMap map(s,a,q,fheader);
        for(const auto& group:groups)for(const auto& v:group.tiles){
            cpv::Av1RangeDecoder decoder(data.subspan(v.offset,v.size),!a.disable_cdf);
            cpv::Av1TileResidualReader reader(decoder,s,a,q,fheader,v.mi_y0,v.mi_y1,v.mi_x0,v.mi_x1);
            while(reader.next([&](const cpv::Av1LeafPrefix& l,const cpv::Av1ResidualUnit& u){map.add(l,u.geometry);})){}
            decoder.finish();
        }
        auto edges=map.finish();
        auto key=[](const auto& e){return std::tuple(e.plane,static_cast<unsigned>(e.edge),e.y,e.x);};
        std::sort(edges.begin(),edges.end(),[&](const auto& l,const auto& r){return key(l)<key(r);});
        for(const auto& e:edges)std::cout<<"LF "<<e.plane<<' '<<static_cast<unsigned>(e.edge)<<' '<<e.y<<' '<<e.x<<' '<<e.width<<' '<<e.level<<'\n';
        std::cout<<"DONE\n";return 0;
    }
    for(const auto& group:groups)for(const auto& v:group.tiles){
        if(!reconstruct)std::cout<<"TILE "<<v.id<<'\n';
        cpv::Av1RangeDecoder decoder(data.subspan(v.offset,v.size),!a.disable_cdf);
        cpv::Av1TileResidualReader reader(decoder,s,a,q,fheader,v.mi_y0,v.mi_y1,v.mi_x0,v.mi_x1);
        if(reconstruct){
            cpv::Av1TileReconstruction raster(s,a,q,v.mi_y0,v.mi_y1,v.mi_x0,v.mi_x1);
            cpv::Av1PartitionLeaf prev{};bool have=false,has_chroma=false;
            auto emit=[&](){
                if(!have)return;
                for(unsigned p=0;p<(has_chroma?3u:1u);++p){
                    const auto view=raster.plane(p);const unsigned sx=p?s.sx:0,sy=p?s.sy:0;
                    const unsigned x=4*(prev.col>>sx),y=4*(prev.row>>sy);
                    const unsigned w=4*((prev.visible_width+sx)>>sx),h=4*((prev.visible_height+sy)>>sy);
                    std::cout<<"PX "<<p<<' '<<prev.row<<' '<<prev.col<<' '<<w<<' '<<h;
                    for(unsigned j=0;j<h;++j)for(unsigned i=0;i<w;++i)
                        std::cout<<' '<<view.pixels[std::size_t(y+j)*view.stride+x+i];
                    std::cout<<'\n';
                }
            };
            while(reader.next([&](const cpv::Av1LeafPrefix& l,const cpv::Av1ResidualUnit& u){
                if(!have||prev.row!=l.geometry.row||prev.col!=l.geometry.col){
                    emit();prev=l.geometry;have=true;has_chroma=l.modes.has_chroma!=0;
                }
                raster.write(l,u);
            })){}
            raster.finish();emit();decoder.finish();
            continue;
        }
        unsigned last_row=~0u,last_col=~0u,leaves=0;
        std::array<std::array<std::uint16_t,4096>,3> palette_pixels{};
        while(reader.next([&](const cpv::Av1LeafPrefix& l,const cpv::Av1ResidualUnit& u){
            const auto& p=l.geometry;
            if(p.row!=last_row||p.col!=last_col){
                last_row=p.row;last_col=p.col;++leaves;
                std::cout<<"LEAF "<<p.row<<' '<<p.col<<' '<<p.width<<' '<<p.height<<' '
                         <<l.block.skip<<' '<<l.tools.y.size()<<' '<<l.tools.u.size()<<'\n';
                std::cout<<"BLOCK "<<p.row<<' '<<p.col<<' '<<p.width<<' '<<p.height<<' '
                         <<l.block.skip<<' '<<l.modes.use_intrabc<<' '
                         <<l.displacement.row<<' '<<l.displacement.col<<'\n';
                std::cout<<"EDGE "<<p.row<<' '<<p.col<<' '<<p.intra_edges<<'\n';
                if(l.modes.use_intrabc)for(unsigned plane=0;plane<3;++plane){
                    if(plane&&(s.mono||!l.modes.has_chroma))continue;
                    const unsigned sx=plane?s.sx:0,sy=plane?s.sy:0;
                    const unsigned x0=4*(v.mi_x0>>sx),y0=4*(v.mi_y0>>sy);
                    const unsigned x1=4*(v.mi_x1>>sx),y1=4*(v.mi_y1>>sy);
                    const auto m=cpv::av1_intrabc_prediction_params(s,l,plane,x0,y0,x1,y1);
                    std::cout<<"IB "<<plane<<' '<<p.row<<' '<<p.col<<' '<<s.depth<<' '<<sx<<' '<<sy<<' '
                             <<m.x<<' '<<m.y<<' '<<m.w<<' '<<m.h<<' '<<m.source_x<<' '<<m.source_y<<' '
                             <<m.half_x<<' '<<m.half_y<<'\n';
                    std::cout<<"IL "<<plane<<' '<<p.row<<' '<<p.col<<' '<<s.sx<<' '<<s.sy<<' '<<s.sb128<<' '
                             <<p.width<<' '<<p.height<<' '<<l.modes.has_chroma<<' '
                             <<l.displacement.row<<' '<<l.displacement.col<<' '
                             <<x0<<' '<<y0<<' '<<x1<<' '<<y1<<'\n';
                }
                auto palette=[&](unsigned plane,const std::vector<unsigned>& colors,unsigned cache,unsigned used){
                    if(colors.empty())return;
                    std::cout<<"PAL "<<plane<<' '<<p.row<<' '<<p.col<<' '<<colors.size()<<' '<<cache<<' '<<used;
                    for(auto v:colors)std::cout<<' '<<v;
                    std::cout<<'\n';
                };
                auto map=[&](unsigned plane,const cpv::Av1PaletteMap& m){
                    if(m.indices.empty())return;
                    std::cout<<"MAP "<<plane<<' '<<p.row<<' '<<p.col<<' '<<m.visible_width<<' '<<m.visible_height;
                    for(unsigned y=0;y<m.visible_height;++y)for(unsigned x=0;x<m.visible_width;++x)
                        std::cout<<' '<<m.indices[y*m.width+x];
                    std::cout<<'\n';
                };
                palette(0,l.tools.y,l.tools.y_cache_size,l.tools.y_cache_used);
                palette(1,l.tools.u,l.tools.u_cache_size,l.tools.u_cache_used);
                palette(2,l.tools.v,0,0);
                map(0,l.maps.y);map(1,l.maps.uv);
                for(unsigned plane=0;plane<3;++plane){
                    const auto& colors=plane==0?l.tools.y:plane==1?l.tools.u:l.tools.v;
                    if(colors.empty())continue;
                    const auto& m=plane?l.maps.uv:l.maps.y;
                    if(m.width>64||m.height>64)throw std::runtime_error("AV1 palette trace geometry");
                    auto dst=std::span(palette_pixels[plane]).first(m.width*m.height);
                    cpv::av1_predict_palette(s.depth,colors,m,0,0,m.width,m.height,dst);
                    std::cout<<"PP "<<plane<<' '<<p.row<<' '<<p.col<<' '<<s.depth<<' '<<m.width<<' '<<m.height;
                    for(auto v:dst)std::cout<<' '<<v;
                    std::cout<<'\n';
                }
            }
            const auto& t=u.geometry;const auto& c=u.coeff;
            const auto geo=cpv::av1_coeff_geometry(t.size);
            if(t.plane?!l.tools.u.empty():!l.tools.y.empty()){
                std::array<std::uint16_t,4096> predicted{};
                auto dst=std::span(predicted).first(geo.width*geo.height);
                cpv::av1_predict_decoded_palette(s,l,t,dst);
                const unsigned x=4*(t.col-(p.col>>(t.plane?s.sx:0)));
                const unsigned y=4*(t.row-(p.row>>(t.plane?s.sy:0)));
                const auto& m=t.plane?l.maps.uv:l.maps.y;
                for(unsigned r=0;r<geo.height;++r)for(unsigned c=0;c<geo.width;++c)
                    if(dst[r*geo.width+c]!=palette_pixels[t.plane][(y+r)*m.width+x+c])
                        throw std::runtime_error("AV1 palette TX prediction mismatch");
                std::cout<<"PT "<<t.plane<<' '<<p.row<<' '<<p.col<<' '<<x<<' '<<y<<' '
                         <<geo.width<<' '<<geo.height<<' '<<4*t.visible_width<<' '<<4*t.visible_height<<'\n';
            }
            // Match actual ordinary intra prediction calls, including skip.
            // Palette and nonzero-alpha CfL have their own prediction paths.
            const bool cfl=t.plane&&l.modes.uv_mode==13&&
                (t.plane==1?l.modes.alpha_u:l.modes.alpha_v)!=0;
            if(cfl){
                const auto cf=cpv::av1_cfl_params(s,l,t);
                const bool ht=t.row>(v.mi_y0>>s.sy),hl=t.col>(v.mi_x0>>s.sx);
                const bool saved=ht&&((p.row&~s.sy)%(s.sb128?32u:16u)==0);
                std::cout<<"CF "<<t.plane<<' '<<p.row<<' '<<p.col<<' '<<s.depth<<' '<<s.sx<<' '<<s.sy<<' '
                         <<cf.w<<' '<<cf.h<<' '<<cf.vw<<' '<<cf.vh<<' '
                         <<4*t.visible_width<<' '<<4*t.visible_height<<' '<<cf.alpha<<' '
                         <<p.width<<' '<<p.height<<' '<<p.visible_width<<' '<<p.visible_height<<' '
                         <<l.tx.width<<' '<<l.tx.height<<' '<<ht<<' '<<hl<<' '<<saved<<'\n';
            }
            if(!l.modes.use_intrabc&&!cfl&&(t.plane?l.tools.u.empty():l.tools.y.empty())){
                const auto e=cpv::av1_transform_edges(s,l,t);
                const unsigned sx=t.plane?s.sx:0,sy=t.plane?s.sy:0;
                const bool smooth=t.plane?l.smooth_uv:l.smooth_y;
                // Exercise the exact raster adapter metadata on each eligible
                // decoded TX, even though actual pixels are reconstructed later.
                const auto a=cpv::av1_raster_intra_params(s,l,t);
                if(a.top_right!=e.top_right||a.bottom_left!=e.bottom_left||a.smooth!=smooth)
                    throw std::runtime_error("AV1 intra adapter metadata mismatch");
                if(a.coded_mode==13)
                    std::cout<<"FI "<<t.row<<' '<<t.col<<' '<<geo.width<<' '<<geo.height<<' '<<a.delta<<'\n';
                std::cout<<"PE "<<t.plane<<' '<<t.row<<' '<<t.col<<' '<<geo.width<<' '<<geo.height<<' '
                         <<e.top_right<<' '<<e.bottom_left<<' '
                         <<(t.row>(v.mi_y0>>sy))<<' '<<(t.col>(v.mi_x0>>sx))<<' '
                         <<smooth<<' '<<(s.intra_edge_filter!=0)<<' '<<u.skipped<<'\n';
            }
            if(u.skipped)return;
            std::cout<<"TX "<<t.plane<<' '<<t.row<<' '<<t.col<<' '<<geo.width<<' '<<geo.height<<' '<<c.tx_type<<' '<<c.eob;
            for(auto x:c.values)std::cout<<' '<<x;
            std::cout<<'\n';
            const auto dq=cpv::av1_dequantize(s,q,l.block,t.plane,c);
            std::cout<<"DQ "<<t.plane<<' '<<t.row<<' '<<t.col<<' '<<geo.width<<' '<<geo.height<<' '<<c.tx_type<<' '<<c.eob;
            for(auto x:dq)std::cout<<' '<<x;
            std::cout<<'\n';
            if(t.size==0&&c.eob){
                const auto residual=cpv::av1_inverse_transform4(s.depth,t.size,c.tx_type,l.block.lossless!=0,dq);
                std::cout<<"R4 "<<l.block.lossless;
                for(auto x:residual)std::cout<<' '<<x;
                std::cout<<'\n';
            }else if((t.size==1||t.size==5||t.size==6)&&c.eob){
                std::array<std::int32_t,64> residual{};
                auto dst=std::span<std::int32_t>(residual).first(geo.count);
                cpv::av1_inverse_transform8(s.depth,t.size,c.tx_type,dq,dst);
                std::cout<<"R8";
                for(auto x:dst)std::cout<<' '<<x;
                std::cout<<'\n';
            }else if((t.size==2||t.size==7||t.size==8||t.size==13||t.size==14)&&c.eob){
                std::array<std::int32_t,256> residual{};
                auto dst=std::span<std::int32_t>(residual).first(geo.count);
                cpv::av1_inverse_transform16(s.depth,t.size,c.tx_type,dq,dst);
                std::cout<<"R16";
                for(auto x:dst)std::cout<<' '<<x;
                std::cout<<'\n';
            }else if((t.size==3||t.size==9||t.size==10||t.size==15||t.size==16)&&c.eob){
                std::array<std::int32_t,1024> residual{};
                auto dst=std::span<std::int32_t>(residual).first(geo.count);
                cpv::av1_inverse_transform32(s.depth,t.size,c.tx_type,dq,dst);
                std::cout<<"R32";
                for(auto x:dst)std::cout<<' '<<x;
                std::cout<<'\n';
            }else if((t.size==4||t.size==11||t.size==12||t.size==17||t.size==18)&&c.eob){
                std::array<std::int32_t,4096> residual{};
                auto dst=std::span<std::int32_t>(residual).first(geo.width*geo.height);
                cpv::av1_inverse_transform64(s.depth,t.size,c.tx_type,dq,dst);
                std::cout<<"R64";
                for(auto x:dst)std::cout<<' '<<x;
                std::cout<<'\n';
            }
        })){}
        if(leaves!=reader.stats().leaves)throw std::runtime_error("AV1 residual trace leaf coverage");
        const auto st=decoder.state();
        decoder.finish(); // normative exit_symbol, including the trailing one and zero padding
        std::cout<<"END "<<v.id<<' '<<reader.stats().leaves<<' '<<reader.stats().superblocks<<' '<<st.symbols<<'\n';
    }
    std::cout<<"DONE\n";
    return 0;
}catch(const cpv::Av1FrameUnsupported& e){std::cerr<<e.what()<<'\n';return 3;}
catch(const cpv::Av1SequenceUnsupported& e){std::cerr<<e.what()<<'\n';return 3;}
catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 2;}}
