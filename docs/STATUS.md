# Текущее состояние проекта

**2026-12-10 — P2.4d.1a BigTIFF probe correction, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.4c.1 run 48363268538](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48363268538) SUCCESS, source a6b47058e6fc823cb393e61e38549d09864c4834da83e25c8c78e383f6d7ff36. Windows/Linux 27/27; tiles284 analytical and libtiff tile bytes exact,32 independent libtiff writer exact,14 malformed; previous1323 strips PASS, total1639 TIFF. WIC6/6; all mandatory gates PASS, optional Pillow JPEG SKIP. EXE783360 bytes, [artifact](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48363268538/artifacts/16314711138), [tiles oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48363268538/artifacts/16314226143).

## Current work

P2.4d.1 BigTIFF magic43, 8-byte offset size and zero reserved field, uint64 directory count/offsets, 20-byte entries, 8-byte inline value fields, SHORT/LONG/LONG8 arrays, checked 64-bit ranges before span conversion, explicit scalar narrowing checks; classic magic42 path retained. First IFD only, even IFD alignment accepted for interoperability, input/canvas256MiB, block-group256MiB, DEFLATE64MiB/block, expanded work512MiB, <=1048576 block entries and4096 IFD entries. BigTIFF container syntax supported within existing budgets, NOT >4GiB file reading; future random-access/large-image work P5. New 28th CTest2 exact +436 truncated, Linux449 converted classic analytical hashes exact and64 independent libtiff BigTIFF writer fixtures across endian/strips/tiles/compression/predictor/planar,32 malformed including high-32-bit offsets/counts and invalid header. Previous1639 corpus mandatory. Initial CI failed at empty-input probe; correction P2.4d.1a pending. Next P2.4e JPEG compression; then GUI/read-only and final qualification. CMYK, orientation other than1, legacy LZW, Predictor3, compressed FillOrder2 and previously deferred layouts remain open. No TIFF GUI yet; no external production codec.

## Release and constraints

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) remains unchanged; main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87. C++23 native x64 AMD64 single EXE, static CRT, Win32/GDI display only, no external production codec. Strict read-only. No GPL source copied; no public artwork distribution before rights review. Actual desktop parity, legacy OS launch and per-monitor DPI remain open.

## Stable release checkpoint after P2.4 (user decision, 2026-12-09)

After the complete P2.4 TIFF/BigTIFF implementation and final mandatory qualification, promote the qualified production sources to main and publish a new stable GitHub release with architecture explicitly identified as Windows x64 (AMD64). Proposed version: 0.0.2.0; suggested asset: ClassicPhotoViewer-0.0.2.0-windows-x64.exe, plus source archive. Update source/build version, About, PE metadata if present, README and release notes consistently. Keep production main clean: no test fixtures, diagnostic executables, reports or working artifacts in the release package; preserve development/test history on its working branch. Verify the final release build and mandatory regression/read-only gates, PE32+/AMD64 and imports; describe only qualified formats and OS support, preserve existing licensing/artwork distribution gate (do not publish unlicensed artwork). Existing stable 0.0.1.0 remains unchanged until this checkpoint. This decision does not authorize promotion or release before P2.4 final PASS.


## P2.4d.1a — BigTIFF empty-input probe correction

Run [48449186950](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48449186950), source cb5620c95b198783a692ef598ef689841183017647f9963b6b8e00247261621f, overall FAILURE (Windows SUCCESS, Linux FAILURE at BigTIFF oracle). Windows/Linux CTest28/28, native BigTIFF2/2 and436 truncated, previous1639 classic TIFF exact, WIC6/6; 449 converted +64 libtiff-written BigTIFF completed without assertion, first16 malformed cases reached rejection before header-prefix-0 failed. Root cause: tiff_decode_probe rejected empty input with "input size" before decode_tiff; oracle requires decoder's "invalid or unsupported TIFF". The direct C++ test already confirms empty input rejection by the core. Correction: allow zero-byte input through the diagnostic probe, avoid a zero-length stream read, keep negative/oversize and I/O checks, and retain strict error/output assertions for all32 malformed cases. Add separate positive-group log summaries and richer failure diagnostics. No decoder core changes or reduced test criteria. Full regression rerun mandatory, no formal BigTIFF PASS until successful. Previous qualified checkpoint remains P2.4c.1. Next JPEG compression only after PASS. Stable Windows x64 release checkpoint unchanged.
