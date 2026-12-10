# Текущее состояние проекта

**2026-12-10 — P2.4e.3 Native CCITT Fax (MH/T.4/T.6), CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.4e.2 run 48455405925](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48455405925) SUCCESS, source 860e43e2b5d3cb7929f01067c3b585be059b3c8909752ade8ae52f3bf45f6567. Windows/Linux28/28, RGB orientations64, JPEG orientations32, CMYK256 exact,6 malformed. Previous2312 TIFF, total2664, WIC6/6. Mandatory gates PASS; optional Pillow JPEG SKIP. EXE784384 bytes, [artifact](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48455405925/artifacts/16358751762), [oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48455405925/artifacts/16358193523).

## Current work

P2.4e.3 native CCITT Compression2 Modified Huffman, Compression3 Group3 1D/mixed2D with optional EOL alignment, Compression4 Group4 2D, both compressed FillOrder values; canonical packed MSB-first output, photometric0/1, strips/tiles and classic/BigTIFF. Standard terminating/makeup tables from TIFF Rev4 https://cool.culturalheritage.org/bytopic/imaging/std/tiff4.html ; fresh reference per block, pass/horizontal/vertical modes, bounded exact rows, optional end markers with zero byte padding, reject extension/uncompressed fax mode and invalid options. Width<=262144, aggregate padded fax pixels<=128Mi, existing256MiB input/canvas and512MiB expanded-work limits retained. No copied decoder implementation. New 29th CTest12 hand-built exact,10 malformed; Linux204 independent libtiff encoded files and sample oracle,6 malformed; 2664 prior corpus mandatory. CI pending.

## Scope review before GUI/release

Orientation1–8 and conventional unprofiled CMYK8/16 lossless now PASS. Remaining after CCITT: old JPEG6, JPEG CMYK/planar, non-JPEG YCbCr and non-default JPEG color ranges/positioning, compressed FillOrder2 for other codecs, legacy reversed LZW, associated WhiteIsZero/palette/packed alpha, signed/float and Predictor3. Explicitly assess remaining practical compatibility before GUI; unsupported variants must be documented. ICC/HDR and multipage P6, >256MiB random access P5. No TIFF GUI yet, no external production codec.

## Release and constraints

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) remains unchanged; main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87. C++23 native x64 AMD64 single EXE, static CRT, Win32/GDI display only, no external production codec. Strict read-only. No GPL source copied; no public artwork distribution before rights review. Actual desktop parity, legacy OS launch and per-monitor DPI remain open.

## Stable release checkpoint after P2.4 (user decision, 2026-12-09)

After the complete P2.4 TIFF/BigTIFF implementation and final mandatory qualification, promote the qualified production sources to main and publish a new stable GitHub release with architecture explicitly identified as Windows x64 (AMD64). Proposed version: 0.0.2.0; suggested asset: ClassicPhotoViewer-0.0.2.0-windows-x64.exe, plus source archive. Update source/build version, About, PE metadata if present, README and release notes consistently. Keep production main clean: no test fixtures, diagnostic executables, reports or working artifacts in the release package; preserve development/test history on its working branch. Verify the final release build and mandatory regression/read-only gates, PE32+/AMD64 and imports; describe only qualified formats and OS support, preserve existing licensing/artwork distribution gate (do not publish unlicensed artwork). Existing stable 0.0.1.0 remains unchanged until this checkpoint. This decision does not authorize promotion or release before P2.4 final PASS.