# Текущее состояние проекта

**2026-12-10 — P2.4 COMPLETE; 0.0.2.0 private stable release preparation.**

Рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md) · [TIFF scope](TIFF_SCOPE.md).

## Последний успешный checkpoint

[P2.4g.1a run 48470178512](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48470178512) SUCCESS, source 48b7bf121eea3786fcb49057a7c65dc0dd3ca05f2f1dff7edbe92ef1ce6fb107. Windows/Linux29/29; TIFF3412/3412 direct/dispatcher exact,237 malformed rejected, source hashes unchanged; production EXE launches4/4 and graceful close, read-only snapshots9/9 normal/ACL, ACL6+6 and ADS3/3. Runner Session0 windows invisible, explains prior .NET lookup failure. PE version0.0.2.0 AMD64 PE32+ GUI,817152 bytes, imports COMCTL32,USER32,GDI32,SHELL32,COMDLG32,KERNEL32 only. All mandatory gates PASS, optional Pillow JPEG SKIP. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48470178512/artifacts/16365771262) · [final TIFF](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48470178512/artifacts/16364938684) · [PE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48470178512/artifacts/16366540033).

## Release checkpoint

User decision: stable0.0.2.0 after P2.4. Main promoted to clean production commit 6a5dcf11c22fb1dc8e994b77b4cdd652cfbb71e12a8feda9598d9778b5482328, 56 files, no tests/tools/workflows/diagnostics/artwork; inactive visual/pack probe branches removed, production-only CMake and README. All codec sources retained from qualified revision. Repository private verified. Release workflow release-0.0.2.0.yml gates publication on clean-main fallback build, actual qualified run/artifact SHA256 archives, matching PE report and final TIFF report, private repo and exact main ref; publishes the original fully tested artwork-bearing EXE, NOT rebuilt fallback. Draft upload checked before publish; no overwrite of existing tag/release. GitHub source archive points to clean main. Pending workflow results, not yet published. Original artwork public distribution unresolved; no public publishing. Physical desktop parity, legacy OS launch and DPI open. TIFF limits in TIFF_SCOPE.md.

## Next

After confirmed publication, P3.1 Native WebP. Retain working branch history and full regression gates; no production external codec. 0.0.1.0 preserved.
