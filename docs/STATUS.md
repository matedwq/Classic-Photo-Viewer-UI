# Текущее состояние проекта

**2026-12-09 — P2.3a.1 Native GIF LZW & Frame Decoder, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.2d.1, run 48340429836](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48340429836) SUCCESS, source 38fa72b54036606bb505fdedfe6c947ece2020a5f0aea4581d9114b40d5ce0b0. P2.2 closed within qualified scope. Windows/Linux 20/20; independent large PNG3/3 exact, Pillow APNG16/16 exact, rational216/216, invalid7/7, six actual timers in each scenario (nominal792ms, elapsed844/797ms), uppercase .APNG PASS. Previous WIC, GUI, ACL, graphics, About and AMD64 gates PASS. EXE769536 bytes (751.5 KiB), [artifact](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48340429836/artifacts/16301404243), [report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48340429836/artifacts/16303126801). Large PNG process times312.6/257.6/26.7ms include IO and process startup.

## Release

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) published successfully via run 48297251962. Main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87, production-only source; published EXE 721408 bytes, baseline JPEG/BMP only. Do not automatically merge development or modify release. Private artwork distribution only pending rights check.

## Current work

P2.3a.1 Native GIF LZW and frame rectangle parser. GIF87a/89a, global/local palettes, four-pass interlace, transparent index, GCE delay/disposal/user input flag, NETSCAPE/ANIMEXTS raw loop count, subblocks, strict trailer. LSB-first LZW min2..8, clear/end, KwKwK, width growth through 12 bits and full dictionary without forced reset, exact output bounds. Input/canvas64MiB, retained rectangles128MiB, max4096 frames. 21st CTest: seven full-dictionary literal sequences, KwKwK, clear after width growth, two-frame palette/control test and malformed/prefix rejection. Mandatory Linux stored independent Pillow12.3.0 static GIF87a interlaced and GIF89a transparent source/BGRA SHA256 gates (generated and decoded locally). No runtime third-party code. Plain Text extension rejected; reserved disposal values rejected; pixel aspect ratio recorded only implicitly (not applied), user-input playback and loop policy deferred. No GUI GIF dispatch or composition yet. Next P2.3a.2 GIF canvas/disposal/loop semantics and independent animated oracle, P2.3b GUI/read-only, P2.3c final. PNG/APNG limits/BGRA8 and relative timer policy unchanged. Main/release unchanged.

## Persistent constraints

C++23 native x64 AMD64, single EXE, static CRT, Win32/GDI display, no runtime external codec/WIC/GDI+/MFC. File/View/About and seven controls, English tooltips, strict read-only. Independent codec implementations, no JPEGSnoop source copying. Generated Microsoft artwork not committed; no public release before rights review. CLI commands one line. User static PNG GUI/read-only qualified. Static PNG and APNG final qualification PASS. GIF core in CI, not yet linked to viewer. P1 qualified automatically; actual old OS launch, visible desktop parity and per-monitor DPI pending.
