# Текущее состояние проекта

**2026-12-10 — P2.4e.1 Native TIFF JPEG Compression7, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.4d.1a run 48452059996](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48452059996) SUCCESS, source c3edc92fff326522b601cb3fb434d8082bbfd1e3b879aa01653d63373a50c30d. Windows/Linux28/28, BigTIFF449 converted+64 independent writer exact, native2/2 and436 truncated,32 malformed, previous1639 classic exact; total2152 main corpus; WIC6/6. All mandatory gates PASS, optional Pillow JPEG SKIP. EXE783360 bytes, [artifact](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48452059996/artifacts/16355974992), [BigTIFF oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48452059996/artifacts/16358020622).

## Current work

P2.4e.1 native JPEG Compression7 reuses native JPEG entropy/IDCT/color pipeline, TIFF-controlled photometric/sampling, strict expected segment geometry, independent table state for each segment and optional UNDEFINED JPEGTables, reject local redefinition of global tables, ignore APP/COM, baseline 8-bit Huffman only. Classic/BigTIFF strips/tiles, chunky gray BlackIsZero/WhiteIsZero, RGB and YCbCr 1x1/2x1/2x2 with centered positioning and full-range default coefficients, explicit ReferenceBlackWhite. JPEG planar/alpha/CMYK, old Compression6, nonbaseline JPEG, nonstandard color ranges and chroma positioning deferred. Prior 256MiB input/canvas, block and512MiB work caps retained; JPEG SOF dimensions <=65535. Technical reference TIFF Tech Note2 https://libtiff.gitlab.io/libtiff/specification/technote2.html (no external code copied). Mandatory Linux160 independent libtiff JPEG fixtures across 4 table modes, endian, container, strips/tiles and5 color/sampling modes, max channel error5 and mean<=1 against libtiff RGBA (lossy JPEG, not exact); 11 invalid. Existing28 CTest and2152 corpus gates retained. CI pending. Next P2.4f GUI/read-only after qualification and scope review; then final. Other previously deferred layouts remain open. BigTIFF >4GiB not supported; no TIFF GUI yet. No production external codec.

## Release and constraints

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) remains unchanged; main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87. C++23 native x64 AMD64 single EXE, static CRT, Win32/GDI display only, no external production codec. Strict read-only. No GPL source copied; no public artwork distribution before rights review. Actual desktop parity, legacy OS launch and per-monitor DPI remain open.

## Stable release checkpoint after P2.4 (user decision, 2026-12-09)

After the complete P2.4 TIFF/BigTIFF implementation and final mandatory qualification, promote the qualified production sources to main and publish a new stable GitHub release with architecture explicitly identified as Windows x64 (AMD64). Proposed version: 0.0.2.0; suggested asset: ClassicPhotoViewer-0.0.2.0-windows-x64.exe, plus source archive. Update source/build version, About, PE metadata if present, README and release notes consistently. Keep production main clean: no test fixtures, diagnostic executables, reports or working artifacts in the release package; preserve development/test history on its working branch. Verify the final release build and mandatory regression/read-only gates, PE32+/AMD64 and imports; describe only qualified formats and OS support, preserve existing licensing/artwork distribution gate (do not publish unlicensed artwork). Existing stable 0.0.1.0 remains unchanged until this checkpoint. This decision does not authorize promotion or release before P2.4 final PASS.