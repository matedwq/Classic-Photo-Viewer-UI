# Classic Photo Viewer — CURRENT STATE

Updated 2026-12-11. This is the canonical resume checkpoint for a new chat. Read this file, then inspect branch HEAD and latest GitHub Actions; the CI status below is at commit creation, not live.

## Current stage

**P3.2c.11a-R1 — Intra Prediction Build and Reference Stride Repair — implemented, CI pending.**
Development branch: [P1_native_ui_bmp](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/P1_native_ui_bmp).
[GitHub Actions](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions) — identify the push run for current branch HEAD (commit message P3.2c.11a-R1).
P3.2c.10b PASS [#136 / 48603769161](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48603769161), qualified a2d7bc59a111d8cd5b8b8eb659ae8f3bb38efa3512399d6934975391543fda0b. Both OS62/62;3392/3392 independent transform vectors/2413568 exact spatial samples/10 depth-transform combinations,0 failed. Real DCT48/48 items/328 CTUs/25043 blocks/1354016 samples exact;24 deferred, no real DST block in existing corpus. All mandatory gates PASS, TIFF3412 exact+237 malformed, GUI30/30, AMD64 PE0.0.3 894464 bytes six imports. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48603769161/artifacts/16433605959) · [Stress report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48603769161/artifacts/16430994784).

P3.2c.11a native prepared-reference intra prediction kernels: planar, DC with luma boundary correction, 33 angular modes with signed fractional interpolation and inverse-angle extension, horizontal/vertical luma edge correction, 4/8/16/32 blocks, 8/10-bit, Y/Cb/Cr. Bounded input sample validation, fixed-size scratch buffer, integer arithmetic. Caller supplies already prepared top/left 2N and shared corner; no neighbour gathering, unavailable-sample substitution or reference smoothing yet. FFmpeg7.1.1 HEVCPredContext direct scalar oracle, 10080 vectors/3427200 samples/840 depth-size-component-mode combinations,12 patterns per combination. Chroma32 tested as generic kernel only, not supported 4:2:0 TU size claim. 63rd CTest: 862240 constant and axis analytic samples,9 invalid rejected. Keep all existing quant/dequant/transform and regression gates. Reference API https://ffmpeg.org/doxygen/7.1/pred_8h_source.html and normative prediction behavior https://ffmpeg.org/doxygen/7.1/pred__template_8c_source.html. No production dispatch or pixel reconstruction. No full local build; CI pending. Next P3.2c.11b reference substitution/smoothing then gather available reconstructed references and integrate residual addition. Expanded real QP and DST corpus remains required before final qualification.

P3.2c.11a initial CI FAIL [#137 / 48691158381](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48691158381), 7619a9cce6207b88e685489b0039900571441dbd352331db10aa8f5afdea5c82. Windows build MSVC C1075 at src/hevc_intra_prediction.cpp:5; Linux GCC expected closing brace at EOF line72. Both failed before CTest and independent prediction gate; no new qualified EXE. Last qualified P3.2c.10b [#136 / 48603769161](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48603769161),62/62 each OS,3392/3392 DSP vectors/2413568 samples,48/48 real DCT/1354016 samples; [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48603769161/artifacts/16433605959).

P3.2c.11a-R1 fixes two defects: missing closing cpv namespace brace (confirmed both compilers; source brace balance checked) and test-only reference adapter incorrectly supplied stride in bytes instead of samples, which would cause 10-bit out-of-bounds writes. Verified FFmpeg 7.1 scalar prediction API and caller stride semantics in https://ffmpeg.org/doxygen/7.1/pred__template_8c_source.html (intra_pred stride divides linesize by sizeof(pixel), prediction kernels use pixel pointers), https://ffmpeg.org/doxygen/7.1/pred_8h_source.html. All three reference call sites now pass n samples; no mathematical native prediction changes, no test reduction. All 63 CTests each OS,862240 analytic samples,9 invalid configurations,10080 independent vectors/3427200 samples/840 combinations and all previous gates remain mandatory. No full local build or actual new test results; CI pending. Only after qualification proceed to reference substitution/smoothing. Production HEIF dispatch disabled, main unchanged.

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
| P3.2c.11a Native prepared-reference intra prediction | Initial FAIL — compile |
| P3.2c.11a-R1 Build / reference stride repair | Current — CI pending |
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
