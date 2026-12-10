# Classic Photo Viewer UI — план проекта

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
