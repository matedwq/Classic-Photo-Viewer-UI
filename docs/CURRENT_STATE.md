# Classic Photo Viewer — CURRENT STATE

Updated 2026-12-10. This is the canonical resume checkpoint for a new chat. Read this file, then inspect branch HEAD and latest GitHub Actions; the CI status below is at commit creation, not live.

## Current stage

**P3.2c.1 — Native HEVC CABAC Arithmetic Engine — implemented, CI pending.**
Development branch: [P1_native_ui_bmp](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/P1_native_ui_bmp).
[GitHub Actions](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions) — identify the push run for current branch HEAD (commit message P3.2c.1).
P3.2b.5 PASS [48542887846](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48542887846), qualified a88fbd81e8a6d206ecdae1a6225638dd57caf1cd6262cb49ae8d906e168252cc. Windows/Linux52/52; substreams32 positive+32 invalid+48 HEIC/72 pictures, 112/112; 2096 cumulative structural comparisons/rejections (not unique images). Scope YUV420 8/10-bit24 each, mono8/10-bit12 each,48 initial candidates. TIFF3412 exact+237 malformed, GUI buffered30/30, strict read-only/ACL and PE AMD64 0.0.3 894464 bytes six imports PASS. Optional Pillow JPEG/system libjpeg and original window comparison skipped. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48542887846/artifacts/16403572317) · [substreams oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48542887846/artifacts/16404331980).

P3.2c.1 introduces native bitwise CABAC arithmetic engine (9-bit offset, regular/MPS/LPS, bypass, termination, state transitions, bounded reads and generic initValue/QP mapping). Independent Python integer interval encoder shares normative probability tables but not decoder logic; expected 19456 context initializations, 384 synthetic streams/37632 bins with per-bin state/range/bit position/termination, 8 malformed fixtures. New 53rd CTest on both runners; preserve every prior mandatory gate. No actual HEVC syntax-context tables, CTU, coefficient, trailing-bit conformance or pixels yet. Next P3.2c.2 syntax-element context initialization and first CTU syntax, after CI PASS. No local full compile or Windows qualification; CI pending. Reference ITU-T H.265 clause 9.3.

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
| P3.2c.1 CABAC arithmetic engine | Current — CI pending |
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
