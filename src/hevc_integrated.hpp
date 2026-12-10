#pragma once
#include "hevc_levels.hpp"
namespace cpv {
struct HevcIntegratedConfig {
    HevcFirstCtuConfig ctu;
    HevcTransformConfig transform;
    unsigned qp_delta_depth{};
    bool sign_hiding{},expect_end{};
};
struct HevcIntegratedTu {
    HevcTu syntax;
    unsigned qg_x{},qg_y{},luma_mode{},chroma_mode{};
    std::array<std::optional<HevcResidual>,3> residual;
};
struct HevcIntegratedCu {
    HevcIntraCu syntax;
    std::vector<HevcIntegratedTu> tus;
};
struct HevcIntegratedCtu {
    HevcFirstCtu prefix;
    std::vector<HevcIntegratedCu> cus;
    unsigned qg_count{},qp_reads{},coded_blocks{},nonzero{};
    std::size_t bits{};
    bool end_slice{};
};
std::array<unsigned,2> hevc_qg_origin(unsigned x,unsigned y,unsigned ctb_log2,unsigned qp_delta_depth,unsigned min_cb_log2);
HevcIntegratedCtu read_hevc_integrated_first_ctu(HevcCabac& a,int qp,const HevcIntegratedConfig& cfg);
HevcIntegratedCtu inspect_hevc_integrated_first_ctu(const HevcPicture& picture);
}
