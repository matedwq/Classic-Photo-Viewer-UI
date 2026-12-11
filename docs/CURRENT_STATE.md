# Classic Photo Viewer — CURRENT STATE

Updated 2026-12-11. This is the canonical resume checkpoint for a new chat. Read this file, then inspect branch HEAD and latest GitHub Actions; the CI status below is at commit creation, not live.

**Owner instruction (2026-12-11): GitHub is the sole canonical project state.** Completed chats may be deleted at any time. Never depend on previous conversations, memory, or prior assistant messages to determine project status. On every new task read this checkpoint and HANDOFF.md, inspect the actual working branch HEAD, latest Actions jobs/logs/artifacts, and use the repository's documented requirements. In each implementation or repair commit update CURRENT_STATE.md, HANDOFF.md, STATUS.md, HISTORY.md and the relevant phase plan: confirmed prior commit/run and artifact links, measured results including skips/coverage gaps, changes, explicit decisions and constraints, current stage/CI pending, mandatory gates, next stage and release conditions. Store reproducible evidence in GitHub/runner artifacts, not in chat. Do not confuse CI pending or an identity-only comparison with full qualification. If repository access is unavailable, report the blocker instead of guessing.

## Current stage

**P3.2c.12b.2c-R1 — Correct lossy CQP/profile fixtures — implemented, CI pending.**
Development branch: [P1_native_ui_bmp](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/P1_native_ui_bmp).
[GitHub Actions](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions) — inspect current HEAD push run.

P3.2c.12b.2c FAIL [#144 / 48711258415](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48711258415), revision d0bc801b8e83ffae2ae5ced7c454579fb938bf1160f2af6793e4d8c82da30fa0. Windows/Linux68/68; old48/48 real items/1356800 exact samples,24 deferred, zero active writes; 550212 thresholds and6144 DSP vectors exact, TIFF3412 exact+237 malformed. Windows PE AMD64 0.0.3 894464 bytes six imports. New24/24 HEIC generated, active gate0/24 PASS,12 failures and12 deferred. All12 8-bit final planes matched FFmpeg before test QP assertion, actual QPs19/29/39 vs requested22/32/42; 10-bit deferred flags=1 scope_profile on all12 verified by downloaded artifact. Actual hvcC and VPS/SPS profile4, compatibility0x08000000, VPS/SPS constraints0x9db800000000 in inspected 64x64-d10-qp22-p2, Main10 Intra/RExt signaling. This is an encoder fixture issue and test assumption, not a proven pixel defect. Active statistics were discarded by early QP assertion; actual active coverage remains unknown. [Failed run corpus/report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48711258415/artifacts/16485174839). [Last fully green EXE #143](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48705543499/artifacts/16483795694); [Windows-only #144 EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48711258415/artifacts/16486346687) not full qualification.

P3.2c.12b.2c-R1 — Correct independent lossy fixture CQP/profile configuration and preserve diagnostic evidence (CI pending). Actual SDK libheif1.17.6-1ubuntu4.11, x265 3.5-2build1. Inspected upstream libheif v1.17.6 encoder_x265.cc: applies main10-intra and totalFrames=1, then processes x265 custom parameters before encoder_open. x265 Release_3.5 source supports total-frames and ipratio; its documented default I/P factor causes I QP offset. Set ipratio=1.0 for explicit CQP; only 10-bit fixtures override total-frames=2,keyint=2,min-keyint=1,bframes=0,rc-lookahead=0,open-gop=0,scenecut=0, still supply exactly one independent IDR picture. No bitstream header rewriting or scope relaxation. Record actual hvcC profile/compatibility; require profile3 for 8-bit and profile2 for 10-bit, actual SPS scope and one independent picture, actual luma QP exactly the requested QP. Record trace QP and per-component independent change counts/native stats even before parity or QP assertion; log every active item and scope deferral. Existing48-fixture corpus,68 CTests, mandatory24/24 new active gate, zero deferred/disabled/mismatch, >=6 changed items, all components at both depths, both orientations, actual QP22/32/42 gates retained. No production code changed. Local exact SDK not available (local libheif lacks HEVC encoder); verified x265 parameter names against Release_3.5 source and prior downloaded corpus, not a new end-to-end pass. On failure inspect profile, actual QP, changed counts and first mismatch, repair or choose a test-only direct x265 Main10 encoder if overrides ineffective. Next SAO only after active parity gate. Main0.0.3 unchanged; stable0.0.4 after full P3.2. References: https://github.com/strukturag/libheif/blob/v1.17.6/libheif/plugins/encoder_x265.cc ; https://github.com/videolan/x265/blob/Release_3.5/source/common/param.cpp ; https://x265.readthedocs.io/en/release_3.3/cli.html .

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
| P3.2c.12b.2c-R1 Correct lossy CQP/profile fixtures | Current — CI pending |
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
