# Classic Photo Viewer — CURRENT STATE

Updated 2026-12-11. This is the canonical resume checkpoint for a new chat. Read this file, then inspect branch HEAD and latest GitHub Actions; the CI status below is at commit creation, not live.

**Owner instruction (2026-12-11): GitHub is the sole canonical project state.** Completed chats may be deleted at any time. Never depend on previous conversations, memory, or prior assistant messages to determine project status. On every new task read this checkpoint and HANDOFF.md, inspect the actual working branch HEAD, latest Actions jobs/logs/artifacts, and use the repository's documented requirements. In each implementation or repair commit update CURRENT_STATE.md, HANDOFF.md, STATUS.md, HISTORY.md and the relevant phase plan: confirmed prior commit/run and artifact links, measured results including skips/coverage gaps, changes, explicit decisions and constraints, current stage/CI pending, mandatory gates, next stage and release conditions. Store reproducible evidence in GitHub/runner artifacts, not in chat. Do not confuse CI pending or an identity-only comparison with full qualification. If repository access is unavailable, report the blocker instead of guessing.

## Current stage

**P3.2c.12b.2c-R2 — Direct x265 Main10 fixture generation — implemented, CI pending.**
Development branch: [P1_native_ui_bmp](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/P1_native_ui_bmp).
[GitHub Actions](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions) — inspect current HEAD push run.

P3.2c.12b.2c-R1 FAIL [#145 / 48713278828](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48713278828), revision f6e7796547588e628ad3cd23dee68030ab9d24436f8746f157c327d60eb4f3f4. Both68/68 CTests, TIFF3412 exact+237 malformed, Windows AMD64 PE0.0.3 894464 bytes six imports. All12 8-bit new fixtures generated with profile3, all12 10-bit fixtures failed in libheif encoder with "Encoder plugin generated an error: Invalid image size" after R1 profile parameter overrides. The independent active plane gate and later HEVC regression gates were not reached; actual QP correction and active parity remain unverified. No evidence of a new native decoder defect. [Last fully green EXE #143](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48705543499/artifacts/16483795694); [Windows-only #145 EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48713278828/artifacts/16486698628) not full qualification.

P3.2c.12b.2c-R2 — Direct x265 Main10 fixture generation (CI pending). Stop trying to override libheif's hard-coded main10-intra path. Retain original48 libheif fixtures and12 active8-bit Main Still Picture via existing libheif encoder with ipratio=1.0. Download/extract Ubuntu x265 CLI alongside reference SDK (package hashes, resolved libx265.so.199, version and binary hashes). For each of12 10-bit fixtures, encode two identical YUV420p10 frames with explicit Main10, CQP22/32/42, ipratio1, no AQ/cutree/WPP/transform skip/B frames/open GOP, one CTU/slice stream; validate real profile2 and exactly one first IDR followed by a second non-IDR picture, package only original first IDR NAL plus original VPS/SPS/PPS in minimal HEIC. hvcC PTL is copied from actual SPS RBSP; no modification of any coded NAL or profile override. Independently read/decode HEIC via libheif and check native structural probe. Preserve generated two-frame Annex B and encoder logs in CI artifact. Move active corpus generation after old HEVC regression gates so a fixture failure no longer prevents previous reference qualification. Local smoke: installed FFmpeg7.1.5/libx265 (not pinned runner SDK) encoded a real two-frame 64x64 Main10 stream at CQP32, no profile4; extracted first IDR using equivalent wrapper and ffprobe confirmed Main10/64x64/yuv420p10le; local libheif1.19.8 decoded the resulting HEIC64x64 at10-bit. This is not new full CI or exact x265 3.5 CLI validation. Verified CLI parameter names in x265 Release_3.5 source. Existing strict24/24 active gate, actual QP22/32/42, zero deferred/disabled/mismatch, >=6 active items, all components at both depths and both orientations unchanged. No production decoder change or runtime dependency. If generation fails inspect encoder logs/commands and NAL/profile; if parity fails analyze first mismatches and pre-filter trace. Next SAO only after active qualification. Main0.0.3 unchanged; stable0.0.4 after full P3.2.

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
| P3.2c.12b.2c-R2 Direct x265 Main10 fixture generation | Current — CI pending |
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
