# Текущее состояние проекта

**2026-12-09 — P2.3a.2 Native GIF Canvas & Loop Playback, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.3a.1, run 48342046300](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48342046300) SUCCESS, source 0fdf0e98857af71661c4a8547eccf7993610974092892c17949269678aa6fe83. Windows/Linux 21/21; LZW9/9, rectangles2/2, 116 malformed/truncated rejected; independent Pillow static GIF2/2 exact. All earlier JPEG/PNG/APNG, About, ACL, graphics and AMD64 gates PASS. EXE769536 bytes (751.5 KiB), [artifact](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48342046300/artifacts/16303828284), [oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48342046300/artifacts/16302588649).

## Release

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) published successfully via run 48297251962. Main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87, production-only source; published EXE 721408 bytes, baseline JPEG/BMP only. Do not automatically merge development or modify release. Private artwork distribution only pending rights check.

## Current work

P2.3a.2: GifCanvas and GifPlayback, native partial-frame composition with binary alpha, keep/unspecified, background and previous rectangle restore, reset each play. Initial transparent canvas if first frame declares transparency, otherwise global background (transparent if missing); disposal background clears transparent for transparent initial screen or frame, otherwise global background. Viewer policy for ambiguous GIF backgrounds, not universal decoder equivalence. NETSCAPE/ANIMEXTS absent=one play, zero=infinite, N=N extra repeats after first; final frame retained; single-frame static (no timer). User requested automatic cyclic animation. GIF delay 0/1cs -> 100ms, >=2cs literal; user-input flag ignored by viewer policy. 22nd CTest canvas/invalid and loop/timing tests. Mandatory Linux stored Pillow12.3.0 oracle generated/decoded locally: 3 GIFs, 4 frames each, two canvas cycles =24 comparisons with transparent RGB normalized, raw loop metadata verified. Actual GUI timing and mixed navigation still pending P2.3b. 64MiB input/canvas, 128MiB retained and 4096-frame cap unchanged; temporary rectangle backups separate. CI pending. Next P2.3b GIF GUI integration using shared timer infrastructure, then final P2.3c. Main/release unchanged.

## Persistent constraints

C++23 native x64 AMD64, single EXE, static CRT, Win32/GDI display, no runtime external codec/WIC/GDI+/MFC. File/View/About and seven controls, English tooltips, strict read-only. Independent codec implementations, no JPEGSnoop source copying. Generated Microsoft artwork not committed; no public release before rights review. CLI commands one line. User static PNG GUI/read-only qualified. Static PNG and APNG final qualification PASS. GIF LZW/rectangle core qualified; composition/playback model in CI, no GUI dispatch yet. P1 qualified automatically; actual old OS launch, visible desktop parity and per-monitor DPI pending.
