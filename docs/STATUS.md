# Текущее состояние проекта

**Актуально на 2026-12-09, P2.1b.2 завершён; релиз 0.0.1.0 готовится.** Это краткий текущий checkpoint; старые записи перенесены без потерь в [HISTORY.md](HISTORY.md). [План проекта](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тестирование](TESTING.md) · [Продолжение чата](HANDOFF.md).

## 1. Точка продолжения

**P1 завершён в объёме автоматической квалификации. Текущий этап: P2.1b.2 — JPEG GUI Integration & Read-Only.** P1.3c+d PASS: 19/19 операций в каждом сценарии, 7/7 объектов, ACL 12/12, ADS 3/3. SOF0 synthetic PASS, WIC independent 12/12 (max channel error 4), Pillow SKIP (not installed). P2.1b.2 adds signature dispatch, JPEG/BMP navigation and mixed-format read-only/ACL tests. CI pending. Next P2.1c progressive and multiscan after PASS.

Репозиторий private: matedwq/Classic-Photo-Viewer-UI. Рабочая ветка P1_native_ui_bmp. Main оставлен без переноса рабочих исходников (checkpoint main 6a3a110ef7a02c6f06ac5f98e5fe3b515d2297630abe40f51548f307d92f9aa9). Последний квалифицированный **исходный код**: [1e0c985](https://github.com/matedwq/Classic-Photo-Viewer-UI/commit/1e0c985fa09acdcb652b9f44f19387edc746e0a78153025e6bb4e5494ef1601a). P2.1b.2 PASS.

## 2. Последний подтверждённый CI

[Run 48293809085 — SUCCESS](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48293809085). Windows job 148267835995, Linux job 148267836371.

| Проверка | Результат |
|---|---|
| Windows x64 CTest | PASS 8/8 |
| Linux x64 CTest | PASS 8/8 |
| Native JPEG Baseline (synthetic) | PASS |
| Independent zlib | PASS 24/24 |
| Original resource bytes/PNG pixels | PASS 119/119 |
| Original BGRA values | 2219888/2219888 exact, 554972 pixels |
| Toolbar mapping/crop/background/composite | PASS 26/26, 64/64, 2/2, 56/56 |
| Icon PE frames | PASS 16/16 byte-exact |
| File/View and allowed commands | PASS 2/2, 5/5 |
| Bottom controls, English tooltip texts | PASS 8/8, 8/8 |
| Empty state, Unicode drop, failed-open preservation | PASS |
| Rotation exact, keyboard accelerators | PASS |
| Zoom and navigation, 505 mappings | PASS |
| DPI/resize logical matrix | PASS 8/8, 100/125/150/200%, two sizes |
| Repeated render GDI objects | 13 before, 13 after — PASS |
| Fullscreen and slideshow transitions | PASS |
| Real WM_TIMER | 3031 ms — PASS |
| Read-only operations | PASS 19/19 in each of two scenarios |
| ACL positive/negative, named ADS | PASS 8/8 + 6/6, 3/3; SDDL unchanged |
| Source snapshot | PASS 8/8, SHA256/size/header/attributes/creation/last-write/inventory exact |
| Original viewer reference capture | SKIP (Session 0) |

## 3. Последняя сборка

ClassicPhotoViewer-0.0.1.0-P2.1b2-windows-x64; EXE **721408 bytes = 704.5 KiB**, ZIP 566051 bytes. Не стабильный релиз.

- [EXE artifact 16279552472](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48293809085/artifacts/16279552472).
- [Visual captures/report artifact 16278624140](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48293809085/artifacts/16278624140).
- [Graphics inventory/atlas artifact 16279926659](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48293809085/artifacts/16279926659).

## 4. Что работает сейчас

- Native Win32 portable GUI, оригинальная Windows 10 иконка и графика панели внутри EXE. Нативная DEFLATE Dynamic распаковка и PNG для внутренних ресурсов.
- Открытие 24/32-bit uncompressed BI_RGB BMP через File/Open, CLI и WM_DROPFILES. Чтение в память, GDI display.
- Fit/actual, vertical trackbar, wheel, pan, rotate only in memory, folder navigation, skip corrupt BMPs, F11 fullscreen, F5 3s slideshow, Escape exit.
- File/View only, семь нижних кнопок; никаких Print/E-mail/Burn/Delete/Save/Export; английские tooltips.
- CI на Windows 10 и Linux, отдельные диагностические инструменты, независимо подтверждённые ресурсы.

## 5. Ограничения и открытые вопросы

| Пункт | Состояние |
|---|---|
| Strict read-only SHA256/metadata qualification | P1.3a+b PASS 8/8 |
| ACL deny-write/delete, alternate streams | PASS 12/12, ADS 3/3 |
| JPEG | SOF0 WIC 12/12 PASS, Pillow SKIP; GUI P2.1b.2 CI pending |
| PNG/APNG как пользовательский формат | Не реализован; internal RGB/RGBA 8bit noninterlaced decode есть |
| GIF/TIFF/RAW/HEIF/WebP/AVIF/JXL и прочие | Не реализованы |
| DPI beyond 125% | Масштабирование; logical matrix прошла, per-monitor не квалифицирован |
| Visual parity оригинального Windows 10 | Частично; Session 0 reference SKIP |
| Реальные клики, hover appearance, multi-monitor, visible-window lifecycle | Нужна ручная проверка |
| Windows 7/Server/11 compatibility | Целевые ОС, не квалифицированы |
| Large images, async/cancel/cache, SIMD | Будущие этапы |
| ICC/EXIF/HDR | Будущие этапы |
| Default app registration | Отложено; никакой системной интеграции сейчас |
| Redistribution original artwork | Проверка прав перед публичным выпуском |
| Stable release | Нет |

Текущие memory limits: input 256 MiB, BMP pixels 256 MiB, internal PNG/DEFLATE 64 MiB. Это временные защитные бюджеты, не окончательные пределы. Полная дорожная карта — [DEVELOPMENT_STAGES.md](DEVELOPMENT_STAGES.md).

Отчёт P1.3c+d: [ACL/ADS artifact 16277105659](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48290102171/artifacts/16277105659). P2.1b.1: centered bilinear chroma across MCU boundaries, odd-edge clamp, full component planes + BGRA combined 256MiB budget (reduced max decoded dimensions compared to output-only cap). Mandatory WIC 12 independently encoded synthetic JPEG cases and optional Pillow/libjpeg 12 cases if installed; fixed max/mean thresholds per oracle. Real camera photo corpus, progressive, multiscan, CMYK, GUI integration and SIMD remain pending. No production WIC/Pillow dependencies.

P2.1b.1 accepted: [WIC oracle artifact 16279536519](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48293809085/artifacts/16279536519), 12/12 PASS, grayscale max1, 444 max3, 422 max2, 420 max4. Pillow SKIP. P2.1b.2: src/image_decode signature dispatcher, GUI filter BMP/JPG/JPEG, mixed navigation, 8th portable CTest, separate generated JPEG/BMP folder read-only and ACL scenarios including uppercase extension, corrupt skip, fullscreen/slideshow, SHA256/ADS/SDDL. Existing BMP tests retained. Production JPEG single scan SOF0 only; real camera corpus and progressive/multiscan/CMYK remain open. CI pending.

## Release checkpoint 0.0.1.0
P2.1b.2 PASS (run 48293809085, exact source a778b4882d1a268773872f85d36989e3ffa88a71ce7068fc51ffabfbc702e4fa). JPEG/BMP mixed read-only snapshots 8/8 twice, ACL 12/12 and ADS 3/3, WIC 12/12, CTest 8/8 both. Main clean production snapshot e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87 (26 files, no tools/tests/docs/CI; only inactive diagnostic blocks stripped, compiled graphics self-check retained). Exact qualified executable 721408 bytes SHA256 4d20f8b7c26069ae2465f958ee2e5ceb90d86e2d44dc397c0fc713bb198e47c9. Private release publication workflow queued on push; verify actual release before claiming published. Next P2.1c.1 progressive JPEG. Public artwork rights, legacy OS, interactive visual parity and real camera corpus remain pending.

## P2.1c.1 — Progressive JPEG SOF2 / x64 build
Release 0.0.1.0 published successfully via run 48297251962; main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87 unchanged. Regression 48297251841 SUCCESS. Current working stage P2.1c.1: progressive DC first/refine, AC spectral first/refine, EOBRUN, per-scan Huffman/DRI, interleaved/noninterleaved traversal, quantized coefficient storage, final IDCT, 512 scan cap and combined 256MiB budget. Three independent libjpeg baseline/progressive pairs (gray, 420, 444) exact native BGRA target; all prefixes and invalid progression rejected. x64 enforced by CMake compiler target check and build_architecture.hpp; actual PE AMD64/PE32+ checked in Windows CI. CI pending. Progressive-specific restart fixtures, additional independent oracle and GUI qualification remain pending; SOF0 multiscan/CMYK not implemented. Main remains release snapshot.

## P2.1c.1 result / P2.1c.1a fixture integrity correction
Run 48298444447 FAIL both 8/9, native_jpeg_progressive `JPEG expected marker`. Both CMake x64 checks PASS; Windows standalone graphics 119/119, BMP read-only/ACL PASS. WIC/JPEG read-only, final PE and Linux zlib steps skipped. Structural inspection confirmed four malformed color fixture payloads: bytes after second DQT declared boundary (offset 158) before SOF. Regenerated all color pairs using local Pillow 12.3.0, plus 4:2:2 smooth pair with restart interval 1. Local independent Pillow decode confirms baseline/progressive RGBA equality for all four pairs. Checked transport length and FNV-1a of each of eight vectors before commit; new C++ fixture integrity check and case-specific diagnostics. Generator retained in tests. Decoder algorithm unchanged; no claim of native progressive PASS yet. CI pending. Main/release unchanged.
