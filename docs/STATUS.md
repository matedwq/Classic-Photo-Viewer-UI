# Текущее состояние проекта

**2026-12-09 — P2.1d.1a Native AVX2 IDCT, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.1c.3b, run 48306616029](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48306616029) SUCCESS, source dffc6898936fa6f5bb5c64aa2b91a94dbae008b290e608ca84734fe91927430e. Windows/Linux 13/13; CMYK/YCCK analytical 40/40, 459 rejects, independent stored libjpeg/Pillow 2/2 (CMYK max0, YCCK max2 mean0.122807), GUI read-only/ACL/ADS and prior gates PASS. EXE 734208 bytes (717 KiB), [artifact](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48306616029/artifacts/16286515810).

## Release

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) published successfully via run 48297251962. Main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87, production-only source; published EXE 721408 bytes, baseline JPEG/BMP only. Do not automatically merge development or modify release. Private artwork distribution only pending rights check.

## Current work

P2.1d.1a: separate scalar/AVX2 IDCT translation units, per-source compiler flags (no global AVX2), CPUID XSAVE/OSXSAVE/AVX/AVX2 and XGETBV XMM/YMM checks, cached runtime dispatch, shared DC-only shortcut, double precision and original sum order without FMA. 8585 deterministic blocks for exact auto/scalar parity, direct AVX2 AC parity on supported CPU, diagnostic timing/checksum. 14th CTest, existing decoder gates unchanged. CI pending; actual old CPU launch and whole-photo speedup not yet qualified. Next SIMD color conversion after parity. ICC P6, 12-bit samples, SOF2 wide DQT, larger photo corpus remain open.

## Persistent constraints

C++23 native x64 AMD64, single EXE, static CRT, Win32/GDI display, no runtime external codec/WIC/GDI+/MFC. File/View and seven controls, English tooltips, strict read-only. Independent codec implementations, no JPEGSnoop source copying. Generated Microsoft artwork not committed; no public release before rights review. CLI commands one line. No user PNG support yet (internal native PNG exists). P1 qualified automatically; actual old OS launch, visible desktop parity and per-monitor DPI pending.
