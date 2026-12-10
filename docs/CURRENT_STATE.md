# Classic Photo Viewer — CURRENT STATE

Updated 2026-12-10. This is the canonical resume checkpoint for a new chat. Read this file, then inspect branch HEAD and latest GitHub Actions; the CI status below is at commit creation, not live.

## Current stage

**P3.2c.8a-R1 — Component-aware intra coefficient scan repair — implemented, CI pending.**
Development branch: [P1_native_ui_bmp](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/P1_native_ui_bmp).
[GitHub Actions](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions) — identify the push run for current branch HEAD (commit message P3.2c.8a-R1).
P3.2c.7-R1 PASS [48580781852](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48580781852), qualified c3351b567e9cafd9bd8b97dfa47efced08d4e31b584a308632e41c208c90a039. Windows/Linux59/59;352 residual blocks/1469 groups/5535 signed coefficients/493 hidden signs exact,12 rejected,Rice0..4;48 HEIC/48 first residual smoke/0 zero CBF/24 deferred. All mandatory prior gates PASS, TIFF3412 exact+237 malformed, GUI buffered30/30, PE AMD64 0.0.3 894464 bytes six imports. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48580781852/artifacts/16420629285) · [Residual report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48580781852/artifacts/16422293742).

P3.2c.8a integrates all CU/TU and Y/Cb/Cr residual blocks within FIRST CTU only, persistent slice CABAC contexts, QG-origin reset and delta syntax state, per-TU coverage and expected end_of_slice_segment_flag based on picture CTB count. QP predictor/derived QP and pixel math not implemented. 60th CTest;192 synthetic complete CTUs (DC-only residuals to isolate integration),8 wrong termination expectation negatives; real 48 HEIC/48 initial candidates must pass complete first CTU structural+termination gate/24 deferred. Failure diagnostic JSON is retained; no lowering of mandatory gate. Real structural success not coefficient equality; independent real trace and multi-CTU neighbour/SAO/slice traversal remain P3.2c.8b onward. Existing initial scope only; production GUI unchanged. Full local build not performed; CI pending.


P3.2c.8a initial run [#128 / 48584749716](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48584749716), 8407719dc2036a68f7c04ec7b6ae39c33d6667b502d5b3370fee716e56775907: overall FAIL. Windows/Linux CTest60/60; 313 QG checks;192 synthetic CTUs/1466 CUs/5855 TUs/429 QGs/303 QP reads/3876 residual blocks exact;8 wrong termination expectations rejected. Real gate 46/48 first CTU,2 failed (64x64-d8-a0-p0.heic and 64x64-d8-a1-p0.heic item1), both end_of_slice_segment_flag mismatch;24 deferred. Prior gates PASS including TIFF3412 exact+237 malformed, GUI30/30, PE AMD64 0.0.3 894464 bytes six imports. [Diagnostic report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48584749716/artifacts/16423904265). Last fully qualified P3.2c.7-R1 [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48580781852/artifacts/16420629285).

P3.2c.8a-R1 repairs confirmed normative scan-selection discrepancy: in Main/Main10 4:2:0, mode-dependent scan applies to luma 4x4/8x8 and chroma 4x4, not chroma 8x8. Checked H.265 7.4.9.11 and FFmpeg transform_unit scan selection (https://ffmpeg.org/doxygen/trunk/libavcodec_2hevc_2hevcdec_8c_source.html). Add component-aware hevc_intra_scan_420 at all real-picture residual entry points; retain generic explicit scan primitives for synthetic CABAC tests. Add 350 component/size/mode checks and 12 integrated angular chroma AC fixtures (Cb/Cr, 4/8/16 chroma sizes, modes10/26); keep existing 192 synthetic CTUs and 8 termination negatives. Enrich end-flag mismatch with expected/actual, bits and decoded counts. This is a confirmed defect and candidate explanation for two real failures, NOT yet a proven root cause. Real 48/48 mandatory gate unchanged; no deferred changes. Full local build not performed; CI pending. Do not advance P3.2c.8b until all gates pass.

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
| P3.2c.8a Integrated first CTU / QG | Initial FAIL — 46/48 real CTUs |
| P3.2c.8a-R1 Component-aware intra scan | Current — CI pending |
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
