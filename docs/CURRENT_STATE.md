# Classic Photo Viewer — CURRENT STATE

Updated 2026-12-10. This is the canonical resume checkpoint for a new chat. Read this file, then inspect branch HEAD and latest GitHub Actions; the CI status below is at commit creation, not live.

## Current stage

**P3.2c.9a — Native HEVC QP Prediction / Inverse Quantization — implemented, CI pending.**
Development branch: [P1_native_ui_bmp](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/P1_native_ui_bmp).
[GitHub Actions](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions) — identify the push run for current branch HEAD (commit message P3.2c.9a).
P3.2c.8c PASS [#132 / 48593084016](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48593084016), qualified 22a733d1cb4104e5e1812dabb982475c01cae75538b0a599e163ae3784decd2f. Both OS60/60; FFmpeg7.1.1 pinned archive verified,48/48 exact items/328 CTUs/25043 blocks/617520 signed nonzero coefficients,0 mismatches/24 deferred;5 comparator negatives. All mandatory prior gates PASS, TIFF3412 exact+237 malformed, GUI30/30, AMD64 PE0.0.3 894464 bytes six imports. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48593084016/artifacts/16428226370) · [Quantized trace](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48593084016/artifacts/16428581426).

P3.2c.9a Native QP prediction / inverse quantization: slice-QP initialization, previous QG carry across CTUs, within-CTU left/above QP, signed depth-aware wrap, 4:2:0 chroma mapping with PPS and slice offsets, flat scaling factor16, signed integer rounding and saturation, 8/10-bit and 4/8/16/32 transforms. Stream dequant blocks from existing CTU callback; no pixel output. Reference FFmpeg7.1.1 same build additionally traces after dequant/clipping, quantized trace gate retained; dequant map comparison exact for nonzero coefficients, implicit zeros, 48 items/328 CTUs/24 deferred. 61st CTest, 6800 QP wrap cases (52*52+64*64), explicit mapping/saturation checks. Direct per-block effective QP parity is not yet independently gated (reference logs QP but compares dequant outputs); add explicit QP trace and broader QG coverage before closing full P3.2c.9 if needed. Flat scaling and initial subset only, no scaling lists, bypass, transform skip, WPP/tiles or inverse transform. FFmpeg references https://ffmpeg.org/doxygen/7.1/hevc_2filter_8c_source.html and https://ffmpeg.org/doxygen/7.1/hevc_2cabac_8c_source.html. No full local build; CI pending. No production dispatch.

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
| P3.2c.9a QP prediction / inverse quantization | Current — CI pending |
| P3.2c Native HEVC CABAC/CTU/CU/TU/intra/filter reconstruction | Pending |
| P3.2d Main/Main10 pixels & independent oracle | Pending |
| P3.2e Grid/alpha/derived/orientation | Pending |
| P3.2f GUI/strict read-only | Pending |
| P3.2g Final qualification/performance/regressions | Pending |
| 0.0.4 RC, clean main, stable release | Owner-approved after FULL P3.2 |
| P3.3 AVIF, P3.4 JPEG XL, P4 RAW/additional, P5 performance, P6 metadata/color/HDR, P7 Windows integration | Pending |

## Architecture and release rules

Windows AMD64 C++23 Portable single EXE, static CRT, native decoding, Win32/GDI UI; no WIC/GDI+ or third-party runtime codecs. External libheif/x265/libde265 et al are independent test-only oracles. Linux portable-codec and Windows self-hosted runners. Source read-only, no modification/export/sidecars. Original Windows classic appearance; captured graphics stay out of repository, public redistribution rights unresolved. MIT author matedwq, BSD notices where applicable. HEVC patent/licensing review separate. Keep private visibility, do not silently change appearance or claim rights clearance.

Stable [0.0.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.3) already published and owner accepted. Main production-only commit 6be34b856d3c4c1b508a40219fef53bbff5122bfdd28ac6171ecaf85b0b3edab. Do not alter main until full P3.2 qualification. Owner instruction 2026-12-10: after all P3.2 finish, version0.0.4, qualify RC, clean production sources/build metadata/license/README only in main; no development tests/tools/docs/workflows/artifacts; keep working branch. Verify clean main build and publish exact qualified EXE with hash, applicable notices, About version/AMD64/author/license and initially unselected license text. No public distribution without rights review. Publish stable before AVIF. All codecs Portable first, then optimized Explorer thumbnail handler/installer, no system DLL replacement.

## Known limitations / next actions

HEIF/HEVC is NOT yet enabled in production viewer. No pixel decoder. Current subset direct hvc1, independent IDR I, single layer/temporal zero. Grid/alpha composition, camera corpus, odd sizes, transforms, profile coverage, HRD, CRA/non-IDR, dependent/inter slices, scaling matrix expansion, actual tile/WPP/CABAC syntax integration, color conversion and Range Extension execution not yet implemented or qualified. Container alpha relationships only read. Explicitly distinguish valid-but-unsupported from corrupt syntax. Do not count structural PASS as decoded-image PASS. For each next turn: verify HEAD and CI job logs/artifacts, fix failure or implement next stage, update this file and detailed docs in same commit, push and report actual run/last successful EXE. 

Detailed [HEIF_PLAN.md](HEIF_PLAN.md), [HANDOFF.md](HANDOFF.md), [PROJECT_PLAN.md](PROJECT_PLAN.md), [DEVELOPMENT_STAGES.md](DEVELOPMENT_STAGES.md), [STATUS.md](STATUS.md), [HISTORY.md](HISTORY.md).
