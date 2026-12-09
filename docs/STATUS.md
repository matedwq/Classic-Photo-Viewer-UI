# Текущее состояние проекта

**2026-12-09 — P2.1c.2b Extended Sequential SOF1 (8-bit samples), CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.1c.2a, run 48301777438](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48301777438) SUCCESS, source 6ea3f770045f45fbf204f33e5a67e13c02671756b8f9080bb589963a3610e296. Windows/Linux 10/10, sequential multiscan native pairs 3/3 exact, WIC 3/3 max error3 max mean0.276525, 1324 malformed/truncated rejected; progressive WIC4/4, baseline WIC12/12, zlib24/24, existing GUI/read-only/ACL/ADS and AMD64 PE32+ PASS. EXE 731648 bytes (714.5 KiB), ZIP 570066 bytes. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48301777438/artifacts/16283916398). [Multiscan oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48301777438/artifacts/16284926345). Pillow and optional system libjpeg unavailable on Linux; original interactive reference Session 0 SKIP.

## Release

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) published successfully via run 48297251962. Main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87, production-only source; published EXE 721408 bytes, baseline JPEG/BMP only. Do not automatically merge development or modify release. Private artwork distribution only pending rights check.

## Current work

P2.1c.2b: SOF1 extended sequential 8-bit samples, 8/16-bit DQT, selected wide quantization tables permitted only for SOF1 (SOF0 and SOF2 wide DQT remain unsupported). Big-endian quantizers, zero and selector checks, pre-rounding saturation. Single/multiple scans reuse sequential path. 12 equivalent transformed SOF1 pairs (same encoded coefficients, changed marker and DQT representation), plus six analytical grayscale fixtures including genuine quantizer 512, signed DC, nonzero AC, extreme saturation stress. Locally verified first four analytical fixtures with Pillow 12.3.0/libjpeg; extreme 65535 fixtures are safety stress, not oracle parity. Mandatory WIC 3 transformed pairs, mixed SOF0 multiscan/SOF1 GUI/Read-Only and ACL/ADS. CI pending. 12-bit sample precision, SOF2 wide DQT, CMYK/YCCK, larger progressive corpus, camera photographs remain open. Next P2.1c.3 after PASS.

## Persistent constraints

C++23 native x64 AMD64, single EXE, static CRT, Win32/GDI display, no runtime external codec/WIC/GDI+/MFC. File/View and seven controls, English tooltips, strict read-only. Independent codec implementations, no JPEGSnoop source copying. Generated Microsoft artwork not committed; no public release before rights review. CLI commands one line. No user PNG support yet (internal native PNG exists). P1 qualified automatically; actual old OS launch, visible desktop parity and per-monitor DPI pending.
