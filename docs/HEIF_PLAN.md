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


## P3.2a.2 — HEIF item identity / location (CI pending)

P3.2a.1 PASS [48517892481](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48517892481), qualified e24c36ee7a55860874aa8252ce52f607f4f149476cf83e56d095d48c0a7b863c; Windows/Linux41/41, BMFF48/48 exact index/brands and64/64 malformed rejected, native8 invalid/budget, TIFF3412/3412 +237 invalid, WebP previous gates including19/19 multi-partition,5/5 performance,288 dispatch +72 malformed, GUI read-only and buffered30/30, PE AMD64 0.0.3 894464 bytes six system imports PASS. Optional Pillow JPEG SKIP. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48517892481/artifacts/16391413224) · [BMFF report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48517892481/artifacts/16390918538).

P3.2a.2 adds heif_items.hpp/.cpp, still item metadata subset: pitm v0/1, iinf v0/1, infe v2/3 (16/32-bit IDs, hidden flag, type/name and MIME/URI strings), iloc v0/1/2, 0/4/8-byte offset/base/index fields and explicit4/8-byte lengths, method0 local file and method1 local idat payload, multiple ordered extents with checked sums and ranges; 4096 items/65536 extents/4096 bytes per string/256MiB aggregate referenced data; duplicate IDs/boxes/locations, missing or hidden primary rejected. No bitstream copies. Legacy infe, protected items, external references, construction method2, implicit/zero extent lengths and other widths explicitly unsupported in this subset (not necessarily malformed per standard). No decoding or GUI changes. Independent synthetic structural fixture writer40 exact IDs and ranges +64 malformed/unsupported rejects, native42nd CTest, all prior gates retained. Not a real HEIC image corpus; real files P3.2a.4. New CI pending, no local compilation yet. Spec syntax reference ISO/IEC14496-12 and https://docs.ogc.org/per/26-011.html. Next P3.2a.3 properties/references after PASS. Main stable0.0.3 unchanged.
