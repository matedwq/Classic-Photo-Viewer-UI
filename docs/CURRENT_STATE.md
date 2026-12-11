# Classic Photo Viewer — CURRENT STATE

Updated 2026-12-11. This is the canonical resume checkpoint for a new chat. Read this file, then inspect branch HEAD and latest GitHub Actions; the CI status below is at commit creation, not live.

**Owner instruction (2026-12-11): GitHub is the sole canonical project state.** Completed chats may be deleted at any time. Never depend on previous conversations, memory, or prior assistant messages to determine project status. On every new task read this checkpoint and HANDOFF.md, inspect the actual working branch HEAD, latest Actions jobs/logs/artifacts, and use the repository's documented requirements. In each implementation or repair commit update CURRENT_STATE.md, HANDOFF.md, STATUS.md, HISTORY.md and the relevant phase plan: confirmed prior commit/run and artifact links, measured results including skips/coverage gaps, changes, explicit decisions and constraints, current stage/CI pending, mandatory gates, next stage and release conditions. Store reproducible evidence in GitHub/runner artifacts, not in chat. Do not confuse CI pending or an identity-only comparison with full qualification. If repository access is unavailable, report the blocker instead of guessing.

## Current stage

**P3.2d.2 — Native YUV-to-BGRA colour conversion — implemented, CI pending.**
Development branch: [P1_native_ui_bmp](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/P1_native_ui_bmp).
[GitHub Actions](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions) — inspect current HEAD push run.

P3.2d.1 PASS [#149 / 48720054473](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48720054473), qualified 3f08f26e0e93c7b75b1a5210caef68a94fce61aa45e0faa2c8caf261f444907b. Both71/71 CTests;144 exact crop windows,32 invalid rejected. Visible planes116/116 /2146560 exact samples,24 existing deferrals,zero failures. Base24/363520,extended24/941600,active deblock24/294912,SAO36/442368,new crop8/104160. Real crop24 total (16 extended +8 new), both8/10-bit, no new deferrals. Previous final filtered planes108/108/2094080 samples and active SAO gate PASS, TIFF3412+237 malformed,GUI30/30,PE AMD64 0.0.3 894464 bytes six imports. Optional Pillow JPEG and original-window comparison SKIP. [Qualified EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48720054473/artifacts/16488933464) · [Visible corpus/report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48720054473/artifacts/16490286959).

P3.2d.2 — Native YUV-to-BGRA colour conversion (CI pending). Native 8/10-bit mono/420 nonlinear Y'CbCr to R'G'B' straight opaque BGRA8, matrix1 BT.709,5/6 BT.601,9 BT.2020 non-constant luminance, explicit unspecified matrix2 fallback BT.601, limited/full range, all six HEVC 420 chroma locations (default left), bilinear edge replication with unrounded chroma, one rational rounding at final byte, signed64-bit bounded coefficients, precomputed horizontal weights. VUI field sequence/differing field location rejected; unsupported matrices and transfers including PQ/HLG explicitly rejected. Primaries/transfer retained, no ICC/gamut/transfer/tone-mapping claims; HEIF colr reconciliation/ICC, alpha semantics, clap/orientation and display management still pending. 72nd CTest120 range/matrix/depth/siting cases plus monochrome identity, chroma siting distinction and10 invalid rejected. Independent exact Fraction oracle480 vectors/47520 bytes/120 configurations, includes odd dimensions/1x1/mono, no tolerance. New24 Main/Main10 real VUI HEIC fixtures (64x64,66x70,QP32,pattern4,SAO, matrices1/6/9, both ranges, all6 sitings per depth), direct x265 CLI with original VPS/SPS/PPS, independent libheif decode and native structural check. Test-only pinned FFmpeg driver opt-in color mode returns independently decoded visible planes and AVFrame metadata; previous modes unchanged. New gate140/140 initial-scope items,24 existing deferrals only,24 new/104592 pixels, exact metadata and dimensions, independent mathematical BGRA oracle using real FFmpeg samples with <=1 byte RGB error solely for floating rounding ties, <=0.1% nonexact bytes (minimum4) per picture, alpha exact. No claim of libswscale bit equivalence (different resampling possible); rational synthetic gate exact. Real corpus coverage gate requires three matrices, both ranges, all6 locations at each depth. Verified x2653.5 CLI option names and matrix/transfer names against upstream; FFmpeg7.1.1 csp.c and HEVC metadata export inspected. No local full build or new CI PASS. If fixture or parity failure diagnose actual metadata/first mismatch before expanding scope. Next P3.2e item-level colour resolution and grid/alpha/derived transforms after PASS; consider additional DST4 and variable QP before final P3.2g. No HEIF production dispatch or new runtime dependency; Main0.0.3 unchanged, stable0.0.4 after FULL P3.2. References: https://github.com/FFmpeg/FFmpeg/blob/n7.1.1/libavutil/csp.c ; https://github.com/FFmpeg/FFmpeg/blob/n7.1.1/libavcodec/hevc/hevcdec.c ; https://github.com/videolan/x265/blob/Release_3.5/source/x265.h .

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
| P3.2d.2 Native chroma/range/matrix conversion / BGRA | Current — CI pending |
| P3.2e Grid/alpha/derived/orientation | Pending |
| P3.2f GUI/strict read-only | Pending |
| P3.2g Final qualification/performance/regressions | Pending |
| 0.0.4 RC, clean main, stable release | Owner-approved after FULL P3.2 |
| P3.3 AVIF, P3.4 JPEG XL, P4 RAW/additional, P5 performance, P6 metadata/color/HDR, P7 Windows integration | Pending |

## Architecture and release rules

Windows AMD64 C++23 Portable single EXE, static CRT, native decoding, Win32/GDI UI; no WIC/GDI+ or third-party runtime codecs. External libheif/x265/libde265 et al are independent test-only oracles. Linux portable-codec and Windows self-hosted runners. Source read-only, no modification/export/sidecars. Original Windows classic appearance; captured graphics stay out of repository, public redistribution rights unresolved. MIT author matedwq, BSD notices where applicable. HEVC patent/licensing review separate. Keep private visibility, do not silently change appearance or claim rights clearance.

Stable [0.0.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.3) already published and owner accepted. Main production-only commit 6be34b856d3c4c1b508a40219fef53bbff5122bfdd28ac6171ecaf85b0b3edab. Do not alter main until full P3.2 qualification. Owner instruction 2026-12-10: after all P3.2 finish, version0.0.4, qualify RC, clean production sources/build metadata/license/README only in main; no development tests/tools/docs/workflows/artifacts; keep working branch. Verify clean main build and publish exact qualified EXE with hash, applicable notices, About version/AMD64/author/license and initially unselected license text. No public distribution without rights review. Publish stable before AVIF. All codecs Portable first, then optimized Explorer thumbnail handler/installer, no system DLL replacement.

## Known limitations / next actions

HEIF/HEVC is NOT yet enabled in production viewer. Final coded-plane reconstruction, deblocking and SAO qualified for initial subset; visible crop qualified; native BGRA CI pending, no production pixel output yet. Current subset direct hvc1, independent IDR I, single layer/temporal zero. Grid/alpha composition, camera corpus, odd sizes, transforms, profile coverage, HRD, CRA/non-IDR, dependent/inter slices, scaling matrix expansion, actual tile/WPP/CABAC syntax integration, color conversion and Range Extension execution not yet implemented or qualified. Container alpha relationships only read. Explicitly distinguish valid-but-unsupported from corrupt syntax. Do not count structural PASS as decoded-image PASS. For each next turn: verify HEAD and CI job logs/artifacts, fix failure or implement next stage, update this file and detailed docs in same commit, push and report actual run/last successful EXE. 

Detailed [HEIF_PLAN.md](HEIF_PLAN.md), [HANDOFF.md](HANDOFF.md), [PROJECT_PLAN.md](PROJECT_PLAN.md), [DEVELOPMENT_STAGES.md](DEVELOPMENT_STAGES.md), [STATUS.md](STATUS.md), [HISTORY.md](HISTORY.md).
