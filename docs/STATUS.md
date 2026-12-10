# Текущее состояние проекта

**2026-12-10 — P2.4e.4b TIFF FillOrder Interoperability, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.4e.4a run 48457621434](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48457621434) SUCCESS, source 96f5a0f00335a0cb8922d6b1a44a342ac847e97e9aa9d885e236644b56a26d30. Windows/Linux29/29, JPEG RGB planar/CMYK chunky/planar96/96, max1 worst mean0.0102,6 malformed; previous2868 corpus PASS, total2964. Optional Pillow JPEG SKIP; all mandatory gates PASS. [Windows x64 artifact](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48457621434/artifacts/16359629009), [JPEG separated oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48457621434/artifacts/16359244988).

## Current work

P2.4e.4b fixes FillOrder2 at storage-block boundary. Local independent libtiff experiment: 11 matched pairs at 8/16 bits (uncompressed, PackBits, LZW, both DEFLATE IDs; JPEG8): raw storage reversed bytewise for first10, JPEG unchanged. Reference https://libtiff.gitlab.io/libtiff/api/group__libtiff__private__image__transfers.html . Independently implemented bit reversal before decompression, canonical MSB output for all sample depths, fax consumes FillOrder itself, JPEG markers unchanged. Correct 18 prior synthetic PackBits FillOrder2 fixtures (reverse compressed bytes rather than pre-compression samples), keep counts and expected pixels, replace obsolete invalid16-bit FillOrder2 assertion with reserved0. Previous corpus2964 retained with corrected encoding. New Linux440 lossless libtiff-generated FillOrder2 fixtures, full native sample/analytical BGRA oracle,8 JPEG fixtures max5 mean1,4 malformed. CI pending. No external production codec. Existing29 CTest retained. Existing bounds retained; normalization uses one bounded raw-block scratch.

## Scope review before GUI/release

CCITT and JPEG CMYK/planar RGB/CMYK PASS. Remaining: old JPEG6, planar YCbCr and non-JPEG YCbCr/non-default JPEG color ranges, legacy reversed LZW, associated WhiteIsZero/palette/packed alpha, signed/float/Predictor3. Next P2.4e.4c remaining compatibility review; explicit release scope, not universal TIFF support. ICC/HDR and multipage P6, >256MiB random access P5. No TIFF GUI yet; P2.4f then final qualification.

## Release and constraints

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) remains unchanged; main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87. C++23 native x64 AMD64 single EXE, static CRT, Win32/GDI display only, no external production codec. Strict read-only. No GPL source copied; no public artwork distribution before rights review. Actual desktop parity, legacy OS launch and per-monitor DPI remain open.

## Stable release checkpoint after P2.4 (user decision, 2026-12-09)

After the complete P2.4 TIFF/BigTIFF implementation and final mandatory qualification, promote the qualified production sources to main and publish a new stable GitHub release with architecture explicitly identified as Windows x64 (AMD64). Proposed version: 0.0.2.0; suggested asset: ClassicPhotoViewer-0.0.2.0-windows-x64.exe, plus source archive. Update source/build version, About, PE metadata if present, README and release notes consistently. Keep production main clean: no test fixtures, diagnostic executables, reports or working artifacts in the release package; preserve development/test history on its working branch. Verify the final release build and mandatory regression/read-only gates, PE32+/AMD64 and imports; describe only qualified formats and OS support, preserve existing licensing/artwork distribution gate (do not publish unlicensed artwork). Existing stable 0.0.1.0 remains unchanged until this checkpoint. This decision does not authorize promotion or release before P2.4 final PASS.