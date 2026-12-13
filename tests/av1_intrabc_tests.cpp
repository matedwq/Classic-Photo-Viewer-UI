#include "av1_intrabc.hpp"
#include <iostream>
#include <vector>
#include <algorithm>
#include <source_location>
#include <string>
namespace {
void check(bool v,const std::source_location loc=std::source_location::current()){
    if(!v)throw std::runtime_error("AV1 IntraBC mismatch at line "+std::to_string(loc.line()));
}
struct Expected {int row,col;unsigned symbols,range,value;int remaining;unsigned pos;};
struct Case {std::array<std::uint8_t,32> bytes;bool adapt;std::array<Expected,2> expected;};
// Fixed independent forward-interval arithmetic vectors; two reads per tile bank.
constexpr Case cases[]={
    {{0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0},false,{{{0,0,1,65344,65343,237,19},{0,0,2,32848,32847,235,21}}}},
    {{0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0},true,{{{0,0,1,65344,65343,237,19},{0,0,2,39988,39987,235,21}}}},
    {{255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255},false,{{{-16384,-16384,25,41280,0,165,91},{-16384,-16384,50,41280,0,90,166}}}},
    {{255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255},true,{{{-16384,-16384,25,41280,0,165,91},{-16384,-16384,50,48392,0,114,142}}}},
    {{157,231,136,56,33,27,161,71,65,159,239,65,142,196,193,220,29,184,8,80,20,68,228,124,17,109,249,182,239,240,253,173},false,{{{8,8,7,58616,30207,236,20},{-8,0,11,42340,35095,233,23}}}},
    {{157,231,136,56,33,27,161,71,65,159,239,65,142,196,193,220,29,184,8,80,20,68,228,124,17,109,249,182,239,240,253,173},true,{{{8,8,7,58616,30207,236,20},{-8,0,11,39076,28887,233,23}}}},
    {{18,199,197,103,96,69,186,126,44,163,165,194,52,100,87,165,64,134,63,137,67,45,14,145,108,209,78,106,195,53,53,143},false,{{{0,0,1,65344,26881,237,19},{-200,0,8,65296,3953,223,33}}}},
    {{18,199,197,103,96,69,186,126,44,163,165,194,52,100,87,165,64,134,63,137,67,45,14,145,108,209,78,106,195,53,53,143},true,{{{0,0,1,65344,26881,237,19},{-16,0,5,33936,602,232,24}}}},
    {{136,167,2,150,160,110,210,181,22,167,91,68,218,5,236,109,99,83,118,194,115,22,56,165,198,52,163,29,151,122,108,114},false,{{{-8,0,4,47612,12411,237,19},{8,-40,12,58808,37906,226,30}}}},
    {{136,167,2,150,160,110,210,181,22,167,91,68,218,5,236,109,99,83,118,194,115,22,56,165,198,52,163,29,151,122,108,114},true,{{{-8,0,4,47612,12411,237,19},{8,-32,11,55928,43094,228,28}}}},
    {{254,135,62,197,223,152,235,235,1,170,18,197,128,165,130,54,134,33,173,251,162,254,98,185,32,151,247,208,107,191,163,85},false,{{{-64,-64,9,59168,42984,222,34},{0,-8,13,38172,19800,219,37}}}},
    {{254,135,62,197,223,152,235,235,1,170,18,197,128,165,130,54,134,33,173,251,162,254,98,185,32,151,247,208,107,191,163,85},true,{{{-64,-64,9,59168,42984,222,34},{0,-8,13,38124,13536,219,37}}}},
    {{115,103,123,244,31,193,3,34,235,174,200,71,37,70,23,254,169,238,229,52,210,231,140,206,122,251,76,132,63,4,218,55},false,{{{16,0,4,35216,848,235,21},{-24,8,11,50684,23806,226,30}}}},
    {{115,103,123,244,31,193,3,34,235,174,200,71,37,70,23,254,169,238,229,52,210,231,140,206,122,251,76,132,63,4,218,55},true,{{{16,0,4,35216,848,235,21},{-16,-24,11,45528,9187,224,32}}}},
    {{233,71,184,35,95,235,28,89,214,178,127,201,203,230,173,198,204,188,28,109,1,208,182,226,212,94,161,55,18,73,18,26},false,{{{-8,-8,7,58568,15916,236,20},{8,-16,14,38576,16159,230,26}}}},
    {{233,71,184,35,95,235,28,89,214,178,127,201,203,230,173,198,204,188,28,109,1,208,182,226,212,94,161,55,18,73,18,26},true,{{{-8,-8,7,58568,15916,236,20},{16,8,14,33880,16791,230,26}}}},
    {{94,39,245,82,158,20,52,143,192,181,53,74,113,135,66,143,239,137,83,166,48,185,224,247,47,194,245,235,230,142,73,252},false,{{{8,0,4,47660,34924,237,19},{0,-8,8,61224,36957,233,23}}}},
    {{94,39,245,82,158,20,52,143,192,181,53,74,113,135,66,143,239,137,83,166,48,185,224,247,47,194,245,235,230,142,73,252},true,{{{8,0,4,47660,34924,237,19},{0,-8,8,59672,30013,233,23}}}},
    {{212,7,50,129,222,62,77,198,171,185,235,204,23,39,215,87,18,87,138,223,96,161,10,11,137,37,74,158,186,211,128,223},false,{{{-8,8,7,58552,23588,236,20},{8,8,14,52164,46481,232,24}}}},
    {{212,7,50,129,222,62,77,198,171,185,235,204,23,39,215,87,18,87,138,223,96,161,10,11,137,37,74,158,186,211,128,223},true,{{{-8,8,7,58552,23588,236,20},{8,8,14,56068,33969,232,24}}}},
    {{74,232,111,176,29,103,101,253,149,189,162,77,189,200,109,31,53,37,194,24,143,138,52,32,227,136,159,81,142,24,184,194},false,{{{0,-8,4,42340,11672,237,19},{8,-16,11,55712,45121,230,26}}}},
    {{74,232,111,176,29,103,101,253,149,189,162,77,189,200,109,31,53,37,194,24,143,138,52,32,227,136,159,81,142,24,184,194},true,{{{0,-8,4,42340,11672,237,19},{8,-8,11,39559,5055,233,23}}}},
    {{191,200,171,223,93,144,126,51,128,192,88,207,99,104,2,232,88,242,249,81,191,115,94,52,61,236,243,5,98,93,239,164},false,{{{16,8,7,43436,9921,234,22},{24,8,14,63512,45608,225,31}}}},
    {{191,200,171,223,93,144,126,51,128,192,88,207,99,104,2,232,88,242,249,81,191,115,94,52,61,236,243,5,98,93,239,164},true,{{{16,8,7,43436,9921,234,22},{16,-24,14,62760,7849,223,33}}}},
    {{150,72,159,155,91,54,224,14,42,207,50,213,250,234,88,9,227,41,214,53,124,22,5,134,166,121,70,210,177,113,204,46},false,{{{-120,0,6,46016,40230,228,28},{0,0,7,47264,978,225,31}}}},
    {{164,233,60,161,23,255,238,104,62,248,8,102,26,207,195,165,99,254,54,169,134,22,211,103,135,190,234,135,204,103,44,235},false,{{{8,8,7,58616,1508,236,20},{-16,-480,18,48976,33128,216,40}}}},
    {{87,235,215,131,10,46,255,61,142,109,213,151,212,223,113,178,193,176,30,203,115,44,18,245,206,41,127,243,71,5,22,61},false,{{{0,-672,9,34124,14981,223,33},{-16,0,13,36336,31226,217,39}}}},
    {{203,123,161,77,164,80,233,196,191,39,21,36,62,224,49,52,55,122,59,190,151,135,175,185,110,13,127,32,115,6,63,93},false,{{{2128,8,14,35692,9794,218,38},{8,-16,21,46752,31605,211,45}}}},
    {{44,103,111,230,132,141,246,103,42,132,236,226,169,22,0,20,100,242,151,168,209,99,45,113,53,251,16,166,166,25,210,50},true,{{{0,8,4,42348,16752,237,19},{-1280,0,14,57616,22091,213,43}}}},
    {{106,230,146,74,222,18,139,209,176,168,35,116,159,149,102,84,63,99,173,142,154,26,99,201,167,65,241,16,251,230,90,125},true,{{{8,0,4,47660,8823,237,19},{5136,-8,19,40604,22726,212,44}}}}
};
}
namespace {
void stacks(){
    using namespace cpv;
    constexpr unsigned rows=64,cols=128;
    std::vector<Av1IntrabcNeighbor> grid(rows*cols,{true,false,1,1,{}});
    auto set=[&](unsigned r,unsigned c,Av1Displacement mv,unsigned w=1,unsigned h=1){
        grid[r*cols+c]={true,true,w,h,mv};
    };
    auto lookup=[&](unsigned r,unsigned c){check(r<rows&&c<cols);return grid[r*cols+c];};
    auto same=[](Av1Displacement a,Av1Displacement b){return a.row==b.row&&a.col==b.col;};
    const Av1Displacement a{0,-2560},b{-512,0},c{-1024,0},d{-512,-256};
    Av1IntrabcGeometry g{16,80,16,16,0,rows,0,cols,false,false,false,false};
    auto stack=av1_intrabc_stack(g,rows,cols,lookup);
    check(stack.count==0&&stack.nearest==0&&same(stack.entries[0].mv,{}));
    set(15,80,a);set(15,81,a);set(15,82,b);set(15,83,b);
    set(16,79,b);set(17,79,c);set(18,79,c);set(19,79,c);
    set(15,84,c);set(15,79,d);set(13,81,a);
    stack=av1_intrabc_stack(g,rows,cols,lookup);
    check(stack.count==4&&stack.nearest==3);
    // The top-ranked candidate's raw row (-1024) is clipped at
    // -MiRow*32 - (MV_BORDER + Block_Height*8) = -768.
    const Av1Displacement clipped_c{-768,0};
    check(same(stack.entries[0].mv,clipped_c)&&stack.entries[0].weight==650);
    check(same(stack.entries[1].mv,a)&&stack.entries[1].weight==648);
    check(same(stack.entries[2].mv,b)&&stack.entries[2].weight==646);
    check(same(stack.entries[3].mv,d)&&stack.entries[3].weight==4);
    check(same(av1_intrabc_predictor(g,stack.entries[0].mv,stack.entries[1].mv),clipped_c));
    // Stable ties, and an unavailable top-right point must not be considered.
    std::fill(grid.begin(),grid.end(),Av1IntrabcNeighbor{true,false,1,1,{}});
    set(15,80,a);set(16,79,b);grid[15*cols+84]={};
    stack=av1_intrabc_stack(g,rows,cols,lookup);
    check(stack.count==2&&stack.nearest==2&&same(stack.entries[0].mv,a)&&same(stack.entries[1].mv,b));
    // Far candidates may never overtake an immediate candidate.
    set(13,81,d);set(13,83,d);set(11,81,d);set(11,83,d);
    stack=av1_intrabc_stack(g,rows,cols,lookup);
    check(stack.count==3&&stack.nearest==2&&same(stack.entries[2].mv,d)&&stack.entries[2].weight==16);
    // Tile boundaries: no access outside tile, including top-left and far scans.
    g.row_start=16;g.col_start=80;
    stack=av1_intrabc_stack(g,rows,cols,[&](unsigned r,unsigned c){check(r>=16&&c>=80);return lookup(r,c);});
    check(stack.count==0);
    // Odd MI offsets in farther rows/columns, and frame-relative clamping.
    std::fill(grid.begin(),grid.end(),Av1IntrabcNeighbor{true,false,1,1,{}});
    g={17,81,8,8,0,rows,0,cols,false,false,false,false};
    set(15,81,{-16000,-16000}); // -3 adjusted to -2, no horizontal shift
    stack=av1_intrabc_stack(g,rows,cols,lookup);
    check(stack.nearest==0&&stack.count==1&&stack.entries[0].weight==4);
    check(stack.entries[0].mv.row==-736&&stack.entries[0].mv.col==-2784);
    // Unwritten scan cells are rejected, rather than guessed.
    grid[16*cols+81]={};bool rejected=false;
    try{(void)av1_intrabc_stack(g,rows,cols,lookup);}catch(const std::runtime_error&){rejected=true;}
    check(rejected);
}
}
int main(){try{
    stacks();
    for(const auto& c:cases){
        cpv::Av1RangeDecoder d(c.bytes,c.adapt);cpv::Av1IntrabcCdf bank;
        for(const auto& e:c.expected){
            auto v=cpv::read_av1_intrabc_difference(d,bank);auto s=d.state();
            check(v.row==e.row&&v.col==e.col&&s.symbols==e.symbols&&s.range==e.range&&s.value==e.value&&s.remaining==e.remaining&&s.input_bits==e.pos);
        }
        check(bank.joint[4]==(c.adapt?2:0));
    }
    cpv::Av1IntrabcGeometry g{0,80,8,8,0,64,0,128,false,true,true,true};
    check(cpv::av1_intrabc_valid(g,{0,-2560}));
    check(!cpv::av1_intrabc_valid(g,{0,-2559})&&!cpv::av1_intrabc_valid(g,{0,0}));
    auto p=cpv::av1_intrabc_predictor(g,{},{});check(p.row==0&&p.col==-2560);
    p=cpv::av1_intrabc_predictor(g,{0,-80},{-8,0});check(p.col==-80);
    p=cpv::av1_intrabc_predictor(g,{}, {-8,0});check(p.row==-8);
    g.col=64;check(!cpv::av1_intrabc_valid(g,{0,-2048}));
    g.col=0;check(!cpv::av1_intrabc_valid(g,{0,0})&&!cpv::av1_intrabc_valid(g,{0,2560}));
    g.row=16;check(cpv::av1_intrabc_valid(g,{-512,0}));
    p=cpv::av1_intrabc_predictor(g,{},{});check(p.row==-512&&p.col==0);
    g.row_start=16;check(!cpv::av1_intrabc_valid(g,{-512,0}));
    g={0,80,4,8,0,64,0,128,false,true,true,false};check(!cpv::av1_intrabc_valid(g,{0,-2560}));
    g.has_chroma=false;check(cpv::av1_intrabc_valid(g,{0,-2560}));
    g={0,96,8,8,0,64,0,128,true,false,false,false};
    p=cpv::av1_intrabc_predictor(g,{},{});check(p.col==-3072&&cpv::av1_intrabc_valid(g,p));
    p=cpv::av1_intrabc_add({-8,16},{16,-24});check(p.row==8&&p.col==-8);
    bool bad=false;try{(void)cpv::av1_intrabc_add({0,16376},{0,8});}catch(const std::runtime_error&){bad=true;}check(bad);
    bad=false;try{(void)cpv::av1_intrabc_add({0,0},{0,1});}catch(const std::runtime_error&){bad=true;}check(bad);
    std::array<std::uint8_t,16> ones;ones.fill(255);cpv::Av1RangeDecoder d(ones,false,1);cpv::Av1IntrabcCdf bank;
    bad=false;try{(void)cpv::read_av1_intrabc_difference(d,bank);}catch(const std::runtime_error&){bad=true;}check(bad);
    std::cout<<"AV1 IntraBC integer differences, persistent CDF, predictor, source bounds and spatial candidate stack PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
