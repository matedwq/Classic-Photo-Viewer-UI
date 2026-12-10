# Текущее состояние проекта

**2026-12-10 — P2.4g.1 Final TIFF Qualification / 0.0.2.0 candidate, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md) · [TIFF scope](TIFF_SCOPE.md).

## Последний успешный checkpoint

[P2.4f.1 run 48459633511](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48459633511) SUCCESS, source dd1996ea53ce9dfd23a9dcc08bda53c83207b8a6a704e751c7d0ca59b769f6bc. Mandatory Windows/Linux gates PASS, prior3412 core corpus, native dispatch and WIC6/6, GUI TIFF/BigTIFF exact pixel and alpha/rotation/zoom/pan/navigation/slideshow PASS, snapshot9/9 normal and9/9 ACL,6/6 allowed+6/6 denied,3/3 ADS. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48459633511/artifacts/16360268486), [read-only](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48459633511/artifacts/16360218726), [ACL](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48459633511/artifacts/16360413517). Optional Pillow JPEG SKIP.

## Current work

P2.4g.1 bumps development candidate version to0.0.2.0, synchronizes About via generated version.hpp, replaces stale build-stage label with Windows x64 (AMD64), adds PE VERSIONINFO resource (matedwq, MIT, product/file version). Linux final corpus replay: require all3412 prior TIFF valid fixtures through actual decode_image and direct TIFF core, exact parity and source SHA256 unchanged; all generated .invalid files rejected by production dispatcher, no output. Independent reference gates retained; no weakening of error checks. Windows adds four real production EXE command-line launches (classic and BigTIFF, normal and denied ACL), title checks and graceful exit within existing snapshots; PE gate checks AMD64/PE32+ GUI, file/product version, author, native import allowlist, no delay imports, file SHA256. Full regression and29 CTest retained. No TIFF decoder changes. CI pending, not a stable release.

## Release gate

After P2.4g PASS prepare clean production main/release candidate, verify reproducible build and licensing. Existing workflow captures original Windows artwork for private qualification; public distribution of that payload is NOT authorized by this milestone. Public artifact requires rights clearance or independently licensed/recreated graphics with appropriate qualification. Main and0.0.1.0 remain unchanged. Actual desktop parity, legacy OS launch and per-monitor DPI remain open. Scope/limits in TIFF_SCOPE.md. No automatic associations, no writes, no external production codec.

## Stable release checkpoint after P2.4 (user decision, 2026-12-09)

After the complete P2.4 TIFF/BigTIFF implementation and final mandatory qualification, promote the qualified production sources to main and publish a new stable GitHub release with architecture explicitly identified as Windows x64 (AMD64). Proposed version: 0.0.2.0; suggested asset: ClassicPhotoViewer-0.0.2.0-windows-x64.exe, plus source archive. Update source/build version, About, PE metadata if present, README and release notes consistently. Keep production main clean: no test fixtures, diagnostic executables, reports or working artifacts in the release package; preserve development/test history on its working branch. Verify the final release build and mandatory regression/read-only gates, PE32+/AMD64 and imports; describe only qualified formats and OS support, preserve existing licensing/artwork distribution gate (do not publish unlicensed artwork). Existing stable 0.0.1.0 remains unchanged until this checkpoint. This decision does not authorize promotion or release before P2.4 final PASS.