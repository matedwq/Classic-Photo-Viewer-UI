# Текущее состояние проекта

2026-12-10 — P3.1b.2, CI pending. Stable [0.0.2.1](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.2.1) unchanged.

## Утверждённая последовательность разработки (решение владельца 2026-12-10)

**Сначала все запланированные кодеки реализуются и квалифицируются в Portable. Затем оптимизированный модуль эскизов Проводника и установочная версия. Системные DLL не заменяем, используем штатные Windows API.**

Это обязательный порядок, а не рекомендация. До завершения форматов Portable не реализуем COM Thumbnail Provider, регистрацию ассоциаций или установщик. Общие архитектурные решения и оптимизации ядра допускаются в ходе разработки Portable, но не переносят P7 вперёд. Portable остаётся самостоятельным EXE без регистрации/установки; установленная версия использует тот же нативный код и собственный изолированный x64 обработчик эскизов. Не заменяем/патчим/удаляем штатные DLL, не используем WIC/GDI+ для декодирования и сторонние runtime-кодеки. Подробности: [WINDOWS_INTEGRATION.md](WINDOWS_INTEGRATION.md).

## P3.1b.1 — Native VP8L single-group entropy core (PASS 48478758520)

P3.1a PASS run48477655376, source 71ad00c6f164b07d58a8003469c81d3640392c0b1ce01a54a8b99f48b073ad61, Windows/Linux30/30; native6 valid structures and312 rejected, independent libwebp24/24 containers, TIFF3412/3412 and237 malformed, PE AMD64 0.0.2.1 819200 bytes. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48477655376/artifacts/16369218050) · [container oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48477655376/artifacts/16369516975). Optional Pillow JPEG SKIP.

New src/webp_lossless.cpp/.hpp: own bounded LSB field reader and canonical prefix codes (simple/normal, repeat16/17/18, optional code-length token limit, full tree/single leaf checks), single prefix group, BGRA literals, LZ77 length/distance, standard 120-neighbor map, overlapping copies, zero-initialized color cache bits1..11, version/dimensions/256MiB raster/input bounds. No transforms or spatial multiple-group decode yet; no dispatch/GUI claim. Native 32 constant fixtures and truncation/unsupported tests, independent handcrafted24 fixtures decoded by libwebp and analytical BGRA, full regression31 CTest expected. Spec https://developers.google.com/speed/webp/docs/webp_lossless_bitstream_specification (sections 3,5,6; own implementation, standard numeric format tables). Reference libwebp test-only. Next P3.1b.2 spatial entropy groups and inverse transforms with actual independent encoder corpus; separate substeps as needed. Main0.0.2.1 untouched.


## P3.1b.2 — VP8L Spatial Entropy Groups (CI pending)

P3.1b.1 PASS [48478758520](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48478758520), source b27a184668c7ecfe76b3b4402f609dd9206c46b8cb01c31c846ceb940c4d247f. Windows/Linux31/31; native32 exact constant fixtures and372 malformed/truncated/unsupported rejected; independent libwebp24/24 exact BGRA (handwritten entropy fixtures, no transforms), container24/24, TIFF3412/3412 and237 malformed, About/buffered UI PASS, PE AMD64 version0.0.2.1 819200 bytes. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48478758520/artifacts/16369538121) · [entropy oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48478758520/artifacts/16369234853). Optional Pillow JPEG SKIP.

P3.1b.2 adds entropy-image decoding (one nonrecursive auxiliary image), group ID from red/green, 4..512-pixel blocks, index order for sparse IDs, select group at each literal/cache/LZ token start; overlapping copies can cross group boundaries and share global cache. Conservative 4096 declared-group limit (format allows65536) plus16Mi alphabet-entry work cap, separate from256MiB raster/input limit; document unsupported over-budget streams. Native45/45 spatial pixels + truncation/budget tests. New independent libwebp oracle11 handwritten spatial streams (all8 block sizes, sparse ID256, cross-group LZ and cache), previous24 mandatory. No inverse transforms, actual encoder corpus or GUI integration yet. All prior regression retained. Next P3.1b.3 inverse transforms, then full independent encoder corpus P3.1b.4. Stable main0.0.2.1 unchanged.
