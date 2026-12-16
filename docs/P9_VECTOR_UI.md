# P9 — Classic Photo Viewer 0.0.5.4 vector graphics and DPI

2026-12-16 · [Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.5.4) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/33d240aca3377e65bb3f400b546ed11f48fe5deda46744084a4b25cdc4e972c4) · [Full checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49857626834) · [Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49874117062)

## P9.5 through P9.9 — release verification

The approved [C++ toolbar](../src/toolbar_shapes.hpp), [dialog artwork](../src/control_art.cpp) and landscape icon 3 are build inputs. The viewer carries a 799,847-byte lossless resource with 210 PNG images, including normal panels, alternate zoom controls and eight symbols for each of 21 profiles. Both executables carry the same 50-size icon. No external image files are required. The installed Setup binary remains available for maintenance.

[Windows clean build and link maps](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49856400062) verified the resources, excluded the generators from the applications and checked window icons. [Windows and Linux resource checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49855249850) exercised 672 button states, 168 symbols, eight custom DPI requests and sanitizer builds. An independent check matched the viewer's panel resource against Linux and decoded all 210 PNGs. All 50 embedded icon frames in each program match the approved ICO.

[Windows integration](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49856400157) covered Unicode drag and drop, a corrupt BMP, an unsupported extension, recovery and quiet navigation. The photo area displays the following message without a modal warning.

> Cannot open image.  
> The image may be damaged, unsupported, or exceed memory limits.

The visual checks passed eight resize and DPI combinations and eight fullscreen and zoom combinations. The icon probe sent 24 DPI requests. Dialog tests applied simulated scales through 500% and checked calculated work areas through 15360 × 8640. Real mixed-monitor moves and physical 16K displays were not tested.

### Windows measurements

The Windows runner alternated the published 0.0.5.3 viewer and the 0.0.5.4 candidate. Medians exclude the first run of each executable and include ten launches each. Input idle is a startup proxy. Load time for an image and display presentation latency are outside this measurement.

| Metric | 0.0.5.3 | 0.0.5.4 |
| --- | ---: | ---: |
| Viewer bytes | 2,055,680 | 2,775,040 |
| Setup bytes | 3,873,280 | 4,855,808 |
| Time to input idle | 54.80 ms | 40.33 ms |
| Private bytes at idle | 5,808,128 | 5,175,296 |
| Process handles at idle | 161 | 165 |

The following samples come from the integration run. The drawing probe uses a memory DC. The full panel column averages 100 blits. The button column averages 400 changes across the four states of the central button.

| Scale | Cached pixels in bytes | Prepare | First panel | Repeated panel | Single button |
| --- | ---: | ---: | ---: | ---: | ---: |
| 100% | 194,232 | 1.12 ms | 1.85 ms | 1.90 ms | 0.024 ms |
| 200% | 756,016 | 3.93 ms | 0.18 ms | 0.15 ms | 0.134 ms |
| 500% | 4,761,088 | 22.26 ms | 1.76 ms | 1.42 ms | 0.122 ms |

These measurements depend on the GDI path and runner. The 100% panel blit took longer than the 200% blit in both focused jobs. Do not extrapolate linearly. At 500% the separate resource job measured 30.24 ms to prepare and 0.271 ms per button. The application caches only the current panel profile and palette. Repeated captures kept the GDI object count at 26. The earlier P9.1 CPU measurements exclude GDI and cover a different workload.

### Final builds

The full run passed 143 Linux and 148 Windows native tests plus the separate thumbnail and instrumented suites. The Windows upgrade tests covered versions 0.0.5.1, 0.0.5.2 and 0.0.5.3, selected associations, thumbnails, custom paths, repair and uninstall. The final tree contains 315 checked files. See the [release record](../tests/native_release_stage.json) for identities and file hashes.

The [independent publication audit](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49873827732) pinned the production commit and all five files. After publication the tag and main matched that commit. All five assets matched the audited sizes and SHA-256 hashes.

## Earlier development milestones

[Hybrid vs fully vector comparison](P9_ICON_COMPARISON.md) covers generation, loading compiled 19-frame and 50-frame resources and the exact viewer sizes at 21 DPI profiles. The owner approved the expanded set for P9.4.

## P9.4 — executable resources and per-window icons

The owner selected the fully vector landscape (variant 3) and 50 ready sizes. The [native generator](../src/emit_app_icon.cpp) runs as a separate build tool. It draws the [C++ geometry](../src/app_icon_mesh.hpp), encodes each result as an [RGBA PNG](../src/icon_encode.hpp), decodes it back and compares every BGRA byte. CMake replaces the ICO only after successful generation. Both application executables consume the same resource group 101. The generator, vector mesh and test-only legacy icon are excluded from the runtime targets. No external image file needs to be installed.

| Density group | Square frames in pixels |
| --- | --- |
| 16–32 | 16, 18, 20, 22, 24, 26, 27, 28, 30, 32 |
| 33–64 | 33, 35, 36, 39, 40, 42, 43, 44, 45, 48, 51, 52, 54, 56, 59, 60, 64 |
| 65–128 | 66, 68, 72, 76, 78, 80, 84, 88, 90, 96, 102, 104, 108, 112, 114, 120, 128 |
| 129–256 | 136, 144, 152, 160, 192, 256 |

[Window handling](../src/dialog_style.hpp) uses only Win32 resource loads. The viewer, Update, About and Setup request both icon sizes. Each window retains its current small and large handles and replaces only the sizes that changed. A failed load preserves the previous pair. Windows scales an existing frame for sizes outside the table. The independent Checksums and Properties symbols also avoid re-creation at unchanged DPI.

### Build verification

[Source revision](https://github.com/matedwq/Classic-Photo-Viewer-UI/commit/f398b9d5e30945dfa97a6de65ebeead6856b52ecc9a4a038e954b5f41e432ac6) · [Clean build](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49850221389/job/153607170808) · [Windows integration](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49850221389/job/153607171435) · [Windows and Linux rasterizer checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49850220703)

The clean build used 310 files. [Resource checks](../tools/verify_icon.cpp) compare directory metadata and the payload of each frame, load all 50 sizes with USER32 and extract the shell icon for both files. The Release link map check uses the build tool as a positive control and rejects generator or rasterizer objects in Viewer and Setup.

| Windows AMD64 file | 0.0.5.3 bytes | P9.4 bytes | Growth |
| --- | ---: | ---: | ---: |
| ClassicPhotoViewer.exe | 2,055,680 | 2,318,848 | 257 KiB |
| ClassicPhotoViewerSetup.exe | 3,873,280 | 4,398,592 | 513 KiB |
| ClassicPhotoThumbnail.dll | 1,096,704 | 1,096,704 | 0 |

Setup has its own group resource and embeds a viewer payload. The size differences are for the complete binaries. These are development measurements and will be revisited after toolbar integration.

The generated ICO contains 373,928 bytes. Two Windows generations and both Linux generations produced SHA-256 `6f09717d12c27fb43a4db012946aff6ba10ab78ac5cd1328ad1f0640f3b19140`. It also matches the approved 50-frame variant 3 comparison output.

All six focused Windows tests passed. They cover resource and shell extraction in the viewer and installer, the viewer's [DPI message test](../tests/p9_viewer_icons.cpp), rasterizer checks, the isolated Windows installer suite and the update dialog. The [dialog matrix](../tests/dialog_geometry.hpp) checks both handles and their reuse in About, Update and both installation pages. A separate visual probe passed. The viewer DPI test exercised 21 covered profiles and three extra requests, repeating each pair and checking for USER/GDI growth across four cycles after warm-up. These are injected DPI messages and programmatic layout changes. Live mixed-monitor and Windows 10/11 scaling checks remain in P9.7.

The portable test target passed 546 checks per run on Windows x64, Linux x64 and a Linux build with AddressSanitizer, UndefinedBehaviorSanitizer and leak detection. This development build preceded toolbar integration and the final P9.9 checks.

## P9.3 — production icon module and UI costs

[Checked revision](https://github.com/matedwq/Classic-Photo-Viewer-UI/commit/aa2b7c16ead4fc9f9728b914b265b72ea68ba9e144e8c3c1871ceecbe2133428) · [Windows measurements](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49845610747/job/153590657128) · [Linux tests](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49845610747/job/153590657765)

[cpv_app_icon](../src/app_icon.hpp) generates the approved third design directly from the C++ landscape mesh, with transparent straight BGRA output. The supported range is 16–1024 pixels. Below 64 px the [renderer](../src/app_icon.cpp) positions the rim and brackets on pixel boundaries and remaps the same landscape into the adjusted interior. At larger sizes the master geometry remains in 256-unit design space. Sampling density drops with increasing size. This was an independent generator at P9.3. P9.4 connects its output to both executables.

The [P9.3 tests](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/aa2b7c16ead4fc9f9728b914b265b72ea68ba9e144e8c3c1871ceecbe2133428/tests/p9_vector_tests.cpp) passed all 274 counted checks in each of three runs. These comprised Windows AMD64 Release, Linux x64 Release and Linux with ASan, UBSan and leak detection. Coverage includes 19 planned resource sizes, 23 additional sizes through 1024 px, invalid size rejection, optical contrast, symmetry, transparent pixels, mesh coverage, repeatability and 16 normal toolbar layouts. Visual inspection included 16, 20, 24, 28, 32, 40, 48, 80 and 256 px.

### Single-threaded graphics work on Windows

The [P8 baseline](../tests/p9_baseline.cpp) and [P9.3 probe](../tests/p9_costs.cpp) ran sequentially in Release on the same Windows runner. Times below are elapsed microseconds for CPU-side operations. These are separate probe processes. No photo decoding, presentation, GPU timing, whole-app startup, idle CPU percentage or interactive Windows 10/11 monitor test is included.

| Size | P8 LoadImageW µs | Vector first µs | Vector median µs | BGRA bytes |
| ---: | ---: | ---: | ---: | ---: |
| 16 | 83 | 1933.1 | 1740.6 | 1024 |
| 32 | 85 | 2746.3 | 2725.8 | 4096 |
| 80 | 362.9 | 7170.9 | 7161.9 | 25600 |
| 160 | 2212.8 | 15564.4 | 14299.2 | 102400 |
| 256 | 1755.5 | 33335.9 | 33249.8 | 262144 |

The legacy test uses the same Win32 group resource and flags as 0.0.5.3 and times loading a non-shared HICON, excluding destruction. The vector test generates pixels only. Handle creation would be additional work. The first column of vector times is the first call at that size in this process. Medians use 15 subsequent renders or 15 resource loads.

| Scale | Panel px | P8 rebuild µs | P8 reuse µs | Vector first µs | Vector median µs | Buffer copy µs | One buffer, bytes |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 100% | 310x51 | 580 | 577 | 7348.5 | 7122.6 | 1.3 | 63240 |
| 150% | 463x77 | 2983 | 938 | 16145.7 | 15929.7 | 3.2 | 142604 |
| 200% | 618x102 | 3329 | 917 | 28071.8 | 27289 | 5.8 | 252144 |
| 300% | 926x154 | 6082 | 877 | 61623.7 | 61008.4 | 22.9 | 570416 |
| 500% | 1544x256 | 13528 | 887 | 170244 | 169633 | 65.8 | 1581056 |

P8 measures the background and seven controls after atlas decoding. Reuse skips filtering but still composites source pieces. Its medians use 41 samples. P9 draws the entire normal toolbar from geometry with 4 × 4 sampling. Copy measures only a full memcpy from an existing BGRA surface into a preallocated equal-sized buffer. This illustrates the cost of moving the pixels and does not predict total cached painting time. At 500% the final normal panel is 1,581,056 bytes, while the temporary supersampling surface alone is 25,296,896 bytes. Budget temporary and retained memory separately. Other states, GDI handles and display transfer will be measured after integration.

### Binary size and integration decisions

The vertex and triangle arrays occupy 153,580 bytes in the test build. All 19 raw BGRA outputs together would need 855,744 bytes. They are generated individually. The [link probe](../tests/p9_size.cpp) built two small Windows executables with the same compiler settings. The base was 109,568 bytes. Calling the icon renderer produced 308,224 bytes, an incremental 198,656 bytes (194 KiB) including pulled-in code, mesh and alignment. This is an isolated link comparison. The final viewer and Setup delta depends on shared code, compressed resources and which legacy assets are removed.

- The initial 19-size proposal was expanded to 50 after comparison. For sizes beyond the table P9.4 delegates resampling to Windows.
- P9.5 was planned to prepare standard panel sizes and reusable states outside paint handling. Evaluate build-time storage against first paint and file size. Hover and press should update only the affected control. Avoid full vector builds on every mouse event, photo change or WM_PAINT.
- The P9.8 plan was to compare actual first draw, DPI changes, state transitions, redraw cost, temporary and retained bytes, handle counts and final executable sizes against the P8 release before asserting a speed or size improvement.

## P9.2 — native rasterizer

[Checked revision](https://github.com/matedwq/Classic-Photo-Viewer-UI/commit/264b2ff2495e2efc40a1586872e49f46a8f11b60d2609ae9e2b5cedc8938efd9) · [Windows x64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49843656145/job/153583676564) · [Linux x64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49843656145/job/153583677236)

The [C++23 rasterizer](../src/ui_vector.cpp) builds as `cpv_ui_vector`. The [API](../src/ui_vector.hpp) accepts device pixel coordinates and produces straight BGRA images. The renderer flattens quadratic and cubic curves and axis-aligned elliptical arcs, fills compound paths using either winding rule, and draws strokes with round caps and joins. Coverage is sampled on a bounded subpixel grid. Solid colors, linear and radial gradients, and interpolated triangles support source-over alpha. Integer edge equations assign shared samples to one triangle so seams cannot receive a second blend. Rasterization uses no OS drawing APIs or external graphics libraries.

The canvas accepts up to 4096 pixels per dimension, 1 to 10 samples per axis and 16,777,216 samples total. Clipping uses half-open bounds. This stage covers small UI surfaces. The viewer's photograph pipeline, display zoom, setup payload and Win32 resource selection have not changed.

### Approved icon 3

The [C++ mesh](../src/app_icon_mesh.hpp) contains 7,700 colored vertices and 15,330 faces. The [native icon module](../src/app_icon.cpp) computes the frame, brackets, shadows and highlights and shades the landscape from the mesh alone. No embedded photograph or source ICO is used to draw this variant. The earlier hybrid [comparison probe](../tests/p9_icon_study.cpp) is retained as P9.1 history. Its exact-copy requirement for the six legacy frames is superseded.

P9.4 generates the executable resources and updates per-window handles. P9.5 integrates the toolbar. Cache performance and final binary sizes will be measured once the artwork is integrated.

### Qualification

[146 checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/264b2ff2495e2efc40a1586872e49f46a8f11b60d2609ae9e2b5cedc8938efd9/tests/p9_vector_tests.cpp) passed in each of three runs on the same revision. Windows used MSVC Release. Linux used GCC Release and a separate AddressSanitizer and UndefinedBehaviorSanitizer build with leak detection enabled. The checks exercise 19 icon sizes from 16 to 256 px and 16 toolbar layouts from 96 to 480 DPI, including intermediate scales. They verify geometry, clipped drawing, thin strokes, gradients, alpha, invalid inputs, shared triangle edges, repeated renders and selected reference colors. Live monitor changes remain part of P9.7.

Local reference comparisons used mean absolute per-channel differences on a 0–255 scale. The 256 × 256 icon over white differed from the approved vector study by about 0.02. The 926 × 154 normal toolbar over RGB(240,240,240) differed from its approved study by about 0.43. These are averages over the full surfaces. They measure agreement with the studies only.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target ui_vector_tests
ctest --test-dir build -C Release --no-tests=error -V -R '^native_ui_vector$'
```

## Approved toolbar

[The C++ design](../tests/p9_toolbar_study.hpp) records the 386 × 64 grid, path commands, seven gradients, mirrored controls and 26 shapes. A 926 × 154 render from these values matched the approved normal-state study pixel for pixel using the same reference renderer. P9.2 exercises the same geometry with the native renderer. P9.5 will integrate all button states.

## P9.1 — what ships in 0.0.5.3

The [qualified build](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49814543135) and [published source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/cf36f5484b46c465601ccc0d5700c45ec8ee34e2fd27e3daaef82d10a76ef22f) form the comparison point. The values below are file sizes on disk. Setup includes payloads, so summing the rows would double count content.

| AMD64 file | Bytes | SHA-256 |
| --- | ---: | --- |
| ClassicPhotoViewer.exe | 2055680 | `bddb6e526e0af0cbd834b59ebea1fec111348ac7c7e978da7f63c6868e58a3dd` |
| ClassicPhotoViewerSetup.exe | 3873280 | `9a1855bb6d24e6e20c3285dea1b8fbde27111bbc351a8e1bd9d8caa18ae46c81` |
| ClassicPhotoThumbnail.dll | 1096704 | `a6cee99972f37cd3be6be838a45cf9c81482a8c3e01dfd44be9388b9497b4ff5` |

- [Embedded art](../src/embedded_graphics.cpp) inflates 341952 bytes to 637023 bytes of packed PNG data. There are 119 entries and 114 unique offset/length pairs. Both [toolbar sets](../src/toolbar_art.hpp) together reference 26 entries with 189762 bytes of PNG data. The `--graphics-preview` path can address the entire collection. Account for that path and its tests before removing assets.
- Each set has five panel pieces, seven controls and an alternate fit glyph. The 96 DPI source is 310 × 51 and the 120 DPI source is 386 × 64. Above the respective native sizes [paintPanel](../src/main.cpp) uses clamped cubic interpolation and eight bounded tile slots. An existing tile saves filtering work. The code still recomposes its source before testing the cache. P9.8 should test the key earlier and invalidate on size, DPI, palette, state and glyph changes.
- [Icon generation](../src/emit_app_icon.cpp) expands 86446 bytes to a 113342-byte ICO during the build. Both PE group resources (ID 101) have 16 entries. Sizes 16, 24, 32, 48 and 64 are present at 4, 8 and 32 bits. Size 256 is 32-bit. The current [window icon code](../src/dialog_style.hpp) requests scaled 16 and 32 pixel handles, so 125% needs 20 and 40, while 175% needs 28 and 56. Neither pair has exact source frames.
- The original P9.1 design listed 19 sizes. The approved 50-frame set above supersedes it. Checksums and Properties keep their own semantic symbols.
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
