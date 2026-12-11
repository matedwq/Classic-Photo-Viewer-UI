# Classic Photo Viewer — CURRENT STATE

Updated 2026-12-11. This is the canonical resume checkpoint for a new chat. Read this file, then inspect branch HEAD and latest GitHub Actions; the CI status below is at commit creation, not live.

**Owner instruction (2026-12-11): GitHub is the sole canonical project state.** Completed chats may be deleted at any time. Never depend on previous conversations, memory, or prior assistant messages to determine project status. On every new task read this checkpoint and HANDOFF.md, inspect the actual working branch HEAD, latest Actions jobs/logs/artifacts, and use the repository's documented requirements. In each implementation or repair commit update CURRENT_STATE.md, HANDOFF.md, STATUS.md, HISTORY.md and the relevant phase plan: confirmed prior commit/run and artifact links, measured results including skips/coverage gaps, changes, explicit decisions and constraints, current stage/CI pending, mandatory gates, next stage and release conditions. Store reproducible evidence in GitHub/runner artifacts, not in chat. Do not confuse CI pending or an identity-only comparison with full qualification. If repository access is unavailable, report the blocker instead of guessing.

## Current stage

**P3.2e.3a — Independent full-container HEIF discovery and exact direct baseline — implemented, CI pending.**
Development branch: [P1_native_ui_bmp](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/P1_native_ui_bmp).
[GitHub Actions](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions) — inspect current HEAD push run.

P3.2e.2b.1 PASS [#154 / 48730584495](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48730584495), qualified 76acbecdab4584b05846571115bc09156b5f9ac796b50b4263a501c517bc9f64. Windows job149798658384 and Linux job149798657981 both75/75 CTests; Grid graph11 malformed/5 unsupported rejected, ordered repeated tiles. Real flat grid12/12 positive,52/52 negative,386220 exact pixels,6042 seam-sensitive bytes (difference between global and independent tile RGB conversion). Direct72/72 positive/192/192 negative/292800 exact pixels, raster512/512/230148 bytes, BGRA140/140/1709648 pixels zero differences, TIFF3412+237 malformed, GUI30/30, PE AMD64 0.0.3 894464 bytes six imports. Optional Pillow JPEG and original-window comparison SKIP. [Qualified EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48730584495/artifacts/16495005170) · [Grid report and fixtures](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48730584495/artifacts/16494073933).

P3.2e.2b.2 — Native HEIF auxiliary alpha graph and straight opacity composition (previous implementation, now PASS). New heif_alpha module and unified internal decode_heif_image[_primary] entry point for direct hvc1 and flat Grid masters, opaque or with direct/flat Grid auxiliary. Resolve exactly one incoming auxl with recognized alpha auxC URNs urn:mpeg:hevc:2015:auxid:1 and urn:mpeg:mpegB:cicp:systems:auxiliary:alpha, empty subtype. Reject missing/duplicate auxC, multiple alpha edges, outgoing master auxl, missing source, chains/cycles, shared targets, unknown auxiliary type/subtype and premultiplied relationship rather than silently discarding transparency. Conservative first scope: no alpha-local transforms or alpha resampling; exact pre-transform master/alpha ispe match; mono 8/10-bit auxiliary only; hidden auxiliary permitted. No graph recursion. After validating the specific edge, project ONLY that auxl and its auxC association out of a private bounded metadata copy; existing direct/grid dependency checks still reject other relevant dependencies and tile aux/prem links. Original file immutable. Grid samples extraction refactored to share native plane assembly; opacity mode requires mono and bypasses color matrix/range conversion, preserving raw alpha values. Direct opacity similarly reconstructed from raw visible luma, independent of color VUI. Master color YUV released before opacity decode; opacity converted full range to A8 with existing exact rounding; RGB retained; master ordered clap/irot/imir applied to combined straight BGRA. Existing per-layer budgets retained (not global RSS cap). New76th CTest checks both URNs and opaque case,8 malformed/6 unsupported. Test fixture packaging preserves actual independently qualified x265 color NALs from SAO corpus and mono auxiliary NALs from libheif base corpus (8/10-bit); existing item/property probes identify source extents, FFmpeg independently decodes reference samples; Python independent plane assembly, exact Fraction H.273 BGRA and full-range alpha rounding. 24 positive containers across all four color/alpha depth pairs, both URNs, direct/direct, direct/grid, grid/direct, grid/grid, opaque direct/grid, rotation and odd edge clipping;44 negative including malformed auxl/auxC, prem, subtype, geometry, nonmono and auxiliary transform; require exact BGRA, nonconstant nonopaque pixels, immutable inputs. Mixed direct/grid tests use single-tile grid matching direct 64x64 geometry, real two-by-two grid/grid uses odd 125x127 output. All old gates preserved unchanged. No local full build or new CI PASS; source packaging/oracle sample extraction uses existing native structural probes, not independent full HEIF decode; P3.2e.3 requires independent full-container decoder and real derived/alpha/orientation fixtures. Initial supported straight-alpha subset only: nested derived graphs, unknown auxiliaries, alpha-local transforms, differing dimensions, premultiplied alpha, HDR/ICC and broader HEVC syntax remain explicit scope limitations. Next .3 independent libheif derived/alpha/orientation qualification; investigate scope and actual alpha geometry on real libheif outputs, retain real DST4 and varying QP qualification before release. No GUI/production dispatch yet, Main0.0.3 unchanged, all production own C++23 and P3.2h before0.0.4 RC.

P3.2e.2b.2 PASS [Actions 48732784238](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48732784238), qualified 752b0b7b19935abdfbd94f0633a7cca248f74f40cdbafd42fb7134793752f47b. Windows job149805872802 and Linux job149805873320 both76/76 CTests; Alpha24/24 positive,44/44 negative,192536 exact BGRA pixels,112604 nonopaque pixels,4 depth pairs. Grid12/12 positive,52/52 negative,386220 exact pixels,6042 seam-sensitive bytes; Direct72/72 positive,192/192 negative,292800 exact pixels. PE AMD64 0.0.3 894464 bytes six imports. Optional Pillow JPEG and original-window comparison SKIP; all mandatory existing steps success. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48732784238/artifacts/16495786692) · [Alpha report and fixtures](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48732784238/artifacts/16496086370).

Split P3.2e.3 into .3a discovery and .3b resolution/full qualification; no production changes in .3a. A standalone test-only libheif/libde265 oracle reads the complete primary HEIC (no native item/NAL extraction), decodes transformed RGBA plus separate untransformed native-depth YCbCr/alpha planes; reuses pinned local test SDK. New Python qualification runs 156 cases: 48 actual libheif encoder originals, 24 known-colour direct originals, 48 ordered transformed direct cases, 12 flat grids and 24 alpha/opaque cases; records SHA-256, decoder failures, dimensions, exact alpha/RGB statistics, raw planes and exact established H.273 colour policy for the 24 known-colour direct cases. Requires every input immutable, complete reporting, successful independent decode with matching geometry in each category and exact BGRA for all 24 known-colour direct cases using libheif full-container samples; differing RGB interpolation is not automatically a native defect or a tolerance-based PASS. PASS_DISCOVERY is explicitly not full .3 qualification. Unsupported or discrepant real files, alpha geometry, grid and orientation differences must be individually resolved or documented as genuine scope exclusions with strict negative tests in .3b; compare raw samples and independent transform semantics, add independently generated derived/oriented files if available, and retain real DST4 and variable QP gates before release. Existing 76 CTests and all preceding gates unchanged. No new CI results or local full build yet; no runtime dependencies, GUI dispatch or main changes. P3.2f/g then mandatory P3.2h before 0.0.4 RC.

## Roadmap

| Stage | Status |
|---|---|
| P3.2a BMFF/HEIF | PASS for direct hvc1 qualified subset |
| P3.2b.1 NAL/RBSP | PASS |
| P3.2b.2.1–2.3 VPS/SPS/VUI | PASS for supported syntax |
| P3.2b.3 PPS | PASS |
| P3.2b.4.1 IDR slice headers | PASS |
| P3.2b.4.2 Picture linkage | PASS |
| P3.2b.5 Bitstream qualification | PASS (initial IDR scope) |
| P3.2c.1 CABAC arithmetic engine | PASS |
| P3.2c.2 First CTU prefix | PASS |
| P3.2c.3 CU quadtree / intra leaf | PASS |
| P3.2c.4 Transform tree / CBF / QP delta | PASS |
| P3.2c.5 Last coefficient / scan | PASS |
| P3.2c.6 Significant groups / coefficient flags | PASS |
| P3.2c.7 Coefficient levels / signs / R1 | PASS |
| P3.2c.8a Integrated first CTU / QG / R1 | PASS |
| P3.2c.8b Multi-CTU / slice traversal / R1 | PASS |
| P3.2c.8c Independent quantized coefficient trace | PASS |
| P3.2c.9a QP prediction / inverse quantization | PASS |
| P3.2c.9b Independent effective QP qualification | PASS |
| P3.2c.10 Integer inverse DCT/DST | PASS for real DCT and analytic DST |
| P3.2c.10b Independent transform basis/stress qualification | PASS |
| P3.2c.11a Native prepared-reference intra prediction / R1 | PASS |
| P3.2c.11b Reference substitution / smoothing | PASS |
| P3.2c.12a Native pre-filter pixel reconstruction | PASS |
| P3.2c.12b.1 Native deblocking kernels | PASS |
| P3.2c.12b.2a Native boundary eligibility and QP thresholds | PASS |
| P3.2c.12b.2b Native picture deblocking integration | CI PASS; real filter inactive |
| P3.2c.12b.2c Active lossy picture deblock qualification | FAIL: encoder QP/profile |
| P3.2c.12b.2c-R1 Correct lossy CQP/profile fixtures | FAIL: libheif Main10 generation |
| P3.2c.12b.2c-R2 Direct x265 Main10 / active deblocking | PASS |
| P3.2c.12c.1 Native SAO BO/EO kernels | PASS |
| P3.2c.12c.2 Picture SAO / CTU integration | PASS |
| P3.2c Native HEVC CABAC/CTU/CU/TU/intra/filter reconstruction | PASS for qualified initial subset |
| P3.2d.1 Visible YUV / SPS conformance crop | PASS |
| P3.2d.2 Native chroma/range/matrix conversion / BGRA | FAIL: test probe build |
| P3.2d.2-R1 Fix colour probe build / BGRA | PASS |
| P3.2d Main/Main10 visible pixels & BGRA | PASS for qualified initial subset |
| P3.2e.1 Raster grid/alpha/crop/orientation primitives | PASS |
| P3.2e.2a Selected direct item properties and transforms | PASS |
| P3.2e.2b.1 Flat Grid graph / native YUV assembly | PASS |
| P3.2e.2b.2 Auxiliary alpha graph / straight opacity composition | PASS |
| P3.2e.3a Full-container discovery / exact direct baseline | Current — CI pending |
| P3.2e.3b Resolve discrepancies / full derived/alpha/orientation qualification | Pending |
| P3.2f GUI/strict read-only | Pending |
| P3.2g Final qualification/performance/regressions | Pending |
| P3.2h.1 Streaming file checksums | Pending — required before RC |
| P3.2h.2 Common image properties | Pending — required before RC |
| P3.2h.3 Classic-style context menu/dialogs and read-only qualification | Pending — required before RC |
| 0.0.4 RC, clean main, stable release | Owner-approved after FULL P3.2 AND P3.2h |
| P3.3 AVIF, P3.4 JPEG XL, P4 RAW/additional, P5 performance, P6 metadata/color/HDR, P7 Windows integration | Pending |

## Owner requirement — P3.2h before 0.0.4 RC (2026-12-11)

After completing P3.2e–g HEIF/HEIC qualification, and BEFORE preparing version 0.0.4 RC, implement and qualify P3.2h — Image Checksums and Properties. Owner requested a right-click context menu in the photo display area with exactly two commands: **Checksums** and **Properties**. Both dialogs must follow the existing Classic Photo Viewer UI style (including the About dialog); English labels, native Win32, no change to the classic main layout. Required functionality applies to ALL supported image formats, not only HEIC. See [IMAGE_INSPECTION_PLAN.md](IMAGE_INSPECTION_PLAN.md) for mandatory scope and acceptance criteria.

Release order is now P3.2e → P3.2f → P3.2g → P3.2h.1–h.3 → 0.0.4 RC → clean main / 0.0.4 Stable → P3.3 AVIF. This is a mandatory additional release gate, superseding the earlier instruction to start RC immediately after P3.2g. Existing codec, read-only, performance, packaging and rights gates remain unchanged. This documentation-only decision does not implement the features or interrupt the current P3.2e.1 qualification. At inspection, source revision cd0ca882fb56b1845e529aac2f81f38d562e46798a71872e3206376c7e8a9725, [Actions #152](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48725137943) in progress; no new PASS claimed. Main 0.0.3 remains unchanged.

## Owner clarification — Properties metadata and missing fields (2026-12-11)

P3.2h.2 / P3.2h.3: Camera information must include all available, safely decoded meaningful camera/capture metadata, including original capture date/time, subsecond precision and explicit time-zone offset when present, body/lens data, exposure settings, flash/white balance, GPS and supported vendor-specific data. Image information must include file creation/last-modified dates and other available meaningful image timestamps/characteristics; distinguish filesystem timestamps from embedded capture/digitization dates. Do not substitute missing timestamps or guess metadata. Omit any absent, malformed, unsupported or nonapplicable property row entirely; no "Not available", dashes or empty rows, and hide entire empty sections. Keep valid zero/false/negative values. Copy All contains displayed values only. Both dialogs retain existing Classic Photo Viewer/About styling and English labels, with scrolling for extensive metadata. Native bounded read-only parsers, no network lookups or metadata edits. The updated [IMAGE_INSPECTION_PLAN.md](IMAGE_INSPECTION_PLAN.md) defines fields and acceptance tests; this owner clarification supersedes the earlier placeholder policy. Mandatory before 0.0.4 RC; P3.2e–g order unchanged. This commit updates documentation only, not implementation or test results.

## Owner clarification — Properties order and strictly own C++ (2026-12-11)

P3.2h: keep the original overview first, section order File information → Image information → Camera information. File name, IEC size, exact bytes, format, codec first in File information. Resolution, megapixels, aspect ratio, bit depth, color model, chroma subsampling, compression, alpha and color profile first in Image information; additional fields next, all image/file dates last. Manufacturer, model, ISO, exposure time, aperture and focal length first in Camera information; additional camera/lens/capture/GPS fields next, capture date and all other camera timestamps last. Missing rows/sections omitted and relative order preserved; no duplicate semantic fields. Copy All uses visible order. Owner explicitly requires ALL production functionality in own C++23, including checksum algorithms, EXIF/TIFF/GPS/MakerNote and other metadata parsing, field formatting, dialog logic and native GUI. No copied third-party implementations, runtime libraries (including OpenSSL), OS crypto/hash or metadata/codec engines, external executables or scripting runtimes. C++ standard library/static CRT and native Win32 APIs for OS services (read-only file I/O, timestamps, GUI, clipboard, threading) permitted; independent tools and Python only for development/test oracles, never shipped or called by production. Retain mandatory P3.2h before RC, classic style, English UI and strict read-only. See [IMAGE_INSPECTION_PLAN.md](IMAGE_INSPECTION_PLAN.md).

## Architecture and release rules

Windows AMD64 C++23 Portable single EXE, static CRT, native decoding, Win32/GDI UI; no WIC/GDI+ or third-party runtime codecs. External libheif/x265/libde265 et al are independent test-only oracles. Linux portable-codec and Windows self-hosted runners. Source read-only, no modification/export/sidecars. Original Windows classic appearance; captured graphics stay out of repository, public redistribution rights unresolved. MIT author matedwq, BSD notices where applicable. HEVC patent/licensing review separate. Keep private visibility, do not silently change appearance or claim rights clearance.

Stable [0.0.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.3) already published and owner accepted. Main production-only commit 6be34b856d3c4c1b508a40219fef53bbff5122bfdd28ac6171ecaf85b0b3edab. Do not alter main until full P3.2 and P3.2h qualification. Owner instructions 2026-12-10 and 2026-12-11: after P3.2a–g and mandatory P3.2h Checksums/Properties finish, version0.0.4, qualify RC, clean production sources/build metadata/license/README only in main; no development tests/tools/docs/workflows/artifacts; keep working branch. Verify clean main build and publish exact qualified EXE with hash, applicable notices, About version/AMD64/author/license and initially unselected license text. No public distribution without rights review. Publish stable before AVIF. All codecs Portable first, then optimized Explorer thumbnail handler/installer, no system DLL replacement.

## Known limitations / next actions

HEIF/HEVC is NOT yet enabled in production viewer. Final coded-plane reconstruction, deblocking and SAO qualified for initial subset; visible crop and native BGRA qualified for initial subset; raster primitives, direct item integration and flat Grid graph qualified; auxiliary alpha graph PASS, no production dispatch yet. Current subset direct hvc1, independent IDR I, single layer/temporal zero. Grid/alpha composition, camera corpus, odd sizes, transforms, profile coverage, HRD, CRA/non-IDR, dependent/inter slices, scaling matrix expansion, actual tile/WPP/CABAC syntax integration, ICC/HDR color management and Range Extension execution not yet implemented or qualified. Straight alpha composition PASS for selected direct/flat-grid graphs; independent full-container discovery CI pending. Explicitly distinguish valid-but-unsupported from corrupt syntax. Do not count structural PASS as decoded-image PASS. For each next turn: verify HEAD and CI job logs/artifacts, fix failure or implement next stage, update this file and detailed docs in same commit, push and report actual run/last successful EXE. 

Detailed [HEIF_PLAN.md](HEIF_PLAN.md), [HANDOFF.md](HANDOFF.md), [PROJECT_PLAN.md](PROJECT_PLAN.md), [DEVELOPMENT_STAGES.md](DEVELOPMENT_STAGES.md), [STATUS.md](STATUS.md), [HISTORY.md](HISTORY.md).
