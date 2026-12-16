# P9.1 — Classic Photo Viewer 0.0.5.4 baseline

2026-12-16 · [Project plan](PROJECT_PLAN.md#0054--vector-graphics-and-dpi) · [Stable 0.0.5.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.5.3) · [Windows measurements](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49837220658)

The audit is complete. Production remains at 0.0.5.3. The normal toolbar design is approved. The second icon study awaits review. All artwork, including the studies, lives in C++ source and headers. The existing RC template references a build output only.

## Icon study 2

The [C++ probe](../tests/p9_icon_study.cpp) uses the [embedded original](../src/packed_app_icon.hpp). Preserve the actual mountain, cloud and water detail. Return the original 16, 24, 32, 48, 64 and 256 px 32-bit frames unchanged, including alpha. For the other 13 sizes, sample the same photograph and draw the frame and corners geometrically with subpixel coverage. Snap thin edges at small sizes. The landscape remains photographic. This hybrid approach avoids replacing detail with a stylized illustration.

The test exercises all 19 sizes in memory. The optional `--export` switch writes raw BGRA samples to the current working directory for review outside the source tree. A separate comparison against the six original ICO frames gave identical BGRA bytes. Window and EXE integration remain scheduled for P9.4.

## Approved toolbar

[The C++ design](../tests/p9_toolbar_study.hpp) records the 386 × 64 grid, path commands, seven gradients, mirrored controls and 26 shapes. A 926 × 154 render from these values matched the approved normal-state study pixel for pixel using the same reference renderer. P9.2 will provide the native renderer. P9.5 will integrate all button states.

## What ships today

The [qualified build](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49814543135) and [published source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/cf36f5484b46c465601ccc0d5700c45ec8ee34e2fd27e3daaef82d10a76ef22f) form the comparison point. The values below are file sizes on disk. Setup includes payloads, so summing the rows would double count content.

| AMD64 file | Bytes | SHA-256 |
| --- | ---: | --- |
| ClassicPhotoViewer.exe | 2055680 | `bddb6e526e0af0cbd834b59ebea1fec111348ac7c7e978da7f63c6868e58a3dd` |
| ClassicPhotoViewerSetup.exe | 3873280 | `9a1855bb6d24e6e20c3285dea1b8fbde27111bbc351a8e1bd9d8caa18ae46c81` |
| ClassicPhotoThumbnail.dll | 1096704 | `a6cee99972f37cd3be6be838a45cf9c81482a8c3e01dfd44be9388b9497b4ff5` |

- [Embedded art](../src/embedded_graphics.cpp) inflates 341952 bytes to 637023 bytes of packed PNG data. There are 119 entries and 114 unique offset/length pairs. Both [toolbar sets](../src/toolbar_art.hpp) together reference 26 entries with 189762 bytes of PNG data. The `--graphics-preview` path can address the entire collection. Account for that path and its tests before removing assets.
- Each set has five panel pieces, seven controls and an alternate fit glyph. The 96 DPI source is 310 × 51 and the 120 DPI source is 386 × 64. Above the respective native sizes [paintPanel](../src/main.cpp) uses clamped cubic interpolation and eight bounded tile slots. An existing tile saves filtering work. The code still recomposes its source before testing the cache. P9.8 should test the key earlier and invalidate on size, DPI, palette, state and glyph changes.
- [Icon generation](../src/emit_app_icon.cpp) expands 86446 bytes to a 113342-byte ICO during the build. Both PE group resources (ID 101) have 16 entries. Sizes 16, 24, 32, 48 and 64 are present at 4, 8 and 32 bits. Size 256 is 32-bit. The current [window icon code](../src/dialog_style.hpp) requests scaled 16 and 32 pixel handles, so 125% needs 20 and 40, while 175% needs 28 and 56. Neither pair has exact source frames.
- P9.4 will generate sizes 16, 20, 24, 28, 32, 36, 40, 48, 56, 64, 72, 80, 96, 112, 128, 144, 160, 192 and 256 at 32 bits with alpha. For each window create exact-size handles from geometry, send WM_SETICON for both sizes and retire old handles safely. Include Viewer, Setup, Update and About. Preserve the distinct Checksums and Properties symbols.
- [Setup registration](../src/install_engine.cpp) sets UninstallString, QuietUninstallString and ModifyPath using the installed Setup. Keep the installed executable across upgrades. No maintenance migration is planned.
- [Explicit open](../src/main.cpp) currently calls MessageBoxW when load fails outside quiet mode. P9.6a will paint the exact [approved two sentences](PROJECT_PLAN.md#0054--vector-graphics-and-dpi) in viewRect. Exercise file picker, Unicode drops, command-line and associated files, repeated bad files, a valid file after a bad one and a bad file after an animation. Avoid stale frames or actions on hidden photos. Quiet probes must preserve the previous image and animation state. Other errors retain their existing handling.

## DPI coverage and gaps

The viewer requests per-monitor v2 with a system-aware fallback. It handles WM_DPICHANGED, updates icons, uses suggested bounds or fullscreen monitor bounds, recomputes layout and clamps panning. Setup, About and Update share a 476 × 260 logical client area, 124 × 25 buttons and 9 pt Segoe UI. The inspection dialogs have a separate layout.

The shared dialog grid clamps the origin but can still exceed the usable work area. For example, 500% needs 2380 × 1300 client pixels before the frame. Test text-only enlargement, wrapped content, button access and constrained work areas. Review the viewer's initial 900 × 650 physical window and fullscreen restore placement after a monitor change. Keep photo zoom independent of UI scaling.

P8 covered nine dialog grid scales and saved viewer captures at 96 and 120 DPI. P9.1 repeated 336 crop checks, four distinct states and 36 placement checks across 12 scales at 3840 × 2160, 7680 × 4320 and 15360 × 8640. These are geometry and rendering checks. Physical mixed-DPI moves, live changes on Windows 10/11, custom 110%, 135%, 160%, 185% and large accessibility text still require interactive coverage in P9.7. Report simulated and actual observations separately.

## CPU comparison data

[Windows x64 run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49837220658/job/153560813082) at [3dc1783f](https://github.com/matedwq/Classic-Photo-Viewer-UI/commit/3dc1783f179aa208f63fb911dc5abcec672c3ecf036af143fbfeb7ec4d103c65) passed. [Probe](../tests/p9_baseline.cpp) and [workflow](../.github/workflows/p9-baseline.yml) compile the P8 sources with MSVC /O2. Startup decode of all 26 sheets took 11053 µs in this run and produced 364976 BGRA bytes. The real viewer loads sheets on demand.

Each sample composes the background and seven normal controls. Values are median / p95 microseconds over 41 samples after warmup. Rebuild forces all applicable scaled tiles to refresh. Reuse retains them. At 96 and 120 DPI there are no scaled tiles. The last column counts only retained pixel bytes for the eight scaled images. Input DPI is integer, including rounded custom values.

| DPI | Panel px | Rebuild µs | Reuse µs | Scaled bytes |
| ---: | ---: | ---: | ---: | ---: |
| 96 | 310x51 | 316/319 | 316/328 | 0 |
| 106 | 342x56 | 1141/1197 | 316/331 | 113540 |
| 120 | 386x64 | 660/684 | 660/682 | 0 |
| 130 | 418x69 | 1823/1906 | 558/598 | 169108 |
| 144 | 463x77 | 1923/2008 | 545/580 | 209360 |
| 154 | 495x82 | 1950/2118 | 497/542 | 235784 |
| 168 | 540x90 | 2016/2142 | 492/530 | 283264 |
| 178 | 573x95 | 2029/2167 | 490/508 | 318212 |
| 192 | 618x102 | 2138/2345 | 500/541 | 367724 |
| 216 | 695x115 | 2445/2614 | 494/517 | 465776 |
| 240 | 772x128 | 2842/3093 | 489/513 | 577648 |
| 288 | 926x154 | 3683/4003 | 492/520 | 832184 |
| 336 | 1081x179 | 4669/4957 | 498/526 | 1128896 |
| 384 | 1235x205 | 5840/6327 | 501/514 | 1482536 |
| 432 | 1390x230 | 7512/7662 | 493/508 | 1867148 |
| 480 | 1544x256 | 8947/9209 | 487/512 | 2310592 |

The 500% rebuild cost was 8.947 ms at the median, falling to 0.487 ms with tile reuse. This excludes GDI transfer, window messages, photo decoding and GPU presentation. Repeat the same workloads on comparable hardware before claiming a speedup. Track first paint, repeated hover, memory peaks, GDI handles, startup and file sizes separately at P9.8. Keep a compact raster cache only where measurements justify it.
