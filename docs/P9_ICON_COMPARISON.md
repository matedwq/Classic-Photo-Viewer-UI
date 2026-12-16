# P9.3 — Hybrid and fully vector icon measurements

[Windows AMD64 Release results](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49847912776/job/153598868902) · [Revision](https://github.com/matedwq/Classic-Photo-Viewer-UI/commit/dbc263c23bf470507e6ef52df3ca300ee3e7475d682625418b97390c799b622f) · [P9 plan](P9_VECTOR_UI.md)

Both designs were measured on the same Windows runner with MSVC, /O2, /MT and /fp:strict. Only tests and comparison assets were built. The approved application design remains variant 3. The comparison predates [P9.4](P9_VECTOR_UI.md), which uses the approved 50-frame variant 3 in both development executables.

## Findings

In the 19-frame probes, creating the 80 and 160 px pair on demand took a combined 9.185 ms for variant 2 after source initialization and 15.180 ms for variant 3. Loading a prepared 80 and 160 px pair from the EXE took about 0.721 ms and 0.734 ms respectively. These are sums of individual medians. The 0.013 ms gap between the loading results is too small to pick an overall winner from one run. Prefer prebuilt frames and retain the window handles until their sizes change.

The 19-frame collection covers both viewer handles at 12 of the 17 tested 25-point scale steps from 100% through 500%. The expanded 50-frame experiment covers all tested sizes including intermediate shell estimates and four custom DPI values. It adds 185,856 bytes to the 19-frame vector resource probe. For a smaller binary, target common sizes and use a cached fallback for other DPI requests. The 50-frame set was subsequently approved for P9.4.

## Footprint in bytes

| Measure | Variant 2 | Variant 3 |
| --- | ---: | ---: |
| Source data in generator | 86,446 packed ICO | 153,580 mesh arrays |
| Standalone generator test EXE | 237,056 | 307,712 |
| Generator delta vs 109,056 baseline | 128,000 | 198,656 |
| 19-frame ICO | 196,951 | 189,808 |
| 19-frame resource-only PE delta | 198,144 | 190,976 |
| 50-frame ICO | 375,454 | 373,928 |
| 50-frame resource-only PE delta | 378,368 | 376,832 |
| All 19 frames as raw BGRA | 855,744 | 855,744 |
| All 50 frames as raw BGRA | 1,557,520 | 1,557,520 |

The resource-only test links the same loader object with and without a group resource. The base EXE is 275,456 bytes. The separate generator test includes the relevant code and data. Variant 2 includes decoding support that the real viewer may already share. These deltas cannot be added to predict the viewer's final size. At 500%, the two 80 and 160 px color planes occupy 128,000 bytes together in either design. This excludes Windows handle overhead and additional masks. Storing 50 compressed frames in the EXE does not require decoding all of them at startup.

## Generation

[Hybrid source](../tests/icon_compare/hybrid.hpp) · [Vector source](../src/app_icon.cpp) · [Timing harness](../tests/icon_compare/generate.cpp)

Variant 2 decodes six existing 32-bit images once. The first initialization took 7.598 ms and the median of 15 repeated preparations was 6.441 ms. The six retained source buffers occupy 295,168 bytes. For these six sizes variant 2 returns an exact pixel copy. For the other dimensions it samples the original photograph and computes a vector frame. Variant 3 generates each icon from its mesh and procedural frame. The sum of per-size medians for 19 outputs was 67.045 ms for variant 2 plus preparation (73.486 ms combined), versus 114.785 ms for variant 3. PNG encoding, disk access and handle creation are excluded.

Values below are elapsed microseconds for the first operation at that size, the median of 15 subsequent operations and the median of 15 simple buffer copies. A zero indicates timing resolution. These are single-threaded operation timings. Whole-process CPU utilization was outside the test.

| px | V2 operation | V2 first / median / copy | V3 first / median / copy |
| ---: | --- | ---: | ---: |
| 16 | copy | 0.400 / 0.100 / 0.000 | 1674.000 / 1458.400 / 0.000 |
| 20 | render | 5121.500 / 5126.400 / 0.000 | 1688.300 / 1628.300 / 0.100 |
| 24 | copy | 0.400 / 0.100 / 0.000 | 1852.400 / 1836.500 / 0.000 |
| 28 | render | 5575.500 / 5541.400 / 0.000 | 2060.800 / 2009.500 / 0.000 |
| 32 | copy | 0.500 / 0.100 / 0.000 | 2227.900 / 2193.500 / 0.000 |
| 36 | render | 5446.400 / 5415.100 / 0.100 | 2103.300 / 2101.900 / 0.000 |
| 40 | render | 5744.500 / 5669.700 / 0.100 | 2322.200 / 2299.400 / 0.100 |
| 48 | copy | 1.000 / 0.200 / 0.100 | 2808.900 / 2725.800 / 0.100 |
| 56 | render | 6526.700 / 6321.800 / 0.100 | 3326.700 / 3152.600 / 0.100 |
| 64 | copy | 7.000 / 0.200 / 0.100 | 3929.100 / 3952.300 / 0.100 |
| 72 | render | 3544.800 / 3525.700 / 0.100 | 4710.000 / 4590.100 / 0.100 |
| 80 | render | 3305.700 / 3230.600 / 0.300 | 5489.200 / 5333.900 / 0.200 |
| 96 | render | 4654.700 / 4631.500 / 0.600 | 7313.600 / 6901.200 / 0.600 |
| 112 | render | 4465.700 / 4436.500 / 0.800 | 9171.900 / 8775.700 / 0.800 |
| 128 | render | 3833.600 / 3790.900 / 1.200 | 11388.900 / 10869.700 / 1.200 |
| 144 | render | 4845.500 / 4829.500 / 1.500 | 8585.000 / 8303.800 / 1.500 |
| 160 | render | 5976.300 / 5954.600 / 2.000 | 10178.500 / 9845.600 / 1.800 |
| 192 | render | 8583.700 / 8565.600 / 2.900 | 13984.600 / 13736.000 / 2.800 |
| 256 | copy | 111.800 / 5.200 / 5.500 | 23370.600 / 23070.700 / 5.000 |

## Ready-size coverage

The viewer uses the 16 and 32 logical pixel columns. The third series uses 24 logical pixels as a planning estimate for common shell requests, based on [Microsoft icon scaling guidance](https://learn.microsoft.com/en-us/windows/apps/design/style/iconography/app-icon-construction). The actual taskbar, Start and Explorer choices can depend on Windows version and view. Each value is rounded from integer DPI, including 106, 130, 154 and 178 for the custom profiles.

| Scale | Small px | Large px | Shell estimate px | Both viewer sizes in 19 |
| ---: | ---: | ---: | ---: | --- |
| 100% | 16 | 32 | 24 | yes |
| 110% | 18 | 35 | 27 | no |
| 125% | 20 | 40 | 30 | yes |
| 135% | 22 | 43 | 33 | no |
| 150% | 24 | 48 | 36 | yes |
| 160% | 26 | 51 | 39 | no |
| 175% | 28 | 56 | 42 | yes |
| 185% | 30 | 59 | 45 | no |
| 200% | 32 | 64 | 48 | yes |
| 225% | 36 | 72 | 54 | yes |
| 250% | 40 | 80 | 60 | yes |
| 275% | 44 | 88 | 66 | no |
| 300% | 48 | 96 | 72 | yes |
| 325% | 52 | 104 | 78 | no |
| 350% | 56 | 112 | 84 | yes |
| 375% | 60 | 120 | 90 | no |
| 400% | 64 | 128 | 96 | yes |
| 425% | 68 | 136 | 102 | no |
| 450% | 72 | 144 | 108 | yes |
| 475% | 76 | 152 | 114 | no |
| 500% | 80 | 160 | 120 | yes |

## Loading from compiled Windows resources

Both test generators use the same [adaptive lossless RGBA PNG encoder](../tests/icon_compare/encode.hpp). All 100 encoded frames decoded back to identical BGRA bytes. The [loader](../tests/icon_compare/load.cpp) verifies the group resource and the returned icon dimensions and color depth. Each size was loaded once for validation and then 31 times using LoadImageW with LR_DEFAULTCOLOR. The measurements exclude DestroyIcon. Each returned handle is destroyed. No window painting, image decoding by the viewer, monitor switching or end-to-end startup is timed.

Each cell shows median / p95 in microseconds. A dash means the size is absent from that resource group. The 19 and 50 groups were tested in separate processes in sequence, so small differences can reflect runner variation.

| px | V2 · 19 | V3 · 19 | V2 · 50 | V3 · 50 |
| ---: | ---: | ---: | ---: | ---: |
| 16 | 67.7 / 83.7 | 71 / 104.1 | 68.9 / 80.3 | 68.7 / 82.9 |
| 18 | — | — | 70.4 / 77.1 | 68.7 / 79 |
| 20 | 71.7 / 101.9 | 72.4 / 77.4 | 71.2 / 76.1 | 71.5 / 96.5 |
| 22 | — | — | 75.3 / 163.9 | 73.4 / 82.3 |
| 24 | 74.7 / 82.9 | 76.1 / 81.8 | 74.8 / 80.7 | 75.2 / 79.7 |
| 26 | — | — | 77.1 / 86 | 76.6 / 82.5 |
| 27 | — | — | 77.3 / 93.4 | 77.3 / 84.9 |
| 28 | 78.9 / 87.7 | 79.3 / 88 | 78.4 / 87.2 | 78.9 / 88.2 |
| 30 | — | — | 82 / 97.7 | 81.4 / 104 |
| 32 | 82.6 / 92.6 | 83.5 / 94.8 | 83.8 / 103.9 | 82.4 / 89.8 |
| 33 | — | — | 85.1 / 92.3 | 85.6 / 92.4 |
| 35 | — | — | 88.2 / 96.3 | 88.4 / 96.6 |
| 36 | 88.5 / 95.4 | 90 / 101.7 | 88.3 / 100.5 | 88.3 / 95.7 |
| 39 | — | — | 90.9 / 133.1 | 93.8 / 112.9 |
| 40 | 92.1 / 101 | 94.2 / 115.7 | 93.3 / 104.6 | 93.9 / 105.5 |
| 42 | — | — | 98.9 / 111.8 | 96.3 / 112.3 |
| 43 | — | — | 97.3 / 105.2 | 95.9 / 108.1 |
| 44 | — | — | 120.3 / 157.2 | 98.8 / 111.4 |
| 45 | — | — | 123.7 / 166.6 | 100.2 / 127 |
| 48 | 114.4 / 143.1 | 104.2 / 117.6 | 134.1 / 148.9 | 103.4 / 115.7 |
| 51 | — | — | 109.1 / 127.2 | 110.3 / 130.7 |
| 52 | — | — | 109.9 / 119.3 | 110.7 / 120.9 |
| 54 | — | — | 114.4 / 137.4 | 122.5 / 227.3 |
| 56 | 119.9 / 132.2 | 119.5 / 129.8 | 118.1 / 135.7 | 120 / 130.4 |
| 59 | — | — | 126.3 / 139 | 127 / 145.3 |
| 60 | — | — | 156 / 193.4 | 127.1 / 148.2 |
| 64 | 152.6 / 164.7 | 142.2 / 156.9 | 181.7 / 204.7 | 141.6 / 155.9 |
| 66 | — | — | 182 / 235.2 | 174 / 186.3 |
| 68 | — | — | 187.8 / 219.3 | 184.8 / 313.2 |
| 72 | 177.4 / 232.9 | 167.3 / 241 | 203 / 296.1 | 197.2 / 214.5 |
| 76 | — | — | 263.4 / 376.5 | 208.1 / 382.4 |
| 78 | — | — | 269.3 / 340.2 | 387.9 / 414.5 |
| 80 | 227.4 / 240.5 | 229.9 / 258.9 | 270 / 317.1 | 221.6 / 267.5 |
| 84 | — | — | 294.3 / 426.7 | 245.6 / 261.3 |
| 88 | — | — | 256.8 / 323.4 | 260.2 / 370.7 |
| 90 | — | — | 317.1 / 402.6 | 260.2 / 289.8 |
| 96 | 281.2 / 303.2 | 290 / 349.3 | 298.7 / 388.7 | 275.5 / 290 |
| 102 | — | — | 311.2 / 332.8 | 306.4 / 375.3 |
| 104 | — | — | 319.3 / 356.4 | 314.3 / 338.6 |
| 108 | — | — | 346.1 / 456.6 | 331.1 / 356 |
| 112 | 349.5 / 369.8 | 361.9 / 404.4 | 457.2 / 504.9 | 352 / 416.6 |
| 114 | — | — | 543 / 592 | 367.5 / 437.7 |
| 120 | — | — | 472.5 / 566.2 | 393.9 / 435.1 |
| 128 | 413.1 / 428.7 | 443.3 / 470 | 416.1 / 434.9 | 427.5 / 448 |
| 136 | — | — | 459.3 / 585 | 470 / 527.9 |
| 144 | 422.7 / 455.6 | 427.6 / 456.1 | 513.2 / 548.8 | 515.1 / 552.6 |
| 152 | — | — | 550.6 / 647.7 | 555.2 / 598.8 |
| 160 | 493.2 / 509.2 | 503.9 / 524 | 598.9 / 613.3 | 606.9 / 665.9 |
| 192 | 663.9 / 688.2 | 690.2 / 720.2 | 759.1 / 2081.7 | 775.7 / 811.6 |
| 256 | 1519.5 / 1586.5 | 1445.5 / 1491.8 | 1985.4 / 2383.5 | 1523.5 / 1597.5 |
