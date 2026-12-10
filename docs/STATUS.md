# Текущее состояние проекта

**2026-12-10 — P2.4e.4a TIFF JPEG CMYK & Planar RGB/CMYK, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.4e.3 run 48456606840](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48456606840) SUCCESS, source 0fd72f35b151e94dff4f79db9fedd3519dd2e6c9c746570c057c1e543a3a85b7. Windows/Linux29/29, native fax12/12 and10 malformed, independent libtiff writer/sample204/204 exact,6 malformed; previous2664 TIFF gates PASS, total2868 main corpus. WIC6/6; mandatory gates PASS, optional Pillow JPEG SKIP. EXE784384 bytes, [artifact](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48456606840/artifacts/16360405042). No separately surfaced fax report artifact in queried listing.

## Current work

P2.4e.4a adds JPEG7 8-bit baseline conventional four-ink CMYK chunky and planar RGB/CMYK (also single-component grayscale separate layout). TIFF controls normal ink polarity, not standalone Adobe APP14 convention. Planar segments decode individually with fresh tables/state, then combine by TIFF plane order into oriented BGRA; existing block-group cap includes four-byte grayscale intermediate per plane. All existing JPEG tags/geometry/budgets retained. Independent Linux96 libtiff-generated files across II/MM, classic/BigTIFF, strips/tiles, RGB planar + CMYK chunky/planar, four JPEGTables modes; libtiff decoded samples used for expected BGRA, max channel5 and mean<=1,6 malformed. Existing29 CTest and2868 corpus retained. CI pending. JPEG YCbCr planar deferred for distinct subsampled-plane geometry and upsampling; old JPEG6, arbitrary ink sets, JPEG alpha, progressive/extended JPEG-in-TIFF not supported. Previous malformed CMYK test renamed to non-JPEG payload; invalid bytes unchanged.

## Scope review before GUI/release

CCITT MH/Group3/Group4 now PASS (no uncompressed extension). Remaining: old JPEG6, planar YCbCr and non-JPEG YCbCr/non-default JPEG color ranges, compressed FillOrder2 for other codecs (audit PackBits synthetic fixtures against independent writer), legacy reversed LZW, associated WhiteIsZero/palette/packed alpha, signed/float/Predictor3. Next P2.4e.4b FillOrder interoperability and scope closure; assess remaining YCbCr/OJPEG/other variants explicitly, document unsupported in release rather than claim universal support. ICC/HDR and multipage P6, >256MiB random access P5. No TIFF GUI yet, no external production codec.

## Release and constraints

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) remains unchanged; main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87. C++23 native x64 AMD64 single EXE, static CRT, Win32/GDI display only, no external production codec. Strict read-only. No GPL source copied; no public artwork distribution before rights review. Actual desktop parity, legacy OS launch and per-monitor DPI remain open.

## Stable release checkpoint after P2.4 (user decision, 2026-12-09)

After the complete P2.4 TIFF/BigTIFF implementation and final mandatory qualification, promote the qualified production sources to main and publish a new stable GitHub release with architecture explicitly identified as Windows x64 (AMD64). Proposed version: 0.0.2.0; suggested asset: ClassicPhotoViewer-0.0.2.0-windows-x64.exe, plus source archive. Update source/build version, About, PE metadata if present, README and release notes consistently. Keep production main clean: no test fixtures, diagnostic executables, reports or working artifacts in the release package; preserve development/test history on its working branch. Verify the final release build and mandatory regression/read-only gates, PE32+/AMD64 and imports; describe only qualified formats and OS support, preserve existing licensing/artwork distribution gate (do not publish unlicensed artwork). Existing stable 0.0.1.0 remains unchanged until this checkpoint. This decision does not authorize promotion or release before P2.4 final PASS.