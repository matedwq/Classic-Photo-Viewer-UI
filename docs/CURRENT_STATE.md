# Classic Photo Viewer — CURRENT STATE

Updated 2026-12-11. This is the canonical resume checkpoint for a new chat. Read this file, then inspect branch HEAD and latest GitHub Actions; the CI status below is at commit creation, not live.

**Owner instruction (2026-12-11): GitHub is the sole canonical project state.** Completed chats may be deleted at any time. Never depend on previous conversations, memory, or prior assistant messages to determine project status. On every new task read this checkpoint and HANDOFF.md, inspect the actual working branch HEAD, latest Actions jobs/logs/artifacts, and use the repository's documented requirements. In each implementation or repair commit update CURRENT_STATE.md, HANDOFF.md, STATUS.md, HISTORY.md and the relevant phase plan: confirmed prior commit/run and artifact links, measured results including skips/coverage gaps, changes, explicit decisions and constraints, current stage/CI pending, mandatory gates, next stage and release conditions. Store reproducible evidence in GitHub/runner artifacts, not in chat. Do not confuse CI pending or an identity-only comparison with full qualification. If repository access is unavailable, report the blocker instead of guessing.

## Current stage

**P3.2d.2-R1 — Fix colour probe build — implemented, CI pending.**
Development branch: [P1_native_ui_bmp](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/P1_native_ui_bmp).
[GitHub Actions](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions) — inspect current HEAD push run.

P3.2d.2 FAIL [#150 / 48722026233](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48722026233), revision 318e62bdbfb8e321530e8d308dfddeaef0db1a5ccf7323a3864af944d35e8e58. Both Windows (job149770483305) and Linux (job149770482900) build failed before CTest: tools/hevc_color_probe.cpp declares const HevcConfig* cfg for hvcC then auto cfg for HevcColorConfig in same scope (MSVC C2374/C2086/C2371/C2665, GCC conflicting declaration and member/type errors). No new executed CTest, color corpus, end-to-end RGB result or qualified EXE for #150; not evidence of a native conversion algorithm defect. Last full green [#149 EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48720054473/artifacts/16488933464) / visible report [16490286959](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48720054473/artifacts/16490286959):71/71 both,116/116 visible items/2146560 exact samples/24 existing deferrals,24 real crops.

P3.2d.2-R1 — Fix colour probe build (CI pending). Rename the second cfg (VUI colour configuration) to color consistently at declaration, BGRA call and metadata print. Preserve hvcC pointer and all native production sources, mathematical oracle, fixture generator, full qualification requirements unchanged. Local isolated preflight in Debian GCC14.2.0/Python3.13.5: copied the actual hevc_color.cpp/.hpp, hevc_color_tests.cpp, hevc_color_vectors_probe.cpp, hevc_color_reference.py and verify_hevc_color_vectors.py from revision 318e62bdbfb8e321530e8d308dfddeaef0db1a5ccf7323a3864af944d35e8e58, using minimal equivalent HevcVisiblePicture/HevcVui/HevcSamplePlane/Image type declarations in place of the full dependency headers. Built both unit and vector executables with -std=c++23 -O1 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all; unit120/120 range/matrix/depth/siting cases and10 invalid rejected PASS; exact Fraction oracle480/480 vectors/47520 bytes/120 configurations/0 failed PASS; no sanitizer diagnostics. Local copied hevc_color.cpp SHA256 744c81c9efb6611f7b0a069f8250bfef8c06f41defc1ba1625965e769134e3ac; local report SHA256 d6edd3d109f2b0562ccd8631ba9ae4b7e9e370e722d2e7d0c8c85afd62ca58c0. This is isolated preliminary evidence, not full repo build, fixed probe integration test, or real encoded HEIC qualification. New CI must pass both72/72 CTests,480/480 exact vectors,24 new VUI fixtures and140/140 qualified BGRA items with24 existing deferrals, exact metadata, <=1 RGB rounding tolerance and <=0.1% nonexact bytes per picture (minimum4), alpha exact, 104592 new pixels and both depths/three matrices/both ranges/six sitings per depth; all previous gates retained. Next P3.2e only after FULL CI PASS. Native production unchanged, Main0.0.3 unchanged; no new dependencies; stable0.0.4 after full P3.2.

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
| P3.2d.2 Native chroma/range/matrix conversion / BGRA | FAIL: test probe build |
| P3.2d.2-R1 Fix colour probe build | Current — CI pending |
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
