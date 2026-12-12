# Этапы разработки и критерии приёмки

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


## P3.2h.2c.3b.2 — Bounded Canon MakerNote subset and coverage audit — CI pending (2026-12-12)

P3.2h.2c.3b.1 combined PASS [Actions 48944499545](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48944499545), revision 7a79da4ac605679ca8b16532b4bdcee5b6cbebdd0a255db0cc20f4847776af42; Linux job 150537030852 81/81 CTests, 4399 bounded TIFF/EXIF cases; Windows job 150542987999 82/82; independent actual-image matrix 19/19 and 212/212 each, zero mismatches; checksum 316/316 each and Windows file 35/35; cumulative HEIF speedup 1.592666x Linux, 1.527322x Windows (repeat). [Qualified EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48944499545/artifacts/16604599178). .3b.1 closed.

.3b.2 implements original C++23 headerless classic Canon MakerNote IFD (parent TIFF byte order and TIFF-relative offsets), exact IFD0 Make Canon, ExifIFD tag 37500 type UNDEFINED, maximum 512 entries, zero next pointer, in-note ASCII value bounds, duplicate and malformed suppression; no traversal of arbitrary pointers. Supported tags: 0x0007 FirmwareVersion, 0x0009 OwnerName (fallback), 0x0095 LensModel (fallback). Standard owner/lens tags win. No guessing firmware from Software, no inferred serial/other tags. Documentation only as format reference: https://exiv2.org/makernote.html and https://exiv2.org/tags-canon.html . Coverage: applies to supported JPEG, PNG/APNG, WebP, HEIF EXIF and classic TIFF metadata with this exact layout, not BigTIFF MakerNote; no unsupported Nikon/Sony/Fujifilm/Olympus/Panasonic/Pentax or other Canon variants. Other private fields intentionally omitted. Real-camera vendor corpus is not yet qualified; test fixtures are independently authored metadata on independently generated decodable JPEG pixels, not camera-original metadata. Unit tests LE/BE, truncation, wrong type, duplicate, foreign make, nonzero next, bounds, standard precedence; expanded independent 23-image corpus with 4 Canon-style cases. Prior 19 and 212 assertions retained. No production viewing/decoder/hash changes, no new runtime dependencies; no local compilation. Next after combined PASS: P3.2h.3 GUI qualification, with additional vendor coverage only when validated, not a claim of exhaustive MakerNote support. Main unchanged.


## P3.2h.2c.3b.1 — Extended standard EXIF / interoperability — CI pending (2026-12-12)

P3.2h.2c.3a-R1 combined PASS on attempt 2 [Actions 48939483559](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48939483559), revision 207ceb8b07ac172e7e75332551f53784d0571e419d648d5cfe046a75514b955a; Linux 150523826205 81/81 CTests, Windows 150529857612 82/82, independent decoded-image corpus 19/19 and 185/185 exact expectations on each platform, zero mismatches, same-run SHA256 source integrity; checksums 316/316 both, Windows file 35/35. HEIF cumulative Linux 1.586166x, Windows 1.526920x, repeat not new optimization; prior gates PASS. Attempt 1 stopped by runner shutdown signal, not a properties result. .3a closed.

Split .3b into .3b.1 standard capture settings and interoperability, .3b.2 documented vendor MakerNote subset and coverage review before GUI .3. .3b.1 adds exact-type ExifIFD fields: APEX exposure/aperture fallback only if the direct tag is absent (marked approximate), flash mode/return/function/red-eye for defined codes, flash energy BCPS, exposure index, focal-plane resolution with declared inch/cm units, gain, custom rendering, subject-distance range, file source/scene type, bounded distinct Interoperability IFD index/version. No recursive traversal, no metadata/hash during ordinary viewing. New LE/BE classic/BigTIFF tests, every truncation prefix, wrong types, reserved codes, duplicates, invalid rational, cycle, direct-value precedence; same 19 actual image matrix now includes independently constructed dense EXIF fields in PNG and two JPEG files. All previous exact tests retained. References (tag semantics only, original C++): https://exiftool.sourceforge.net/TagNames/EXIF.html ; https://developer.adobe.com/xmp/docs/xmp-namespaces/exif/ ; https://wwws.loc.gov/preservation/digital/formats/content/tiff_tags.shtml .

MakerNote support inventory at this revision: zero vendor layouts decoded; opaque tag 37500 intentionally ignored (unknown notes in fixture). Canon firmware tag 0x0007, Nikon, Sony, Fujifilm, Olympus/OM, Panasonic, Pentax/Ricoh and other private layouts not yet admitted; firmware not inferred from Software. Next .3b.2 only implement individually documented, bounds-validated layout(s) with independent evidence; unsupported proprietary data omitted, never invent comprehensive support. No local build or new CI result yet. No decoder/checksum/viewer changes; Main unchanged.


## P3.2h.2c.3a-R1 — Actual properties corpus diagnostic and fixture repair — CI pending (2026-12-12)

P3.2h.2c.3a combined FAIL [Actions 48937437321](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48937437321), revision 6bfc39ec196b0e1fed41b36c5c044dfe5348ab7df5764b4ae54134148a348113; Linux job 150514062874 compiled all targets, 81/81 CTests, checksum independent oracle 316/316, HEIF performance 12/12 and all earlier Linux oracle steps PASS, cumulative HEIF large speedup 1.570813x (repeat, no codec change). New properties probe returned 1; Python check=True/capture_output hid both output streams, so exact failing field/fixture not established. Windows job 150519830575 skipped due to required Linux gate. Do not advance to .3b or GUI.

R1 test-only: expose stdout/stderr, collect all per-fixture property mismatches and phase-specific exceptions instead of aborting first, preserve FAIL report and fixture artifact even on failure, assert all 19 cases and exact expected values. Fix independently identified odd-offset test ExifIFD by aligning ASCII payloads and nested IFD, add EXIF version 0232 and exact three camera rows to demonstrate traversal and unknown MakerNote omission. Follow actual APNG animation admission path without requiring unrelated static decode first. No expectations weakened, no production code or main changes; no local compile/run (repository unavailable to local runtime). This repairs diagnostics and definite fixture defect, not a claim of root-cause resolution; remaining mismatches, if any, must be corrected before .3a PASS. Windows same-run hashes and full prior gates remain mandatory. Next .3b after combined PASS.


## P3.2h.2c.3a — Independent actual image properties matrix — CI pending (2026-12-12)

P3.2h.2c.2 combined PASS [Actions 48933208413](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48933208413), qualified d044a53eea2eedaebc55d73e05d785476ab6233869c55c5cdabaafc25c3001c3; Linux job 150500246514 81/81 CTests, 659 bounded technical metadata cases; Windows job 150506435058 82/82, Windows checksum oracle 316/316 and native file qualification 35/35, HEIF Windows 12/12 and all prior workflow gates PASS. HEIF cumulative large speedup Linux 1.587920x, Windows 1.523716x (repeat, no new codec optimization). [Qualified EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48933208413/artifacts/16600405168). .2c.2 closed.

Split .2c.3 into .3a independent actual decodable image corpus and .3b remaining meaningful standard EXIF/interoperability fields, documented MakerNote support/omission and final coverage review before .3 GUI. .3a is test-only: independent Python stdlib encoders and known external encoder fixtures covering BMP, baseline/progressive JPEG, PNG 8/16-bit, APNG, static and animated GIF, TIFF LE/BE defaults, BigTIFF LE/BE, WebP lossy/lossless and HEIF grid/direct alpha; on-demand native model checked against known parameters, actual decode, exact expected rows, absence, section/order/Copy All, misleading extension, distinct supplied file dates, malformed embedded EXIF and unknown MakerNote omission; same-run manifest and hashes on Windows. No new decoder, checksum or viewer path changes, no new runtime dependency. No local compilation or result for this new stage yet. This is a representative matrix, not exhaustive tag coverage, filesystem timestamp adapter, or GUI qualification. Main unchanged.


## Утверждённая последовательность разработки (решение владельца 2026-12-10)

**Сначала все запланированные кодеки реализуются и квалифицируются в Portable. Затем оптимизированный модуль эскизов Проводника и установочная версия. Системные DLL не заменяем, используем штатные Windows API.**

Это обязательный порядок, а не рекомендация. До завершения форматов Portable не реализуем COM Thumbnail Provider, регистрацию ассоциаций или установщик. Общие архитектурные решения и оптимизации ядра допускаются в ходе разработки Portable, но не переносят P7 вперёд. Portable остаётся самостоятельным EXE без регистрации/установки; установленная версия использует тот же нативный код и собственный изолированный x64 обработчик эскизов. Не заменяем/патчим/удаляем штатные DLL, не используем WIC/GDI+ для декодирования и сторонние runtime-кодеки. Подробности: [WINDOWS_INTEGRATION.md](WINDOWS_INTEGRATION.md).


Редакция 2026-12-09. Текущее состояние — [STATUS.md](STATUS.md). PASS ниже означает подтверждённую автоматическую квалификацию в заявленном объёме, а не все возможные сценарии.

## P0 / P1 — фундамент

| Подэтап | Задача / критерий | Состояние |
|---|---|---|
| P0 | Архитектура, репозиторий, требования, build baseline | PASS |
| P1.1 / P1.1a–e | C++23, CMake, Win32, BI_RGB BMP 24/32 bit; SHA-256 checkout, Windows/Linux CI | PASS |
| P1.2a / a.1 | Базовый UI, исправление идентификатора Escape | PASS |
| P1.2b.1 | Локальный захват оригинальных ресурсов, 16 кадров иконки | PASS |
| P1.2b.2 | Инвентаризация, 119 PNG, 114 уникальных, атлас | PASS |
| P1.2b.3a | RLE/LZSS, dedup, roundtrip | PASS |
| P1.2b.3b.1 | Huffman и LZSS+Huffman | PASS |
| P1.2b.3b.2a / .1 | RFC1950/1951, native inflate, fixed/stored, реальные IDAT | PASS |
| P1.2b.3b.2b / .1 | Native dynamic DEFLATE, 24 независимых zlib-проверки | PASS |
| P1.2b.3c | Сравнение реальных EXE, выбор Dynamic depth128 | PASS, закрыто |
| P1.2b.4a | Встроенный архив, RGB/RGBA PNG 8 bit, BGRA exact 119/119 | PASS |
| P1.2b.4b | Оригинальные кнопки, 16 спрайтов, 64 кадра | PASS |
| P1.2b.4c | 10 фрагментов фона, 26 ID, 56 композиций | PASS |
| P1.2b.5a | Снимки и визуальная квалификация | PASS собственных снимков; оригинал SKIP |
| P1.2b.5b / .1, P1.2c | File/View, семь кнопок, TOOLINFO V2, английские подсказки | PASS, 8/8 текстов |
| P1.2d.1 | Вертикальный Zoom, 505 mappings, навигация, пропуск повреждённых BMP | PASS |
| P1.2e.1 / .2 | Fullscreen/slideshow, таймер, сохранение окна | PASS после исправления |
| P1.2f.1 / .1a | Empty state, Unicode drag/drop, поворот, accelerators, DPI 8/8, GDI lifetime | PASS |
| P1.3 | Strict Read-Only Architecture | **PASS — оба сценария, ACL 12/12, ADS 3/3** |

Автоматический UI принят в имеющемся объёме. Ручной визуальный паритет, реальное наведение мыши, per-monitor DPI и старые Windows не приняты. Не возобновлять бесконечно исследования сжатия/пиксельного паритета без конкретного обнаруженного дефекта.

## P1.3 — завершённые подэтапы

| Подэтап | Результат / gate |
|---|---|
| P1.3a | Аудит всех путей чтения/записи. Единый ограниченный read-only вход в декодеры, безопасная работа с путями и отказами доступа. Проверить отсутствие производственных путей Save/Export/Repair/Delete/sidecar. |
| P1.3b | Сгенерировать отдельный набор тестовых BMP; снимки файлов и каталогов до/после: SHA-256, размер, LastWriteTime, атрибуты, встроенные метаданные, имена/потоки при доступности. Выполнить открытие, навигацию, rotate, zoom/pan, fullscreen, slideshow, закрытие, повторное открытие. |
| P1.3c | Отдельный сценарий read-only attribute и ACL deny write/delete (только одноразовые тестовые файлы/каталоги). Доказать, что тестовый доступ на запись действительно запрещён, а чтение работает. Не менять ACL пользовательских файлов, репозитория или системных каталогов. |
| P1.3d | Итоговый Windows gate; документировать исключение OS last-access, отделить диагностические записи от production. Проверить регрессию всех шести CTest и UI. |

Можно объединить подэтапы при небольшом объёме; не отмечать PASS до получения реальных результатов. Не использовать опасные проверки записи на настоящих фотографиях.

## P2 — основные нативные декодеры

| Подэтап | Реализация / gate |
|---|---|
| P2.1a | JPEG baseline SOF0, 8 bit Huffman; bounded marker parsing (SOI/EOI, DQT, DHT, SOF, SOS, DRI), bit stuffing, restart, zigzag, dequant, IDCT, grayscale, YCbCr subsampling, BGRA; независимая реализация без GPL-копирования |
| P2.1b | Независимая сверка JPEG с тестовым эталоном: размеры, цвет, допуски округления IDCT, 4:4:4/4:2:2/4:2:0, odd dimensions, restart, некорректные таблицы, обрезанные файлы, лимиты; подключение открытия и навигации в GUI после gate |
| P2.1c | Progressive SOF2, multiple scans, DC/AC first/refinement, EOBRUN; SOF1 и дополнительные цветовые варианты RGB/CMYK/YCCK, если подтверждены требованиями и fixtures |
| P2.1d | Runtime-dispatched AVX2 (сначала IDCT), scalar fallback; CPUID/OSXSAVE/XGETBV, cross-platform parity, измерение скорости/памяти |
| P2.2a | Расширение существующего PNG: grayscale, indexed palette, tRNS, bit depths 1/2/4/8/16, Adam7, input/output budgets |
| P2.2b | APNG: acTL/fcTL/fdAT, frame bounds, blend/dispose, timing, default image; затем GUI playback и malformed tests |
| P2.3 | GIF87a/89a, LZW, palettes, transparency, interlace, animation/disposal |
| P2.4 | TIFF/BigTIFF: IFD, strips/tiles, endian, uncompressed/PackBits/LZW/DEFLATE/JPEG и варианты цвета поэтапно; multipage |

Обязательные требования для каждого кодека: чистый вход bytes/span, результат в памяти, никакого MFC или вызовов OS codec, контролируемая арифметика, размеры/лимиты, некорректные файлы, независимый oracle только в тестах. Собственные декодеры не гарантируют побитового равенства JPEG между разными корректными IDCT; допуски должны быть заранее определены и документированы.

## P3 / P4 — расширенные форматы

P3.1 WebP (RIFF, VP8L, VP8, alpha, animation); P3.2 HEIF/HEIC (ISO BMFF, items/properties, HEVC); P3.3 AVIF (BMFF + AV1); P3.4 JPEG XL. Это крупные независимые кодеки; структурный парсер не равен пиксельному декодеру. Каждый разбивать на исследование спецификации, базовый decode, regression и GUI integration.

P4.1 DNG/TIFF-RAW; P4.2 NEF/CR2/CR3/ARW/RAF и другие camera RAW; P4.3 PSD/EXR/JPEG 2000 и дополнительные форматы. Сначала bounded container parsing, embedded preview как явно обозначенный preview, затем реальное RAW decoding/demosaic. Не объявлять RAW supported только по наличию JPEG-превью. Точный список форматов, версии и профили уточняются при реализации.

## P5–P8

- P5: измеряемые SIMD/CPU-оптимизации, отдельные scalar paths, async worker + cancel/generation, bounded LRU/cache, большие изображения и контролируемый memory budget. Не повышать лимиты без расчётов и тестов.
- P6: EXIF orientation, ICC, HDR/bit depth, полноценное отображение анимации и многостраничных файлов; исходники неизменны. Поддержку цветового преобразования и HDR квалифицировать отдельно от декодирования.
- P7: запланированный установщик, ассоциации и собственный изолированный x64 COM Thumbnail Provider с общим нативным ядром, без обхода UserChoice, без удаления/подмены системных компонентов. Подэтапы P7.1–P7.6 в WINDOWS_INTEGRATION.md; portable сохраняется.
- P8: реальные Windows 7/10/11 и Server, проверка PE imports, launch, GUI, codec tests, malformed/fuzzing, performance, packaging, лицензии, стабильный portable релиз. Точный порядок P7/P8 не блокирует автономный выпуск; P7 отложен.

### P2.1a.1 — текущий подэтап
Independent scalar SOF0 core and synthetic fixtures; CI pending. Follow-up P2.1b.1 independent reference comparison and chroma interpolation, P2.1b.2 production GUI dispatch/read-only regression only after qualification. Preserve BMP support. Progressive/multiscan remain P2.1c.

P2.1a.1 PASS run 48291868241 (7/7 both). P2.1b.1 in CI: centered bilinear reconstruction, independent WIC mandatory and Pillow optional; generated images only, real camera corpus and GUI gate remain. P2.1b.2 after independent validation.

P2.1b.1 PASS WIC 12/12, Pillow SKIP, run 48292809241. P2.1b.2 GUI integration in CI: signature dispatch, JPEG/BMP navigation, read-only/ACL regression. P2.1c next after PASS.

P2.1b.2 PASS run 48293809085. First limited milestone release 0.0.1.0 requested; main clean snapshot e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87. Next P2.1c.1 Progressive JPEG SOF2.

P2.1c.1 in CI: progressive core, paired independent fixtures, x64 enforcement. Next progressive independent oracle / restart and GUI regression, then sequential multiscan P2.1c.2.

P2.1c.1 FAIL (8/9 each, malformed color fixture); P2.1c.1a corrected independently generated pairs, adds 422/restarts and fixture integrity checks. Await qualification before sequential multiscan.

P2.1c.1a PASS run 48299528024 (9/9 both, 4 pairs exact, AMD64 PE32+ verified). P2.1c.1b mandatory WIC SOF2 and GUI/read-only/ACL tests, optional larger libjpeg matrix. After qualification P2.1c.2 sequential multiscan.

P2.1c.1b PASS run 48300578446. P2.1c.2a SOF0 sequential multiscan core + independent paired oracle CI pending; later SOF1 subset and GUI/read-only regression as needed, then CMYK/YCCK.

P2.1c.2a PASS 48301777438 (10/10 both, WIC3/3, 1324 rejects). P2.1c.2b SOF1 8-bit sample precision, 16-bit DQT, transformed pair/analytical/WIC and mixed multiscan/SOF1 GUI ACL qualification CI pending. Next CMYK/YCCK.

P2.1c.2b PASS run 48303223082. P2.1c.3a CMYK/YCCK core CI pending; P2.1c.3b independent oracle and GUI before SIMD.

P2.1c.3a PASS run 48305093327. P2.1c.3b independent CMYK/YCCK reference and GUI ACL/ADS CI pending; next P2.1d.1 AVX2 IDCT.

P2.1c.3b PASS. P2.1d.1a AVX2 IDCT runtime dispatch in CI; next SIMD color conversion after exact parity.

P2.1d.1a PASS run 48307844881. P2.1d.2a YCbCr SIMD conversion in CI; next final JPEG qualification and end-to-end benchmark after PASS.

P2.1d.2a PASS 48315355415. P2.1d.3a final full decode qualification in CI; next P2.2 native PNG after mandatory gates pass (correct measured defects first).

P2.1d.3a PASS 48317575233; P2.1 closed in qualified scope. P2.2a.1 all noninterlaced color/depth modes CI pending; P2.2a.2 Adam7 and independent decoder, P2.2b GUI read-only, P2.2c APNG.

P2.2a.1 PASS 48330094155. P2.2a.2 Adam7 all static colors/depths and independent decoder qualification CI pending. Next P2.2b PNG GUI/Read-Only then APNG.

P2.2a.2 PASS 48332000308. P2.2b.1 user static PNG integration, alpha, mixed read-only/ACL CI pending. Next APNG core after PASS.

P2.2b.1 PASS 48333650034. P2.2c.1 native APNG frame decoder CI pending; P2.2c.2 composition and independent oracle; P2.2c.3 animation/timing and GUI read-only; P2.2d final qualification.

P2.2c.1 PASS 48335380933. P2.2c.2 native APNG canvas composition and independent mathematical oracle in CI; next P2.2c.3 playback/timing and GUI read-only.

P2.2c.2 PASS 48336588018. P2.2c.3a APNG GUI playback and user-approved About in CI; next final PNG/APNG qualification after PASS.

P2.2c.3a PASS run 48338843057. P2.2d.1 final PNG/APNG corpus and real-timer qualification CI pending. Next P2.3 native GIF after mandatory PASS.

P2.2d.1 PASS 48340429836. P2.3a.1 GIF LZW/frame decoder CI pending; P2.3a.2 GIF composition/loop and independent animated oracle; P2.3b GUI/read-only; P2.3c final GIF qualification.

P2.3a.1 PASS 48342046300. P2.3a.2 composition/loop model and independent animated GIF qualification in CI; next P2.3b GUI/read-only.

P2.3a.2 independent oracle FAIL 48346967930. P2.3a.2b background disposal correction and exact independent spec-policy qualification in CI. Do not advance GUI until PASS.


P2.3a.2b PASS run 48348979686. P2.3b.1 native GIF GUI playback and strict read-only/ACL CI pending; then P2.3c final GIF qualification.


P2.3b.1a PASS 48351040071. P2.3c.1 final GIF qualification CI pending; after PASS P2.4 TIFF.


P2.3c.1 PASS 48352718226; GIF closed qualified scope. P2.4a.1 classic TIFF II/MM uncompressed 8-bit gray/RGB strips CI pending. P2.4a.2 baseline extensions and independent decoder; compressed strips, tiles, BigTIFF, JPEG compression and GUI/read-only staged thereafter. Multipage presentation P6.


P2.4a.1 PASS 48354632617. P2.4a.2a extended unsigned TIFF color and baseline WIC CI pending; P2.4a.2b alpha/planar and broader external oracle next, then compression.


P2.4a.2a PASS 48356621901. P2.4a.2b alpha/planar and libtiff scanline/raster oracle CI pending; next P2.4b.1 PackBits.


P2.4a.2b PASS 48357994913. P2.4b.1 PackBits Compression32773 CI pending; next native TIFF LZW.


P2.4b.1 PASS 48359265819. P2.4b.2 LZW Compression5 CI pending; next DEFLATE/Predictor including LZW Predictor2.


P2.4b.2 PASS 48360662362. P2.4b.3 DEFLATE8/32946 and Predictor2 for LZW/DEFLATE CI pending; next P2.4c tiles.


P2.4b.3 PASS 48362028698. P2.4c.1 classic TIFF tiles in CI; next P2.4d BigTIFF.


P2.4c.1 PASS 48363268538. P2.4d.1 BigTIFF64-bit IFD and offsets CI pending; next P2.4e JPEG compression.


P2.4d.1 run 48449186950 FAILED at empty-input diagnostic probe; positive BigTIFF513/513 and CTest28/28 both passed. P2.4d.1a corrects probe to exercise decoder on zero bytes; all32 malformed assertions remain mandatory. Full regression CI pending; P2.4e only after PASS. Main unchanged.


P2.4d.1a PASS 48452059996. P2.4e.1 baseline JPEG Compression7 strips/tiles and JPEGTables CI pending. Old JPEG6 and planar JPEG deferred; next GUI/read-only after scope review.


P2.4e.1 PASS 48454010603. Added P2.4e.2 orientation1–8 and conventional CMYK8/16-bit; scope review in STATUS. Next P2.4f after CI PASS and scope closure.


P2.4e.2 PASS 48455405925. P2.4e.3 native CCITT Compression2/3/4 in CI; remaining compatibility scope before GUI.


P2.4e.3 PASS 48456606840. P2.4e.4a JPEG CMYK and planar RGB/CMYK CI pending; next P2.4e.4b FillOrder interoperability.


P2.4e.4a PASS 48457621434. P2.4e.4b FillOrder2 interoperability CI pending; next P2.4e.4c scope review.


P2.4e.4b PASS 48458489598. P2.4e.4c scope review documented TIFF_SCOPE.md. P2.4f.1 native TIFF/BigTIFF signature dispatch, open/navigation and read-only CI pending; next P2.4g final qualification.


P2.4f.1 PASS 48459633511: TIFF/BigTIFF GUI, alpha, navigation and strict read-only. P2.4g.1 0.0.2.0 Windows x64 candidate final qualification: 3412 direct/dispatch parity, malformed corpus, actual EXE normal/ACL launch, PE version/import audit and full regression CI pending. Public artwork rights gate remains; main and stable0.0.1.0 unchanged.


## P2.4g.1a — Final qualification harness correction

Run [48468766945](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48468766945), source 99756ffd24459caa1689db6f2a57c945bf69616b6d9359e4f7648d8fa40ad4f5, Windows/Linux FAILURE, CTest29/29 both and all previous TIFF reference gates PASS. Linux final dispatch processed3404/3404 valid and237/237 malformed without pixel/source-hash failure; expected3412 assertion failed because final replay omitted existing tiff-zip-libtiff-5-2 (8 independent LZW Predictor2 fixtures). Correct list, require exact3412 and237, write JSON before count assertions. Windows visual probe passed TIFF operations, but real EXE launch could not obtain exact expected title via Process.MainWindowHandle/MainWindowTitle within15s. Root cause of timeout not yet proven. Replace discovery with test-only Win32 EnumWindows filtered by PID, class CPVNativeWindow and exact title, request normal launch, log class/title/visibility/handle/session transitions, graceful PID-checked WM_CLOSE and exit0 mandatory. Normal and denied ACL launches retained; no skip or weaker decode/exit criteria. No production source change, no new command-line switch. PE/import gate not reached previously; candidate817152 bytes (798KiB). Full regression mandatory before release; main untouched. Artwork rights remain a distinct release blocker.


# Текущее состояние проекта

**2026-12-10 — P2.4 COMPLETE; 0.0.2.0 private stable release preparation.**

Рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md) · [TIFF scope](TIFF_SCOPE.md).

## Последний успешный checkpoint

[P2.4g.1a run 48470178512](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48470178512) SUCCESS, source 48b7bf121eea3786fcb49057a7c65dc0dd3ca05f2f1dff7edbe92ef1ce6fb107. Windows/Linux29/29; TIFF3412/3412 direct/dispatcher exact,237 malformed rejected, source hashes unchanged; production EXE launches4/4 and graceful close, read-only snapshots9/9 normal/ACL, ACL6+6 and ADS3/3. Runner Session0 windows invisible, explains prior .NET lookup failure. PE version0.0.2.0 AMD64 PE32+ GUI,817152 bytes, imports COMCTL32,USER32,GDI32,SHELL32,COMDLG32,KERNEL32 only. All mandatory gates PASS, optional Pillow JPEG SKIP. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48470178512/artifacts/16365771262) · [final TIFF](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48470178512/artifacts/16364938684) · [PE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48470178512/artifacts/16366540033).

## Release checkpoint

User decision: stable0.0.2.0 after P2.4. Main promoted to clean production commit 6a5dcf11c22fb1dc8e994b77b4cdd652cfbb71e12a8feda9598d9778b5482328, 56 files, no tests/tools/workflows/diagnostics/artwork; inactive visual/pack probe branches removed, production-only CMake and README. All codec sources retained from qualified revision. Repository private verified. Release workflow release-0.0.2.0.yml gates publication on clean-main fallback build, actual qualified run/artifact SHA256 archives, matching PE report and final TIFF report, private repo and exact main ref; publishes the original fully tested artwork-bearing EXE, NOT rebuilt fallback. Draft upload checked before publish; no overwrite of existing tag/release. GitHub source archive points to clean main. Pending workflow results, not yet published. Original artwork public distribution unresolved; no public publishing. Physical desktop parity, legacy OS launch and DPI open. TIFF limits in TIFF_SCOPE.md.

## Next

After confirmed publication, P3.1 Native WebP. Retain working branch history and full regression gates; no production external codec. 0.0.1.0 preserved.


# Текущее состояние проекта

**2026-12-10 — UI.1 About focus and flicker hotfix / 0.0.2.1 candidate, CI pending.**

P2.4 complete (run48470178512, Windows/Linux29/29; TIFF3412/3412,237 malformed). Clean main 6a5dcf11c22fb1dc8e994b77b4cdd652cfbb71e12a8feda9598d9778b5482328 and private stable0.0.2.0 publication run [48471541833](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48471541833) SUCCESS. User reports About license text initially selected and visible flicker during zoom and mouse drag of enlarged image. WebP paused pending UI fixes.

## Current work

UI.1: explicit initial About OK focus and EM_SETSEL(0,0), return FALSE from WM_INITDIALOG; manual license selection/copy and read-only retained. Main paint uses persistent client-sized 32-bit top-down DIB memory DC, render dirty rectangle offscreen then one BitBlt, no separate WM_ERASEBKGND/class brush, all main invalidations no erase, wheel/trackbar/drag/animation view-only invalidation; unchanged drag skips invalidation. Toolbar state refreshed only on fit-state transition for continuous zoom. Alpha compositing cache reused across zoom/pan, invalidated on every source/frame/rotation replacement and recomputed for fullscreen background. Source pixels unchanged. Buffer bounded256MiB, released on destruction; direct paint fallback on allocation/GDI failure. No codec change. Automated About focus/selection and 30 buffered frame comparisons including wheel, drag, background erase, DIB reuse and view-only presentation preserving toolbar; full previous regression mandatory. Session0 cannot prove physical desktop flicker or smoothness; manual interactive verification required before promotion. Version0.0.2.1 candidate proposed to preserve published0.0.2.0. Main and existing releases unchanged; no WebP until user verifies. Original artwork private-only, licensing gate retained.

[Last fully qualified EXE 0.0.2.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48470178512/artifacts/16365771262) (contains user-reported UI defects). [Private release 0.0.2.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.2.0). [TIFF scope](TIFF_SCOPE.md).


## UI.1 automated qualification PASS — manual desktop acceptance pending

[Run 48473012214](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48473012214), qualified source be78c160c9df04f7373a2b250465db32e56e39c02848d1743af3cf77c9d97670, Windows/Linux29/29, About initial OK focus and empty license selection PASS; buffered interaction30/30 exact frame comparisons, WM_ERASEBKGND no-op, DIB reuse, viewport-only blit preserves toolbar, source pixels unchanged; visual captures8/8. TIFF3412/3412 direct/dispatcher exact,237 malformed rejected; real EXE launches4/4, read-only snapshots9/9 normal/ACL; all mandatory regressions PASS, optional Pillow JPEG SKIP. PE version0.0.2.1 AMD64 PE32+ GUI,819200 bytes, same six direct OS imports (COMCTL32,USER32,GDI32,SHELL32,COMDLG32,KERNEL32); DLLs are OS dependencies referenced by PE import table, not embedded or distributed, no external codec or dynamic CRT. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48473012214/artifacts/16366519355) · [visual report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48473012214/artifacts/16365883717) · [PE report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48473012214/artifacts/16366806859). Next gate: user interactive About, wheel/trackbar zoom, enlarged image mouse drag and fullscreen check on physical desktop. Session0 automated pixel parity is not proof of visible flicker-free presentation or frame timing. No further decoder changes until acceptance; main and published0.0.2.0 unchanged. After manual PASS promote clean0.0.2.1 and private release, then P3.1 WebP.


# Текущее состояние проекта

**2026-12-10 — UI.1 accepted by owner; 0.0.2.1 promoted to main, release CI pending.**

[Qualified run 48473012214](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48473012214), source be78c160c9df04f7373a2b250465db32e56e39c02848d1743af3cf77c9d97670; Windows/Linux29/29, About focus/empty selection PASS,30/30 buffered frames exact, TIFF3412/3412 and237 malformed, strict read-only, PE AMD64 version0.0.2.1,819200 bytes, six direct OS DLL imports. Owner confirms both UI defects resolved on actual desktop. Main 36559a24d57ed481b7f2aa92d7a0ec2491e306debb33c4c47377e6aa670da865, production-only56 files; only main.cpp/about_dialog.hpp, CMake version and README changed relative to0.0.2.0. Private release workflow verifies clean source build and exact qualified EXE/PE/TIFF artifact hashes before publishing. No new codecs in hotfix; existing releases preserved. [Qualified EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48473012214/artifacts/16366519355). Publication not yet confirmed.

## Next development

P3.1 Native WebP after release confirmation. Owner requests installed suite, default associations, fast Explorer thumbnails and removal of third-party image codec dependency. Recommended architecture documented in [WINDOWS_INTEGRATION.md](WINDOWS_INTEGRATION.md), [PROJECT_PLAN.md](PROJECT_PLAN.md), and stage plan: keep native system APIs, no reimplementation/replacement of Windows DLLs; single portable EXE + optional own isolated x64 COM Thumbnail Provider DLL sharing static C++23 decoder core; size-aware decode and benchmark optimization P5, installer/associations/Explorer qualification P7. No WIC/GDI+ decoding or external codecs; no silent UserChoice bypass; source strict read-only remains. Windows inbox components not removed; other apps may require their own codecs. Proposed installer choice and measurable performance thresholds after baseline. Public original-artwork redistribution rights unresolved, private releases only. Old OS/per-monitor DPI/other physical desktop matrix remain unqualified.

[Handoff](HANDOFF.md) · [Stages](DEVELOPMENT_STAGES.md) · [Architecture](ARCHITECTURE.md) · [Testing](TESTING.md) · [History](HISTORY.md).


# P3.1a — Native RIFF/WebP container

P3.1a implementation pending CI: native C++23 structural parser, offsets into immutable bytes, simple VP8/VP8L, VP8X, ICC/EXIF/XMP ranges, ALPH, ANIM/ANMF geometry, durations, loop count, blend/dispose. 256MiB input/canvas, 4096 frames, 65536 chunks. Checked sizes, little-endian arithmetic, zero padding, known reconstruction ordering, no duplicate images, dimensions/canvas checks. Conservative strict policy rejects trailing bytes and nonzero reserved fields; VP8L alpha hint advisory. No entropy/pixel validation, no WebP dispatch/UI extensions yet. Test-only libwebp encoder 24 static files, native synthetic structural/truncation/limit tests; 30 CTest expected and prior regression mandatory. Reference libraries not linked in production. Independent animation writer qualification later. Specs: https://developers.google.com/speed/webp/docs/riff_container and https://developers.google.com/speed/webp/docs/webp_lossless_bitstream_specification . Next P3.1b VP8L native lossless decode, then VP8 lossy, alpha, animation, GUI/read-only and final. Main stable0.0.2.1 untouched.

Owner explicit agreement 2026-12-10: ALL planned codecs in portable EXE first, then thumbnail module and installed suite. No system DLL reimplementation, no early COM/installer work. P5 performance foundations may support portable codecs; P7 integration only after codec scope complete.


## P3.1b.1 — Native VP8L single-group entropy core (CI pending)

P3.1a PASS run48477655376, source 71ad00c6f164b07d58a8003469c81d3640392c0b1ce01a54a8b99f48b073ad61, Windows/Linux30/30; native6 valid structures and312 rejected, independent libwebp24/24 containers, TIFF3412/3412 and237 malformed, PE AMD64 0.0.2.1 819200 bytes. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48477655376/artifacts/16369218050) · [container oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48477655376/artifacts/16369516975). Optional Pillow JPEG SKIP.

New src/webp_lossless.cpp/.hpp: own bounded LSB field reader and canonical prefix codes (simple/normal, repeat16/17/18, optional code-length token limit, full tree/single leaf checks), single prefix group, BGRA literals, LZ77 length/distance, standard 120-neighbor map, overlapping copies, zero-initialized color cache bits1..11, version/dimensions/256MiB raster/input bounds. No transforms or spatial multiple-group decode yet; no dispatch/GUI claim. Native 32 constant fixtures and truncation/unsupported tests, independent handcrafted24 fixtures decoded by libwebp and analytical BGRA, full regression31 CTest expected. Spec https://developers.google.com/speed/webp/docs/webp_lossless_bitstream_specification (sections 3,5,6; own implementation, standard numeric format tables). Reference libwebp test-only. Next P3.1b.2 spatial entropy groups and inverse transforms with actual independent encoder corpus; separate substeps as needed. Main0.0.2.1 untouched.


## P3.1b.2 — VP8L Spatial Entropy Groups (CI pending)

P3.1b.1 PASS [48478758520](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48478758520), source b27a184668c7ecfe76b3b4402f609dd9206c46b8cb01c31c846ceb940c4d247f. Windows/Linux31/31; native32 exact constant fixtures and372 malformed/truncated/unsupported rejected; independent libwebp24/24 exact BGRA (handwritten entropy fixtures, no transforms), container24/24, TIFF3412/3412 and237 malformed, About/buffered UI PASS, PE AMD64 version0.0.2.1 819200 bytes. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48478758520/artifacts/16369538121) · [entropy oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48478758520/artifacts/16369234853). Optional Pillow JPEG SKIP.

P3.1b.2 adds entropy-image decoding (one nonrecursive auxiliary image), group ID from red/green, 4..512-pixel blocks, index order for sparse IDs, select group at each literal/cache/LZ token start; overlapping copies can cross group boundaries and share global cache. Conservative 4096 declared-group limit (format allows65536) plus16Mi alphabet-entry work cap, separate from256MiB raster/input limit; document unsupported over-budget streams. Native45/45 spatial pixels + truncation/budget tests. New independent libwebp oracle11 handwritten spatial streams (all8 block sizes, sparse ID256, cross-group LZ and cache), previous24 mandatory. No inverse transforms, actual encoder corpus or GUI integration yet. All prior regression retained. Next P3.1b.3 inverse transforms, then full independent encoder corpus P3.1b.4. Stable main0.0.2.1 unchanged.


## P3.1b.3 — Native VP8L Inverse Transforms (CI pending)

P3.1b.2 PASS [48479611819](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48479611819), source db9fa81bb8c4fbc61d22341e79cae064ece46beca653b19682fe97a714ba4440, Windows/Linux31/31; native32 constants,45/45 spatial pixels,396 rejected; independent24 entropy +11 spatial =35 distinct exact BGRA streams; eight block sizes4..512, sparse group256, cross-group LZ/cache PASS; TIFF3412/3412 and237 malformed, PE AMD64 version0.0.2.1 819200 bytes, buffered interaction30/30. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48479611819/artifacts/16370246825) · [spatial oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48479611819/artifacts/16370091222). Optional Pillow JPEG SKIP.

P3.1b.3 implements all four inverse transforms from WebP Lossless specification section4: predictor0..13 (per-channel floor averages, Select tie top, clamp modes, special edges/rightmost TR), signed fixed-point cross-color, modulo subtract-green, cumulative palette with 1/2/4/8-bit indices, absent indices transparent black. Transform order reversed and width tracked after palette packing; reject duplicate transform and predictor>13. Auxiliary entropy images decoded with no main header/meta marker. Input/canvas256MiB, group cap4096 retained. Test native subtract-green and malformed transform checks plus independent libwebp and analytical oracle66 handcrafted streams, 35 previous distinct entropy/spatial streams, full regression. No claim of real encoder compatibility yet; next P3.1b.4 actual encoder corpus, expanded malformed/edge tests and full lossless qualification. GUI/dispatch still deferred. Main0.0.2.1 unchanged.


## P3.1b.4 — VP8L Full Encoder Qualification (CI pending)

P3.1b.3 PASS [48480637483](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48480637483), source 5e6dceb06376e251cd82f9137ab7b3e3b9fc46565301c4964f884a59a8342e41, Windows/Linux31/31, native398 malformed/truncated/unsupported rejected; independent24 entropy +11 spatial +66 transform =101 distinct exact BGRA streams, all14 predictors, signed color, subtract green, palette, reverse order PASS. TIFF3412/3412 and237 malformed, UI buffered30/30, PE AMD64 0.0.2.1 819200 bytes. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48480637483/artifacts/16370602575) · [transform report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48480637483/artifacts/16369751992). Optional Pillow JPEG SKIP.

New P3.1b.4 actual encoder gate: test-only C++ helper linked to system libwebp on Linux (requires development headers/library), lossless presets0/4/9 and large0/6, exact=1 preserves hidden RGB, single-thread reference. Deterministic228 encoder cases: 216 combinations of 6 dimensions, 6 synthetic patterns (constant/gradient/palette/noise/repeated/photo-like), opaque/alpha and3 presets;12 larger1025x513. Native output compared byte-for-byte to independently decoded libwebp and exact original BGRA; source hashes checked. Report includes first-transform census, size, subprocess elapsed time (not a decoder throughput benchmark), per-case errors and output hashes, preserved valid fixtures. 60 deliberate invalid RIFF/VP8L mutations/truncations from6 real encoded seeds must exit1 with no output, source unchanged. 101 prior distinct oracle cases and all existing mandatory regression retained. No production source changes in this qualification step. CI must pass before claiming qualified VP8L within limits (256MiB,4096 prefix groups); real photo corpus, broad fuzzing and performance remain future work. Next fix any failures, otherwise P3.1c native VP8 lossy. No GUI WebP dispatch yet; stable main0.0.2.1 unchanged. Owner-approved portable-first ordering remains binding.


## P3.1b.4a — Test-only libwebp SDK acquisition (CI pending)

P3.1b.4 run [48481862371](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48481862371), source 101e07bddd1206722a6eb6552a86202a330ce2de9d19988ca49a85af3696b5e5: Windows success31/31; Linux CTest31/31, previous101 independent VP8L exact BGRA, TIFF3412/3412 and237 malformed PASS; Linux final encoder step failed at compilation: webp/encode.h missing. Actual228 encoded fixture and60 malformed tests NOT RUN, not a decoder failure or full VP8L qualification PASS. Installed libwebp runtime already works in previous ctypes oracles. PE AMD64 0.0.2.1 819200 bytes PASS.

P3.1b.4a adds tests/build_webp_lossless_encoder.sh: query installed libwebp7:amd64 version; reuse installed matching development headers or apt-get download exactly matching libwebp-dev:amd64 into build/webp-test-sdk and verify package/version/architecture, log SHA256, extract locally with dpkg-deb -x. Link installed SONAME libwebp.so.7 directly, audit ldd. No sudo, apt install, host package/runner configuration change or production dependency. Official configured APT repositories/indexes must provide matching package; if unavailable mandatory gate fails explicitly, no header ABI guessing or reduced coverage. Full228/60 exact hidden-RGB tests unchanged,101 existing oracle cases and all regressions retained. No production code changed. Next: verify actual encoder corpus; repair decoder if required, only then P3.1c VP8 lossy. Stable main0.0.2.1 unchanged; approved portable-first order retained. Last fully successful [P3.1b.3 EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48480637483/artifacts/16370602575).


## P3.1c.1 — VP8 native boolean decoder and control prefix (CI pending)

P3.1b.4a PASS [48482918814](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48482918814), qualified source 8da165671490d56ca555b493f5f23e8316529c054b098ff5cb1ccebd1d910a7d. Windows/Linux31/31; SDK locally acquired matching libwebp1.3.2-0.4build3, encoder228/228 exact source+oracle BGRA,60 malformed rejected, prior101 exact =329 distinct valid streams. First transform census none35,predictor33,color0,green65,palette95 (color independently covered in handcrafted tests). TIFF3412/3412 and237 malformed, buffered30/30, PE AMD64 0.0.2.1 819200 bytes. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48482918814/artifacts/16371596846) · [full oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48482918814/artifacts/16371770550). Optional Pillow JPEG SKIP. Close P3.1b qualified scope within memory/group budgets; no GUI WebP yet, real photo corpus/performance/fuzzing deferred.

P3.1c.1: new webp_vp8.cpp/.hpp, own bounded boolean arithmetic reader (RFC6386 sections7,9,19), visible keyframe tag/dimensions, control prefix through refresh entropy flag, segmentation and signed quant/filter deltas, loop-filter type/level/sharpness, 1/2/4/8 coefficient partitions with checked offset/length. No token probability updates or macroblock decode yet. Test-only probe, native CTest32 expected; arbitrary-precision interval writer32 analytical header cases,48 actual libwebp lossy encoder structural cases,22 malformed partition cases. No pixel claim for VP8. Spec https://datatracker.ietf.org/doc/html/rfc6386 . Proposed substeps: c.2 token probability tables/updates and keyframe modes; c.3 coefficient entropy/dequantization; c.4 intra prediction and inverse DCT/WHT; c.5 loop filter and YUV->BGRA; c.6 independent pixel qualification. Adjust breakdown to actual test findings. Existing full VP8L gate and all regressions mandatory. Main0.0.2.1 unchanged. Approved portable-first ordering remains binding.


## P3.1c.2 — VP8 coefficient probabilities and keyframe modes (CI pending)

P3.1c.1 PASS [48483851754](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48483851754), source b1c296727d854a157d6c07e90b13d936f20653f48b4154d0c92bab0f00f612b6, Windows/Linux32/32;32 analytical headers,48 actual libwebp encoder structures,22 malformed partitions and33 native invalid headers rejected; VP8L329/329,TIFF3412/3412, UI30/30, PE AMD64 0.0.2.1 819200 bytes. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48483851754/artifacts/16372190287) · [VP8 header report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48483851754/artifacts/16371895793). Optional Pillow JPEG SKIP.

P3.1c.2: continue same bounded boolean reader after control prefix; 1056 coefficient default/update probabilities, optional skip probability, segmentation ID and skip bit, keyframe 5 luma/4 UV modes, all10 intra4 subblock modes with above/left context and whole-macroblock propagation, bounded raster macroblock records. RFC6386 sections9.10–11,13.4–13.5. Numerical format tables only transcribed from libwebp v1.3.2 tree_dec.c with RFC context remapping, BSD notice preserved in src/webp_vp8_tables.hpp; no decoder implementation copied and no runtime dependency. Future release must include upstream notice in distributed materials (and preferably About), before code is linked into production; main unchanged. New independent integer-interval writer checks16 analytical streams (table values shared with normative data file, paths/context independently authored),48 actual libwebp files for structural consumption,4 truncated controls; previous32 CTest and all regressions retained. No coefficient token/pixel decoding yet, real macroblock modes not independently compared to reference decoder internals. Next c.3 coefficient entropy/dequantization after PASS. Approved portable-first order unchanged.


## P3.1c.3 — VP8 coefficient entropy and dequantization (CI pending)

P3.1c.2 PASS [48484958342](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48484958342), source 6e8aefa7ec58dd9838ba2522dfbe23559a25145ab5b6d7fda81d4ad612b12bb3; Windows/Linux32/32,16 analytical mode streams,48 encoder structures,4 truncated rejected. Real luma census [716,9,4,1,702] =1432 MB; subblock census [5860,1749,440,361,512,562,468,515,462,303] =11232. VP8L329/329, TIFF3412/3412, buffered30/30, PE AMD64 version0.0.2.1 819200 bytes. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48484958342/artifacts/16371058992) · [modes oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48484958342/artifacts/16372581239). Optional Pillow JPEG SKIP.

P3.1c.3: native coefficient decoding of Y2/Y/U/V, EOB and zero-run branch omission, six category extra-bit tables, signed values, coefficient band/zigzag, independent above/left nonzero contexts incl Y2 persistence across B_PRED, skip flags, row modulo coefficient partitions, 4 segment quant matrices (absolute/delta, signed deltas, clamping, Y2/UV rules), wide int32 dequantization on demand. 256MiB temporary coefficient storage cap; later row-based reconstruction can reduce memory. Quant numeric tables from RFC6386 section14.1 via libwebp v1.3.2 quant_dec.c, existing BSD notice retained; no decoder code/library linked. Test-only 16 analytical frames across 1/2/4/8 partitions (432 MB; exact quantized and dequantized coefficients), 48 actual encoder structural decode,4 missing partitions, native quant endpoints/clamps and wide arithmetic; 33 CTest expected. Analytical writer shares fixed format tables, independent paths and context grids. Real coefficients not directly compared to reference internals; pixel oracle required c.6. Next c.4 inverse WHT/DCT and intra prediction after PASS. No GUI or pixel support yet. Main0.0.2.1 unchanged; portable-first ordering binding.


## P3.1c.4 — VP8 intra prediction and inverse DCT/WHT (CI pending)

P3.1c.3 PASS [48486403038](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48486403038), source 9212c9ecae93cfd8b565d8a5ebf28f866c2c693656debd389470701be9d4aa4f; Windows/Linux33/33,16 analytical coefficient/dequant frames432 MB exact,48 actual libwebp structural decode,4 missing partitions rejected, quant endpoint/clamp/wide PASS. VP8L329/329,TIFF3412/3412, UI30/30, PE AMD64 0.0.2.1 819200 bytes. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48486403038/artifacts/16373097669) · [residual oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48486403038/artifacts/16371219729). Optional Pillow JPEG SKIP.

P3.1c.4 adds native inverse WHT/DCT (64-bit intermediate, explicit floor shift), 4 whole prediction modes and10 subblock modes, edge/top-right references, reconstructed padded YUV420 planes and clipping. RFC6386 sections12,14,20; scalar implementation, no production reference codec. Test-only native DC/prediction/padding plus96 actual libwebp encoder fixtures compared byte-exact to independent libwebp MODE_YUV with bypass_filtering=1; per-plane difference count/max/mean and first mismatch saved even on failure. 34 CTest expected, previous all gates retained. Test SDK acquired by prior mandatory VP8L encoder gate. Pixel exactness not yet confirmed; loop filter and RGB conversion deferred c.5, full final qualification c.6. Temporary full-frame coefficient budget retained, future row pipeline optimization. No WebP UI dispatch yet. Main0.0.2.1 unchanged; approved portable-first ordering binding.


## P3.1c.4a — VP8 Y2 inverse WHT ordering fix (CI pending)

P3.1c.4 [48487539765](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48487539765), source 7bd7cc204dede409d5536f09510244fd32cdb6bf4c86051e950eea860b48b5a4: Windows/Linux CTest34/34, Windows job success; Linux mandatory unfiltered YUV oracle FAILED76/96 exact. All96 U and V planes exact,20 Y mismatches, max144; no native rejection. VP8L329/329, TIFF3412/3412 +237 invalid, prior VP8 coefficient/mode gates PASS, PE AMD64 version0.0.2.1 819200 bytes. [YUV failure report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48487539765/artifacts/16372947543). Last full PASS [P3.1c.3 EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48486403038/artifacts/16373097669).

Static audit found definite WHT butterfly ordering defect: output indices2/3 swapped (d-c,a-b rather than a-b,d-c), affecting both passes and Y2 only, consistent with first mismatches at the third 4x4 block and exact chroma. Corrected one-dimensional output ordering per RFC6386 section14.3; no changes to DCT, predictors, coefficient decoder, tolerance or corpus. Existing DC-only WHT test could not detect permutation. Added independent 4x4 matrix multiplication oracle160 cases (16 basis locations x8 signed magnitudes +32 dense blocks), explicit signed rounding, first mismatch plane/x/y/macroblock diagnostics in actual96 YUV gate. Root cause confirmed by source inspection; impact on all20 mismatches remains pending CI. Keep exact96/96 mandatory, full regression retained. Next if PASS c.5 loop filtering and YUV->BGRA, otherwise investigate remaining differences. Main0.0.2.1 unchanged. Portable-first ordering binding.


## P3.1c.5a — Native VP8 loop filter (CI pending)

P3.1c.4a PASS [48488645054](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48488645054), source ffe0b2aeeca0d5a2417594a3ecdfeff186cc4d7bc15e4e4988cb0bd7ce79f374; WHT160/160 exact, unfiltered YUV96/96 exact all planes (prior76/96, all20 mismatches resolved), Windows/Linux34/34, VP8L329/329, TIFF3412/3412 +237 invalid, buffered30/30, PE AMD64 0.0.2.1 819200 bytes. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48488645054/artifacts/16373781196) · [YUV oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48488645054/artifacts/16374571115). Optional Pillow JPEG SKIP.

Split c.5 into c.5a loop filtering and c.5b chroma upsampling + YUV->BGRA to isolate failures. New src/webp_vp8_filter.cpp implements RFC6386 section15 simple luma-only and normal luma/chroma filter, outer/inner edges, signed clipping/rounding, HEV and edge thresholds, segment strength absolute/delta, sharpness, reference/mode deltas and zero-level bypass. Unfiltered prediction completed first; raster macroblock filtering, vertical then horizontal, inner edges enabled for intra4 or nonzero residuals. Native targeted filter/strength/zero bypass tests,35 CTest expected; same96 actual encoder patterns compared to libwebp MODE_YUV with filtering enabled, separate mandatory previous96 bypass oracle. Independent actual encoder corpus may not exercise every simple-filter parameter; native tests cover simple and normal boundary behavior, broader qualification pending. No BGRA conversion/GUI yet. Main0.0.2.1 unchanged, portable-first order binding. Next c.5b after exact filtered96/96.


## P3.1c.5b — Native VP8 chroma upsampling and BGRA (CI pending)

P3.1c.5a PASS [48489702037](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48489702037), qualified source 83d3dc4624db81e49e582c57030f4e60b2e6e2ab13d255e7fd1c2d59086f3ac5; Windows/Linux35/35, unfiltered and filtered YUV each96/96 exact, TIFF3412/3412 +237 malformed, buffered30/30, PE AMD64 0.0.2.1 819200 bytes; optional Pillow JPEG SKIP. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48489702037/artifacts/16374448174) · [filtered YUV report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48489702037/artifacts/16373974250).

P3.1c.5b adds own centered 4:2:0 chroma interpolation with single rounded 9/3/3/1 weighted sum and visible-edge replication, fixed-point studio-range BT.601 conversion, opaque BGRA, geometry and 256MiB output budget, decode_vp8 payload entry. Local mathematical prototype compared to libwebp on nine random encoded dimensions (including 1x1, 1x33, 33x1, odd dimensions): exact; this is not a compiled repository test. Native analytical color and chroma tests, mandatory default libwebp BGRA comparison on same96 encoder cases, per-case hashes/errors/first mismatch, all prior YUV and regression gates retained; expected36 CTest. Reference only in tests; no runtime codec dependency. No GUI/dispatch yet, alpha/animation separate. Next c.6 broader independent lossy pixel and malformed qualification after exact96/96. Stable main0.0.2.1 untouched; portable-first ordering binding. Full-frame coefficient storage and combined peak memory optimization remain deferred.


## P3.1c.6 — Final native VP8 Lossy qualification (CI pending)

P3.1c.5b PASS [48490844642](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48490844642), source 0396c17ce87ab763a26568a996e46605d0083b07c960476901bdd4f1bd7390d4; Windows/Linux36/36, 7 analytical colors and9 chroma samples, unfiltered/filtered YUV each96/96 exact, BGRA96/96 exact, VP8L329/329 plus60 malformed, TIFF3412/3412 plus237 malformed, buffered30/30, PE AMD64 0.0.2.1 819200 bytes and native imports PASS. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48490844642/artifacts/16373884178) · [BGRA oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48490844642/artifacts/16374811788). Optional Pillow JPEG SKIP.

Final lossy gate adds independent test-only libwebp advanced encoder with 4 profiles (quality15/37/73/94, methods0/3/4/6, requested segment counts1/4/4/2, filter types simple/normal, strengths0/55/45/90, sharpness0/2/5/7, requested partition logs0/1/2/3), 8 dimensions from2x2 to1025x513, 3 textures =96 extra encoded cases. Actual header census and distinct SHA256 counts recorded, not assumed from encoder config; some requested options may be ignored by libwebp. Exact default libwebp BGRA comparison mandatory for all96 additional cases; original96 BGRA and both YUV gates retained. 72 definite malformed cases from six independent seeds (RIFF, keyframe flags/version, dimensions, impossible control sizes, one-byte control) must return1 with no output and unchanged inputs. Report and fixtures uploaded even if gate fails. No production codec changes; test-only dependency uses existing local matching SDK. 36 CTest expected unchanged. Not a fuzzing or real-photo benchmark; full-frame coefficient budget, rare bitstream configurations, legacy OS and real-photo corpus remain explicit limitations. If PASS, close VP8 lossy scope and proceed to P3.1d ALPH (raw/compressed and inverse filters); otherwise repair actual failures first. No GUI yet. Stable main0.0.2.1 untouched. Portable-first order remains binding.


## P3.1d.1 — Native WebP ALPH raw/compressed and inverse filters (CI pending)

P3.1c.6 PASS [48492409292](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48492409292), source 46b753374fa0ae4611f491f901c8588150095145fba73651a05d3436b6fcd819, Windows/Linux36/36, original96 + extended96 exact BGRA, 72 malformed rejected, VP8L329/329 +60 malformed, TIFF3412/3412 +237 malformed, buffered30/30, PE AMD64 0.0.2.1 819200 bytes. Actual extended census simple/normal48/48, segmented51, unsegmented45, nonzero filter72, sharpness0/2/5/7 each24; all96 encoded streams had one coefficient partition despite requested 1/2/4/8. Multi-partition analytical coefficient coverage retained, broader multi-partition pixel corpus not yet qualified. Optional Pillow JPEG SKIP. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48492409292/artifacts/16375192001) · [final VP8 report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48492409292/artifacts/16375602708). Close P3.1c qualified scope only.

P3.1d.1 implements RFC9649 section2.7.1.2: ALPH raw and headerless VP8L stream with implicit geometry, green-channel extraction, all four inverse filters and boundary predictors, modulo256, optional level-reduction hint without dithering, straight BGRA merge. Reuse same lossless decoder core via headerless entry, avoid copying bitstream or second codec. Existing strict container reserved-bit policy and 256MiB input/output bounds retained. New decode_webp_frame entry for parsed frames, no GUI or canvas composition. Native targeted 37th CTest, independent 48 handcrafted raw/compressed ALPH cases (all filters and degenerate dimensions) +36 actual libwebp encoder cases, exact BGRA and original alpha, 36 definite malformed cases. All previous gates retained including 329 VP8L and 192 VP8. Preprocessing quality reduction encoder corpus, animation/composition and integrated GUI read-only qualification not yet complete. Reference test-only. Next P3.1d.2 broader alpha encoder profile/level-reduction qualification and final alpha gate, then P3.1e animated WebP. Main0.0.2.1 unchanged; portable-first ordering binding. Spec https://www.rfc-editor.org/rfc/rfc9649.html#section-2.7.1.2 .


## P3.1d.2 — WebP Alpha final encoder qualification (CI pending)

P3.1d.1 PASS [48493605422](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48493605422), source cc4e46d03e26aa89c8c40b01bccf661480040efce520054ab9ea976f9b006f33; Windows/Linux37/37, 48 independent handcrafted ALPH +36 actual encoder cases =84/84 exact BGRA and36/36 malformed rejected; native8 filter +6 degenerate edge cases exact,8 invalid rejected. VP8L329/329 +60 malformed, VP8 lossy192/192 +72 malformed, TIFF3412/3412 +237 malformed, buffered30/30, PE AMD64 0.0.2.1 819200 bytes, native imports PASS. Optional Pillow JPEG SKIP. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48493605422/artifacts/16376231156) · [ALPH oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48493605422/artifacts/16376970040).

P3.1d.2 adds test-only actual libwebp alpha encoder: 2 alpha compression methods (raw/lossless), 3 filter selection settings (none/fast/best), 2 alpha qualities100/35, 5 dimensions3x2..513x257 and3 alpha patterns =180 extra cases. Default libwebp BGRA exact mandatory, alpha100 independently compared to original, alpha35 compared to decoded reference (not source). Mandatory actual method and preprocessing census covers0/1 and at least one reference alpha reduction; actual filter census reported, not inferred from requested settings. 12 extra VP8L unified frame entry checks with exact hidden RGB using previously qualified test encoder, exact source and libwebp BGRA. Source and fixture hashes checked, failure coordinates and all encoded fixtures preserved. Previous84 alpha and36 invalid, all prior gates mandatory; 37 CTest expected unchanged. No production code changes. Reference optional alpha dithering not implemented, no GUI/animation yet, rare multi-partition VP8 pixel corpus and real-photo/fuzz/performance qualifications remain open. After PASS close P3.1d in tested scope and implement P3.1e animated WebP canvas/composition. Main0.0.2.1 unchanged; portable-first order binding.


## Owner-approved release checkpoint — 0.0.3 (2026-12-10)

Owner decision: immediately after completion of the full native WebP scope (P3.1a through P3.1g), publish version **0.0.3** to main and as a stable GitHub release. Do not start the next codec before this release checkpoint. Release prerequisites: qualified VP8L/VP8/ALPH, animated WebP including composition, blend/disposal, timing and loop playback, production GUI dispatch and strict read-only/ACL, final WebP and previous codec regressions, release PE/native-import verification and applicable license/artwork notices. Resolve release-blocking failures before publication; document remaining non-blocking limits. Build/version metadata and About must agree on 0.0.3 and AMD64. Keep main as clean production source (no development test corpus, diagnostic tooling or working docs); retain working history, tests and docs on the development branch. Publish the qualified portable Windows x64 single EXE and matching source with stable (not prerelease) release metadata; no mandatory external codecs. No installer or Explorer thumbnail module at this checkpoint: owner-approved all-codecs-first portable sequence remains binding. Until WebP is completed and release gates pass, main and existing stable 0.0.2.1 remain unchanged. Current P3.1d.2 code run [48494521716](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48494521716) is not invalidated by this docs-only decision.


## P3.1e.1 — Native Animated WebP frame rectangles (CI pending)

P3.1d.2 PASS [48494521716](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48494521716), qualified code 9a23bcd0edf03d6fb30b7388881c047812f158527ba14ee136e848e35a1aaa34; subsequent docs-only owner checkpoint 0353056f95f8b33ecac22392a9e9af5837ca4a698624c8ec8fdefab87e58f9f5. Windows/Linux37/37, final alpha180/180 + previous84/84 =264/264 exact; alpha method raw120/compressed60, preprocessing0/1 each90, filters0/1/2 169/9/2, gradient covered earlier handcrafted tests; 48 actual reduced alpha cases, unified VP8L12/12 exact; VP8L329/329, VP8 lossy192/192, TIFF3412/3412 +237 invalid, buffered30/30, PE AMD64 0.0.2.1 819200 bytes. Optional Pillow JPEG SKIP. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48494521716/artifacts/16376197768) · [final alpha report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48494521716/artifacts/16376846675). Close P3.1d qualified scope.

P3.1e.1 adds native WebpAnimation and WebpAnimationFrame rectangles using parse_webp and decode_webp_frame. Preserve original offsets, millisecond duration (including zero/24-bit max), raw loop total plays (zero infinite), BGRA background and blend/dispose flags, mixed VP8/VP8L/ALPH. Preflight aggregate retained rectangle budget128MiB before decode; inherited canvas/input256MiB,4096 frames; no partial result on failure. New native38th CTest (4 exact rectangles and malformed/budget checks), independent Python RIFF writer with 12 animations/60 actual encoder rectangles compared bytewise to independent libwebp still BGRA and exact metadata; 36 definite malformed sequences, including invalid late frames, no output/unchanged inputs. No canvas composition or playback claim yet. P3.1e.2 canvas blend/disposal/background semantics with independent animation oracle; P3.1e.3 timing, playback and final animation qualification; then P3.1f production GUI/read-only and P3.1g final WebP. Spec https://developers.google.com/speed/webp/docs/riff_container . Reference test-only, no runtime dependency. Main0.0.2.1 unchanged. Owner-approved stable0.0.3 immediately after full WebP and release gates, before next codec; portable-first order binding.


## P3.1e.2 — Native WebP canvas / blend / dispose (CI pending)

P3.1e.1 PASS [48495649911](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48495649911), qualified d2d905ba2af5fdbb522db29b584e780f8e8364df8907ce7670dc765c2e9fd063; Windows/Linux38/38, 12/12 animations and60/60 exact rectangles/metadata,36/36 malformed rejected, native4 exact/3 invalid-budget, VP8L329/329 +12 unified, VP8 lossy192/192, ALPH264/264, TIFF3412/3412 +237 invalid, buffered30/30, PE AMD64 0.0.2.1 819200 bytes, native imports PASS. Optional Pillow JPEG SKIP. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48495649911/artifacts/16377231040) · [rectangles](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48495649911/artifacts/16377177966).

P3.1e.2 adds one retained straight-BGRA WebpCanvas with source replacement, fixed-point source-over matching WebPAnimDecoder rounding, deferred disposal, reset, bounds validation before mutation and 256MiB canvas budget. Preserve bitstream alpha hint for full-canvas independence; preserve hidden RGB on directly copied rectangles. Compatibility policy: transparent black initial canvas and disposal, ANIM BGRA retained as metadata (not baked into canvas), matching libwebp demux decoder rather than optional background hint rendering. Reference arithmetic/independent-frame semantics: https://chromium.googlesource.com/webm/libwebp/+/b569988d3f631a01546c35a80d549f362792b605/src/demux/anim_decode.c ; BSD libwebp attribution/notice must be included in release as already required for VP8 tables. RFC9649 https://www.rfc-editor.org/rfc/rfc9649.html . No runtime library; test-only libwebpdemux.so.2 and libwebp.so.7 using matching SDK from earlier gate. New39th CTest analytical blend/disposal/reset/invalid nonmutation, exact independent full canvas and cumulative raw timestamp gate on12 sequences/60 canvases, previous rectangle gates retained. New code not locally compiled; CI pending. No playback scheduler or GUI yet. P3.1e.3 playback timing/loop and final animation qualification after PASS; then P3.1f GUI/read-only and P3.1g final. Owner-approved 0.0.3 stable after full WebP before next codec; main0.0.2.1 untouched.


## P3.1e.2-R1 — Restore mandatory independent canvas oracle (CI pending)

P3.1e.2 run [48497388448](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48497388448), source 3a669197977b0d2a03f2adf6394da4658b321c245ea73e84baf7c957232eaca1: Windows success, Linux failure only at independent animation full canvas qualification; both native CTest39/39, all preceding codec gates passed including VP8L, VP8 BGRA192/192, ALPH264/264 +12 unified, animated rectangles60/60 +36 malformed, TIFF3412/3412. Linux ld error cannot find -l:libwebpdemux.so.2. No independent canvas pixel result was produced; do not mark P3.1e.2 PASS. Host libwebp7:amd64 and downloaded development SDK version1.3.2-0.4build3 confirmed in logs. The missing demux reference runtime is a test environment dependency, not a demonstrated CPV pixel defect.

R1 changes only test infrastructure: tests/build_webp_canvas_oracle.sh downloads libwebpdemux2:amd64 exactly matching installed libwebp7 version using existing trusted apt indexes; checks package name/version/architecture and records SHA256, extracts to per-run build workspace, links reference executable with local SONAME and relative RUNPATH, verifies ldd resolves local demux and libwebp7 without missing libraries. No sudo, no host package installation, no system configuration changes. Existing matching SDK header policy retained; missing package/version fails the gate rather than silently substituting/skipping. No changes to native canvas, production source or pixel tolerances. Mandatory 12/12 animations and60/60 full canvases + raw timestamps exact still required; all previous gates retained, expected39 CTest each. Report and dependency provenance uploaded even on failure. New CI not yet qualified. P3.1e.3 playback only after canvas gate PASS; owner-approved 0.0.3 stable after P3.1g and release gates before next codec. Main0.0.2.1 unchanged.


## P3.1e.3 — Native WebP playback qualification (CI pending)

P3.1e.2-R1 PASS [48498327824](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48498327824), qualified d909fed896c0e0ee05249300238bb2953a2046a630a3cb66d21aa1bcdaab0b3c; Windows/Linux39/39, exact matching workspace-local libwebpdemux2 runtime1.3.2-0.4build3 resolved, independent12/12 animations and60/60 full BGRA canvases + cumulative raw timestamps exact,60/60 rectangle oracle +36 malformed, VP8L329/329 +12 unified, VP8 lossy192/192, ALPH264/264, TIFF3412/3412 +237 invalid, buffered30/30, PE AMD64 0.0.2.1 819200 bytes, native imports PASS. Optional Pillow JPEG SKIP. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48498327824/artifacts/16378941564) · [canvas oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48498327824/artifacts/16379071640). Close P3.1e.2 qualified scope.

P3.1e.3 adds WebpPlayback owning decoded rectangles and one existing WebpCanvas, same public timing/advance model as GIF/APNG. Raw ANMF milliseconds retained; presentation delay floor10ms consistent with APNG, otherwise exact up to24-bit max. Nonzero ANIM loop_count means total plays, zero infinite; finite stop holds last visible canvas including pending disposal; reset to transparent before next play, single frame static (no needless timer). Saturating 64-bit completed count. New40th CTest tests finite1/2, infinite, full65535 plays, delay0/1/9/10/11/max, one-frame static, invalid empty, stable canvas allocation and pixel reset. Independent mandatory 12 animations,135 displayed canvases and delay/index/loop/finished state compared to libwebpdemux single-pass oracle repeated up to3 cycles; original source immutable. Previous gates retained. No production GUI dispatch/timer yet; next P3.1f integration and strict read-only after PASS, P3.1g final. Existing 128MiB rectangle and256MiB canvas limits remain; wall-clock GUI scheduling and broader performance tests deferred. Owner-approved 0.0.3 stable after full WebP and release gates before next codec; main0.0.2.1 unchanged. New code not locally compiled, CI pending.


## P3.1f.1 — WebP production dispatch / GUI / strict read-only (CI pending)

P3.1e.3 PASS [48499561813](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48499561813), qualified bba2d3a5025dd98b8401d9d5d870b737663e8a03be4db68915656fd4e0b86acf; Windows/Linux40/40,12/12 animations and135/135 repeated displayed canvases/delays/loop state exact,65535 total plays unit test PASS,60/60 canvas and60/60 rectangles,36 malformed animations rejected, VP8L329 +12 unified, VP8 lossy192, ALPH264 exact, TIFF3412/3412, buffered30/30, AMD64 PE0.0.2.1 819200 bytes native imports PASS. Optional Pillow JPEG SKIP. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48499561813/artifacts/16380602089) · [playback oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48499561813/artifacts/16380702257). Close P3.1e qualified scope.

P3.1f.1 integrates WebP into production decode_image signature dispatch (static frame or full validated animated first canvas); main ViewerPlayback variant now includes WebpPlayback, shared timer, rotation, fullscreen, slideshow lifecycle, failed-load atomicity, static single-frame optimization, case-insensitive .webp navigation and open dialog. Existing read_image_bytes stays read-only. Animation container parsed twice for classification and validated decode; no bitstream copy. Native runtime no new DLLs. Windows new fixed independently qualified VP8L fixtures, 2-frame infinite/finite ANMF, 1-frame ANMF, corrupt WebP, BMP and GIF. Shared visual probe checks actual WM_TIMER, stale events, rotation, repeated cycles, finite2 plays (140ms nominal,4 real events), fullscreen, failed load preservation, navigation, static alpha exact, slideshow and cleanup. Existing PS snapshot/ACL/ADS machinery extended to WebP (6 positive/6 denied handles,3 named streams, exact source snapshots excluding access time); real production EXE launch/close for first/last fixtures. Linux independent production dispatch gate276 static,12 animated first canvases,72 malformed through decode_image, source bytes unchanged, 360 total. All previous gates retained,40 CTest expected. New code not locally compiled; CI pending. Further GUI alpha paint/extended corpus and performance review in P3.1g; no claim of complete qualification yet. Retained limits 128MiB rectangles,256MiB canvas and optional ANIM background policy. Owner-approved 0.0.3 stable after P3.1g and release gates, before next codec; main0.0.2.1 unchanged.


## P3.1g.1 — Final WebP qualification / performance baseline (CI pending)

P3.1f.1 PASS [48510180993](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48510180993), qualified 27a36be9bc8e27f4f61a95e868dfadb6c466e78246fc93772cb3d3507877879c; Windows/Linux40/40, production signature276 static +12 animated exact and72 malformed rejected, GUI real 4 timer events in157/156ms (nominal140), read-only normal/ACL snapshots11/11 each, production EXE open/close first/last PASS, native imports only, AMD64 PE0.0.2.1 890880 bytes (870KiB, +70KiB vs previous 800KiB). All previous codec gates pass, optional Pillow JPEG SKIP. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48510180993/artifacts/16384469978) · [dispatch](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48510180993/artifacts/16385139874) · [ACL](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48510180993/artifacts/16386321474). Close P3.1f in qualified scope.

P3.1g.1 adds mandatory actual libwebp low_memory encoder corpus, requiring real 2/4/8 coefficient partitions (previous default token buffering forced one: https://github.com/webmproject/libwebp/blob/v1.3.2/src/enc/webp_enc.c). 18 combinations across 257x257 and1025x513, 3 textures and3 partition counts plus1920x1080 8-partition =19 independent exact production BGRA and immutable-source checks. No relaxing requested/actual counts or pixel tolerances. Linux benchmark uses three in-process timed production decodes excluding input I/O and checksum, median and process-wide peak RSS (KiB, not incremental allocation); 5 cases including VP8 at1080p, VP8L and ALPH, repeat determinism and independently checked FNV64 pixel hash. Reference median is contextual only, includes ctypes copying and is not a strict speed-comparison gate. No arbitrary performance threshold or claim of no regression without comparable prior baseline. Windows visual probe adds exact partial-alpha paint in normal/fullscreen for static and animated WebP; original pixels unchanged; both read-only/ACL modes. Existing40 CTest and all previous mandatory gates retained. No production decoder modifications, new code/CI pending. Remaining broader real-photo corpus, fuzz/performance profiling, ICC/EXIF, memory limits128MiB rectangles/256MiB canvas and optional dithering documented; release acceptance requires artwork distribution rights review and BSD libwebp notice, correct version0.0.3 build/PE/About and clean main. Next after PASS prepare release candidate and qualify clean release build; do not start next codec before stable0.0.3. Main0.0.2.1 unchanged.


## 0.0.3-RC1 — Release candidate qualification (CI pending)

P3.1g.1 PASS [48511823712](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48511823712), qualified fdf5f94312af3a7f2719f26049dfb49673f4cbb71f33728883d716dd0a9c5142. Windows/Linux40/40; 19/19 actual VP8 2/4/8 token-partition streams exact BGRA,5/5 performance/determinism checks, static and animated partial alpha paint exact in normal/fullscreen and normal/ACL; 4 real timer events156ms both (140 nominal). VP8L329, VP8 lossy192+19, ALPH264, unified VP8L12, animated rectangles60/canvas60/playback135, production dispatch288 exact;1359 total comparisons (not unique fixtures); prior malformed/read-only and TIFF3412/3412 +237 invalid, buffered30/30, AMD64 PE890880 bytes and six native imports PASS. Optional Pillow JPEG SKIP. Linux native/reference median ms: 257x257 VP8 3.68929/1.09392;1025x513 VP8 56.4493/23.82465;1920x1080 VP8 126.709/60.99975;257x129 VP8L0.656684/0.049334;513x257 ALPH9.66659/2.66829. Native process peak RSS56180KiB all5 (not isolated allocations; reference ctypes methodology differs). No strict relative speed claim. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48511823712/artifacts/16385702078) · [report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48511823712/artifacts/16386696587) · [ACL](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48511823712/artifacts/16385714291). Close P3.1g and full planned WebP scope.

RC1 sets CMake project version 0.0.3 (three components), PE fixed file/product version 0,0,3,0 and strings 0.0.3, About generated version AMD64 unchanged style/OK focus/no selection. Preserve MIT, append full BSD notice extracted from existing libwebp table header in About and THIRD_PARTY_NOTICES.txt; About probe checks notice beginning/end and prior MIT checks. No production codec or artwork changes. Full CI replay40/40 expected, exact previous oracles, read-only/ACL, version strings and fixed PE numbers, AMD64/native imports. New candidate not qualified until run passes. After PASS prepare clean main source from qualified revision, retain development branch, verify clean build and exact qualified asset SHA/PE/report provenance, include BSD notices in release distribution, private-only publication as previous checkpoints; public original artwork redistribution rights still unresolved (private visibility does not establish rights), do not publish publicly or change repository visibility. Original artwork public release requires rights or replacement; legacy OS, per-monitor DPI, larger real-photo/fuzz coverage, memory limits, ICC/EXIF and SIMD optimization remain documented. Main0.0.2.1 unchanged until candidate PASS; owner approved stable0.0.3 before next codec. No installer or thumbnail module yet.


## 0.0.3 Stable — release publication (CI pending)

RC1 PASS [48513150691](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48513150691), qualified 957f2c3881bb301880e9e8f7cbe735fbda2ee17256ced6b3aba9b2495a248bcd. Windows/Linux40/40, all mandatory gates PASS including WebP1359 exact comparisons,19/19 actual VP8 partitions2/4/8, 288/288 dispatch +72 malformed,135 playback, TIFF3412/3412 +237 malformed, buffered30/30, exact partial alpha normal/fullscreen, strict read-only/ACL/ADS, About MIT/BSD no selection. PE AMD64 version0.0.3 fixed0.0.3.0,894464 bytes (873.5KiB), native six system DLLs. Native median performance ms3.65585/54.8653/126.302/0.614951/9.55762 vs previous3.68929/56.4493/126.709/0.656684/9.66659, process RSS56180KiB unchanged; optional Pillow JPEG SKIP. [Qualified EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48513150691/artifacts/16387187652). Repo visibility private verified. Clean main promoted 6be34b856d3c4c1b508a40219fef53bbff5122bfdd28ac6171ecaf85b0b3edab, 26 changed paths:19 new WebP source files, four production source updates, CMake, README, BSD notice; existing56+20=76 clean files expected. Removed inactive visual/pack probes from main.cpp using same transform verified exact on prior clean source. No tests/tools/docs/workflows or locally captured artwork on main. Working branch retained. Release workflow verifies clean main fallback build and exact RC1 artifact archive digests, PE hash/version/size, final TIFF/WebP reports and private repo/main guards, uploads exact qualified EXE and BSD notice to draft and verifies before stable publish. No overwrite existing release/tag. Publication pending until workflow success. Original artwork public rights unresolved; private checkpoint only, no change to repo visibility or public publishing. Source archive does not include captured artwork, fallback build not identical to original qualified EXE. No installer or thumbnails, no next codec until publication confirmed.


## P3.2a.1 — Shared ISO BMFF foundation (CI pending)

Stable0.0.3 published [48514708281](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48514708281), clean main 6be34b856d3c4c1b508a40219fef53bbff5122bfdd28ac6171ecaf85b0b3edab (76 files, AMD64 fallback build PASS), [release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.3), exact qualified EXE SHA256 cf70595af63f5662863dff3420b24ecdac8a10bd3a4897bf3c0d77b124acb867, 894464 bytes. Owner manually tested and accepted 2026-12-10. Private release only; public original-artwork rights unresolved. Close WebP and release checkpoint.

Start P3.2 Native HEIF/HEIC, detailed [HEIF_PLAN.md](HEIF_PLAN.md). P3.2a.1 implements independent immutable BMFF index: checked ordinary/extended/EOF box sizes, UUID header, ftyp major/minor/compatible brands, HEVC/AV1/generic/sequence hints, version0 flags0 top-level meta child ranges. No codec inference from brand alone; no HEIF decode or GUI activation. 256MiB input,65536 indexed boxes,4096 brands, size-zero top-level only; strict one ftyp/meta policy, unknown boxes bounded; no generic recursive scanning. New native41st CTest and Python independently written synthetic structural fixtures48 exact indexes/brands +64 malformed; not full valid HEIF images, actual corpus later. All previous WebP/TIFF/GUI/read-only/PE gates retained. New code not locally compiled; CI pending. Next P3.2a.2 item identities and extent resolution after PASS. No installer or Explorer thumbnails until portable codecs complete. HEVC patent/licensing and profile coverage review separate, no runtime libraries. Main stable0.0.3 unchanged.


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
