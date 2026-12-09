# Текущее состояние проекта

**Актуально на 2026-12-09, P2.1a.1 в тестировании.** Это краткий текущий checkpoint; старые записи перенесены без потерь в [HISTORY.md](HISTORY.md). [План проекта](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тестирование](TESTING.md) · [Продолжение чата](HANDOFF.md).

## 1. Точка продолжения

**P1 завершён в объёме автоматической квалификации. Текущий этап: P2.1a.1 Native JPEG Baseline Core.** P1.3c+d PASS: 19/19 операций в каждом сценарии, 7/7 объектов, ACL 12/12, ADS 3/3. Реализовано самостоятельное SOF0 ядро и синтетические тесты; CI pending. После PASS — независимые JPEG fixtures/oracle, улучшение chroma interpolation, затем GUI integration P2.1b. Самостоятельная реализация; исследование JPEGSnoop уже проведено, код не импортирован.

Репозиторий private: matedwq/Classic-Photo-Viewer-UI. Рабочая ветка P1_native_ui_bmp. Main оставлен без переноса рабочих исходников (checkpoint main 6a3a110ef7a02c6f06ac5f98e5fe3b515d2297630abe40f51548f307d92f9aa9). Последний квалифицированный **исходный код**: [9146299](https://github.com/matedwq/Classic-Photo-Viewer-UI/commit/9146299ee5ac939bf96d3d55fc46f639e51318ebb3a24fb47effb6af19c5cc77). P2.1a.1 пока не квалифицирован.

## 2. Последний подтверждённый CI

[Run 48290102171 — SUCCESS](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48290102171). Windows job 148255012394, Linux job 148255011777.

| Проверка | Результат |
|---|---|
| Windows x64 CTest | PASS 6/6 |
| Linux x64 CTest | PASS 6/6 |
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
| ACL positive/negative, named ADS | PASS 6/6 + 6/6, 3/3; SDDL unchanged |
| Source snapshot | PASS 7/7, SHA256/size/header/attributes/creation/last-write/inventory exact |
| Original viewer reference capture | SKIP (Session 0) |

## 3. Последняя сборка

ClassicPhotoViewer-0.0.1.0-P1.3cd-windows-x64; EXE **701440 bytes = 685 KiB**, ZIP 553871 bytes. Не стабильный релиз.

- [EXE artifact 16277780084](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48290102171/artifacts/16277780084).
- [Visual captures/report artifact 16277160625](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48290102171/artifacts/16277160625).
- [Graphics inventory/atlas artifact 16277120572](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48290102171/artifacts/16277120572).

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
| JPEG | SOF0 core implemented, synthetic CI pending; GUI not enabled |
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

Отчёт P1.3c+d: [ACL/ADS artifact 16277105659](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48290102171/artifacts/16277105659). P2.1a.1: src/jpeg.hpp/.cpp, tests/jpeg_tests.cpp, native_jpeg_baseline CTest (7th). Single scan SOF0, grayscale/3-component, DQT/DHT/DRI, DC/AC, scalar separable IDCT, nearest chroma, BGRA. No real-photo independent oracle yet; no production JPEG dispatch. SOF2/multiscan/CMYK, interpolation, performance and broad malformed/fuzz qualification pending.
