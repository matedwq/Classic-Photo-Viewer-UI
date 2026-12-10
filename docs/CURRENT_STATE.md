# Classic Photo Viewer — CURRENT STATE

Updated 2026-12-10. This is the canonical resume checkpoint for a new chat. Read this file, then inspect branch HEAD and latest GitHub Actions; the CI status below is at commit creation, not live.

## Current stage

**P3.2c.7-R1 — Residual oracle harness repair — implemented, CI pending.**
Development branch: [P1_native_ui_bmp](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/P1_native_ui_bmp).
[GitHub Actions](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions) — identify the push run for current branch HEAD (commit message P3.2c.7-R1).
P3.2c.6 PASS [48576541197](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48576541197), qualified c438bf883a310e0da7a08304e64fd9471bcc2c4b548b2e2301ec8b49c2a3b9fb. Windows/Linux58/58;10048 bounded context checks,352 synthetic maps/1397 groups/3817 nonzero ranks/13 inferred DC exact,10 rejected;48 HEIC/48 first group smoke/0 zero CBF/24 deferred. Mandatory prior gates PASS, TIFF3412 exact+237 malformed, GUI buffered30/30, PE AMD64 0.0.3 894464 bytes six imports. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48576541197/artifacts/16420860823) · [Significance report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48576541197/artifacts/16418819260).

P3.2c.7 adds baseline I-slice greater1/greater2 (24+6 contexts), group context carry, Rice/escape remainder, bounded signed 16-bit levels and sign data hiding. Integrates last position, significance, levels and signs in correct interleaved group order into a complete quantized residual block, raster output. 59th CTest,352 synthetic full residual blocks,12 negatives including level bounds, all Rice parameters 0..4; real 48 HEIC/48 candidate first TU first coded component residual smoke or zero CBF/24 deferred. Real smoke NOT independent coefficient trace or pixel comparison; no full CTU/slice, inverse quantization, transform, reconstruction or GUI yet. Scope excludes transform skip/bypass, extended precision and persistent Rice. Normative syntax and context constants checked against FFmpeg HEVC CABAC documentation https://ffmpeg.org/doxygen/trunk/hevc_2cabac_8c_source.html ; no runtime linkage. Next P3.2c.8 integrated CU/TU residual traversal and QP groups, independent real residual trace qualification before pixel reconstruction. Full local build not performed; CI pending.


P3.2c.7 initial run [#126 / 48578665455](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48578665455), 4ba7636521a2cda44ddfec2a39404e7bf02c23b1cf3ac00db4465e66b5cdf134: overall FAILURE; Windows success, Linux CTest59/59 but mandatory residual oracle step failed. Both CTest59/59; earlier mandatory regression gates PASS, TIFF3412 exact+237 malformed, GUI30/30, AMD64 PE0.0.3 894464 bytes six imports. Python reached real-corpus loop line140 after all 352 synthetic assertions, Rice0..4 coverage, hidden-sign coverage and 12 negative assertions; no final residual report and real HEIC not evaluated. Root cause: top-level `base` Path overwritten by integer coefficient base level, TypeError int / str. No C++ mismatch reported by synthetic phase; real HEIC correctness remains unqualified. Last fully qualified checkpoint remains P3.2c.6 [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48576541197/artifacts/16420860823). P3.2c.7 Windows-only build [artifact](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48578665455/artifacts/16422140157) is not a fully qualified release.

P3.2c.7-R1 fixes test variable collision with base_dir/extended_dir/corpora and base_level. Preflight both corpus manifests before synthetic phase, assert exact synthetic/negative counts, emit synthetic-only summary JSON and CI artifact before real gate. Existing final report is still written only after real 48 HEIC /48 candidate first residual or zero CBF /24 deferred assertions. No changes to C++/production codec, no reduced assertions or optionalized mandatory gate. Full Windows/Linux CI requested by push; local full build not performed. Do not advance P3.2c.8 until full residual oracle and all mandatory regression gates PASS. Real smoke remains not independent residual trace.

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
| P3.2c.7 Coefficient levels / signs | Initial CI FAIL — harness collision after synthetic gate |
| P3.2c.7-R1 Residual oracle harness repair | Current — CI pending |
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
