# Текущее состояние проекта

**Актуально на 2026-12-09, P1.3a+b в тестировании.** Это краткий текущий checkpoint; старые записи перенесены без потерь в [HISTORY.md](HISTORY.md). [План проекта](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тестирование](TESTING.md) · [Продолжение чата](HANDOFF.md).

## 1. Точка продолжения

**P1.2 — автоматическая квалификация UI завершена. Текущий этап: P1.3a+b Strict Read-Only Input & Source Invariance.** Реализован отдельный модуль read-only входа, тестовый probe и внешняя сверка снимков исходной директории; CI ожидается. После PASS выполнить P1.3c/d (ACL deny write/delete и итоговая квалификация), затем P2.1a Native JPEG Decoder (baseline). Самостоятельная реализация; исследование JPEGSnoop уже проведено, код не импортирован.

Репозиторий private: matedwq/Classic-Photo-Viewer-UI. Рабочая ветка P1_native_ui_bmp. Main оставлен без переноса рабочих исходников (checkpoint main 6a3a110ef7a02c6f06ac5f98e5fe3b515d2297630abe40f51548f307d92f9aa9). Последний квалифицированный **исходный код**: [c146d8b](https://github.com/matedwq/Classic-Photo-Viewer-UI/commit/c146d8bce32faa2ab0896a313888c9b812c0a145fdb572926b4877c3bfc97aad). Повторный docs-only CI [48288125096](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48288125096) SUCCESS (94f7e8f). Последний успешный EXE того запуска: [16276060882](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48288125096/artifacts/16276060882), 783872 bytes. P1.3a+b — новый исходный код, ещё не квалифицирован.

## 2. Последний подтверждённый CI

[Run 48286440692 — SUCCESS](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48286440692). Windows job 148242298806, Linux job 148242299313.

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
| Real WM_TIMER | 3031 ms (target 3000 ms) — PASS |
| Original viewer reference capture | SKIP (Session 0) |

## 3. Последняя сборка

ClassicPhotoViewer-0.0.1.0-P1.2f1a-windows-x64; EXE **783872 bytes = 765.5 KiB**, ZIP 596822 bytes. Не стабильный релиз.

- [EXE artifact 16274388258](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48286440692/artifacts/16274388258).
- [Visual captures/report artifact 16274527958](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48286440692/artifacts/16274527958).
- [Graphics inventory/atlas artifact 16274483033](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48286440692/artifacts/16274483033).

## 4. Что работает сейчас

- Native Win32 portable GUI, оригинальная Windows 10 иконка и графика панели внутри EXE. Нативная DEFLATE Dynamic распаковка и PNG для внутренних ресурсов.
- Открытие 24/32-bit uncompressed BI_RGB BMP через File/Open, CLI и WM_DROPFILES. Чтение в память, GDI display.
- Fit/actual, vertical trackbar, wheel, pan, rotate only in memory, folder navigation, skip corrupt BMPs, F11 fullscreen, F5 3s slideshow, Escape exit.
- File/View only, семь нижних кнопок; никаких Print/E-mail/Burn/Delete/Save/Export; английские tooltips.
- CI на Windows 10 и Linux, отдельные диагностические инструменты, независимо подтверждённые ресурсы.

## 5. Ограничения и открытые вопросы

| Пункт | Состояние |
|---|---|
| Strict read-only SHA256/metadata qualification | Реализованы тесты; P1.3a+b CI pending |
| ACL deny-write/delete, alternate streams | Следующий P1.3c/d |
| JPEG | Не реализован |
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
