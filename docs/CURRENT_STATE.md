# Classic Photo Viewer — CURRENT STATE

Updated 2026-12-10. This is the canonical resume checkpoint for a new chat. Read this file, then inspect branch HEAD and latest GitHub Actions; the CI status below is at commit creation, not live.

## Current stage

**P3.2b.4.2 — HEVC Picture / Slice Linkage — implemented, CI pending.**
Development branch: [P1_native_ui_bmp](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/P1_native_ui_bmp).
[GitHub Actions](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions) — identify the push run for current branch HEAD (commit message P3.2b.4.2).
Last qualified commit c72f3fb03e113af9fa3d56d75acab6e525fc8c99264041ed2cd7df4765a6c5b8, P3.2b.4.1 [PASS run48538641472](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48538641472).
[Last successful EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48538641472/artifacts/16403167762) · [Slice oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48538641472/artifacts/16402497429).

Previous mandatory gates: 50/50 CTest Windows x64 and Linux x64; 1864/1864 structural comparisons/rejections (not unique images), HEIF664, NAL196, PTL268, extended VPS/SPS248, VUI144, PPS176, slice168. Actual corpus48 HEIC,72 coded items,288 NALs,486 EPB. TIFF3412 exact+237 malformed; WebP288 dispatch+72 malformed,19 multi-partition and5 performance, GUI buffered30/30 and strict read-only/ACL PASS. Optional Pillow JPEG SKIP only. PE AMD64, version0.0.3,894464 bytes (873.5KiB), six system imports, no runtime dependencies added.

Current change: hevc_picture.hpp/.cpp, hevc_picture_probe, hevc_picture_tests, verify_hevc_picture.py. Resolves hvcC parameter sets by ID, active VPS/SPS/PPS, owned IDR RBSP buffers, expected CTB tile-scan intervals, first/mixed slice checks and bounded budgets. No CABAC or pixels; no assertion of actual CTB coverage. Expected51/51 each,24 synthetic positives,48 rejects,48 actual HEIC with72 coded pictures. Verify mandatory gates; if FAIL fix before proceeding, do not weaken checks. Next P3.2b.5 (bitstream qualification, entry point mapping/profile gate), then P3.2c native CABAC/reconstruction.

## Roadmap

| Stage | Status |
|---|---|
| P3.2a BMFF/HEIF | PASS for direct hvc1 qualified subset |
| P3.2b.1 NAL/RBSP | PASS |
| P3.2b.2.1–2.3 VPS/SPS/VUI | PASS for supported syntax |
| P3.2b.3 PPS | PASS |
| P3.2b.4.1 IDR slice headers | PASS |
| P3.2b.4.2 Picture linkage | Current — CI pending |
| P3.2b.5 Bitstream qualification | Pending |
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

HEIF/HEVC is NOT yet enabled in production viewer. No pixel decoder. Current subset direct hvc1, independent IDR I, single layer/temporal zero. Grid/alpha composition, camera corpus, odd sizes, transforms, profile coverage, HRD, CRA/non-IDR, dependent/inter slices, scaling matrix expansion, actual tile/WPP/CABAC, color conversion and Range Extension execution not yet implemented or qualified. Container alpha relationships only read. Explicitly distinguish valid-but-unsupported from corrupt syntax. Do not count structural PASS as decoded-image PASS. For each next turn: verify HEAD and CI job logs/artifacts, fix failure or implement next stage, update this file and detailed docs in same commit, push and report actual run/last successful EXE. 

Detailed [HEIF_PLAN.md](HEIF_PLAN.md), [HANDOFF.md](HANDOFF.md), [PROJECT_PLAN.md](PROJECT_PLAN.md), [DEVELOPMENT_STAGES.md](DEVELOPMENT_STAGES.md), [STATUS.md](STATUS.md), [HISTORY.md](HISTORY.md).
