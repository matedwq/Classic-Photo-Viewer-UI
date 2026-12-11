# Classic Photo Viewer — CURRENT STATE

Updated 2026-12-11. This is the canonical resume checkpoint for a new chat. Read this file, then inspect branch HEAD and latest GitHub Actions; the CI status below is at commit creation, not live.

**Owner instruction (2026-12-11): GitHub is the sole canonical project state.** Completed chats may be deleted at any time. Never depend on previous conversations, memory, or prior assistant messages to determine project status. On every new task read this checkpoint and HANDOFF.md, inspect the actual working branch HEAD, latest Actions jobs/logs/artifacts, and use the repository's documented requirements. In each implementation or repair commit update CURRENT_STATE.md, HANDOFF.md, STATUS.md, HISTORY.md and the relevant phase plan: confirmed prior commit/run and artifact links, measured results including skips/coverage gaps, changes, explicit decisions and constraints, current stage/CI pending, mandatory gates, next stage and release conditions. Store reproducible evidence in GitHub/runner artifacts, not in chat. Do not confuse CI pending or an identity-only comparison with full qualification. If repository access is unavailable, report the blocker instead of guessing.

## Current stage

**P3.2d.1 — Native visible YUV / SPS conformance crop — implemented, CI pending.**
Development branch: [P1_native_ui_bmp](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/P1_native_ui_bmp).
[GitHub Actions](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions) — inspect current HEAD push run.

P3.2c.12c.2 PASS [#148 / 48718432803](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48718432803), qualified bd18aa72509a4d1a356d4e3cd42b281d2b0cdfdf9a7062dc581f71f445c2e6dd. Both70/70 CTests;4 picture SAO format/merge/halo cases,28 invalid rejected. Final coded planes108/108 exact /2094080 samples /24 existing deferrals, zero failed. New SAO corpus36/36/442368 samples,16 active items,zero deferrals; independent changes Y/Cb/Cr8-bit12750/2644/2691,10-bit14406/3135/2843, total38469. BO1449 and EO37020 changes,4 BO/65 EO component CTUs,29 left/17 up merges on real encoded fixtures. Old48/48/1356800 samples; active deblock24/24/294912 samples; SAO DSP4096/4096/262144 samples/182984 changed/72 groups; TIFF3412 exact+237 malformed,GUI30/30,PE AMD64 0.0.3 894464 bytes six imports. Optional Pillow JPEG and original-window comparison SKIP. [Qualified EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48718432803/artifacts/16488519616) · [Final filtered corpus/report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48718432803/artifacts/16489676341). P3.2c initial-scope reconstruction and loop filtering PASS; real DST4, variable QP and wider syntax coverage remain outstanding.

P3.2d.1 — Native visible YUV / SPS conformance crop (CI pending). Split P3.2d into .1 visible YUV geometry and independent exact crop, .2 native chroma resampling / SDR YUV-to-BGRA conversion with independent pixel oracle. Add HevcVisiblePicture and reconstruct_hevc_visible; validate coded geometry, bit depth, chroma, all sample ranges, resource budget, overflow-safe crop offsets and SPS display dimensions; compact planes in place without allocating an extra full-frame buffer, preserve native depth and VUI metadata. HEVC conformance units are 2x2 luma for 420,1x1 for mono; do not conflate with HEIF clap/irot/imir or optional VUI default display window, which remain unapplied. 71st CTest144 exact analytic windows (all four edges, identity, both depths and chroma formats),32 invalid rejected, VUI retained. Test-only pinned FFmpeg driver adds explicit cropped AVFrame mode with AV_CODEC_FLAG_UNALIGNED and normal SAO; existing uncropped modes unchanged. Separate 8 direct x265 Main/Main10 HEIC (66x70,130x98,QP32,patterns2/3,8/10-bit,SAO enabled); actual SPS crop must be nonzero, visible dimensions exact, independent libheif structural/decode check and native pixel parity. Gate116/116 items across previous108 and new8,24 existing deferrals only,zero mismatch; new8/8/104160 visible YUV samples and real crops at both depths. Preserve earlier full coded-plane/SAO/deblock/regression gates. New CI not yet run; no local end-to-end build; actual x265 crop geometry, libheif handling and parity need verification. If new fixture generation or crop parity fails, diagnose rather than weaken. Next P3.2d.2 colour conversion: explicit matrix/range/chroma siting, deterministic BGRA8, separate ICC/HDR management scope. Real DST4 and variable-QP coverage still pending before final release. No production HEIF dispatch yet, no runtime dependencies. Main0.0.3 unchanged; stable0.0.4 after full P3.2.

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
| P3.2d.1 Visible YUV / SPS conformance crop | Current — CI pending |
| P3.2d.2 Native chroma/range/matrix conversion / BGRA | Pending |
| P3.2e Grid/alpha/derived/orientation | Pending |
| P3.2f GUI/strict read-only | Pending |
| P3.2g Final qualification/performance/regressions | Pending |
| 0.0.4 RC, clean main, stable release | Owner-approved after FULL P3.2 |
| P3.3 AVIF, P3.4 JPEG XL, P4 RAW/additional, P5 performance, P6 metadata/color/HDR, P7 Windows integration | Pending |

## Architecture and release rules

Windows AMD64 C++23 Portable single EXE, static CRT, native decoding, Win32/GDI UI; no WIC/GDI+ or third-party runtime codecs. External libheif/x265/libde265 et al are independent test-only oracles. Linux portable-codec and Windows self-hosted runners. Source read-only, no modification/export/sidecars. Original Windows classic appearance; captured graphics stay out of repository, public redistribution rights unresolved. MIT author matedwq, BSD notices where applicable. HEVC patent/licensing review separate. Keep private visibility, do not silently change appearance or claim rights clearance.

Stable [0.0.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.3) already published and owner accepted. Main production-only commit 6be34b856d3c4c1b508a40219fef53bbff5122bfdd28ac6171ecaf85b0b3edab. Do not alter main until full P3.2 qualification. Owner instruction 2026-12-10: after all P3.2 finish, version0.0.4, qualify RC, clean production sources/build metadata/license/README only in main; no development tests/tools/docs/workflows/artifacts; keep working branch. Verify clean main build and publish exact qualified EXE with hash, applicable notices, About version/AMD64/author/license and initially unselected license text. No public distribution without rights review. Publish stable before AVIF. All codecs Portable first, then optimized Explorer thumbnail handler/installer, no system DLL replacement.

## Known limitations / next actions

HEIF/HEVC is NOT yet enabled in production viewer. Final coded-plane reconstruction, deblocking and SAO qualified for initial subset; visible crop CI pending, no RGB or production pixel output yet. Current subset direct hvc1, independent IDR I, single layer/temporal zero. Grid/alpha composition, camera corpus, odd sizes, transforms, profile coverage, HRD, CRA/non-IDR, dependent/inter slices, scaling matrix expansion, actual tile/WPP/CABAC syntax integration, color conversion and Range Extension execution not yet implemented or qualified. Container alpha relationships only read. Explicitly distinguish valid-but-unsupported from corrupt syntax. Do not count structural PASS as decoded-image PASS. For each next turn: verify HEAD and CI job logs/artifacts, fix failure or implement next stage, update this file and detailed docs in same commit, push and report actual run/last successful EXE. 

Detailed [HEIF_PLAN.md](HEIF_PLAN.md), [HANDOFF.md](HANDOFF.md), [PROJECT_PLAN.md](PROJECT_PLAN.md), [DEVELOPMENT_STAGES.md](DEVELOPMENT_STAGES.md), [STATUS.md](STATUS.md), [HISTORY.md](HISTORY.md).
