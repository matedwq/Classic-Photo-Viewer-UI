# Classic Photo Viewer — CURRENT STATE

Updated 2026-12-11. This is the canonical resume checkpoint for a new chat. Read this file, then inspect branch HEAD and latest GitHub Actions; the CI status below is at commit creation, not live.

**Owner instruction (2026-12-11): GitHub is the sole canonical project state.** Completed chats may be deleted at any time. Never depend on previous conversations, memory, or prior assistant messages to determine project status. On every new task read this checkpoint and HANDOFF.md, inspect the actual working branch HEAD, latest Actions jobs/logs/artifacts, and use the repository's documented requirements. In each implementation or repair commit update CURRENT_STATE.md, HANDOFF.md, STATUS.md, HISTORY.md and the relevant phase plan: confirmed prior commit/run and artifact links, measured results including skips/coverage gaps, changes, explicit decisions and constraints, current stage/CI pending, mandatory gates, next stage and release conditions. Store reproducible evidence in GitHub/runner artifacts, not in chat. Do not confuse CI pending or an identity-only comparison with full qualification. If repository access is unavailable, report the blocker instead of guessing.

## Current stage

**P3.2c.12c.2 — Native picture SAO integration — implemented, CI pending.**
Development branch: [P1_native_ui_bmp](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/P1_native_ui_bmp).
[GitHub Actions](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions) — inspect current HEAD push run.

P3.2c.12c.1 PASS [#147 / 48716471305](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48716471305), qualified 66806db1e59b61b3e8a7ba0700adddf834053e74d95aef575c2ff6d5a6977174. Both69/69 CTests;41032 analytic SAO cases,10 invalid rejected,4096/4096 independent FFmpeg SAO DSP vectors/262144 samples,182984 changed,72/72 active depth/type/class groups,zero mismatches. Prior active deblock24/24/294912 samples/24 active,56664 independently changed,actual QP22/32/42,zero deferred; old48/48/1356800 samples,24 deferred;6144 DSP and550212 thresholds exact;TIFF3412 exact+237 malformed,GUI30/30,PE AMD64 0.0.3 894464 bytes six imports. Optional Pillow JPEG and original-window comparison SKIP. [Qualified EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48716471305/artifacts/16488297580) · [SAO DSP report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48716471305/artifacts/16488537704).

P3.2c.12c.2 — Native picture SAO integration (CI pending). Add optional CTU callback to existing single-pass reconstruction/deblock pipeline; collect resolved raster CTU prefixes (no duplicate CABAC or reconstruction). Apply SAO after complete deblocking, using original immutable component plane, one temporary component plane at a time, no copy for inactive components; validate geometry/resource limit/plane range, CTU count, offset signs/ranges, enable flags, chroma shared type/EO class, left/up merge location and resolved equality. Internal CTU neighbours available within single independent slice; absent picture-edge neighbours unchanged. New 70th CTest covers four 8/10-bit mono/420 formats, BO/EO/off, both merge directions, cross-CTU halo and28 invalid cases. Test-only direct x265 Main/Main10 36 SAO-enabled HEIC fixtures (64x64 and128x96,8/10 bit,QP22/32/42,3 texture/ramp patterns), exact first IDR and original parameter sets; preserve previous48+24 regression fixtures. Independent libheif fixture decode and FFmpeg7.1.1 normal vs SAO-suppressed dense coded plane checks for108 initial-scope items /2094080 samples total,24 existing deferrals only; compare native deblock baseline AND final filtered output on each item, exact per-component changed counts, report native BO/EO changed and CTU merges. Mandatory new36/36,zero new deferrals/mismatches,>=6 active SAO items,nonzero changes at both depths and all three components across corpus, both BO and EO actually change samples. Synthetic left/up merge mandatory; real merge counts measured, not yet mandatory each direction. All prior gates retained. No local end-to-end build or new CI pass yet; actual SAO encoder coverage and parity on new fixtures unknown. If gate fails diagnose first mismatch or expand fixture coverage rather than weakening. Next P3.2d final cropped Main/Main10 pixels and RGB only after PASS; real DST4, intra-picture varying QP and real merge coverage still need expanded qualification before final release. HEIF not yet connected to production dispatch; Main0.0.3 unchanged; stable0.0.4 after full P3.2.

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
| P3.2c.12c.2 Picture SAO / CTU integration | Current — CI pending |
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
