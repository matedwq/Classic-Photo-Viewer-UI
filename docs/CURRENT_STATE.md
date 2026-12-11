# Classic Photo Viewer — CURRENT STATE

Updated 2026-12-11. This is the canonical resume checkpoint for a new chat. Read this file, then inspect branch HEAD and latest GitHub Actions; the CI status below is at commit creation, not live.

## Current stage

**P3.2c.12b.2b — Native HEVC picture deblocking integration — implemented, CI pending.**
Development branch: [P1_native_ui_bmp](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/P1_native_ui_bmp).
[GitHub Actions](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions) — inspect current HEAD push run.

P3.2c.12b.2a PASS [#142 / 48701064344](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48701064344), qualified 05df54f35488475ea9582f95bb609bafa0082945f867c9c2074fef952e1cdde3. Windows/Linux67/67; 8160 geometry cases,8 threshold anchors,12 invalid rejected,550212/550212 independent thresholds exact. 6144/6144 DSP vectors,393216 samples; real pre-filter48/48,1356800 samples,24 deferred. TIFF3412 exact+237 malformed,GUI30/30,AMD64 PE0.0.3 894464 bytes six system imports; optional Pillow JPEG and original-window comparison SKIP. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48701064344/artifacts/16481962843) · [Threshold report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48701064344/artifacts/16481493059).

P3.2c.12b.2b native initial-scope picture deblocking integration: optional reconstruction metadata captures unbiased final CU QP on 8x8 cells (including zero-CBF CUs), marks luma TU top/left boundaries on 4x4 segments with 8-grid eligibility; no duplicate reconstruction or external input. Reuse qualified thresholds and patch kernel; vertical picture pass then horizontal, mono and 4:2:0 8/10-bit, PPS chroma offsets and slice disable/beta/tc flags. Full sample/plane/map validation, explicit coded geometry multiple of8, per-component filter and changed-write counters. 68th CTest synthetic directional 32x32 pictures, both depths, mono and chroma, disabled identity and6 malformed inputs. Independent FFmpeg7.1.1 reference uses opt-in SAO suppression after syntax parsing and uncropped plane dump, all48 initial-scope items/1356800 coded samples exact mandatory,24 deferred;3 comparator negatives and source hashes unchanged. Prior regression gates unchanged. Real QP diversity and actual nonzero filter coverage need review after run; synthetic tests require changed samples but real corpus might be low-QP. No SAO, RGB, production dispatch, full local build or verified new result yet. Next SAO if real parity and coverage adequate, otherwise expanded filter corpus or repair. Reference https://ffmpeg.org/doxygen/7.1/hevc_2filter_8c_source.html. Main0.0.3 unchanged; stable0.0.4 after full P3.2.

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
| P3.2c.12b.2b Native picture deblocking integration | Current — CI pending |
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

HEIF/HEVC is NOT yet enabled in production viewer. Pre-filter reconstruction and deblocking kernels qualified; no production pixel output or final loop-filter/crop/RGB qualification. Current subset direct hvc1, independent IDR I, single layer/temporal zero. Grid/alpha composition, camera corpus, odd sizes, transforms, profile coverage, HRD, CRA/non-IDR, dependent/inter slices, scaling matrix expansion, actual tile/WPP/CABAC syntax integration, color conversion and Range Extension execution not yet implemented or qualified. Container alpha relationships only read. Explicitly distinguish valid-but-unsupported from corrupt syntax. Do not count structural PASS as decoded-image PASS. For each next turn: verify HEAD and CI job logs/artifacts, fix failure or implement next stage, update this file and detailed docs in same commit, push and report actual run/last successful EXE. 

Detailed [HEIF_PLAN.md](HEIF_PLAN.md), [HANDOFF.md](HANDOFF.md), [PROJECT_PLAN.md](PROJECT_PLAN.md), [DEVELOPMENT_STAGES.md](DEVELOPMENT_STAGES.md), [STATUS.md](STATUS.md), [HISTORY.md](HISTORY.md).
