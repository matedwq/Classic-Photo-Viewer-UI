# Продолжение работы в новом чате

**Checkpoint: 2026-12-09.** Этот документ предназначен для передачи контекста разработчику/ChatGPT без старой длинной переписки. Источник истины — актуальная ветка и фактические журналы CI, не устаревший текст.

## Готовое сообщение для нового чата

> Продолжаем разработку Classic Photo Viewer UI. Репозиторий: https://github.com/matedwq/Classic-Photo-Viewer-UI, рабочая ветка P1_native_ui_bmp. Прочитай README.md и документы docs/HANDOFF.md, docs/STATUS.md, docs/PROJECT_PLAN.md, docs/DEVELOPMENT_STAGES.md, docs/ARCHITECTURE.md, docs/TESTING.md, docs/DECODER_REUSE_AUDIT.md. При необходимости изучи docs/HISTORY.md. Последний квалифицированный код c146d8bce32faa2ab0896a313888c9b812c0a145fdb572926b4877c3bfc97aad, CI 48286440692 PASS Windows/Linux 6/6. P1.2f.1a завершён. Проверь актуальный GitHub статус (после checkpoint могли появиться новые commits/runs). P1.3a+b реализован и отправлен в CI; проверь актуальный результат, затем P1.3c/d (ACL deny-write/delete и итоговая квалификация). После прохождения — P2.1a самостоятельный Native JPEG Decoder. После каждого этапа анализируй реальные тесты, исправляй подтверждённые ошибки, обновляй docs, коммить в рабочую ветку, давай ссылки на новый CI и последний успешный EXE. CLI-команды всегда в одну строку, скрипты для ручного скачивания по возможности в .txt. Не переносить GPL-код из JPEGSnoop; техническое исследование уже проведено. Не менять main и не создавать стабильный релиз без отдельного согласования.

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

P1.3a+b уже реализует аудит production I/O, единый read-only input и изолированные BMP SHA256/size/LastWriteTime/attributes/metadata/folder inventory checks. Проверить результат CI, исправить обнаруженные недостатки, добавить ACL write-denied fixture и итоговые проверки P1.3c/d; прогнать операции UI и все регрессии. Никаких ACL изменений за пределами test fixtures. После подтверждения перейти к P2.1a, а не начинать дополнительное исследование визуального паритета без нового дефекта.
