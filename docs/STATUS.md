# Текущее состояние проекта

**2026-12-09 — P2.1c.1b Progressive JPEG Independent & GUI Qualification, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.1c.1a, run 48299528024](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48299528024) SUCCESS, source 4a50a2f3633d5658e70cb1c78da5943bea1c90001f565968c137c536294320e7. Windows/Linux 9/9, progressive paired BGRA exact 4/4 including 422 restart1, WIC baseline 12/12, zlib 24/24, existing BMP/JPEG read-only/ACL/ADS PASS, native x64 PE machine 0x8664 / PE32+ 0x20b PASS. Pillow SKIP (not installed). EXE 731136 bytes (714 KiB), ZIP 569758 bytes. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48299528024/artifacts/16282641321). Original graphic pixels 119/119, original interactive reference Session 0 SKIP.

## Release

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) published successfully via run 48297251962. Main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87, production-only source; published EXE 721408 bytes, baseline JPEG/BMP only. Do not automatically merge development or modify release. Private artwork distribution only pending rights check.

## Current work

P2.1c.1b: no decoder algorithm changes. Export eight previously qualified JPEG fixtures to test folder; mandatory WIC comparison of four SOF0/SOF2 pairs, exact pair equality independently in both decoders, absolute gates for gray/444 and smooth 422, noisy 420 absolute differences reported but not gated because of chroma kernel variation. Add SOF2 mixed GUI/read-only and ACL/ADS tests with separate artifacts. Optional Linux system libjpeg development library (test only) generates six larger pairs, including 1025x769, random textures, 444/422/420 and restart intervals; strict equality across coding modes and existing Pillow error thresholds. Explicit SKIP if library unavailable. No runner package installation. CI pending. After PASS P2.1c.2 sequential multiscan. CMYK/YCCK, SIMD, camera corpus, legacy OS and manual visual parity pending. 256 MiB combined progressive memory budget, max 512 scans.

## Persistent constraints

C++23 native x64 AMD64, single EXE, static CRT, Win32/GDI display, no runtime external codec/WIC/GDI+/MFC. File/View and seven controls, English tooltips, strict read-only. Independent codec implementations, no JPEGSnoop source copying. Generated Microsoft artwork not committed; no public release before rights review. CLI commands one line. No user PNG support yet (internal native PNG exists). P1 qualified automatically; actual old OS launch, visible desktop parity and per-monitor DPI pending.
