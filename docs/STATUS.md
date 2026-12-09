# Текущее состояние проекта

**2026-12-09 — P2.1d.2a Native AVX2 YCbCr color conversion, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.1d.1a, run 48307844881](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48307844881) SUCCESS, source 4df997a966810ce4ae88d6fef7878e8d2580ae2435e27f4423cd6a90da78c0c8. Windows/Linux 14/14; auto/scalar IDCT 8585/8585 exact on both, AVX2 supported, benchmark Windows 70.514 -> 10.3273 ms (6.82792x), Linux 53.5844 -> 9.04209 ms (5.92611x), checksum 8375933 both. All independent JPEG, GUI/read-only/ACL/ADS, graphics and PE AMD64 gates PASS. EXE 736256 bytes (719 KiB), [artifact](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48307844881/artifacts/16287701060).

## Release

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) published successfully via run 48297251962. Main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87, production-only source; published EXE 721408 bytes, baseline JPEG/BMP only. Do not automatically merge development or modify release. Private artwork distribution only pending rights check.

## Current work

P2.1d.2a: isolated AVX2 YCbCr-to-BGRA color conversion, same double precision and scalar operation order, no FMA, existing CPUID/XGETBV gate, scalar tail/fallback, exact four-byte plane reads. 444 direct planes, subsampled components use existing centered interpolation into bounded 256-pixel chunks (768 bytes scratch). Grayscale/RGB/CMYK/YCCK renderer unchanged. 15th CTest exhaustively compares all 16,777,216 YCbCr combinations auto/scalar, 258 unaligned lengths/tails and output guards, diagnostic 8Mi-pixel benchmark. Existing regression gates unchanged. CI pending; no new speedup claim until measurement. Next P2.1d.3 final JPEG qualification including end-to-end benchmark and fallback validation; consider optimizing subsampling only if measured bottleneck. Actual old CPU launch, large photo corpus, ICC P6, 12-bit precision and SOF2 wide DQT pending.

## Persistent constraints

C++23 native x64 AMD64, single EXE, static CRT, Win32/GDI display, no runtime external codec/WIC/GDI+/MFC. File/View and seven controls, English tooltips, strict read-only. Independent codec implementations, no JPEGSnoop source copying. Generated Microsoft artwork not committed; no public release before rights review. CLI commands one line. No user PNG support yet (internal native PNG exists). P1 qualified automatically; actual old OS launch, visible desktop parity and per-monitor DPI pending.
