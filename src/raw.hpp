#pragma once
#include "bmp.hpp"
#include <array>

namespace cpv::raw {
using Matrix=std::array<double,9>;
using Triple=std::array<double,3>;
constexpr Matrix identity{1,0,0,0,1,0,0,0,1};
struct Camera {
    Matrix color[2]{identity,identity},calibration[2]{identity,identity};
    Triple neutral{},analog{1,1,1};
    double illuminant[2]{},exposure=0;
    bool matrix=false;
    // Reference-camera RGB, white-balanced, to D50 XYZ (DNG 1.2+).
    Matrix forward[2]{};
    bool has_forward=false;
};
void set_white_xy(Camera& c,double x,double y);
// Row-major, uncropped unsigned sensor raster. All offsets except the CFA
// phase and black-level repeats are absolute sensor coordinates.
struct Sensor {
    unsigned width{},height{},channels{},depth{},orientation=1;
    unsigned x{},y{},w{},h{},left{},top{},right{},bottom{};
    unsigned black_w=1,black_h=1;
    bool stacked_rgb=false;
    double emerald_gain=1;
    bool subsampled_rg=false; // Quattro red and green at even sensor positions
    bool bayer=false,directional=false,balance_edges=false;
    bool xtrans=false,super_ccd=false,double_width=false,half_pitch_x=false;
    std::array<unsigned,16> diamond{};
    std::array<unsigned,36> mosaic6{};
    std::array<unsigned,4> pattern{};
    Triple white{};
    std::vector<double> black,delta_h,delta_v;
    std::vector<std::uint16_t> samples,linear;
    std::array<std::vector<float>,3> curves;
    // DNG OpcodeList2 works in active-area coordinates on normalized
    // samples, before interpolation. Keep the position of each existing
    // map/curve so that clamping occurs in the original operation order.
    struct AxisCorrection {
        unsigned top,left,bottom,right,plane,planes,rows,cols;
        bool column,scale;
        std::vector<float> values;
        bool lookup=false;
    };
    std::vector<AxisCorrection> axis;
    // DNG OpcodeList3 uses active-area coordinates after interpolation.
    // Preserve the positions of GainMap and Warp in this instruction list.
    struct GainMap{
        unsigned left{},top{},right{},bottom{};
        unsigned width{},height{};
        double scale_x{},scale_y{},origin_x{},origin_y{};
        std::vector<float> gains;
        unsigned first{},planes{3},channels{3},rows{1},cols{1};
    };
    struct ColourCorrection {
        AxisCorrection area;
        std::vector<double> polynomial;
        GainMap gain{};
        bool vignette=false;
    };
    std::vector<ColourCorrection> colour;
    unsigned gain_position{},warp_position{};
    bool ordered_radial=false;
    std::array<unsigned,4> correction_split{};
    bool spatial() const noexcept{return has_gains||!axis.empty()||!colour.empty();}
    std::array<GainMap,4> gain_maps;
    bool has_gains=false,shared_gain=false;
    bool fix_constant=false,warp=false,gain_after_warp=false,fisheye=false;
    unsigned bad_sample{};
    std::vector<unsigned> bad_sites;
    // OpcodeList1 addresses stored sensor samples, including masked pixels.
    struct SampleMap {
        unsigned top,left,bottom,right,plane,planes,rows,cols;
        std::vector<std::uint16_t> values;
    };
    std::vector<SampleMap> sample_maps;
    unsigned before_repair{};
    std::array<std::array<double,6>,3> distortion{};
    double warp_x{},warp_y{};
    GainMap rgb_gain;
    // DNG 1.6/1.7 profile tables are sampled in linear RIMM after
    // camera calibration. These are distinct from OpcodeList gain maps.
    struct Profile {
        unsigned width{},height{},levels{};
        double x0{},y0{},dx{},dy{};
        std::array<float,5> weights{};
        float gamma=1;
        std::vector<float> gains,tone;
    } profile;
    // DNG FixVignetteRadial, applied in linear light after demosaicing.
    std::array<double,5> radial{};
    double center_x{},center_y{},inverse_radius2{};
    Camera camera;
    // An FP24 DNG has a 17-bit significand. Retain every sample in
    // binary32 until black subtraction and white normalization.
    std::vector<float> floating;
};
// Four in-file Pentax exposures on the same RGGB grid. The first
// exposure supplies the crop, camera calibration and motion fallback.
void combine_pentax(Sensor&,const std::array<std::vector<std::uint16_t>,4>&);
Image render(const Sensor& sensor,const Image* guide=nullptr);
Image render_dng_thumbnail(const Sensor&,unsigned edge,unsigned rows_out=0);
Image render_bayer_thumbnail(const Sensor&,unsigned edge);
Image render_rggb_thumbnail(const Sensor& sensor);
Sensor unpack_dng(std::span<const std::uint8_t> bytes);
}
