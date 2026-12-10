# Classic Photo Viewer — CURRENT STATE

Updated 2026-12-10. This is the canonical resume checkpoint for a new chat. Read this file, then inspect branch HEAD and latest GitHub Actions; the CI status below is at commit creation, not live.

## Current stage

**P3.2c.8b-R1 — Build and diagnostic target isolation — implemented, CI pending.**
Development branch: [P1_native_ui_bmp](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/P1_native_ui_bmp).
[GitHub Actions](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions) — identify the push run for current branch HEAD (commit message P3.2c.8b-R1).
P3.2c.8a-R1 PASS [48586982297](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48586982297), qualified 1641ac5cb6e71a2c5c91f9af4a5946dd187abb84262487fcfa8cb6a3e4cb6b44. Windows/Linux60/60;350 component scan checks,12 angular AC vectors,192 CTUs/1466 CUs/5855 TUs/429 QGs/303 QP reads/3876 residuals exact;8 termination negatives,313 QG checks. Real48/48 complete first CTU/0 failed/24 deferred (both prior failures resolved). Mandatory prior gates PASS, TIFF3412 exact+237 malformed, GUI30/30, PE AMD64 0.0.3 894464 bytes six imports. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48586982297/artifacts/16425700964) · [CTU report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48586982297/artifacts/16426215925).

P3.2c.8b adds raster traversal of entire single independent I slice, persistent CABAC contexts, CTU-local geometry, left/above split depth boundary state, left MPM (above MPM DC at CTU top), SAO merge left/up with inherited parameters, per-CTU QG syntax reset and end_of_slice_segment_flag validation only true at final CTU. Streaming callback with absolute CTU origin and local CU/TU coordinates; row-sized border storage. Existing first-CTU wrappers preserved. FFmpeg HEVC decoder reference for boundary semantics https://ffmpeg.org/doxygen/trunk/libavcodec_2hevc_2hevcdec_8c_source.html. 60 existing CTests,96 synthetic multi-CTU slices with zero residuals and SAO merges,8 truncated negatives,48/48 real complete slice mandatory structural gate/24 deferred. Full slice syntax completion still not independent residual/pixel equality; no tiles/WPP/multiple slices, QP predictor, trailing-bit conformance validation, inverse quantization or reconstruction. 30k coded dimension cap. Next independent residual trace qualification before mathematical reconstruction. No full local build; CI pending.


P3.2c.8b initial CI [#130 / 48589319119](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48589319119), 16b0e4237ed5f0ea54828433520e1da051413213387a64e646398a447435c3ad: both configure steps failed at CMakeLists.txt:496 due to duplicate hevc_slice_probe executable target; no compilation, CTest, synthetic/real slice gates or regression results. Source audit also found new full-slice probe and Python test overwrote existing P3.2b.4.1 slice-header probe/test, and both CI steps shared report directory. Last fully qualified P3.2c.8a-R1 [#129](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48586982297), 60/60 on each OS,48/48 first CTU; [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48586982297/artifacts/16425700964).

P3.2c.8b-R1 restores original tools/hevc_slice_probe.cpp and tests/verify_hevc_slice.py byte-for-byte from qualified 1641ac5cb6e71a2c5c91f9af4a5946dd187abb84262487fcfa8cb6a3e4cb6b44; new full slice files are tools/hevc_full_slice_probe.cpp and tests/verify_hevc_full_slice.py, CMake target hevc_full_slice_probe, separate build/hevc-full-slice report directory. Static check all literal executable target names unique, both original header and new full slice CI commands retained. No decoder changes or reduced checks. 60 CTests each,96 synthetic multi-CTU slices,8 truncated negatives,48/48 real complete slices and 24 deferred remain mandatory. Full local build not performed; CI pending. Do not advance independent residual trace qualification until all gates pass.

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
| P3.2c.8b Multi-CTU / slice traversal | Initial FAIL — CMake target collision |
| P3.2c.8b-R1 Build / diagnostic target isolation | Current — CI pending |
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
