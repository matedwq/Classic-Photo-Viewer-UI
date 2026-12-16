#pragma once
// Approved normal toolbar study in 386 x 64 design units.
// The mirrored controls share their paths. Paint values above RGB name gradients.
#include <cstdint>
namespace cpv::artwork {
using Paint=std::uint32_t;
enum : Paint { none=0x1000000, glyph,metal,edge,sphere,gloss,photo,sky };
struct Stop { double offset; Paint rgb; };
struct Gradient {
    Paint id;
    const Stop* stops;
    unsigned count;
    double cx=0,cy=0,radius=0; // radius 0 selects a vertical gradient
};
enum Op { move, line, horizontal, vertical, quad, cubic, arc, close, circle, roundRect, relativeArc };
struct Step { Op op; double args[7]{}; };
struct Shape {
    const Step* path;
    unsigned count;
    Paint fill,stroke;
    double width,opacity;
    bool evenOdd,roundJoin;
    int mirror; // nonzero selects mirror - x
};
inline constexpr unsigned width=386, height=64;
inline constexpr Stop glyphStops[]={{0,0x168eed},{.43,0x0759bc},{1,0x26318e}};
inline constexpr Stop metalStops[]={{0,0xf5fbff},{.42,0xc2d2dc},{.47,0xa7a9aa},{1,0xf4f5f6}};
inline constexpr Stop edgeStops[]={{0,0x898e95},{1,0x383842}};
inline constexpr Stop sphereStops[]={{0,0xd8faff},{.24,0x31c6ff},{.57,0x104cb8},{.89,0x000f83},{1,0x253ca2}};
inline constexpr Stop glossStops[]={{0,0xfbfeff},{.42,0x97a7e5},{1,0x3a50bc}};
inline constexpr Stop photoStops[]={{0,0xffffff},{.5,0xffffff},{1,0xb9b7b3}};
inline constexpr Stop skyStops[]={{0,0x74baff},{.7,0xe6faff},{1,0xccdbe5}};
inline constexpr Gradient gradients[]={
    {glyph,glyphStops,3},
    {metal,metalStops,4},
    {edge,edgeStops,2},
    {sphere,sphereStops,5,.48,1.05,.9},
    {gloss,glossStops,3},
    {photo,photoStops,3},
    {sky,skyStops,3}
};
inline constexpr Step backPath[]={
    {move,{21,12.5}},
    {horizontal,{178.5}},
    {arc,{30.5,30.5,0,0,1,224.5,12.5}},
    {horizontal,{365.5}},
    {arc,{19,19,0,0,1,365.5,50.5}},
    {horizontal,{224.5}},
    {arc,{30.5,30.5,0,0,1,178.5,50.5}},
    {horizontal,{21}},
    {arc,{19,19,0,0,1,21,12.5}},
    {close}
};
inline constexpr Step dividerPath[]={
    {move,{104.5,20}},
    {vertical,{44}},
    {move,{298.5,20}},
    {vertical,{44}}
};
inline constexpr Step highlightPath[]={
    {move,{105.5,20}},
    {vertical,{44}},
    {move,{299.5,20}},
    {vertical,{44}}
};
inline constexpr Step zoomPath[]={
    {move,{31,34.8}},
    {line,{27,38.8}},
    {quad,{25.8,40,27.4,41.5}},
    {quad,{28.7,43,30,41.6}},
    {line,{34.2,37.6}},
    {arc,{9,9,0,1,0,31,34.8}},
    {close},
    {move,{32.7,30}},
    {relativeArc,{5.8,5.8,0,1,0,11.6,0}},
    {relativeArc,{5.8,5.8,0,1,0,-11.6,0}},
    {move,{37.5,26.3}},
    {horizontal,{39.6}},
    {vertical,{29}},
    {horizontal,{42.3}},
    {vertical,{31}},
    {horizontal,{39.6}},
    {vertical,{33.7}},
    {horizontal,{37.5}},
    {vertical,{31}},
    {horizontal,{35}},
    {vertical,{29}},
    {horizontal,{37.5}},
    {close}
};
inline constexpr Step dropdownPath[]={
    {move,{51.4,29.7}},
    {horizontal,{61.3}},
    {line,{56.4,35.6}},
    {close}
};
inline constexpr Step fitPath[]={
    {move,{73,23.8}},
    {horizontal,{79}},
    {line,{73,29.8}},
    {close},
    {move,{91,23.8}},
    {vertical,{29.8}},
    {line,{85,23.8}},
    {close},
    {move,{73,40.2}},
    {vertical,{34.2}},
    {line,{79,40.2}},
    {close},
    {move,{91,40.2}},
    {horizontal,{85}},
    {line,{91,34.2}},
    {close},
    {move,{76.5,27.7}},
    {horizontal,{87.5}},
    {vertical,{36.3}},
    {horizontal,{76.5}},
    {close},
    {move,{79.2,30}},
    {vertical,{34}},
    {horizontal,{84.8}},
    {vertical,{30}},
    {close}
};
inline constexpr Step rotatePath[]={
    {move,{318,20}},
    {line,{318,24.4}},
    {cubic,{328,24.4,331.5,34.4,324.9,39.7}},
    {cubic,{320.8,43,314.4,41.5,311.3,36}},
    {line,{314.6,34.2}},
    {cubic,{316.2,37.4,319.9,38.7,322.5,36.7}},
    {cubic,{326,34.1,324.9,28.1,318,28.1}},
    {line,{318,32}},
    {line,{310,26}},
    {close}
};
inline constexpr Step buttonPath[]={
    {move,{116,16.5}},
    {horizontal,{173.5}},
    {quad,{165.5,31.5,173.5,46.5}},
    {horizontal,{116}},
    {quad,{111,44,110.4,32}},
    {quad,{110.4,21,116,16.5}},
    {close}
};
inline constexpr Step lipPath[]={
    {move,{116.3,17.5}},
    {horizontal,{171.8}},
    {move,{116.3,45.4}},
    {horizontal,{171.8}}
};
inline constexpr Step arrowPath[]={
    {move,{133,26.7}},
    {quad,{133,24.7,135,24.7}},
    {quad,{137,24.7,137,26.7}},
    {vertical,{36.4}},
    {quad,{137,38.3,135,38.3}},
    {quad,{133,38.3,133,36.4}},
    {close},
    {move,{139.5,29.9}},
    {line,{147.8,25}},
    {quad,{150.1,24,150.1,26.8}},
    {vertical,{36.3}},
    {quad,{150.1,39,147.8,38}},
    {line,{139.5,33}},
    {quad,{137,31.5,139.5,29.9}},
    {close}
};
inline constexpr Step shadowPath[]={
    {circle,{201.5,32.5,25.6}}
};
inline constexpr Step orbPath[]={
    {circle,{201.5,32.5,25}}
};
inline constexpr Step reflectionPath[]={
    {move,{177.3,30.1}},
    {arc,{24.4,24.4,0,0,1,225.7,30.1}},
    {quad,{225.5,33.3,221,31.9}},
    {quad,{201,26.7,182,31.9}},
    {quad,{177.7,33.1,177.3,30.1}},
    {close}
};
inline constexpr Step shinePath[]={
    {move,{180,43}},
    {quad,{187,56,201.5,56}},
    {quad,{216,56,223,43}},
    {quad,{216,57,201.5,57}},
    {quad,{187,57,180,43}},
    {close}
};
inline constexpr Step frameShadowPath[]={
    {roundRect,{187,21.7,29,24.6,2.8}}
};
inline constexpr Step framePath[]={
    {roundRect,{188,21,27,24,1.9}}
};
inline constexpr Step blueSkyPath[]={
    {move,{192,26.4}},
    {horizontal,{211.2}},
    {vertical,{40.4}},
    {horizontal,{192}},
    {close}
};
inline constexpr Step cloudPath[]={
    {move,{193,31}},
    {quad,{194,29,195,30}},
    {quad,{196,27,199,31}},
    {move,{201,29}},
    {quad,{203,25,206,29}},
    {quad,{210,28,210,30}},
    {close}
};
inline constexpr Step hillsPath[]={
    {move,{192,31}},
    {line,{195,32}},
    {line,{197,31}},
    {line,{202,35}},
    {line,{205,34}},
    {line,{211,36}},
    {vertical,{38}},
    {horizontal,{192}},
    {close}
};
inline constexpr Step bankPath[]={
    {move,{192,33}},
    {line,{198,35}},
    {line,{205,36}},
    {line,{211,37}},
    {horizontal,{192}},
    {close}
};
inline constexpr Step waterPath[]={
    {move,{192,37}},
    {horizontal,{211}},
    {vertical,{40}},
    {horizontal,{192}},
    {close}
};
inline constexpr Step borderPath[]={
    {move,{192,40}},
    {vertical,{26.4}},
    {horizontal,{211.5}},
    {vertical,{40}},
    {close}
};
inline constexpr Shape shapes[]={
    {backPath,10,0xe9edf0,0x9d9ea3,1,1,false,false,0},
    {dividerPath,4,none,0x9a9ca2,1,1,false,false,0},
    {highlightPath,4,none,0xffffff,1,1,false,false,0},
    {zoomPath,23,glyph,0xffffff,.48,1,true,true,0},
    {dropdownPath,4,glyph,0xffffff,.48,1,false,true,0},
    {fitPath,26,glyph,0xffffff,.48,1,true,true,0},
    {rotatePath,10,glyph,0xffffff,.48,1,false,true,0},
    {rotatePath,10,glyph,0xffffff,.48,1,false,true,669},
    {buttonPath,7,metal,edge,.95,1,false,false,0},
    {lipPath,4,none,0xffffff,.7,1,false,false,0},
    {arrowPath,15,glyph,0xffffff,.55,1,false,false,0},
    {buttonPath,7,metal,edge,.95,1,false,false,403},
    {lipPath,4,none,0xffffff,.7,1,false,false,403},
    {arrowPath,15,glyph,0xffffff,.55,1,false,false,403},
    {shadowPath,1,0x647393,none,0,.35,false,false,0},
    {orbPath,1,sphere,0x132f93,1.1,1,false,false,0},
    {reflectionPath,6,gloss,none,0,1,false,false,0},
    {shinePath,6,0xcdf8ff,none,0,1,false,false,0},
    {frameShadowPath,1,0x000931,none,0,.36,false,false,0},
    {framePath,1,photo,0x67768a,.6,1,false,false,0},
    {blueSkyPath,5,sky,none,0,1,false,false,0},
    {cloudPath,7,0xffffff,none,0,.85,false,false,0},
    {hillsPath,9,0x43876e,none,0,1,false,false,0},
    {bankPath,6,0x225838,none,0,1,false,false,0},
    {waterPath,5,0x5297c1,none,0,1,false,false,0},
    {borderPath,5,none,0x67788d,.9,1,false,false,0}
};
} // namespace cpv::artwork
