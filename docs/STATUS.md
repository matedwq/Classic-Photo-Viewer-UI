# Текущее состояние проекта

**2026-12-10 — P2.4e.2 TIFF Orientation & Conventional CMYK, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.4e.1 run 48454010603](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48454010603) SUCCESS, source e35ddeb84e865b41ed5eda7693e198b56581e7d64ceeba05ca5325114d2bbe12. Windows/Linux28/28; JPEG TIFF160/160 within max5/mean1, observed max1 and worst mean0.0098; 11 invalid rejected. Previous2152 TIFF exact, total2312 corpus; WIC6/6, mandatory gates PASS, optional Pillow JPEG SKIP. EXE784384 bytes, [artifact](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48454010603/artifacts/16358552001), [JPEG oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48454010603/artifacts/16356839587).

## Current work

P2.4e.2 scope review found TIFF orientation2–8 and conventional CMYK as practical pre-GUI gaps. Implement orientation1–8 direct coordinate mapping for all supported codecs, no additional full raster; swap dimensions for5–8. Add Separated photometric5 four-ink CMYK unsigned8/16-bit, chunky/planar, existing lossless compressions and Predictor2, classic/BigTIFF strips/tiles; rounded unprofiled subtractive conversion at source precision; explicit InkSet1/NumberOfInks4, reject spot names and alpha. Mandatory Linux64 RGB orientation exact,256 CMYK analytical/native libtiff samples exact (8-bit orientation1 additionally independent RGBA tolerance2),32 JPEG orientation metamorphic exact,6 malformed. Baseline orientation-invalid fixture now9 rather than newly supported6. Existing28 CTest and2312 corpus gates retained. CI pending.

## Scope review before GUI/release

P2.4e.2 is an added compatibility substage; do not call TIFF universally supported. Remaining gaps for explicit evaluation before final qualification: legacy OJPEG6, JPEG CMYK and planar, non-JPEG YCbCr and non-default JPEG color ranges/positioning, compressed FillOrder2, old reversed LZW, associated WhiteIsZero/palette/packed alpha, bilevel fax CCITT, signed/float samples and Predictor3. These are not silently declared PASS; prioritize practical compatibility and record unsupported variants in final release notes. ICC/HDR, multipage presentation remain P6; large random-access >256MiB P5. No TIFF GUI yet; next scope closure/GUI P2.4f after CI PASS, then final qualification. No production external codec.

## Release and constraints

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) remains unchanged; main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87. C++23 native x64 AMD64 single EXE, static CRT, Win32/GDI display only, no external production codec. Strict read-only. No GPL source copied; no public artwork distribution before rights review. Actual desktop parity, legacy OS launch and per-monitor DPI remain open.

## Stable release checkpoint after P2.4 (user decision, 2026-12-09)

After the complete P2.4 TIFF/BigTIFF implementation and final mandatory qualification, promote the qualified production sources to main and publish a new stable GitHub release with architecture explicitly identified as Windows x64 (AMD64). Proposed version: 0.0.2.0; suggested asset: ClassicPhotoViewer-0.0.2.0-windows-x64.exe, plus source archive. Update source/build version, About, PE metadata if present, README and release notes consistently. Keep production main clean: no test fixtures, diagnostic executables, reports or working artifacts in the release package; preserve development/test history on its working branch. Verify the final release build and mandatory regression/read-only gates, PE32+/AMD64 and imports; describe only qualified formats and OS support, preserve existing licensing/artwork distribution gate (do not publish unlicensed artwork). Existing stable 0.0.1.0 remains unchanged until this checkpoint. This decision does not authorize promotion or release before P2.4 final PASS.