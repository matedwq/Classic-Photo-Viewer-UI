#include "av1_grain_header.hpp"
#include "av1_partition.hpp"
#include "av1_restoration.hpp"
#include "av1_tile_group.hpp"
#include "av1_obu.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
int main(int argc,char** argv){try{
    if(argc!=2)throw std::runtime_error("usage: av1_restoration_probe ITEM_OBU");
    std::ifstream f(std::filesystem::path(argv[1]),std::ios::binary|std::ios::ate);
    if(!f)throw std::runtime_error("input open");
    const auto n=f.tellg();
    if(n<=0||n>std::streamoff(256u*1024u*1024u))throw std::runtime_error("input bounds");
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(n));f.seekg(0);
    if(!f.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size())))throw std::runtime_error("input read");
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
    std::cout<<"{\"roots\":[";
    bool comma=false;
    std::vector<std::pair<unsigned,cpv::Av1RestorationUnit>> all;
    for(const auto& group:groups)for(const auto& v:group.tiles){
        if(comma)std::cout<<',';comma=true;
        cpv::Av1RangeDecoder decoder(data.subspan(v.offset,v.size),!a.disable_cdf);
        cpv::Av1RestorationState lr;
        const auto units=cpv::read_av1_restoration(decoder,lr,s,a,fheader,v.mi_y0,v.mi_x0);
        for(const auto& u:units)all.emplace_back(v.id,u);
        const auto before=decoder.state();const auto counts=lr.counts();
        const unsigned bsl=s.sb128?5:4,half=1u<<(bsl-1);
        cpv::Av1PartitionCdfs bank;
        const auto part=cpv::read_av1_partition(decoder,bank,bsl,0,v.mi_y0+half<a.mi_rows,v.mi_x0+half<a.mi_cols);
        const auto st=decoder.state();
        std::cout<<'['<<v.id<<','<<units.size()<<','<<before.symbols<<','<<before.range<<','<<before.value<<','<<before.remaining<<','<<before.input_bits
            <<','<<counts[0]<<','<<counts[1]<<','<<counts[2]<<','<<static_cast<unsigned>(part)<<','<<st.symbols<<','<<st.range<<','<<st.value<<','<<st.remaining<<','<<st.input_bits<<']';
    }
    std::cout<<"],\"units\":[";
    comma=false;
    for(const auto& pair:all){
        if(comma)std::cout<<',';comma=true;
        const auto& u=pair.second;
        std::cout<<'['<<pair.first<<','<<u.plane<<','<<u.row<<','<<u.col<<','<<u.type<<','<<u.sgr_set;
        for(auto x:u.wiener)std::cout<<','<<x;
        for(auto x:u.sgr)std::cout<<','<<x;
        std::cout<<']';
    }
    std::cout<<"]}\n";
    return 0;
}catch(const cpv::Av1FrameUnsupported& e){std::cerr<<e.what()<<'\n';return 3;}
catch(const cpv::Av1SequenceUnsupported& e){std::cerr<<e.what()<<'\n';return 3;}
catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 2;}}
