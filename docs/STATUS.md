# Текущее состояние проекта

**2026-12-10 — P2.4f.1 TIFF/BigTIFF GUI & Strict Read-Only, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md) · [TIFF scope](TIFF_SCOPE.md).

## Последний успешный checkpoint

[P2.4e.4b run 48458489598](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48458489598) SUCCESS, source d2b773945b2e13059b1db923c2958e2c50d55a43712ed6610921aa9243a5df15. Windows/Linux29/29, FillOrder2 lossless440 exact + JPEG8 within max5/mean1,4 malformed. JPEG separated96 max1/worst mean0.0102; previous2964 corpus PASS, total3412. WIC6/6, all mandatory gates PASS, optional Pillow JPEG SKIP. EXE784384 bytes, [artifact](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48458489598/artifacts/16360116875), [FillOrder oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48458489598/artifacts/16358864663).

## Current work

P2.4e.4c review records qualified core and explicit unsupported profiles in TIFF_SCOPE.md; practical profile boundary for 0.0.2.0, not universal support. P2.4f.1 connects Classic/BigTIFF II/MM magic42/43 to native decode_image; open dialog filters and case-insensitive folder navigation for tif/tiff/btf/tf8/bigtiff; static images use common transactional load, alpha compositor and read-only input; no new save/write/registration behavior. Existing native TIFF and BigTIFF positive tests exercise dispatch, four malformed signature cases added. Windows generated fixtures classic RGBA9x5 and oriented BigTIFF5x9->9x5, corrupt TIFF, BMP and JPEG: verify exact first pixels, no animation timer, alpha normal/fullscreen, rotate/zoom/pan, failed open preserves image, skip corrupt, mixed navigation/slideshow/wrap, reopen exact. Reuse full snapshot and NTFS deny-write/delete/attribute/directory ACL + ADS qualification. Prior29 CTest and3412 core corpus gates retained; CI pending. Next P2.4g final qualification incl real production dispatch, release packaging and all regression checks. No production external codec. No main/release until final PASS.

## Release and constraints

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) remains unchanged; main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87. C++23 native x64 AMD64 single EXE, static CRT, Win32/GDI display only. Strict read-only. No GPL source copied; no public artwork distribution before rights review. Actual desktop parity, legacy OS launch and per-monitor DPI remain open. See TIFF_SCOPE.md for unsupported TIFF profiles and memory limits.

## Stable release checkpoint after P2.4 (user decision, 2026-12-09)

After the complete P2.4 TIFF/BigTIFF implementation and final mandatory qualification, promote the qualified production sources to main and publish a new stable GitHub release with architecture explicitly identified as Windows x64 (AMD64). Proposed version: 0.0.2.0; suggested asset: ClassicPhotoViewer-0.0.2.0-windows-x64.exe, plus source archive. Update source/build version, About, PE metadata if present, README and release notes consistently. Keep production main clean: no test fixtures, diagnostic executables, reports or working artifacts in the release package; preserve development/test history on its working branch. Verify the final release build and mandatory regression/read-only gates, PE32+/AMD64 and imports; describe only qualified formats and OS support, preserve existing licensing/artwork distribution gate (do not publish unlicensed artwork). Existing stable 0.0.1.0 remains unchanged until this checkpoint. This decision does not authorize promotion or release before P2.4 final PASS.