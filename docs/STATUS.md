# Текущее состояние проекта

**Актуально на 2026-12-09, P2.1b.2 в тестировании.** Это краткий текущий checkpoint; старые записи перенесены без потерь в [HISTORY.md](HISTORY.md). [План проекта](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тестирование](TESTING.md) · [Продолжение чата](HANDOFF.md).

## 1. Точка продолжения

**P1 завершён в объёме автоматической квалификации. Текущий этап: P2.1b.2 — JPEG GUI Integration & Read-Only.** P1.3c+d PASS: 19/19 операций в каждом сценарии, 7/7 объектов, ACL 12/12, ADS 3/3. SOF0 synthetic PASS, WIC independent 12/12 (max channel error 4), Pillow SKIP (not installed). P2.1b.2 adds signature dispatch, JPEG/BMP navigation and mixed-format read-only/ACL tests. CI pending. Next P2.1c progressive and multiscan after PASS.

Репозиторий private: matedwq/Classic-Photo-Viewer-UI. Рабочая ветка P1_native_ui_bmp. Main оставлен без переноса рабочих исходников (checkpoint main 6a3a110ef7a02c6f06ac5f98e5fe3b515d2297630abe40f51548f307d92f9aa9). Последний квалифицированный **исходный код**: [1e0c985](https://github.com/matedwq/Classic-Photo-Viewer-UI/commit/1e0c985fa09acdcb652b9f44f19387edc746e0a78153025e6bb4e5494ef1601a). P2.1b.2 пока не квалифицирован.

## 2. Последний подтверждённый CI

[Run 48292809241 — SUCCESS](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48292809241). Windows job 148264399231, Linux job 148264399782.

| Проверка | Результат |
|---|---|
| Windows x64 CTest | PASS 7/7 |
| Linux x64 CTest | PASS 7/7 |
| Native JPEG Baseline (synthetic) | PASS |
| Independent zlib | PASS 24/24 |
| Original resource bytes/PNG pixels | PASS 119/119 |
| Original BGRA values | 2219888/2219888 exact, 554972 pixels |
| Toolbar mapping/crop/background/composite | PASS 26/26, 64/64, 2/2, 56/56 |
| Icon PE frames | PASS 16/16 byte-exact |
| File/View and allowed commands | PASS 2/2, 5/5 |
| Bottom controls, English tooltip texts | PASS 7/7, 8/8 |
| Empty state, Unicode drop, failed-open preservation | PASS |
| Rotation exact, keyboard accelerators | PASS |
| Zoom and navigation, 505 mappings | PASS |
| DPI/resize logical matrix | PASS 8/8, 100/125/150/200%, two sizes |
| Repeated render GDI objects | 13 before, 13 after — PASS |
| Fullscreen and slideshow transitions | PASS |
| Real WM_TIMER | 3031 ms — PASS |
| Read-only operations | PASS 19/19 in each of two scenarios |
| ACL positive/negative, named ADS | PASS 7/7 + 6/6, 3/3; SDDL unchanged |
| Source snapshot | PASS 7/7, SHA256/size/header/attributes/creation/last-write/inventory exact |
| Original viewer reference capture | SKIP (Session 0) |

## 3. Последняя сборка

ClassicPhotoViewer-0.0.1.0-P2.1b1-windows-x64; EXE **701440 bytes = 685 KiB**, ZIP 553871 bytes. Не стабильный релиз.

- [EXE artifact 16279497173](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48292809241/artifacts/16279497173).
- [Visual captures/report artifact 16279322263](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48292809241/artifacts/16279322263).
- [Graphics inventory/atlas artifact 16278907327](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48292809241/artifacts/16278907327).

## 4. Что работает сейчас

- Native Win32 portable GUI, оригинальная Windows 10 иконка и графика панели внутри EXE. Нативная DEFLATE Dynamic распаковка и PNG для внутренних ресурсов.
- Открытие 24/32-bit uncompressed BI_RGB BMP через File/Open, CLI и WM_DROPFILES. Чтение в память, GDI display.
- Fit/actual, vertical trackbar, wheel, pan, rotate only in memory, folder navigation, skip corrupt BMPs, F11 fullscreen, F5 3s slideshow, Escape exit.
- File/View only, семь нижних кнопок; никаких Print/E-mail/Burn/Delete/Save/Export; английские tooltips.
- CI на Windows 10 и Linux, отдельные диагностические инструменты, независимо подтверждённые ресурсы.

## 5. Ограничения и открытые вопросы

| Пункт | Состояние |
|---|---|
| Strict read-only SHA256/metadata qualification | P1.3a+b PASS 7/7 |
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

P2.1b.1 accepted: [WIC oracle artifact 16279536519](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48292809241/artifacts/16279536519), 12/12 PASS, grayscale max1, 444 max3, 422 max2, 420 max4. Pillow SKIP. P2.1b.2: src/image_decode signature dispatcher, GUI filter BMP/JPG/JPEG, mixed navigation, 8th portable CTest, separate generated JPEG/BMP folder read-only and ACL scenarios including uppercase extension, corrupt skip, fullscreen/slideshow, SHA256/ADS/SDDL. Existing BMP tests retained. Production JPEG single scan SOF0 only; real camera corpus and progressive/multiscan/CMYK remain open. CI pending.
