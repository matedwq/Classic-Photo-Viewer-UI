#pragma once
#include "benchmark.hpp"
namespace cpv::bench::detail {struct Trial;}
namespace cpv::bench::v3 {
detail::Trial execute(View,unsigned,std::stop_token);
// Each row is an independent Custom selection. The format number is used
// only for shared photo/thumbnail/animation decoding (not as a selection).
enum Group:unsigned { photos, thumbnails, animations, hdr, raw, vector, first, navigation };
inline constexpr std::array groups{"Photo","Thumbnail","Animation","HDR","RAW","Vector","First image","Navigation"};
inline constexpr std::array names{"JPEG","WebP","PNG","HEIC","GIF","HDR","DNG","SVGZ","First open","Navigation"};
inline constexpr std::string_view profile="CPV-3.0-10";
struct Work {
    Case image;
    Group group;
    unsigned weight;
    double ms;
    unsigned bytes;
    std::uint64_t input,pixels;
};
inline constexpr std::array<Work,10> tests{{
    {{0,4000,3000,1,"JPEG 12 MP",false},photos,10,189.902,2836640,3586369904737541448ULL,7838504733608152943ULL},
    {{2,2000,2000,1,"WebP lossless",false},photos,10,17.024,1101588,3588160055446505437ULL,14277043168745459779ULL},
    {{1,4000,3000,1,"PNG 256 px",true},thumbnails,8,66.1435,3046350,1515854931226238734ULL,2235869557520340536ULL},
    {{3,4000,3000,1,"HEIC 256 px",true},thumbnails,7,142.475,68096,1826712388702962416ULL,17030812775932085034ULL},
    {{7,800,600,12,"GIF 12 frames",false},animations,15,3.6024,96831,12574892773854794445ULL,9203124868530215669ULL},
    {{0,2048,1024,1,"HDR Radiance",false},hdr,10,6.37481,528435,2145405904448631018ULL,8350626879457768711ULL},
    {{0,2048,1536,1,"DNG Bayer 16-bit",false},raw,10,99.0299,5655554,10863042565336421109ULL,13695640328233338020ULL},
    {{0,1920,1080,1,"SVGZ 1080p",false},vector,10,6.33903,7263,11242442660787401212ULL,17687961582804371812ULL},
    {{0,2560,1440,1,"First JPEG",false},first,10,27.4019,779148,8989541146817529161ULL,5747984217917943481ULL},
    {{0,1600,1200,3,"Folder step",false},navigation,10,12.6023,736679,11121198376174255960ULL,14549852705956784671ULL}
}};
static_assert(names.size()==tests.size()&&names.size()==formats.size());
inline bool latency(const Work& w){return w.group==first||w.group==navigation;}
inline const char* legacy_unit(const Work& w){
    if(latency(w))return "ms";
    return w.group==photos||w.group==animations||w.group==hdr?"Gpix/s":"Mpix/s";
}
double units(const Work&);
Bytes prepare(unsigned index,std::stop_token);
}
