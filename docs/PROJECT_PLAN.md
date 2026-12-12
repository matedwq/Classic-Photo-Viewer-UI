# Classic Photo Viewer UI — план проекта

## P3.2h.3b — Extended GUI, clipboard, snapshot and cancellation qualification — CI pending (2026-12-12)

P3.2h.3a combined PASS [Actions 48951823272](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48951823272), qualified 014ed97f77a5d16decedcc874d88ce57443edf807b81c30773610c2b10497772; Linux 150560616911 81/81 CTests, Windows 150566778571 82/82, actual native context menu/dialog smoke PASS, buffered frames 30/30, independent 23/23 fixtures 244/244 each, checksum 316/316 each and Windows 35/35, 4993 TIFF/EXIF cases. Cumulative HEIF 1.579629x Linux 1.484743x Windows; all gates PASS. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48951823272/artifacts/16608152078). Close .3a.

.3b test-only additions guarded CPV_VISUAL_PROBE: run actual modal dialogs for all 23 decoded same-run fixtures, rotate in viewer first, require independent Properties manifest (including omitted rows, camera count, original resolution), actual list vs Copy All, explicit clipboard CF_UNICODETEXT roundtrip for selected value and Copy All, scroll, control containment/system DPI, original snapshot and no checksum fields in Properties. Mouse viewport coordinate eligibility and keyboard smoke retained; actual external pointer/menu interaction and multi-monitor DPI manual verification remain before RC. Independent Python hashlib/zlib five-digest manifest for 23 files plus separately encoded 4096x4096 24-bit BMP (~48MiB); actual large image load and worker progress/completion, cooperative close at deterministic actual checksum chunk callback checkpoint, no partial output, reopen/full digest, UI timer polls and close latency; not a stalled-device cancellation guarantee or >4GiB GUI load (existing full >4GiB core test retained). Disposable changed file rejected in both dialogs, no original fixture modified. Existing static read-only probes now open both dialogs on normal/denied-write fixtures under the same external SHA256, size, timestamps, ACL and ADS snapshots. Corpus SHA256 checks before/after Windows GUI run including large BMP. All previous gates retained; CI timeout and separate artifact. Clipboard tests on dedicated test runner only. No shipping behavior changes; no local Windows run. After combined PASS proceed to mandatory P3.2i cursor-anchored zoom then RC, with manual visual/DPI and final release qualification still required. Main unchanged.


## P3.2h.3a — Native inspection GUI integration and smoke qualification — CI pending (2026-12-12)

P3.2h.2c.3b.2 combined PASS [Actions 48948616556](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48948616556), qualified c953ca7682c0657eb1e66166dba6ce5322e1db76200a28d848553c0845f2c721; Linux job 150550265074 81/81 CTests and 4993 bounded TIFF/EXIF/MakerNote cases; Windows job 150555894363 82/82; both independent 23/23 decoded fixtures and 244/244 exact expectations, zero mismatches, checksum 316/316 each and Windows 35/35; cumulative HEIF Linux 1.589392x Windows 1.506730x (repeat). [Qualified EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48948616556/artifacts/16606941475). Close .2 within documented coverage; Canon subset only, real-camera corpus/other vendor layouts not qualified.

Split h.3 into .3a GUI integration/smoke and .3b expanded real GUI/clipboard/read-only/cancellation/DPI qualification. .3a adds exactly Checksums and Properties to photo viewport WM_CONTEXTMENU including keyboard anchor (no toolbar). Modal native Segoe UI dialogs follow About style, scrollable list, read-only value edit, explicit Copy Value/Copy All, Close/Escape, no initial selection; a worker starts only on dialog initialization, progress/status via UI timer, no HWND in worker, shared lifetime and cooperative stop; close does not join blocked I/O, previous outstanding worker prevents another start. Immutable target path/snapshot/original unrotated dimensions captured on successful load; Properties rereads only on demand, checks snapshot before/after and uses native FILETIME UTC conversion; Checksums uses existing qualified snapshot API. No cache, no extra normal-view read/hash/metadata. Pause slideshow advancement while menu/dialog active; animation frames may continue, owner navigation/commands/drops blocked. Actual owner modal window uses native clipboard only on command. Existing visual probe smoke invokes actual dialog code with test auto-close, verifies two menu items, keyboard anchor, worker completion, exact list row content, initial focus/selection and image pixels unchanged. Full prior gates retained. No local Windows compile/run; CI pending. Limitations: stop cooperative, blocked storage may continue temporarily, no full clipboard/large GUI/ACL/DPI/visual/cancellation qualification yet; those are .3b. P3.2i cursor-anchored zoom mandatory after .3b and before RC; Main unchanged.


## Owner requirement — P3.2i: cursor-anchored zoom and visible-centre fallback (2026-12-12)

MANDATORY before 0.0.4 RC and Stable. Updated release order: finish P3.2h.2c.3b.2 qualification -> P3.2h.3 Checksums/Properties context menu and dialogs -> P3.2i cursor-anchored zoom/pan -> 0.0.4 RC -> clean main and verified 0.0.4 Stable -> P3.3 native AVIF. Existing gates remain mandatory. Do not advance/restart the current MakerNote qualification merely because this documentation-only change is recorded.

Owner observed that after enlarging and dragging a photo, rotating the wheel scales toward the original image centre rather than the currently inspected area. Confirmed implementation at c953ca7682c0657eb1e66166dba6ce5322e1db76200a28d848553c0845f2c721: src/main.cpp WM_MOUSEWHEEL accumulates WHEEL_DELTA then calls scale(hwnd,factor) without converting lParam screen coordinates; scale sets zoom and clamps existing pan without calculating an anchor. src/zoom_model.hpp currently models scale/slider only.

Implementation contract (P3.2i, not yet implemented):
- Wheel up/down scales in/out around the same image point beneath the cursor when it is within the intersection of the drawn photo rectangle and current photo viewport (not toolbar, letterbox, off-window or other child control). Use signed screen coordinates from WM_MOUSEWHEEL lParam and ScreenToClient for the actual viewer; account for window position, negative monitor coordinates, fullscreen, DPI, rotation and exact renderer rectangle.
- When cursor is not on the displayed photo, scale about the centre of the CURRENT VISIBLE image rectangle (intersection of rendered image and viewport), not the original unpanned image centre. If no valid visible intersection/no image, use safe viewport-centre fallback or no-op respectively. For an image spanning the viewport, this is the viewport centre. Toolbar zoom/keyboard/slider without a photo cursor may use the same visible-centre anchor while preserving Fit and Actual explicit reset semantics.
- Preserve the source point under the anchor at each scale change: in continuous coordinates, newPan = anchor - viewportCentre - (anchor - viewportCentre - oldPan)*(newScale/oldScale). Derive from exact draw geometry (including integer rounding) to avoid drift; clamp after anchor calculation. If clamping or fit makes invariance impossible, keep existing edge constraints and centre axes smaller than viewport; no exposed unintended blank space. No jumps on unchanged/clamped scale, preserve fit sentinel, zoom limit 16x, current 1.25 wheel factor and high-resolution wheel accumulation, explicit fit/reset and pan behavior. No new source decoding, hash/metadata inspection, file mutation or unnecessary repaints.
- Portable C++ model tests: panned image, off-centre cursor, repeated zoom in/out, image/viewport centre fallback, mixed axis letterboxing, fit/max limits, edge clamping, landscape/portrait, resized/rotated viewport and rounding stability. Win32 automated real message tests using ClientToScreen and actual lParam, after pan, cursor outside photo, high-resolution +/-60 deltas, multi-notch, negative screen coordinates where available, fullscreen/DPI, slider/toolbar regression, source bytes/pixels unchanged; existing buffered drawing and no flicker tests must remain PASS. Require <=1 screen pixel anchor drift where unclamped, exact fit/max and no forbidden blank areas; retain all prior Linux/Windows regression, read-only and performance gates. Manual visual check of wheel zoom after pan recommended before RC.
- UI stays classic, English labels, native C++23/Win32, no new dependencies.

Status: PLANNED, documentation-only change; current active P3.2h.2c.3b.2 run [48948616556](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48948616556) remains the qualification of unchanged production/test code. Main and released 0.0.3 unchanged.


## Утверждённая последовательность разработки (решение владельца 2026-12-10)

**Сначала все запланированные кодеки реализуются и квалифицируются в Portable. Затем оптимизированный модуль эскизов Проводника и установочная версия. Системные DLL не заменяем, используем штатные Windows API.**

Это обязательный порядок, а не рекомендация. До завершения форматов Portable не реализуем COM Thumbnail Provider, регистрацию ассоциаций или установщик. Общие архитектурные решения и оптимизации ядра допускаются в ходе разработки Portable, но не переносят P7 вперёд. Portable остаётся самостоятельным EXE без регистрации/установки; установленная версия использует тот же нативный код и собственный изолированный x64 обработчик эскизов. Не заменяем/патчим/удаляем штатные DLL, не используем WIC/GDI+ для декодирования и сторонние runtime-кодеки. Подробности: [WINDOWS_INTEGRATION.md](WINDOWS_INTEGRATION.md).


**Редакция: 2026-12-10.** Владелец и руководитель требований: matedwq. Репозиторий: [matedwq/Classic-Photo-Viewer-UI](https://github.com/matedwq/Classic-Photo-Viewer-UI). Рабочая ветка: P1_native_ui_bmp. Актуальные результаты: [STATUS.md](STATUS.md). Исторические записи: [HISTORY.md](HISTORY.md).

## 1. Цель

Создать собственный быстрый просмотрщик изображений с интерфейсом классического Windows Photo Viewer из Windows 10, но с независимыми декодерами современных и старых форматов. В первом стабильном выпуске — один переносимый ClassicPhotoViewer.exe, без установки, дополнительных DLL кодеков, интерпретаторов, обязательных библиотек или регистрации в ОС. Не заменять системные компоненты.

Проект не является программой восстановления фотографий. Никаких операций редактирования исходных файлов. Просмотр, вращение и преобразование цветов выполняются в памяти.

## 2. Границы и принципы

- C++23, нативный Win32, GDI только для отрисовки, статическая CRT. Windows x64, базовая ISA SSE2, дополнительные SIMD пути только после runtime-проверки возможностей CPU/OS.
- Нативные реализации кодеков внутри EXE: без WIC/GDI+ декодирования, сторонних кодеков, MFC, Qt, .NET, Python и отдельных процессов в рабочем приложении. Независимые эталоны разрешены только в тестовом инструментарии.
- Интерфейс Windows 10 является эталоном, не Windows 7. File, View и About сверху (About по запросу пользователя 2026-12-09); семь нижних кнопок. Нет Print/E-mail/Burn/Delete/Save/Export. Все подсказки только на английском.
- Оригинальные локально извлечённые графические ресурсы и иконка без потерь; генерация C++ массивов и PE RT_ICON/RT_GROUP_ICON на раннере. Никакой зависимости от PhotoViewer.dll во время работы. Не публиковать исходные ресурсы Microsoft без проверки прав.
- Strict Read-Only: никакой записи, переименования, удаления, замены, изменения EXIF, создания sidecar или временных файлов в каталогах фотографий. Изменения изображения существуют только в памяти.
- Исследование JPEGSnoop разрешено как техническое изучение. Самостоятельно реализовывать декодеры по спецификациям, без копирования GPL-кода. Текущая лицензия собственного проекта MIT; при фактическом заимствовании чужого кода требуется отдельная проверка совместимости и сохранение лицензионных уведомлений.
- Не объявлять формат, ОС или функцию поддерживаемыми, пока нет доказательства проверки. Не считать SKIP успешной проверкой.

## 3. Целевая платформенная матрица

Windows 7 SP1; Windows 10; Windows 11; Windows Server 2008 R2 SP1, 2012, 2012 R2, 2016, 2019, 2022 с GUI, x64. Текущий раннер — Windows 10 IoT Enterprise LTSC 21H2 (19044). Linux используется для переносимых тестов кодеков, не является целевой ОС GUI. Поддержка старых систем — цель, а не подтверждённый факт; проверять загрузку EXE, импорты, работу GUI, SIMD fallback на реальных системах.

## 4. Дорожная карта

| Этап | Результат | Состояние |
|---|---|---|
| P0 | Требования, репозиторий, CI, baseline | Завершён |
| P1 | Win32 UI, BMP/DIB, графика, строгий read-only | Автоматический UI и Read-Only PASS |
| P2 | JPEG, PNG/APNG, GIF, TIFF | Завершён; 0.0.2.1 UI fix принят пользователем |
| P3 | WebP, HEIF/HEIC, AVIF, JPEG XL | План |
| P4 | Камерный RAW, PSD, EXR, JPEG 2000 и дополнительные форматы | План |
| P5 | SIMD, асинхронное декодирование, ограниченный кэш, большие изображения, size-aware thumbnail decode | План |
| P6 | ICC, EXIF, HDR, анимация, multipage | План |
| P7 | Установщик, ассоциации, собственный COM Thumbnail Provider, тесты Explorer | Запланировано; portable EXE сохраняется |
| P8 | Матрица Windows, hardening, сборка стабильного portable релиза | План |

Подэтапы и критерии приёмки — [DEVELOPMENT_STAGES.md](DEVELOPMENT_STAGES.md). Нумерация P2–P8 может детализироваться без изменения основных требований.

## 5. Первый стабильный выпуск

Один автономный EXE, все заявленные форматы реально декодируются, основные функции UI и инварианты read-only квалифицированы, предусмотрены пределы ресурсов и ошибки повреждённых файлов. Проверены импорты/зависимости, реальные целевые ОС и лицензионная возможность распространения оригинальной графики. Не включать инструменты CI, тестовые данные, диагностические EXE, отчёты и внешние кодеки в стабильный пользовательский архив.

До прохождения критериев сборки 0.0.1.0-P* — разработки, не стабильные релизы. Версию стабильного выпуска согласовать с пользователем.

## 6. Управление проектом

Пользователь определяет требования и проводит ручные проверки. Ассистент проверяет реальные логи GitHub Actions, вносит изменения и фиксирует результат документами. После каждого этапа обновлять STATUS, добавлять запись HISTORY с commit/run/artifact IDs и сохранять список нерешённых проблем. Не менять глобальную конфигурацию раннеров или рабочие ветки без необходимости. Не обещать фоновой работы.


## Stable release checkpoint after P2.4 (user decision, 2026-12-09)

After the complete P2.4 TIFF/BigTIFF implementation and final mandatory qualification, promote the qualified production sources to main and publish a new stable GitHub release with architecture explicitly identified as Windows x64 (AMD64). Proposed version: 0.0.2.0; suggested asset: ClassicPhotoViewer-0.0.2.0-windows-x64.exe, plus source archive. Update source/build version, About, PE metadata if present, README and release notes consistently. Keep production main clean: no test fixtures, diagnostic executables, reports or working artifacts in the release package; preserve development/test history on its working branch. Verify the final release build and mandatory regression/read-only gates, PE32+/AMD64 and imports; describe only qualified formats and OS support, preserve existing licensing/artwork distribution gate (do not publish unlicensed artwork). Existing stable 0.0.1.0 remains unchanged until this checkpoint. This decision does not authorize promotion or release before P2.4 final PASS.


## 7. Установленная версия и быстрые эскизы

По запросу владельца 2026-12-10 расширен P7: единое ядро C++23, самостоятельный portable EXE и опциональный собственный x64 thumbnail-handler DLL. Системные DLL не заменяем; поддерживаемые Win32/COM API остаются платформенным слоем. Подробная архитектура и этапы — [WINDOWS_INTEGRATION.md](WINDOWS_INTEGRATION.md). P5 включает size-aware decode и измеряемые SIMD/thumbnail оптимизации. P3/P4 сохраняют приоритет, P7 не блокирует portable релизы.


# P3.1a — Native RIFF/WebP container

P3.1a implementation pending CI: native C++23 structural parser, offsets into immutable bytes, simple VP8/VP8L, VP8X, ICC/EXIF/XMP ranges, ALPH, ANIM/ANMF geometry, durations, loop count, blend/dispose. 256MiB input/canvas, 4096 frames, 65536 chunks. Checked sizes, little-endian arithmetic, zero padding, known reconstruction ordering, no duplicate images, dimensions/canvas checks. Conservative strict policy rejects trailing bytes and nonzero reserved fields; VP8L alpha hint advisory. No entropy/pixel validation, no WebP dispatch/UI extensions yet. Test-only libwebp encoder 24 static files, native synthetic structural/truncation/limit tests; 30 CTest expected and prior regression mandatory. Reference libraries not linked in production. Independent animation writer qualification later. Specs: https://developers.google.com/speed/webp/docs/riff_container and https://developers.google.com/speed/webp/docs/webp_lossless_bitstream_specification . Next P3.1b VP8L native lossless decode, then VP8 lossy, alpha, animation, GUI/read-only and final. Main stable0.0.2.1 untouched.

Owner explicit agreement 2026-12-10: ALL planned codecs in portable EXE first, then thumbnail module and installed suite. No system DLL reimplementation, no early COM/installer work. P5 performance foundations may support portable codecs; P7 integration only after codec scope complete.


## P3.1b.1 — Native VP8L single-group entropy core (CI pending)

P3.1a PASS run48477655376, source 71ad00c6f164b07d58a8003469c81d3640392c0b1ce01a54a8b99f48b073ad61, Windows/Linux30/30; native6 valid structures and312 rejected, independent libwebp24/24 containers, TIFF3412/3412 and237 malformed, PE AMD64 0.0.2.1 819200 bytes. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48477655376/artifacts/16369218050) · [container oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48477655376/artifacts/16369516975). Optional Pillow JPEG SKIP.

New src/webp_lossless.cpp/.hpp: own bounded LSB field reader and canonical prefix codes (simple/normal, repeat16/17/18, optional code-length token limit, full tree/single leaf checks), single prefix group, BGRA literals, LZ77 length/distance, standard 120-neighbor map, overlapping copies, zero-initialized color cache bits1..11, version/dimensions/256MiB raster/input bounds. No transforms or spatial multiple-group decode yet; no dispatch/GUI claim. Native 32 constant fixtures and truncation/unsupported tests, independent handcrafted24 fixtures decoded by libwebp and analytical BGRA, full regression31 CTest expected. Spec https://developers.google.com/speed/webp/docs/webp_lossless_bitstream_specification (sections 3,5,6; own implementation, standard numeric format tables). Reference libwebp test-only. Next P3.1b.2 spatial entropy groups and inverse transforms with actual independent encoder corpus; separate substeps as needed. Main0.0.2.1 untouched.


## Owner-approved release checkpoint — 0.0.3 (2026-12-10)

Owner decision: immediately after completion of the full native WebP scope (P3.1a through P3.1g), publish version **0.0.3** to main and as a stable GitHub release. Do not start the next codec before this release checkpoint. Release prerequisites: qualified VP8L/VP8/ALPH, animated WebP including composition, blend/disposal, timing and loop playback, production GUI dispatch and strict read-only/ACL, final WebP and previous codec regressions, release PE/native-import verification and applicable license/artwork notices. Resolve release-blocking failures before publication; document remaining non-blocking limits. Build/version metadata and About must agree on 0.0.3 and AMD64. Keep main as clean production source (no development test corpus, diagnostic tooling or working docs); retain working history, tests and docs on the development branch. Publish the qualified portable Windows x64 single EXE and matching source with stable (not prerelease) release metadata; no mandatory external codecs. No installer or Explorer thumbnail module at this checkpoint: owner-approved all-codecs-first portable sequence remains binding. Until WebP is completed and release gates pass, main and existing stable 0.0.2.1 remain unchanged. Current P3.1d.2 code run [48494521716](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48494521716) is not invalidated by this docs-only decision.


## 0.0.3 Stable — release publication (CI pending)

RC1 PASS [48513150691](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48513150691), qualified 957f2c3881bb301880e9e8f7cbe735fbda2ee17256ced6b3aba9b2495a248bcd. Windows/Linux40/40, all mandatory gates PASS including WebP1359 exact comparisons,19/19 actual VP8 partitions2/4/8, 288/288 dispatch +72 malformed,135 playback, TIFF3412/3412 +237 malformed, buffered30/30, exact partial alpha normal/fullscreen, strict read-only/ACL/ADS, About MIT/BSD no selection. PE AMD64 version0.0.3 fixed0.0.3.0,894464 bytes (873.5KiB), native six system DLLs. Native median performance ms3.65585/54.8653/126.302/0.614951/9.55762 vs previous3.68929/56.4493/126.709/0.656684/9.66659, process RSS56180KiB unchanged; optional Pillow JPEG SKIP. [Qualified EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48513150691/artifacts/16387187652). Repo visibility private verified. Clean main promoted 6be34b856d3c4c1b508a40219fef53bbff5122bfdd28ac6171ecaf85b0b3edab, 26 changed paths:19 new WebP source files, four production source updates, CMake, README, BSD notice; existing56+20=76 clean files expected. Removed inactive visual/pack probes from main.cpp using same transform verified exact on prior clean source. No tests/tools/docs/workflows or locally captured artwork on main. Working branch retained. Release workflow verifies clean main fallback build and exact RC1 artifact archive digests, PE hash/version/size, final TIFF/WebP reports and private repo/main guards, uploads exact qualified EXE and BSD notice to draft and verifies before stable publish. No overwrite existing release/tag. Publication pending until workflow success. Original artwork public rights unresolved; private checkpoint only, no change to repo visibility or public publishing. Source archive does not include captured artwork, fallback build not identical to original qualified EXE. No installer or thumbnails, no next codec until publication confirmed.


## P3.2b.4.1 — HEVC independent IDR intra slice header (CI pending)

P3.2b.3 PASS [48536647750](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48536647750), qualified 9f4522d919597ed5a358ed76f3b3f66fa46b8f5fbab664ddc0e38a6950a79a28; Windows/Linux49/49, PPS36 synthetic+68 invalid+72 actual,176/176,1696 cumulative structural checks, HEIF664/NAL196/prefix268/core248/VUI144. TIFF3412/3412+237 malformed, WebP288 dispatch+72 invalid,19 partitions,5 performance, GUI/read-only, buffered30/30, AMD64 PE0.0.3 894464 bytes six system imports PASS. Optional Pillow JPEG SKIP. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48536647750/artifacts/16402755080) · [PPS report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48536647750/artifacts/16401144945).

P3.2b.4.1 native hevc_slice.cpp/.hpp: IDR19/20 independent I slice headers, linked SPS/PPS IDs, first/nonfirst CTB address, output/SAO/QP/chroma/deblock flags, inferred defaults, Tile/WPP raw EBSP entry sizes, bounded extension bytes, exact byte alignment and RBSP/EBSP CABAC start, reject absent payload and out-of-range entries. Dependent segments, CRA/non-IDR, inter slices and multilayer explicitly unsupported; no CABAC decoding or pixel output. H.265 7.3.6.1/7.4.7.1; independent implementation, FFmpeg syntax cross-check only. New50th CTest; 36 synthetic positive,60 invalid/unsupported,72 actual slices expected across48 HEIC using qualified parameter and NAL probes plus independent bitstring reader and EBSP reconstruction. Prior gates retained. No local compile, CI pending. After PASS P3.2b.4.2 sample/picture linkage and header coverage, then P3.2b.5 and CABAC. Main remains 0.0.3.

### Owner-approved 0.0.4 Stable release gate (2026-12-10)
Only after FULL P3.2 HEIF/HEIC completion including native pixel decoding, integration, read-only, performance and final regression qualification, publish 0.0.4 Stable AMD64 Portable before P3.3 AVIF. Prepare and qualify 0.0.4 RC, promote production-only C++ source/resources/build metadata/license/README to clean main (no development tests/tools/docs/diagnostics/workflows/artifacts), retain development branch and logs. Build and verify main; publish exact qualified EXE with verified hashes, MIT and applicable third-party notices; do not claim unsupported profiles. Keep current private visibility; captured artwork public rights unresolved, HEVC patent/licensing review required for distribution, no public rights clearance inferred from private status. No installer or thumbnail handler before all portable codecs. Main/0.0.3 unchanged until final P3.2 gate.


## Owner requirement — P3.2h before 0.0.4 RC (2026-12-11)

After completing P3.2e–g HEIF/HEIC qualification, and BEFORE preparing version 0.0.4 RC, implement and qualify P3.2h — Image Checksums and Properties. Owner requested a right-click context menu in the photo display area with exactly two commands: **Checksums** and **Properties**. Both dialogs must follow the existing Classic Photo Viewer UI style (including the About dialog); English labels, native Win32, no change to the classic main layout. Required functionality applies to ALL supported image formats, not only HEIC. See [IMAGE_INSPECTION_PLAN.md](IMAGE_INSPECTION_PLAN.md) for mandatory scope and acceptance criteria.

Release order is now P3.2e → P3.2f → P3.2g → P3.2h.1–h.3 → 0.0.4 RC → clean main / 0.0.4 Stable → P3.3 AVIF. This is a mandatory additional release gate, superseding the earlier instruction to start RC immediately after P3.2g. Existing codec, read-only, performance, packaging and rights gates remain unchanged. This documentation-only decision does not implement the features or interrupt the current P3.2e.1 qualification. At inspection, source revision cd0ca882fb56b1845e529aac2f81f38d562e46798a71872e3206376c7e8a9725, [Actions #152](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48725137943) in progress; no new PASS claimed. Main 0.0.3 remains unchanged.


## Owner clarification — Properties metadata and missing fields (2026-12-11)

P3.2h.2 / P3.2h.3: Camera information must include all available, safely decoded meaningful camera/capture metadata, including original capture date/time, subsecond precision and explicit time-zone offset when present, body/lens data, exposure settings, flash/white balance, GPS and supported vendor-specific data. Image information must include file creation/last-modified dates and other available meaningful image timestamps/characteristics; distinguish filesystem timestamps from embedded capture/digitization dates. Do not substitute missing timestamps or guess metadata. Omit any absent, malformed, unsupported or nonapplicable property row entirely; no "Not available", dashes or empty rows, and hide entire empty sections. Keep valid zero/false/negative values. Copy All contains displayed values only. Both dialogs retain existing Classic Photo Viewer/About styling and English labels, with scrolling for extensive metadata. Native bounded read-only parsers, no network lookups or metadata edits. The updated [IMAGE_INSPECTION_PLAN.md](IMAGE_INSPECTION_PLAN.md) defines fields and acceptance tests; this owner clarification supersedes the earlier placeholder policy. Mandatory before 0.0.4 RC; P3.2e–g order unchanged. This commit updates documentation only, not implementation or test results.


## Owner clarification — Properties order and strictly own C++ (2026-12-11)

P3.2h: keep the original overview first, section order File information → Image information → Camera information. File name, IEC size, exact bytes, format, codec first in File information. Resolution, megapixels, aspect ratio, bit depth, color model, chroma subsampling, compression, alpha and color profile first in Image information; additional fields next, all image/file dates last. Manufacturer, model, ISO, exposure time, aperture and focal length first in Camera information; additional camera/lens/capture/GPS fields next, capture date and all other camera timestamps last. Missing rows/sections omitted and relative order preserved; no duplicate semantic fields. Copy All uses visible order. Owner explicitly requires ALL production functionality in own C++23, including checksum algorithms, EXIF/TIFF/GPS/MakerNote and other metadata parsing, field formatting, dialog logic and native GUI. No copied third-party implementations, runtime libraries (including OpenSSL), OS crypto/hash or metadata/codec engines, external executables or scripting runtimes. C++ standard library/static CRT and native Win32 APIs for OS services (read-only file I/O, timestamps, GUI, clipboard, threading) permitted; independent tools and Python only for development/test oracles, never shipped or called by production. Retain mandatory P3.2h before RC, classic style, English UI and strict read-only. See [IMAGE_INSPECTION_PLAN.md](IMAGE_INSPECTION_PLAN.md).
