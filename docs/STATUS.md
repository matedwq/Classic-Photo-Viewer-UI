# Текущее состояние проекта

**2026-12-09 — P2.1d.3a Final JPEG Whole-Image Qualification, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.1d.2a, run 48315355415](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48315355415) SUCCESS, source 65ebf7c910f67ca6fbcfdaad53901d82209f7c8267427ca1cf43e8eca5b788b5. Windows/Linux 15/15; exhaustive YCbCr 16777216/16777216 exact, tails/guards258/258, Windows color 182.163 -> 16.7182 ms (10.8961x), Linux 131.487 -> 16.6327 ms (7.90535x), checksum817 both. IDCT Windows6.84642x/Linux5.92068x. All independent JPEG, GUI/read-only/ACL/ADS, graphics and AMD64 gates PASS. EXE738816 bytes (721.5 KiB), [artifact](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48315355415/artifacts/16289503843).

## Release

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) published successfully via run 48297251962. Main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87, production-only source; published EXE 721408 bytes, baseline JPEG/BMP only. Do not automatically merge development or modify release. Private artwork distribution only pending rights check.

## Current work

P2.1d.3a: test-only scalar library with separate symbols, no AVX2 translation units, compile-time disabled detection and calls; linked only into jpeg_final_tests beside normal cpv_codec. Four deterministic large synthetic baseline/progressive pairs (gray,444,422,420 up to 4033x3025), AC texture, odd edges, restart interval23, exact whole-image BGRA across automatic and scalar plus coding modes, 8 truncation cases rejected in both; timing with input already in memory, alternating order, no speed threshold. 16th mandatory CTest. Additional Windows WIC independently encoded/decoded four large cases, existing pixel tolerances unchanged; compare auto/scalar across all previously exported JPEG corpora and new WIC files. Report artifacts, no new runtime dependency. CI pending. Actual non-AVX2 hardware and real camera photographs remain untested; 12-bit precision, SOF2 wide DQT, ICC deferred. Next P2.1d.3b if actual failure or measured bottleneck needs correction, otherwise P2.2 native user PNG.

## Persistent constraints

C++23 native x64 AMD64, single EXE, static CRT, Win32/GDI display, no runtime external codec/WIC/GDI+/MFC. File/View and seven controls, English tooltips, strict read-only. Independent codec implementations, no JPEGSnoop source copying. Generated Microsoft artwork not committed; no public release before rights review. CLI commands one line. No user PNG support yet (internal native PNG exists). P1 qualified automatically; actual old OS launch, visible desktop parity and per-monitor DPI pending.
