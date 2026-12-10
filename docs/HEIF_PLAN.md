# P3.2 Native HEIF / HEIC — staged plan
Stable 0.0.3 (WebP) published and owner manually accepted on 2026-12-10.
No external runtime decoder, no WIC/GDI+ decoding, C++23 AMD64, immutable bounded input. ISO BMFF foundation shared later with AVIF; brands are hints, item types and configuration determine actual codec. Separate structure from HEVC pixels. References: ISO/IEC 14496-12 (https://www.iso.org/obp/ui/), ISO/IEC 23008-12 and https://nokiatech.github.io/heif/technical.html, https://www.loc.gov/preservation/digital/formats/fdd/fdd000526.shtml, ITU-T H.265. Independently implement from technical specifications; no GPL transplant. HEVC patent/licensing distribution review separate from source license; no claim of patent clearance.
| Stage | Scope |
| --- | --- |
| P3.2a.1 | BMFF checked top-level boxes, 32/64/EOF sizes, UUID, ftyp brands, meta child ranges |
| P3.2a.2 | Item identity and locations: pitm, iinf/infe, iloc, idat, extent construction and limits |
| P3.2a.3 | iprp/ipco/ipma, ispe, pixi, hvcC, color/orientation/aux properties, iref dependencies |
| P3.2a.4 | Real independently generated HEIF/HEIC container corpus and malformed qualification |
| P3.2b | Native HEVC NAL/RBSP, VPS/SPS/PPS, slice headers and supported profile review |
| P3.2c | Native HEVC entropy/CABAC, CTU/CU/TU, intra prediction, transforms, reconstruction and filters; split into measured substeps |
| P3.2d | Main/Main10 still image output, chroma/depth conversion, independent exact/tolerance-qualified pixel oracle; profile gaps explicit |
| P3.2e | Grid/derived images, alpha auxiliaries, transformations and applicable sequence scope; no unsupported claims |
| P3.2f | GUI integration and strict read-only/ACL/ADS |
| P3.2g | Final interoperability, performance, malformed and regression gates |
Sequence/inter-predicted HEVC, range extensions, ICC/HDR and unusual item constructions require separate scope review, not automatically qualified. Initial limits 256 MiB input, 65536 indexed boxes, 4096 compatible brands; size-zero permitted only at top level, meta version/flags0, one top-level ftyp/meta. Unknown boxes skipped after range checks; no nested generic recursion. No HEIF file opening enabled until pixel decoder qualifies. Reference libraries test-only.
