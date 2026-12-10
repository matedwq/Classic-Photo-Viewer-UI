# Продолжение работы в новом чате

**Checkpoint: 2026-12-09.** Этот документ предназначен для передачи контекста разработчику/ChatGPT без старой длинной переписки. Источник истины — актуальная ветка и фактические журналы CI, не устаревший текст.

## Готовое сообщение для нового чата

> Продолжаем разработку Classic Photo Viewer UI. Репозиторий: https://github.com/matedwq/Classic-Photo-Viewer-UI, рабочая ветка P1_native_ui_bmp. Прочитай README.md и документы docs/HANDOFF.md, docs/STATUS.md, docs/PROJECT_PLAN.md, docs/DEVELOPMENT_STAGES.md, docs/ARCHITECTURE.md, docs/TESTING.md, docs/DECODER_REUSE_AUDIT.md. При необходимости изучи docs/HISTORY.md. Последний квалифицированный код 1e0c985fa09acdcb652b9f44f19387edc746e0a78153025e6bb4e5494ef1601a, CI 48292809241 PASS Windows/Linux 7/7, WIC 12/12, Pillow SKIP. Проверь актуальный GitHub статус (после checkpoint могли появиться новые commits/runs). P2.1b.2 GUI JPEG/BMP dispatch, navigation and mixed read-only/ACL tests в CI. После PASS P2.1c progressive/multiscan. После каждого этапа анализируй реальные тесты, исправляй подтверждённые ошибки, обновляй docs, коммить в рабочую ветку, давай ссылки на новый CI и последний успешный EXE. CLI-команды всегда в одну строку, скрипты для ручного скачивания по возможности в .txt. Не переносить GPL-код из JPEGSnoop; техническое исследование уже проведено. Не менять main и не создавать стабильный релиз без отдельного согласования.

## Что открыть сначала

1. [STATUS.md](STATUS.md) — текущий checkpoint и ссылки на результаты.
2. [PROJECT_PLAN.md](PROJECT_PLAN.md) — обязательные требования и scope.
3. [DEVELOPMENT_STAGES.md](DEVELOPMENT_STAGES.md) — полный план с gate.
4. [ARCHITECTURE.md](ARCHITECTURE.md) — структура исходников и решения.
5. [TESTING.md](TESTING.md) — CI, раннеры, правила тестов.
6. [DECODER_REUSE_AUDIT.md](DECODER_REUSE_AUDIT.md) — исследование JPEGSnoop.
7. [HISTORY.md](HISTORY.md) — полная хронология прежних STATUS, включая исправления и доказательства.

## Напоминания, чтобы не пересматривать решения

- Только Windows x64 portable single EXE C++23, static CRT, own codecs. Linux — переносимая квалификация. Win32/GDI UI, никаких WIC/GDI+ decoding, внешних кодеков или MFC.
- Визуальный эталон Windows 10, не Windows 7. Сверка оригинальных pixels ресурсов уже exact 119/119; не возобновлять компрессионные эксперименты. Native Dynamic DEFLATE depth128 выбран после сравнения реальных linked EXE.
- Сверху File и View, Open внутри File. Внизу семь кнопок без Delete. Нет Print, E-mail, Burn, Save, Export. Все всплывающие подсказки английские независимо от языка Windows.
- Строго read-only, никакой записи оригиналов и sidecars. Вращение только в памяти. Не добавлять восстановление фотографий.
- Точный original window parity, real desktop interaction и legacy OS launch остаются открытыми; автоматический UI checkpoint не равен этим проверкам.
- Не устанавливать и не удалять системный viewer; associations отложены до стабильного portable EXE.
- Существующий MIT проект: JPEGSnoop исследован, no copied source, independent implementation. Лицензионные уведомления и права на оригинальные Microsoft graphics не обходить.
- Рабочая ветка P1_native_ui_bmp, main не сливать автоматически. GitHub repo SHA256; exact checkout уже исправлен. Не тащить build/diagnostics/original artwork в commit.

## Рабочий цикл

Пользователь обычно пишет «Тесты завершены, анализ, следующий этап». Это означает: проверить последний реальный CI, проанализировать logs, принять этап только при PASS, реализовать следующий подэтап или устранить FAIL, commit/push, проверить новый run ID, дать актуальные ссылки, обновить STATUS/HISTORY. Пользователь задаёт требования и тестирует, не обязан самостоятельно писать код. Не выдумывать тесты/коммиты, не обещать фоновую работу. При отсутствии доступа честно указать ограничение.

## Следующий конкретный шаг

P2.1b.1 WIC 12/12 PASS, Pillow SKIP. P2.1b.2 production signature dispatch and mixed-format read-only/ACL qualification in CI. Verify actual run; fix confirmed failures, then P2.1c progressive/multiscan, P2.1d SIMD. Real camera corpus and Pillow reference remain open.

## Latest checkpoint superseding earlier text
P2.1b.2 PASS run 48293809085; main clean snapshot e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87 and private release 0.0.1.0 publication requested. Check actual GitHub release status. Next P2.1c.1 Progressive JPEG SOF2 on working branch; main only updated on explicitly approved releases.

Current stage P2.1c.1 Progressive JPEG core and enforced x64 in CI. Check newest run; main stays 0.0.1.0. After PASS extend progressive oracle/restart and GUI read-only coverage, then sequential multiscan.

Latest P2.1c.1a fixes malformed color fixture vectors after run 48298444447 failed 8/9 both. Decoder unchanged, four independent pairs including restart interval1; local Pillow equality and fixture transport validated. Check new CI before proceeding.

Latest checkpoint superseding earlier sections: P2.1c.1a PASS run 48299528024, 9/9 both, 4/4 paired BGRA exact, x64 PE verified. P2.1c.1b WIC SOF2 oracle, progressive GUI/read-only/ACL and optional system libjpeg larger corpus in CI. Check actual newest run, fix confirmed failures, then P2.1c.2 sequential multiscan. Main and published 0.0.1.0 unchanged.

Latest checkpoint P2.1c.1b PASS run 48300578446 (9/9 both, WIC progressive4/4, 2573 rejects, GUI/ACL PASS, optional large corpus SKIP). P2.1c.2a sequential multiscan SOF0 in CI; check latest run and fix actual failures, then remaining SOF1/GUI tests and CMYK/YCCK. Main 0.0.1.0 unchanged.

Latest P2.1c.2a PASS run 48301777438, 10/10 both, WIC multiscan3/3. P2.1c.2b SOF1 8-bit samples and 16-bit DQT, mixed GUI ACL in CI. Check newest run, fix confirmed failures, then P2.1c.3 CMYK/YCCK. 12-bit samples not supported. Main remains 0.0.1.0.

Latest P2.1c.2b PASS 48303223082 (11/11 both, WIC3/3); P2.1c.3a CMYK/YCCK core in CI. Check new run, then P2.1c.3b independent color/GUI tests before SIMD. Main 0.0.1.0 unchanged.

Latest P2.1c.3a PASS 48305093327, 12/12 both, 40/40 analytical; P2.1c.3b independent CMYK/YCCK and read-only GUI in CI. Check latest run, then P2.1d.1 AVX2 IDCT with scalar fallback. Main remains 0.0.1.0.

Latest P2.1c.3b PASS 48306616029, 13/13 both, independent2/2 and CMYK/YCCK GUI/ACL PASS. P2.1d.1a AVX2 IDCT in CI, check parity and timing, then P2.1d.2 SIMD color. Main unchanged.

Latest P2.1d.1a PASS 48307844881, 14/14 both, 8585/8585 exact, IDCT speedup Windows6.83x Linux5.93x. P2.1d.2a YCbCr AVX2 in CI; check latest run, then final JPEG qualification/whole-image benchmark and scalar fallback. Main remains 0.0.1.0.

Latest P2.1d.2a PASS run 48315355415, 15/15 both, exhaustive color exact, Windows10.90x/Linux7.91x color kernel. P2.1d.3a final whole-image qualification in CI; inspect results and fix confirmed defects, then P2.2 PNG. Main remains 0.0.1.0.

Latest P2.1d.3a PASS run 48317575233; JPEG closed qualified scope. P2.2a.1 noninterlaced PNG color/depth in CI; check results, then Adam7/independent decoder and GUI, APNG. Main 0.0.1.0 unchanged.

Latest P2.2a.1 PASS 48330094155, 17/17 both, native26/26 and independent zlib26/26. P2.2a.2 Adam7 and independent WIC qualification in CI; inspect latest results, then P2.2b GUI/read-only, APNG later. Main remains 0.0.1.0.

Latest P2.2a.2 PASS run 48332000308, 17/17 both, Adam7 156/156, WIC/zlib52/52. P2.2b.1 static PNG GUI and alpha read-only in CI; inspect latest results then APNG core. Main remains 0.0.1.0.

Latest P2.2b.1 PASS 48333650034, static PNG GUI/alpha/read-only qualified. P2.2c.1 APNG rectangle decoder in CI; inspect latest results then composition/independent oracle. Main 0.0.1.0 unchanged.

Latest P2.2c.1 PASS 48335380933, 18/18 both, APNG8/8 and 2789 rejects. P2.2c.2 composition in CI; inspect latest results, then P2.2c.3 animation/timing and GUI. Main 0.0.1.0 unchanged.

Latest P2.2c.2 PASS 48336588018, 19/19 both and 216/216 independent canvases. P2.2c.3a APNG GUI and About in CI; inspect latest results, then final PNG/APNG qualification. User approved File/View/About; seven lower controls unchanged. Main 0.0.1.0 unchanged.

Latest P2.2c.3a PASS 48338843057, 20/20 both, About and APNG playback/ACL PASS, EXE769536. P2.2d.1 final PNG/APNG corpus/timer tests in CI. Inspect actual results, correct failures, then P2.3 GIF. Main remains 0.0.1.0.

Latest P2.2d.1 PASS 48340429836, 20/20 both, large PNG3/3, Pillow APNG16/16, real timers844/797ms, EXE769536. P2.3a.1 GIF LZW/core in CI; inspect actual results then composition and animated oracle. Main 0.0.1.0 unchanged.

Latest P2.3a.1 PASS 48342046300, 21/21 both, LZW9/9, independent static2/2. P2.3a.2 composition/loop CI; user wants automatic cyclic GIF. Inspect results then integrate GIF GUI/read-only using APNG timer architecture. Main 0.0.1.0 unchanged.

P2.3a.2 run48346967930 FAIL independent finite oracle; both CTest22/22 PASS. P2.3a.2b correction committed, independent hashes and original Pillow discrepancy documented. Last qualified P2.3a.1 run48342046300. Check new CI; after exact24/24 and prior gates PASS, integrate GIF GUI. Main unchanged.


Latest P2.3a.2b PASS 48348979686, 22/22 both, independent GIF static2/2 and animated24/24 exact; P2.3b.1 GIF GUI/read-only/ACL in CI. Inspect actual run, fix confirmed failures, then P2.3c final GIF qualification. Main remains 0.0.1.0.


P2.3b.1 run 48350885534 rejected before jobs (duplicate artifact YAML key); P2.3b.1a fixes workflow only, no codec or UI change. Qualification pending.


Latest P2.3b.1a PASS 48351040071, 22/22 both, GIF GUI/ACL and 12/12 real events twice, EXE783360. P2.3c.1 final independent palette/interlace, limits, long playback, real timer and alpha paint CI pending; after PASS P2.4 TIFF. Main remains 0.0.1.0.


Latest P2.3c.1 PASS 48352718226, 23/23 both, GIF17/17, 20000 canvases, RSS17152KiB, Windows real timer/alpha/ACL PASS. P2.4a.1 classic TIFF uncompressed grayscale/RGB core CI pending; check latest run, then P2.4a.2 baseline extensions and independent decoder. No TIFF GUI yet. Main remains 0.0.1.0.


Latest P2.4a.1 PASS 48354632617, 24/24 both, TIFF37/37 analytical, 496 prefixes and 18 invalid rejected. P2.4a.2a extended grayscale/palette/RGB16 and baseline independent WIC in CI; after PASS P2.4a.2b alpha/planar and broader external oracle. Main remains 0.0.1.0.


Latest P2.4a.2a PASS 48356621901, 24/24 both, TIFF37+52 exact, WIC6/6, 25 invalid and 496 truncated. P2.4a.2b alpha/planar plus mandatory test-only libtiff in CI; after PASS P2.4b.1 PackBits. Main remains 0.0.1.0.


Latest P2.4a.2b PASS 48357994913, 24/24 both, TIFF217 exact, libtiff128 scanlines/8 raster, WIC6. P2.4b.1 native PackBits core CI pending; after PASS P2.4b.2 TIFF LZW. Main remains 0.0.1.0.


## Stable release checkpoint after P2.4 (user decision, 2026-12-09)

After the complete P2.4 TIFF/BigTIFF implementation and final mandatory qualification, promote the qualified production sources to main and publish a new stable GitHub release with architecture explicitly identified as Windows x64 (AMD64). Proposed version: 0.0.2.0; suggested asset: ClassicPhotoViewer-0.0.2.0-windows-x64.exe, plus source archive. Update source/build version, About, PE metadata if present, README and release notes consistently. Keep production main clean: no test fixtures, diagnostic executables, reports or working artifacts in the release package; preserve development/test history on its working branch. Verify the final release build and mandatory regression/read-only gates, PE32+/AMD64 and imports; describe only qualified formats and OS support, preserve existing licensing/artwork distribution gate (do not publish unlicensed artwork). Existing stable 0.0.1.0 remains unchanged until this checkpoint. This decision does not authorize promotion or release before P2.4 final PASS.


Latest P2.4b.1 PASS 48359265819, 25/25 both, PackBits188/188 TIFF and256/256 streams. P2.4b.2 native TIFF LZW in CI; after PASS P2.4b.3 DEFLATE/Predictor. Stable Windows x64 release after entire P2.4 per user decision; main unchanged.


Latest P2.4b.2 PASS 48360662362, 26/26 both, LZW170 exact and14 streams,2363 malformed. P2.4b.3 DEFLATE8/32946 and Predictor2 LZW/DEFLATE in CI; next P2.4c tiles. Stable Windows x64 after entire P2.4; main unchanged.


Latest P2.4b.3 PASS 48362028698, 27/27 both, 748 new TIFF exact, total1323. P2.4c.1 native classic tiles CI pending; next BigTIFF after PASS. Stable Windows x64 after entire P2.4; main unchanged.


Latest P2.4c.1 PASS 48363268538, 27/27 both, tiles316 exact, total1639 TIFF. P2.4d.1 BigTIFF 64-bit container in CI; after PASS P2.4e JPEG compression. Input remains256MiB; >4GiB random access P5. Stable Windows x64 after entire P2.4; main unchanged.


P2.4d.1 run 48449186950 FAILED at empty-input diagnostic probe; positive BigTIFF513/513 and CTest28/28 both passed. P2.4d.1a corrects probe to exercise decoder on zero bytes; all32 malformed assertions remain mandatory. Full regression CI pending; P2.4e only after PASS. Main unchanged.


Latest P2.4d.1a PASS 48452059996, 28/28 both, BigTIFF513 exact, total2152. P2.4e.1 native JPEG Compression7 CI pending; GUI/read-only after PASS and scope review. Stable Windows x64 after entire P2.4; main unchanged.


Latest P2.4e.1 PASS 48454010603,28/28 both, JPEG160/160 max1 worst mean0.0098, total2312. P2.4e.2 orientation1–8 + conventional CMYK8/16-bit lossless in CI; scope review remaining gaps before GUI. Stable Windows x64 after entire P2.4; main unchanged.


P2.4e.2 PASS 48455405925,28/28 both,352 new images,2664 total. P2.4e.3 CCITT MH/T.4/T.6 CI pending; remaining compatibility scope review then GUI/read-only. Stable Windows x64 after P2.4; main unchanged.


Latest P2.4e.3 PASS 48456606840,29/29 both, fax204 exact, total2868. P2.4e.4a JPEG CMYK chunky/planar and RGB planar CI pending; next FillOrder audit. Stable Windows x64 after entire P2.4; main unchanged.


P2.4e.4a PASS 48457621434,29/29 both, JPEG separated96/96 max1 worst mean0.0102, total2964. P2.4e.4b FillOrder2 raw-block correction CI pending; next scope review. Stable Windows x64 after entire P2.4; main unchanged.


Latest P2.4e.4b PASS 48458489598,29/29 both, FillOrder448, total3412. P2.4e.4c supported-profile review recorded TIFF_SCOPE.md. P2.4f.1 GUI/strict read-only CI pending; final P2.4g next. Stable Windows x64 after entire P2.4; main unchanged.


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


## Утверждённая последовательность разработки (решение владельца 2026-12-10)

**Сначала все запланированные кодеки реализуются и квалифицируются в Portable. Затем оптимизированный модуль эскизов Проводника и установочная версия. Системные DLL не заменяем, используем штатные Windows API.**

Это обязательный порядок, а не рекомендация. До завершения форматов Portable не реализуем COM Thumbnail Provider, регистрацию ассоциаций или установщик. Общие архитектурные решения и оптимизации ядра допускаются в ходе разработки Portable, но не переносят P7 вперёд. Portable остаётся самостоятельным EXE без регистрации/установки; установленная версия использует тот же нативный код и собственный изолированный x64 обработчик эскизов. Не заменяем/патчим/удаляем штатные DLL, не используем WIC/GDI+ для декодирования и сторонние runtime-кодеки. Подробности: [WINDOWS_INTEGRATION.md](WINDOWS_INTEGRATION.md).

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
