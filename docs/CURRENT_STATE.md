# Classic Photo Viewer — CURRENT STATE

Updated 2026-12-11. This is the canonical resume checkpoint for a new chat. Read this file, then inspect branch HEAD and latest GitHub Actions; the CI status below is at commit creation, not live.

**Owner instruction (2026-12-11): GitHub is the sole canonical project state.** Completed chats may be deleted at any time. Never depend on previous conversations, memory, or prior assistant messages to determine project status. On every new task read this checkpoint and HANDOFF.md, inspect the actual working branch HEAD, latest Actions jobs/logs/artifacts, and use the repository's documented requirements. In each implementation or repair commit update CURRENT_STATE.md, HANDOFF.md, STATUS.md, HISTORY.md and the relevant phase plan: confirmed prior commit/run and artifact links, measured results including skips/coverage gaps, changes, explicit decisions and constraints, current stage/CI pending, mandatory gates, next stage and release conditions. Store reproducible evidence in GitHub/runner artifacts, not in chat. Do not confuse CI pending or an identity-only comparison with full qualification. If repository access is unavailable, report the blocker instead of guessing.

## Current stage

**P3.2e.1 — Native HEIF raster composition and orientation primitives — implemented, CI pending.**
Development branch: [P1_native_ui_bmp](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/P1_native_ui_bmp).
[GitHub Actions](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions) — inspect current HEAD push run.

P3.2d.2-R1 PASS [#151 / 48723246157](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48723246157), qualified 6500fe39448b72f5fc0cce2fa5a308034e6d46e58e9d6ad6644eaae19b65cd72. Windows job149774515340 and Linux job149774515784 both72/72 CTests;120 analytical color cases,10 invalid rejected; exact Fraction vectors480/480/47520 bytes/120 configurations. End-to-end BGRA140/140 qualified items/1709648 pixels/6838592 bytes,zero rounding differences,zero failures,24 existing scope deferrals. Base24/290816 pixels,extended24/753280,deblock24/196608,SAO36/294912,crop8/69440,color24/104592. Exact VUI metadata coverage: matrices1/6/9,both ranges,all6 chroma locations at each depth. Prior visible116/116/2146560 exact,TIFF3412+237 malformed,GUI30/30,PE AMD64 0.0.3 894464 bytes six imports. Optional Pillow JPEG and original-window comparison SKIP. [Qualified EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48723246157/artifacts/16491482922) · [BGRA report/corpus](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48723246157/artifacts/16491072617) · [Exact color vectors](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48723246157/artifacts/16491583544). Close P3.2d for qualified initial subset. Reference is independent FFmpeg visible samples + H.273 equations, not libswscale bit-equivalence or ICC/HDR color management.

P3.2e.1 — Native HEIF raster composition and orientation primitives (CI pending). Split P3.2e into independently qualified raster operations (.1), selected-item properties/color resolution and graph integration (.2 onward), then actual encoded derived/alpha/orientation corpus and malformed/dependency qualification. New heif_raster.hpp/.cpp: parse grid v0 with 16/32-bit output dimensions, reserved flags/trailing bytes rejected, max4096 tiles, dimension30000 and256MiB per-raster/aggregate tile limits. Equal tile geometry, row-major order, right/bottom clipping with strict coverage; no graph traversal yet. Integral clap extent/origin computed using signed rational offsets and 64-bit checked bounds; nonintegral aperture explicitly unsupported, crop compacted in owned buffer. Irot0/90/180/270 counterclockwise, imir encoded0 top-bottom and1 left-right, all BGRA channels preserved; orientation semantics cross-checked against pinned libheif v1.17.6 box.cc and pixelimage.cc, not copied code. Raw auxiliary opacity 8/10-bit full-range to 8-bit alpha with round-to-nearest; RGB untouched, validate all samples before modification. Straight-alpha only; premultiplied relationship must be rejected or explicitly resolved at integration. New73rd CTest:10 geometry anchors,1280 exhaustive opacity samples,18 malformed inputs rejected. Independent Python row/column model512 vectors:128 ordered orientation,128 integral clap,64 grid16+64 grid32,64 alpha8+64 alpha10; exact dimensions and BGRA bytes,zero mismatches. Prior72 CTests and all real HEIC BGRA and earlier gates retained. No full local compile or new CI result yet. These are synthetic raster tests, not actual derived-container decode claims. Next P3.2e.2 selected item decoding, essential-property policy, ispe/pixi consistency, nclx vs VUI reconciliation, apply transforms in association order, grid dimg dependency traversal with cycles/budget checks and auxl alpha handling; may split by integration scope. Explicitly handle valid unsupported ICC/HDR, fractional clap, premultiplied alpha, overlay/identity/sequence, unsupported HEVC scope without silent incorrect output. Real encoded corpus and independent oracle mandatory before GUI/dispatch. Remaining DST4 and intra-picture variable QP coverage before final release. Main0.0.3 unchanged, no new runtime dependency, stable0.0.4 only after full P3.2. References: https://github.com/strukturag/libheif/blob/v1.17.6/libheif/box.cc and https://github.com/strukturag/libheif/blob/v1.17.6/libheif/pixelimage.cc .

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
| P3.2e.1 Raster grid/alpha/crop/orientation primitives | Current — CI pending |
| P3.2e.2 Selected-item properties / graph integration | Pending |
| P3.2e.3 Real derived/alpha/orientation qualification | Pending |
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

## Architecture and release rules

Windows AMD64 C++23 Portable single EXE, static CRT, native decoding, Win32/GDI UI; no WIC/GDI+ or third-party runtime codecs. External libheif/x265/libde265 et al are independent test-only oracles. Linux portable-codec and Windows self-hosted runners. Source read-only, no modification/export/sidecars. Original Windows classic appearance; captured graphics stay out of repository, public redistribution rights unresolved. MIT author matedwq, BSD notices where applicable. HEVC patent/licensing review separate. Keep private visibility, do not silently change appearance or claim rights clearance.

Stable [0.0.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.3) already published and owner accepted. Main production-only commit 6be34b856d3c4c1b508a40219fef53bbff5122bfdd28ac6171ecaf85b0b3edab. Do not alter main until full P3.2 and P3.2h qualification. Owner instructions 2026-12-10 and 2026-12-11: after P3.2a–g and mandatory P3.2h Checksums/Properties finish, version0.0.4, qualify RC, clean production sources/build metadata/license/README only in main; no development tests/tools/docs/workflows/artifacts; keep working branch. Verify clean main build and publish exact qualified EXE with hash, applicable notices, About version/AMD64/author/license and initially unselected license text. No public distribution without rights review. Publish stable before AVIF. All codecs Portable first, then optimized Explorer thumbnail handler/installer, no system DLL replacement.

## Known limitations / next actions

HEIF/HEVC is NOT yet enabled in production viewer. Final coded-plane reconstruction, deblocking and SAO qualified for initial subset; visible crop and native BGRA qualified for initial subset; raster composition CI pending, no production dispatch yet. Current subset direct hvc1, independent IDR I, single layer/temporal zero. Grid/alpha composition, camera corpus, odd sizes, transforms, profile coverage, HRD, CRA/non-IDR, dependent/inter slices, scaling matrix expansion, actual tile/WPP/CABAC syntax integration, ICC/HDR color management and Range Extension execution not yet implemented or qualified. Container alpha relationships only read. Explicitly distinguish valid-but-unsupported from corrupt syntax. Do not count structural PASS as decoded-image PASS. For each next turn: verify HEAD and CI job logs/artifacts, fix failure or implement next stage, update this file and detailed docs in same commit, push and report actual run/last successful EXE. 

Detailed [HEIF_PLAN.md](HEIF_PLAN.md), [HANDOFF.md](HANDOFF.md), [PROJECT_PLAN.md](PROJECT_PLAN.md), [DEVELOPMENT_STAGES.md](DEVELOPMENT_STAGES.md), [STATUS.md](STATUS.md), [HISTORY.md](HISTORY.md).
