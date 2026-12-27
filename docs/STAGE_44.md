# 1.3.9 · Documents, scans and additional image formats

[Stage 44 plan](ROADMAP_AFTER_1.3.0.md#44--documents-and-scans) · [Native test cases](../tests/stage44_tests.cpp) · [Release and downloads](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.3.9)

Windows x64 (AMD64), Windows ARM64 and macOS on Apple silicon (arm64) use the same native C++ readers. No external decoder, rendering library or system image codec was added. The CPV-2 workloads and scoring are unchanged. The external encoders and reference renders mentioned below are offline tests only.

## Documents and scans

* PDF font differences can contain escaped glyph names, variant suffixes and additional Latin, Cyrillic and punctuation names. Text painting separates fill and stroke opacity. These mappings help when a useful Unicode map is missing. They cannot recover every custom encoding or reproduce all embedded typefaces.
* The [embedded-font check](../tools/stage44_pdf_font.cpp) loaded DejaVu Sans as an in-memory TrueType fixture. Eight glyph names including Cyrillic, an escape, an alternate suffix, punctuation and numerals produced the same pixels as their explicit Unicode equivalents. Opaque fill, half-opacity fill, quarter-opacity outline and combined painting passed independently. The test font's SHA-256 was `57f73e11f51999432bf7ab22ce55b6f945d5eca1bf824404cfa9ec2e3718c84e`. No font is bundled with this test.
* Axial shadings and nested radial shadings support exponential interpolation, bounded stitched functions, transformed coordinates and channel conversion for gray, RGB and CMYK. ICC-based shadings fall back to their channel count. The supported subset uses a unit domain, at most 32 stitched pieces and extension at both ends. Some clipping, blending, font metrics, ICC transforms and complex shading remain approximate.
* The SVG rasteriser fills the solid interior of opaque rectangles directly and handles fractional edges on the same 4 × 4 coverage grid. An isolated comparison before and after this optimisation matched dimensions and pixel fingerprints for all available outputs of 562 PDF, XPS, EPS, PS and DjVu cases. A separate JBIG2 run also matched the prior release.
* On Apple silicon the viewer reuses up to three previously rendered pages within a 64 MiB budget. Pages with deferred resources skip this cache. Background rendering keeps the displayed image until the new region is ready and discards cancelled work. Zoom can recover vector detail within supported documents. Scans remain limited by the available pixels. Page Up and Page Down turn pages. Left, Right, Previous and Next change files.
* The [page selection test](../tools/stage44_pages.cpp) called the portable Mac media code on Linux AMD64. It used a generated three-page PDF with 768 fractional rectangles per page and verified every page against its initial render. Over 80 warm selections in each of four processes (old, new, new, old), median process CPU time was 13,812, 2, 2 and 12,075 µs respectively. The 95th percentiles were 29,337, 14, 12 and 29,600 µs. This measures cache hits in page selection alone. AppKit drawing, file reads and first visits are excluded.

### File comparison

Each successful row required a first image and all five stream thumbnails at 96, 128, 256, 512 and 1,024 px. Inputs came from the [document](../tests/p65_documents_corpus.jsonl) and [specialist](../tests/p523_specialist_corpus.jsonl) manifests. Input lengths and SHA-256 digests were checked. Some inputs exercise unsupported operators or intentionally invalid data.

| Format | Inputs | 1.3.8 | 1.3.9 | Successful inputs with changed output |
| --- | ---: | ---: | ---: | ---: |
| PDF | 100 | 93 | 93 | 1 |
| XPS | 100 | 99 | 99 | 0 |
| EPS | 100 | 68 | 68 | 0 |
| PS | 230 | 40 | 40 | 0 |
| DjVu | 32 | 30 | 30 | 0 |
| JBIG2 | 50 | 42 | 42 | 0 |
| Total | 612 | 372 | 372 | 1 |

The changed PDF was `shading_extend.pdf`. Against a separate pdftoppm reference at 1,191 × 1,684, mean absolute RGB error fell from 61.00 to 42.67 on a 0–255 scale. Visible differences remain. The native tests also compare a cropped, scaled rendering against the corresponding full-page pixels. The PostScript reader intentionally handles a bounded drawing subset. Many executable PostScript programs require a general interpreter.

## Cameras, drawings and animation

### Kodak DC25 and sensor strips

All six K25 captures in the [format corpus](stage42-formats.jsonl) yielded a sensor image and five thumbnails. Four produce 493 × 373 and two produce 320 × 240. The decoder reuses four rows of interpolated sensor samples. It estimates bounded per-channel offsets from the camera's RGB preview when valid. Only global channel corrections are taken from the preview. The sensor supplies the full-resolution detail.

The comparison averaged the rendered RGB values into 80 × 60 cells and compared them with the in-camera preview. The mean absolute difference, averaged equally across files, fell from 18.46 to 17.61 on a 0–255 scale. Individual results in manifest order were 23.19 → 21.83, 17.00 → 16.22, 17.35 → 16.98, 16.09 → 15.93, 18.88 → 16.91 and 18.24 → 17.81. The same preview guides the adjustment, so this checks consistency with the camera rendering. Independent colour accuracy remains unverified.

The [strip probe](../tools/stage44_strip_probe.cpp) creates two non-contiguous strips with physical placement reversed, verifies every unpacked sample, opens the image, requests a 256 px stream thumbnail and checks that overlapping strips fail. These five cases passed with 96,174,212 exact sensor samples in total. They are generated layout tests. They do not establish support for all cameras, firmware revisions or compressed variants.

| Profile | Sample grid | Encoding | Decoded dimensions |
| --- | --- | --- | --- |
| Epson R-D1 ERF | 3,040 × 2,024 | Packed 12-bit | 3,040 × 2,024 |
| Mamiya ZD MEF | 5,344 × 4,016 | Packed 12-bit | 4,016 × 5,344 |
| Sony DSC-R1 SR2 | 3,984 × 2,608 | 14-bit in 16-bit words | 3,925 × 2,608 |
| Hasselblad96 3FR | 4,096 × 4,096 | Uncompressed 16-bit | 4,096 × 4,096 |
| Hasselblad H4D-40 FFF | 7,410 × 5,586 | Uncompressed 16-bit | 7,327 × 5,502 |

The large FFF test embeds a 512 × 384 RGB preview. The stream request read under 10% of the file. Without a usable preview this fixture exceeds the shell's encoded-input budget for a full fallback decode. Ordinary viewing can still load the sensor image.

A separate [comparison of 23 real camera files](stage44-raw.csv) used 11 FFF, seven 3FR, three ERF, one MEF and one SR2 input from [p526](../tests/p526_camera_results.jsonl) and [p51](../tests/p51_sensors.csv). All 23 input digests and unpacked sensor SHA-256 values agreed with the pinned references. The full-image and 256 px stream thumbnail dimensions, BGRA fingerprints and thumbnail paths matched 1.3.8. These files cover existing profiles. The reversed strip layouts above were tested with synthetic data.

### ASCII DXF

Display and all five thumbnail sizes succeeded for **209 of 249** files, up from 202. The seven gains include short entity sections, points, hatches and multiline text. Among previously readable drawings, 183 retained the same dimensions and pixel fingerprints and 19 changed as the renderer drew additional entities. Rendering a file does not guarantee CAD fidelity. The native tests verify the holes in a filled hatch at every thumbnail size.

The 2D renderer handles solid polygons, hatch contours with line, arc or ellipse edges, nested holes, dimension blocks, array inserts, leaders and basic text or attributes. Pattern fills, fonts, specialised Civil 3D objects, external references, binary DXF and 3D scenes remain limited. Use a CAD application to check dimensions and model geometry.

### HEIF sequences

The HEVC presentation timeline accepts reverse segments, a leading hold for an empty edit and finite repeats ending in a partial cycle. Sampling and display order remain separate so hidden references can be decoded. Selection skips auxiliary and thumbnail tracks.

The [21 sequences](stage44-heif.jsonl) covered **11 complete playbacks** with 105 frames, up from six playbacks. The new cases were C030, C031, C048, MIAF005 and C037. For each file the [probe](../tools/stage44_heif.cpp) checks in-memory and seekable thumbnails at five sizes before attempting playback. All 105 thumbnail comparisons passed, including the 50 from inputs that could only be opened as stills in this run. The 10 playback failures involve prediction SAO offsets (5), inter transform partitioning (3), non-square or intra prediction (1) and differing reference sources (1). A still thumbnail does not imply that playback will complete.

### FLIF

The 8-bit scanline reader handles selected grayscale, RGB and RGBA animations. It shares entropy contexts across frames, reads delays and repeats, handles DuplicateFrame and FrameShape, and checks the first frame CRC when present. Output is bounded at 1,024 frames and 16,777,216 pixels summed across frames. A thumbnail uses the first image and avoids materialising the rest of the output sequence. Interleaved entropy data can still require reading the full stream.

An independent command-line encoder produced 112 trials from small grayscale ramps of widths 8, 37, 64 and 256 with 8 rows, seven frame patterns and four encoder options. Some options produce the same bytes. The [C++ checker](../tools/stage44_flif.cpp) compared every displayed frame to the original pixels, checked 40, 70 and 100 ms delays where applicable, the first image and five thumbnail sizes. **94 trials passed**. The other 18 used the unsupported FrameLookback transform. A further 24 RGB and RGBA trials without FrameLookback passed, including all original frame pixels, timings and first-frame shell checks. The checker accounts for premultiplied alpha in shell output and straight alpha in the viewer. Of three public FLIF files in the format corpus, the scanline still passed and two interlaced inputs remain unsupported. Palette, ColorBuckets and higher-precision data also remain outside this subset.

## CPU measurements on document and camera inputs

The [timing harness](../tools/stage44_timing.cpp) measures process CPU time on Linux AMD64 for the first full decode and a separate 256 px in-memory thumbnail request. File reads, executable launch, display and validation are outside the timer. For each of the 508 inputs readable in both builds, the first hex digit of its SHA-256 selects old/new/new/old or the reverse. Each process warms up, then takes the median of three measurements, or 15 for K25. Each file contributes the average of its two process medians per build. The tables compare 1.3.8 → 1.3.9 in milliseconds. Lower is better. The [per-process CSV](stage44-cpu.csv) gives CPU time in microseconds. The first run is listed as rates and the repeat as rates2.

The additional DXF geometry costs time. In the repeat, the 19 drawings with changed output averaged 3.73 → 16.32 ms for a full render. The other 183 averaged 2.91 → 3.42 ms. Their mean 256 px time was 1.08 → 1.07 ms. XPS thumbnail means and several other comparisons changed direction under load. Small differences on shared hardware should be interpreted cautiously.


#### With no concurrent corpus replay

| Inputs | Files | Open, mean ms | 256 px, mean ms | Open, median ms | 256 px, median ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| PDF | 93 | 11.271 → 11.151 (-1.1%) | 1.391 → 1.330 (-4.4%) | 1.273 → 1.241 (-2.5%) | 0.416 → 0.335 (-19.4%) |
| XPS | 99 | 11.219 → 10.967 (-2.3%) | 5.175 → 5.582 (+7.9%) | 4.097 → 4.226 (+3.1%) | 2.490 → 2.379 (-4.5%) |
| EPS | 68 | 5.197 → 3.879 (-25.3%) | 1.004 → 0.958 (-4.5%) | 2.075 → 1.750 (-15.6%) | 0.518 → 0.519 (+0.1%) |
| PS | 40 | 1.496 → 1.365 (-8.7%) | 0.293 → 0.193 (-34.3%) | 1.042 → 1.054 (+1.2%) | 0.202 → 0.062 (-69.3%) |
| DXF | 202 | 2.984 → 4.638 (+55.4%) | 1.110 → 1.121 (+1.0%) | 1.613 → 1.952 (+21.0%) | 0.316 → 0.330 (+4.4%) |
| K25 | 6 | 2.702 → 2.659 (-1.6%) | 3.634 → 3.490 (-4.0%) | 3.200 → 3.096 (-3.2%) | 4.183 → 3.960 (-5.3%) |

#### During other compatibility checks

| Inputs | Files | Open, mean ms | 256 px, mean ms | Open, median ms | 256 px, median ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| PDF | 93 | 17.732 → 15.943 (-10.1%) | 2.151 → 1.934 (-10.1%) | 2.110 → 1.860 (-11.8%) | 0.585 → 0.401 (-31.6%) |
| XPS | 99 | 13.007 → 14.155 (+8.8%) | 6.604 → 5.777 (-12.5%) | 5.132 → 4.548 (-11.4%) | 2.776 → 2.629 (-5.3%) |
| EPS | 68 | 4.835 → 4.198 (-13.2%) | 1.282 → 1.097 (-14.5%) | 2.169 → 1.932 (-10.9%) | 0.762 → 0.625 (-18.0%) |
| PS | 40 | 2.776 → 2.044 (-26.4%) | 0.401 → 0.393 (-2.1%) | 1.789 → 1.590 (-11.1%) | 0.274 → 0.121 (-55.8%) |
| DXF | 202 | 4.278 → 5.521 (+29.1%) | 1.409 → 1.501 (+6.5%) | 2.140 → 2.303 (+7.6%) | 0.465 → 0.550 (+18.2%) |
| K25 | 6 | 4.442 → 4.727 (+6.4%) | 5.364 → 6.070 (+13.2%) | 5.138 → 4.479 (-12.8%) | 5.117 → 6.294 (+23.0%) |

## Performance summary

CPV-2 Standard with automatic scheduling and SIMD, in points. Higher is better. Each pair compares 1.3.8 with 1.3.9 on the same host. The table uses the arithmetic mean of every completed automatic run per version in this qualification. The Apple silicon row uses both orders on macOS 26. A second host running macOS 15 is reported separately. The tables below show the two orders separately. Hosted CPUs are shared. Treat small changes and differences between test orders with caution.

| Platform | Runs per version | Photo | Thumbnails | Animation | Overall |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 2 | 20,178.5 → 20,743.1 (+2.80%) | 25,120.2 → 25,657.3 (+2.14%) | 87,312.7 → 86,969.1 (-0.39%) | 23,879.2 → 24,454.2 (+2.41%) |
| Windows ARM64 | 2 | 18,186.1 → 18,037.8 (-0.82%) | 21,088.4 → 20,739.4 (-1.65%) | 84,440.4 → 84,021.5 (-0.50%) | 21,520.4 → 21,333.5 (-0.87%) |
| macOS Apple silicon (arm64) | 4 | 24,788.5 → 25,747.3 (+3.87%) | 31,678.0 → 33,734.9 (+6.49%) | 114,105.7 → 124,756.6 (+9.33%) | 29,548.3 → 30,964.6 (+4.79%) |

### macOS file timings across both test orders

The cells show sums of per-input means in milliseconds for 1.3.8 → 1.3.9. Lower is better. Each host used 15 photo files and 10 thumbnail inputs, with four independent runs per version for each case. The thumbnail columns use repeated requests. All sizes count 50 combinations. The filesystem cache stays enabled. Process launch and drawing are excluded. The first open includes the file read and image construction. The repeat column uses the median of the next five opens.

| Host | First open | Repeat open | 256 px | All sizes |
| --- | ---: | ---: | ---: | ---: |
| macOS 26 | 2583.4 → 2821.6 (+9.22%) | 1211.6 → 1187.9 (-1.96%) | 529.1 → 520.8 (-1.57%) | 2724.4 → 2737.7 (+0.49%) |
| macOS 15 | 2374.8 → 2290.5 (-3.55%) | 1223.1 → 1223.5 (+0.03%) | 550.0 → 558.5 (+1.55%) | 2897.2 → 2860.1 (-1.28%) |

### Files on Apple silicon

This table measures the file-backed thumbnail function used by Quick Look. The operating system file cache is warm and no Finder cache result is used. The 256 px columns average four per-run medians per version, split equally between forward and reverse order. The last column adds the five means at 96, 128, 256, 512 and 1,024 px. Times are milliseconds. A decrease means faster processing.

| Host | Source | 256 px, 1.3.8 | 256 px, 1.3.9 | Time change | Five sizes, 1.3.8 → 1.3.9 |
| --- | --- | ---: | ---: | ---: | ---: |
| macOS 26 | HEIC 12 MP | 103.47 | 97.98 | -5.3% | 521.07 → 516.68 (-0.8%) |
| macOS 26 | AVIF 4 MP | 129.97 | 125.84 | -3.2% | 639.96 → 635.35 (-0.7%) |
| macOS 26 | PNG 12 MP | 66.69 | 65.93 | -1.1% | 329.93 → 325.27 (-1.4%) |
| macOS 15 | HEIC 12 MP | 111.98 | 108.82 | -2.8% | 580.59 → 558.87 (-3.7%) |
| macOS 15 | AVIF 4 MP | 126.01 | 130.21 | +3.3% | 664.02 → 643.94 (-3.0%) |
| macOS 15 | PNG 12 MP | 49.67 | 52.44 | +5.6% | 254.21 → 256.81 (+1.0%) |

Sizes with higher mean latency in this run, including small differences within normal timing variation

* macOS 26 HEIC 12 MP — 512 px (+3.1%), 1024 px (+7.3%).
* macOS 26 AVIF 4 MP — 512 px (+8.3%).
* macOS 26 PNG 12 MP — 96 px (+8.3%).
* macOS 15 HEIC 12 MP — 1024 px (+0.7%).
* macOS 15 AVIF 4 MP — 256 px (+3.3%).
* macOS 15 PNG 12 MP — 96 px (+4.3%), 256 px (+5.6%).

These cases use generated images with fixed checksums. Results depend on image entropy, colour, scale and machine load. A warm request excludes launching Finder, loading the extension and fetching an image from cloud storage. CPV-2 exercises encoded data in memory. Both measurements are reported separately.

### Selected CPV-2 timings on Apple silicon

The table uses the mean of the reported per-run medians and p95 values for each CPV-2 case on Apple M1 (Virtual). Each version has 4 runs. A negative time change means less time. The two run orders and all other cases appear below.

| Input | 1.3.8 ms | 1.3.9 ms | Time change | p95 ms, 1.3.8 → 1.3.9 |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 52.03 | 50.12 | -3.7% | 60.27 → 71.39 |
| JPEG 24 MP progressive | 132.66 | 124.95 | -5.8% | 141.16 → 148.23 |
| JPEG 48 MP baseline | 103.96 | 104.04 | +0.1% | 117.10 → 127.83 |
| PNG 4 MP RGB | 6.82 | 6.98 | +2.3% | 8.02 → 8.73 |
| PNG 12 MP RGBA | 64.53 | 64.98 | +0.7% | 69.51 → 72.45 |
| WebP 4 MP lossless | 1.85 | 1.71 | -7.4% | 2.68 → 2.06 |
| WebP 12 MP lossy | 99.29 | 96.24 | -3.1% | 105.15 → 100.27 |
| JPEG 256 px | 20.16 | 17.82 | -11.6% | 24.03 → 20.08 |
| PNG 256 px | 57.11 | 54.97 | -3.7% | 62.21 → 64.15 |
| WebP 256 px | 95.94 | 89.83 | -6.4% | 103.55 → 113.19 |
| HEIC 256 px | 97.96 | 89.66 | -8.5% | 101.33 → 98.24 |
| AVIF 256 px | 131.59 | 119.59 | -9.1% | 145.52 → 139.28 |
| JPEG XL 256 px | 118.50 | 116.77 | -1.5% | 143.92 → 126.08 |
| GIF 256 px | 0.94 | 0.76 | -18.7% | 1.05 → 0.91 |
| Animated WebP 256 px | 3.54 | 4.03 | +14.1% | 4.64 → 4.77 |
| APNG 256 px | 5.47 | 5.33 | -2.6% | 7.15 → 5.99 |
| BMP 256 px | 3.72 | 3.50 | -5.7% | 4.70 → 4.01 |
| GIF 800 x 600 | 2.69 | 2.39 | -11.4% | 3.70 → 3.05 |
| Animated WebP 1080p | 12.68 | 11.09 | -12.5% | 14.92 → 15.47 |
| APNG 1080p | 25.80 | 24.76 | -4.0% | 46.66 → 37.64 |

### HEIC, AVIF and PNG thumbnails from files on Apple silicon

The 12 MP HEIC (8-bit), 4 MP AVIF (8-bit) and 12 MP PNG (RGBA) files went through the thumbnail function used by Quick Look. The table combines both run orders. Each cell shows milliseconds for 1.3.8 → 1.3.9 and the relative time change. The first request at each size runs in a process that has already opened the photo. The two right columns average the per-run medians and p95 values from nine additional requests at 256 px and five at each other size. All fifty thumbnail outputs from the ten-file test set matched byte for byte across versions in both orders.

| Format and edge | First request | Repeat median | Repeat p95 |
| --- | ---: | ---: | ---: |
| HEIC 96 px | 108.13 → 93.14 (-13.9%) | 99.59 → 97.31 (-2.3%) | 112.28 → 108.68 (-3.2%) |
| HEIC 128 px | 94.75 → 88.55 (-6.6%) | 104.90 → 97.18 (-7.4%) | 111.97 → 112.86 (+0.8%) |
| HEIC 256 px | 113.06 → 104.27 (-7.8%) | 103.47 → 97.98 (-5.3%) | 125.24 → 115.89 (-7.5%) |
| HEIC 512 px | 101.29 → 100.71 (-0.6%) | 104.31 → 107.52 (+3.1%) | 115.36 → 119.07 (+3.2%) |
| HEIC 1024 px | 113.62 → 105.28 (-7.3%) | 108.80 → 116.69 (+7.3%) | 124.47 → 139.58 (+12.1%) |
| AVIF 96 px | 135.65 → 113.17 (-16.6%) | 129.71 → 125.79 (-3.0%) | 139.21 → 146.35 (+5.1%) |
| AVIF 128 px | 132.04 → 125.17 (-5.2%) | 127.21 → 125.80 (-1.1%) | 137.89 → 135.01 (-2.1%) |
| AVIF 256 px | 131.32 → 135.21 (+3.0%) | 129.97 → 125.84 (-3.2%) | 154.33 → 157.71 (+2.2%) |
| AVIF 512 px | 121.66 → 128.79 (+5.9%) | 123.94 → 134.27 (+8.3%) | 147.31 → 145.90 (-1.0%) |
| AVIF 1024 px | 133.69 → 132.79 (-0.7%) | 129.13 → 123.65 (-4.2%) | 142.92 → 137.15 (-4.0%) |
| PNG 96 px | 61.11 → 68.30 (+11.8%) | 60.37 → 65.36 (+8.3%) | 63.89 → 75.49 (+18.2%) |
| PNG 128 px | 61.73 → 62.51 (+1.3%) | 67.68 → 64.53 (-4.6%) | 76.72 → 83.41 (+8.7%) |
| PNG 256 px | 63.87 → 60.48 (-5.3%) | 66.69 → 65.93 (-1.1%) | 74.62 → 78.20 (+4.8%) |
| PNG 512 px | 67.84 → 83.51 (+23.1%) | 68.12 → 65.82 (-3.4%) | 83.24 → 74.32 (-10.7%) |
| PNG 1024 px | 67.58 → 79.02 (+16.9%) | 67.07 → 63.62 (-5.1%) | 73.91 → 71.26 (-3.6%) |

## Opening files on Apple silicon

The 15 files contain the generated CPV-2 photo streams written to disk under extensionless names. The two orders each contribute two runs per version. Each run starts a separate process per input. The first open includes the file read and production Media constructor with an empty viewer cache. The filesystem cache stays enabled. Repeated opens can use the viewer cache. A repeat is the median of the next five opens. The test excludes executable launch, display conversion to Core Graphics and drawing. Full image dimensions and CRC32 agree on every open. Quick Look checks all output bytes independently.

Each input below shows the mean of four first opens and the mean of four repeat medians in milliseconds. The total is a sum across the 15 inputs. The total percentage compares the sums. Negative percentages mean less time.

| Input | First 1.3.8 | First 1.3.9 | Change | Repeat 1.3.8 | Repeat 1.3.9 | Change |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 76.805 | 74.272 | -3.298% | 0.424 | 0.400 | -5.799% |
| JPEG 24 MP progressive | 252.755 | 246.717 | -2.389% | 140.188 | 156.159 | +11.392% |
| JPEG 48 MP baseline | 140.372 | 144.119 | +2.670% | 118.241 | 113.396 | -4.098% |
| PNG 4 MP RGB | 19.515 | 17.604 | -9.792% | 0.070 | 0.104 | +48.651% |
| PNG 12 MP RGBA | 64.585 | 66.373 | +2.768% | 0.521 | 0.650 | +24.796% |
| WebP 4 MP lossless | 14.792 | 12.393 | -16.219% | 0.147 | 0.162 | +10.226% |
| WebP 12 MP lossy | 109.985 | 100.990 | -8.179% | 0.204 | 0.173 | -14.905% |
| HEIC 12 MP 8-bit | 143.728 | 135.504 | -5.722% | 0.089 | 0.124 | +38.637% |
| HEIC 48 MP 10-bit | 446.736 | 600.789 | +34.484% | 428.596 | 401.987 | -6.208% |
| AVIF 4 MP 8-bit | 147.755 | 178.561 | +20.850% | 0.068 | 0.099 | +46.433% |
| AVIF 12 MP 10-bit | 413.138 | 411.675 | -0.354% | 0.146 | 0.145 | -0.848% |
| JPEG XL 12 MP lossy | 137.484 | 154.218 | +12.171% | 0.121 | 0.135 | +11.557% |
| JPEG XL 24 MP lossless | 508.786 | 561.803 | +10.420% | 450.965 | 447.869 | -0.687% |
| BMP 12 MP | 19.375 | 25.728 | +32.792% | 12.475 | 12.684 | +1.670% |
| BMP 48 MP | 87.564 | 90.857 | +3.760% | 59.332 | 53.792 | -9.338% |
| **Total** | 2583.375 | 2821.602 | +9.222% | 1211.589 | 1187.878 | -1.957% |

The following table keeps the four runs separate. Runs 1 and 2 put the new version first in the four-process comparison for each file. Runs 3 and 4 put the old version first. Each cell is a sum over the 15 inputs in milliseconds. The median gives the middle of the four run totals. Relative variation is the population standard deviation divided by the mean.

| Operation | Version | Run 1 | Run 2 | Run 3 | Run 4 | Median | Relative variation |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| First | 1.3.8 | 2668.28 | 2522.09 | 2602.08 | 2541.05 | 2571.57 | 2.22% |
| First | 1.3.9 | 3114.72 | 2429.12 | 3008.96 | 2733.61 | 2871.29 | 9.42% |
| Repeat | 1.3.8 | 1286.35 | 1133.71 | 1161.72 | 1264.58 | 1213.15 | 5.37% |
| Repeat | 1.3.9 | 1102.43 | 1221.45 | 1242.64 | 1184.99 | 1203.22 | 4.50% |

## Release qualification

[Qualified revision](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/7a38625f477a855f7f12633d0a2c2df891807f73e234635966fc8d2f3d41c30e) · [Windows and portable regression](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52067787662) · [Apple silicon tests and package](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52067787660) · [Windows source builds](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52067787664)

The installer targets are Windows x64, Windows ARM64 and Apple silicon. The macOS 26 run uses the macOS 15 deployment target. All jobs built the same revision. Linux runs the portable regression suite on both CPU architectures. The last two columns show one synthetic 16,000 × 12,500 grayscale JPEG and a 1,027 × 513 corner region, timed separately in milliseconds. They measure a generated fixture in a test process, without disk I/O or window presentation.

| Platform | CTest passed | Failed | Skipped | Overview ms | Region ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 195 | 0 | 0 | 547.40 | 1.48 |
| Windows ARM64 | 195 | 0 | 0 | 1325.89 | 2.02 |
| macOS Apple silicon (arm64) | 191 | 0 | 0 | 592.07 | 2.55 |
| Linux AMD64 | 189 | 0 | 0 | 1118.95 | 2.52 |
| Linux ARM64 | 189 | 0 | 0 | 861.48 | 1.75 |

The Windows checks exercise install and cleanup, update selection, viewer and diagnostic windows, report export, Explorer components and the benchmark UI. The Apple run checks the AppKit bundle, Quick Look extension, native architecture and package contents. A separate check matched all seven installed files against the qualified bundle by SHA-256. The viewer and Quick Look extension both report 1.3.9 and a minimum macOS version of 15.0. The three platform source builds exclude development fixtures. The release gate checks the tag's production files, the architecture and embedded Windows payloads, and the six uploaded digests. The macOS app carries an ad hoc signature. The package is unsigned and has no Apple notarisation. The Windows installers are unsigned. Hosted checks cannot cover every physical monitor, local policy or shell cache.

### Compatibility replay

The [compatibility corpus](../tests/compatibility_corpus.jsonl) covered 2,736 entries (2,736 distinct SHA-256 digests, 35.71 GB). All expected classifications matched. Both display and thumbnail succeeded for 2,718 entries. These include 25 partial images, 5 base results and 2 posters. The animation pass checked 12,123 frame records. These are compatibility outcomes. Pixel equivalence was tested separately.

The 18 remaining rejections are unchanged from 1.3.8. Five HEICs hit a container range, box size, item information, location or HEVC coefficient check. Nine JPEG XL files hit directory, prefix, split, brand, reference or size limits. Three GIFs and one APNG were rejected by their stream parsers. Some are negative fixtures. This is not an estimate of the share of valid photos that fail in everyday use.

| Group | Files | Image | Thumbnail | Partial | Base | Poster | Frames |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| animated-gif | 135 | 135 | 135 | 0 | 0 | 0 | 6125 |
| animated-webp | 108 | 108 | 108 | 0 | 0 | 0 | 5998 |
| apng | 100 | 99 | 99 | 18 | 0 | 2 | 0 |
| arw | 100 | 100 | 100 | 0 | 0 | 0 | 0 |
| avif | 100 | 100 | 100 | 0 | 1 | 0 | 0 |
| bigtiff | 120 | 120 | 120 | 0 | 0 | 0 | 0 |
| bmp | 100 | 100 | 100 | 5 | 0 | 0 | 0 |
| cr2 | 104 | 104 | 104 | 0 | 0 | 0 | 0 |
| cr3 | 100 | 100 | 100 | 0 | 0 | 0 | 0 |
| dng | 104 | 104 | 104 | 0 | 0 | 0 | 0 |
| gif | 100 | 97 | 97 | 0 | 0 | 0 | 0 |
| heic | 187 | 182 | 182 | 0 | 4 | 0 | 0 |
| jpg | 200 | 200 | 200 | 1 | 0 | 0 | 0 |
| jxl | 100 | 91 | 91 | 0 | 0 | 0 | 0 |
| nef | 104 | 104 | 104 | 0 | 0 | 0 | 0 |
| nrw | 174 | 174 | 174 | 0 | 0 | 0 | 0 |
| orf | 100 | 100 | 100 | 0 | 0 | 0 | 0 |
| pef | 100 | 100 | 100 | 0 | 0 | 0 | 0 |
| png | 100 | 100 | 100 | 1 | 0 | 0 | 0 |
| raf | 100 | 100 | 100 | 0 | 0 | 0 | 0 |
| rw2 | 100 | 100 | 100 | 0 | 0 | 0 | 0 |
| srw | 100 | 100 | 100 | 0 | 0 | 0 | 0 |
| tiff | 100 | 100 | 100 | 0 | 0 | 0 | 0 |
| webp | 100 | 100 | 100 | 0 | 0 | 0 | 0 |

Supplementary replays overlap with the main corpus. Counts are kept separate.

* The Linux AMD64 comparison used both native builds on the same 200 JPEG, 100 PNG and 100 WebP files from the compatibility corpus. The output dimensions and 64-bit pixel fingerprints matched on all 400 full images and their 256-pixel thumbnails. Two damaged files (lines 1223 and 1480) used the production partial-image path in both versions. The same checks also matched for all 36 public HEIC, AVIF and JPEG XL inputs listed in the [stage 26 comparison](STAGE_26.md). The inputs were verified against their SHA-256 digests.
* A [dedicated run](../tools/stage42_replay.cpp) of the final build used the same 187 HEIC, 100 AVIF and 100 PNG inputs as stage 43. Against saved 1.3.8 measurements, geometry and BGRA fingerprints matched for 1,910 stream thumbnails (382 inputs at five sizes) and all 379 successful direct decodes on Linux AMD64. The direct path excludes two HEIC base images and one partial PNG. The broader viewer replay above covers these fallback paths. Five HEIC cases remained unreadable.
* The 1,002-file Internet set matched the expected first-image and thumbnail results at all five sizes. There were 979 readable files, including partial and poster results, and 23 expected rejections.
* The 273-file set matched 257 readable cases and 16 known rejections.
* WebP animation set — 300 successful cases with 17,403 frames.
* YouTube certification WebP set — 13 successful cases with 337 frames.

A separate 1.3.8 versus 1.3.9 playback comparison matched all 300 animated WebP streams. SHA-256 covered image data, dimensions, frame timing and playback state, including three passes for a total of 52,209 displayed frames.

The native media test verified the 28 pinned display, animation and thumbnail results. The broad compatibility and supplemental replays used [69742e6](https://github.com/matedwq/Classic-Photo-Viewer-UI/commit/69742e6). The remaining change to production code in 7a38625 only affected FLIF. FLIF tests and the full build matrix ran on the final code.

### Unchanged rejections by manifest line

The table identifies the exact inputs for which both display and thumbnail generation failed. The reason is the first-image decoder's diagnostic after applying the [expected outcome updates](../tests/compatibility_updates.json). The input set includes intentionally malformed streams such as the HEIC bit-flip case and six JPEG XL files labelled partial. A rejection alone does not establish whether the file is invalid.

| Line | Group | Input | Bytes | Decoder result |
| ---: | --- | --- | ---: | --- |
| [L1576](../tests/compatibility_corpus.jsonl#L1576) | APNG | syntax_num_frames_zero.png | 65 | invalid or unsupported PNG |
| [L1636](../tests/compatibility_corpus.jsonl#L1636) | GIF | bug00005_0.gif | 7,332 | invalid or unsupported GIF |
| [L1659](../tests/compatibility_corpus.jsonl#L1659) | GIF | php_bug_75571.gif | 1,731 | invalid or unsupported GIF |
| [L1683](../tests/compatibility_corpus.jsonl#L1683) | GIF | issue2012_drona1.gif | 10,508 | invalid or unsupported GIF |
| [L1876](../tests/compatibility_corpus.jsonl#L1876) | HEIC | pclr_zero_columns.heic | 3,173 | HEIF extent range/budget |
| [L1921](../tests/compatibility_corpus.jsonl#L1921) | HEIC | NegativeArraySizeException.HeifReader.processBoxes.heif | 41,389 | BMFF box size |
| [L1922](../tests/compatibility_corpus.jsonl#L1922) | HEIC | NegativeArraySizeException.ItemInfoBox.init.heif | 41,389 | HEIF infe size |
| [L1923](../tests/compatibility_corpus.jsonl#L1923) | HEIC | NullPointerException.HeifPictureHandler.processBox.heif | 41,389 | HEIF unknown/duplicate location |
| [L1973](../tests/compatibility_corpus.jsonl#L1973) | HEIC | bitflip_c002.heic | 111,897 | CTU 13,9: HEVC coefficient remainder range |
| [L2074](../tests/compatibility_corpus.jsonl#L2074) | JXL | smoothing-444-owner-partial.jxl | 112 | Invalid JPEG XL directory index |
| [L2078](../tests/compatibility_corpus.jsonl#L2078) | JXL | ac-matrices-custom-partial.jxl | 270 | JPEG XL image size limit |
| [L2089](../tests/compatibility_corpus.jsonl#L2089) | JXL | progressive-lz-owner-partial.jxl | 94 | Incomplete JPEG XL prefix tree |
| [L2098](../tests/compatibility_corpus.jsonl#L2098) | JXL | patches_ec_upsampling_dim_shift.jxl | 49 | JPEG XL converted reference |
| [L2099](../tests/compatibility_corpus.jsonl#L2099) | JXL | modular_xyb_8_owner.jxl | 176 | Invalid JPEG XL split |
| [L2115](../tests/compatibility_corpus.jsonl#L2115) | JXL | upsample4-custom-33x5-owner-partial.jxl | 141 | JPEG XL oversubscribed lengths |
| [L2131](../tests/compatibility_corpus.jsonl#L2131) | JXL | upsample8-custom-33x5-owner-partial.jxl | 451 | JPEG XL oversubscribed lengths |
| [L2147](../tests/compatibility_corpus.jsonl#L2147) | JXL | splines-duplicate-fragment.jxl | 162 | Invalid JPEG XL brand |
| [L2163](../tests/compatibility_corpus.jsonl#L2163) | JXL | subsampled-qf-owner-partial.jxl | 74 | Invalid JPEG XL directory index |

## Throughput on the native runners

Both versions were built with the same toolchain and run on the same host for each row. The reference is the shared 1.3.8 ports tree at [353ffea](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/353ffea255aa2dda25a14ef35e62e7755a6bc0d82b4339d1ce3fe1ae94793c71). CPV-2 Standard, Auto viewer scheduling and Auto SIMD ran in the order 1.3.8, 1.3.9, 1.3.9, 1.3.8. The table shows the two-run arithmetic mean for each score. Each case uses five internal samples. One further scalar run of 1.3.9 checked the same pinned streams and decoded pixels. Generation is excluded from the scores.

Higher scores are better. Absolute values depend on available cores, host scheduling and contention. Compare versions within each row. Small differences can be noise.

| Platform | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 20178.52 → 20743.12 (+2.8%) | 25120.19 → 25657.32 (+2.1%) | 87312.71 → 86969.10 (-0.4%) | 23879.24 → 24454.16 (+2.4%) |
| Windows ARM64 | 18186.11 → 18037.84 (-0.8%) | 21088.43 → 20739.44 (-1.7%) | 84440.37 → 84021.52 (-0.5%) | 21520.41 → 21333.54 (-0.9%) |
| macOS Apple silicon (arm64) | 22343.17 → 23977.60 (+7.3%) | 29989.65 → 30616.90 (+2.1%) | 107619.84 → 119854.70 (+11.4%) | 26915.22 → 28846.20 (+7.2%) |

## Variation between runs

CPV-2 scores are points. Each cell below is the population standard deviation divided by the mean of the two runs for that version. Two runs provide a check on variability, without establishing statistical significance. Signed changes in the throughput table include slower cases.

| Platform | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 2.10% → 0.42% | 1.90% → 0.62% | 1.42% → 0.74% | 2.01% → 0.20% |
| Windows ARM64 | 0.03% → 0.55% | 0.53% → 0.22% | 0.51% → 0.62% | 0.13% → 0.36% |
| macOS Apple silicon (arm64) | 2.55% → 4.78% | 7.52% → 9.75% | 3.48% → 14.58% | 1.63% → 6.26% |

## Targeted decoder timings

Times in milliseconds, 1.3.8 → 1.3.9. Lower times are better. The [targeted run](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/353ffea255aa2dda25a14ef35e62e7755a6bc0d82b4339d1ce3fe1ae94793c71/tests/stage33_focus.cpp) used unchanged CPV-2 inputs in memory. PNG and 8-bit HEIC use 12 MP sources. Each animation has 12 frames at 800 × 600 for GIF and 1,920 × 1,080 for WebP and APNG. Each entry is the average of two nine-sample medians in baseline, candidate, candidate, baseline order. Each process warmed the decoder first and compared the pixel fingerprint of every measured result with its warm-up. The four fingerprints also had to match between processes for each case on each platform. Image generation, verification and display are outside the timed intervals. The animation tests time decoding and compositing. They exclude playback delays.

| Platform | PNG 256 px | HEIC 256 px | GIF | Animated WebP | APNG |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 46.11 → 44.09 (-4.4%) | 113.24 → 112.85 (-0.3%) | 2.58 → 2.54 (-1.3%) | 28.08 → 27.69 (-1.4%) | 26.27 → 26.24 (-0.1%) |
| Windows ARM64 | 56.87 → 56.85 (-0.0%) | 177.50 → 176.59 (-0.5%) | 3.26 → 3.20 (-1.8%) | 27.95 → 28.03 (+0.3%) | 25.53 → 25.53 (-0.0%) |
| macOS arm64 | 55.44 → 53.64 (-3.2%) | 89.71 → 92.02 (+2.6%) | 2.58 → 2.41 (-6.3%) | 10.55 → 14.63 (+38.7%) | 26.81 → 22.95 (-14.4%) |

## Large streaming thumbnails

Elapsed time in milliseconds for a single native 256-pixel thumbnail of generated 24-bit BMP data, 1.3.8 → 1.3.9. The reader generated constant scanlines in memory. These tests exercise the complete reduction, check every output byte and enforce a 512 KiB limit per read. They exclude physical disk latency. The single timing pair is indicative only.

| Platform | 100 MP | 200 MP | 500 MP | 1,000 MP |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 33.05 → 34.60 (+4.7%) | 41.68 → 43.30 (+3.9%) | 72.43 → 69.23 (-4.4%) | 140.33 → 138.34 (-1.4%) |
| Windows ARM64 | 63.28 → 65.92 (+4.2%) | 77.39 → 77.98 (+0.8%) | 112.57 → 112.47 (-0.1%) | 225.48 → 225.24 (-0.1%) |
| macOS arm64 | 35.94 → 56.46 (+57.1%) | 44.27 → 62.43 (+41.0%) | 78.82 → 98.51 (+25.0%) | 155.29 → 196.69 (+26.7%) |

## Startup and long sessions

Startup uses the actual executables with the same generated 1920×1080 24-bit BMP. The first pair is listed separately. Ten subsequent launches per version alternate in balanced pairs. The file system cache was not flushed. These are process-level measurements on hosted machines, without a physical cold boot. Windows measures process creation to publication of the image title, sampled by polling. macOS times the built-in AppKit self-test through exit, including image and thumbnail preparation, zoom, display and opening the benchmark UI. Compare versions within one system only. With ten warmed measurements, nearest-rank p95 is the slowest launch.

| Platform | First 1.3.8 → 1.3.9 (ms) | Warm median (ms) | Warm p95 (ms) |
| --- | ---: | ---: | ---: |
| Windows AMD64 | 57.77 → 47.27 | 52.93 → 52.24 | 57.22 → 64.08 |
| Windows ARM64 | 61.61 → 50.98 | 50.10 → 51.91 | 53.50 → 53.23 |
| macOS arm64 | 610.59 → 329.88 | 424.50 → 309.01 | 662.99 → 531.08 |

The native 1.3.9 test process repeatedly decodes a 640×360 BMP and generates a thumbnail at one of five sizes (96, 128, 256, 512, 1024). It checks every full frame and every thumbnail byte against the first cycle of that size. Windows reports peak working set and macOS reports peak RSS. These are process high-water marks during this workload. The test does not cover every possible long-running UI or codec session.

| Platform | 100 cycles (MiB) | 500 cycles | 1,000 cycles | Total (ms) |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7.86 | 7.91 | 7.91 | 630.252 |
| Windows ARM64 | 9.38 | 9.43 | 9.43 | 620.152 |
| macOS arm64 | 6.31 | 6.31 | 6.31 | 300.06 |

## Binary sizes

KiB, 1.3.8 → 1.3.9. The extension column measures the Explorer DLL or the executable in the Quick Look extension. macOS uses the system package mechanism.

| Platform | Viewer | Extension | Installer | Uninstaller |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 6932.0 → 6981.5 | 4770.5 → 4820.5 | 13177.5 → 13277.0 | 459.5 → 459.5 |
| Windows ARM64 | 6479.5 → 6522.5 | 4334.5 → 4377.5 | 12275.5 → 12361.5 | 459.5 → 459.5 |
| macOS arm64 | 6087.7 → 6178.4 | 5489.2 → 5547.8 | 5823.9 → 5885.9 | — |

## Animation and thumbnail rendering

Times in microseconds, 1.3.8 → 1.3.9. Lower is better. Both versions ran the same [timing code](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/353ffea255aa2dda25a14ef35e62e7755a6bc0d82b4339d1ce3fe1ae94793c71/tests/stage28_render.cpp) on the same host in old, new, new, old order. Each entry averages two process medians after a warm-up. Every displayed pixel contributed to the verification hash outside the timed intervals. Sequence fingerprints agreed across the four runs on each system. These tests exclude file I/O, entropy decoding, display uploads, scheduling and monitor refresh.

### Changing frames

Each process advanced 32 frames and recorded the last 31 execution times. APNG used three different 1280 × 720 full-size SOURCE frames with PREVIOUS disposal and loop resets. The Lottie solid layer changed position on a 512 × 512 canvas. SVG translated 16 quadratic paths on the same canvas size. Direct APNG presentation reuses the existing pixel buffers. Sub-microsecond results primarily reflect control flow and timer resolution. Where the measured time rounded to zero the percentage is omitted.

| Platform | APNG playback | Lottie motion | SVG motion |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 0.000 → 0.000 (timer limit) | 285.550 → 184.800 (-35.28%) | 652.400 → 692.250 (+6.11%) |
| Windows ARM64 | 0.050 → 0.100 (+100.000%) | 227.200 → 56.500 (-75.13%) | 764.400 → 765.700 (+0.17%) |
| macOS Apple silicon (arm64) | 0.500 → 0.521 (+4.20%) | 146.312 → 78.209 (-46.55%) | 549.083 → 527.083 (-4.01%) |

### Canvas, holds and thumbnails

The six historical cases use nine measured samples per process. The APNG canvas test copies into an independent canvas, even when the source is full-size. GIF uses an opaque palette frame. WebP overlays a mixed-alpha patch on a base frame. Lottie and SVG advance the clock through fixed positions. These hold times illustrate avoided work and do not predict continuous motion. The SVG thumbnail case parses and renders a fresh 128-pixel image.

| Platform | GIF | APNG canvas | WebP | Lottie hold | SVG hold | SVG thumbnail |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 191.100 → 193.400 (+1.20%) | 95.900 → 95.200 (-0.73%) | 267.600 → 260.250 (-2.75%) | 0.050 → 0.000 (timer limit) | 0.000 → 0.000 (timer limit) | 124.500 → 133.450 (+7.19%) |
| Windows ARM64 | 332.750 → 331.000 (-0.53%) | 115.200 → 111.300 (-3.39%) | 420.400 → 421.850 (+0.34%) | 0.100 → 0.100 (+0.00%) | 0.100 → 0.050 (-50.00%) | 219.150 → 223.300 (+1.89%) |
| macOS Apple silicon (arm64) | 326.959 → 317.354 (-2.94%) | 119.625 → 99.604 (-16.74%) | 313.584 → 323.979 (+3.32%) | 0.333 → 0.500 (+50.15%) | 0.188 → 0.188 (+0.27%) | 202.792 → 109.812 (-45.85%) |

### Opaque thumbnail reduction

The 12 MP cases reduce 4,000 × 3,000 rows to 256 × 192 using the shell area filter. The timing includes accumulator setup and filtering of padded BGR and BGRX rows. It excludes decoding and IO. Lower times in microseconds are better.

| Platform | BGR | BGRX |
| --- | ---: | ---: |
| Windows x64 (AMD64) | 4219.700 → 4026.450 (-4.58%) | 4917.950 → 5146.900 (+4.66%) |
| Windows ARM64 | 3943.650 → 3945.500 (+0.05%) | 4080.050 → 3966.500 (-2.78%) |
| macOS Apple silicon (arm64) | 1926.771 → 1863.938 (-3.26%) | 2157.479 → 2079.813 (-3.60%) |

## Apple silicon GIF display preparation

The native 12-frame, 800 × 600 GIF in CPV-2 was decoded before timing. Each process measured sixteen loops after a warm-up and retained all twelve original images for the lifetime check. The timer includes advancement and creation of the Core Graphics image for each frame. It excludes entropy decoding, drawing to a window, delays and the pixel check. The final column gives the ratio of mean loop medians. All times are milliseconds for a complete loop.

| Order | 1.3.8 | 1.3.9 | Time change |
| --- | ---: | ---: | ---: |
| 1.3.8 first | 1.6103 | 1.4217 | -11.7% |
| 1.3.9 first | 1.4220 | 1.5361 | +8.0% |
| Both orders | 1.5162 | 1.4789 | -2.5% |

## Per-case results


### Windows x64 (AMD64)

[Actions run 52067787662](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52067787662) · AMD EPYC 9V45 96-Core Processor · 4 logical processors · 16378 MiB · SSE2 SSSE3 SSE4.1 AVX2 FMA3 BMI2 AVX-512

Individual Overall scores in execution order were 23399.3, 24404.6, 24503.7, 24359.2.
Peak working set in MiB for the entire benchmark in that order was 584.3, 584.0, 584.0, 583.9. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.3.8 | Median 1.3.9 | Time change | p95 1.3.8 | p95 1.3.9 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 44.33 | 43.79 | -1.2% | 50.67 | 46.50 |
| JPEG 24 MP progressive | 145.88 | 144.77 | -0.8% | 148.22 | 169.10 |
| JPEG 48 MP baseline | 132.49 | 124.04 | -6.4% | 152.88 | 136.71 |
| PNG 4 MP RGB | 9.06 | 9.32 | +2.8% | 9.58 | 9.66 |
| PNG 12 MP RGBA | 50.09 | 49.93 | -0.3% | 51.44 | 53.50 |
| WebP 4 MP lossless | 5.10 | 5.12 | +0.4% | 5.42 | 5.27 |
| WebP 12 MP lossy | 135.32 | 134.28 | -0.8% | 136.39 | 139.43 |
| HEIC 12 MP 8-bit | 108.74 | 96.38 | -11.4% | 109.79 | 101.40 |
| HEIC 48 MP 10-bit | 498.41 | 449.63 | -9.8% | 508.98 | 463.79 |
| AVIF 4 MP 8-bit | 163.59 | 161.68 | -1.2% | 170.62 | 163.46 |
| AVIF 12 MP 10-bit | 545.77 | 540.85 | -0.9% | 560.39 | 555.14 |
| JPEG XL 12 MP lossy | 143.13 | 141.75 | -1.0% | 146.91 | 143.84 |
| JPEG XL 24 MP lossless | 482.70 | 480.74 | -0.4% | 491.54 | 487.33 |
| BMP 12 MP | 6.20 | 6.12 | -1.4% | 6.45 | 7.17 |
| BMP 48 MP | 24.44 | 24.01 | -1.8% | 26.03 | 25.46 |
| JPEG 256 px | 15.24 | 15.29 | +0.4% | 15.35 | 15.37 |
| PNG 256 px | 43.59 | 44.09 | +1.1% | 44.29 | 45.24 |
| WebP 256 px | 139.64 | 139.93 | +0.2% | 150.20 | 141.24 |
| HEIC 256 px | 102.72 | 106.62 | +3.8% | 107.91 | 108.12 |
| AVIF 256 px | 166.02 | 161.44 | -2.8% | 193.16 | 167.37 |
| JPEG XL 256 px | 147.42 | 146.99 | -0.3% | 153.75 | 151.82 |
| GIF 256 px | 1.09 | 1.11 | +2.2% | 1.20 | 1.23 |
| Animated WebP 256 px | 9.58 | 7.90 | -17.5% | 10.57 | 8.08 |
| APNG 256 px | 6.17 | 6.03 | -2.2% | 6.38 | 6.11 |
| BMP 256 px | 6.80 | 6.44 | -5.2% | 6.88 | 6.56 |
| GIF 800 x 600 | 2.27 | 2.47 | +8.6% | 2.40 | 2.59 |
| Animated WebP 1080p | 30.33 | 28.87 | -4.8% | 31.13 | 31.02 |
| APNG 1080p | 26.60 | 25.98 | -2.3% | 27.56 | 26.61 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 34.602 ms
200 MP, 600004112 bytes, peak read 480000, 256px 43.2967 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 138.345 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 69.2338 ms
Large raster tests passed
```

### Windows ARM64

[Actions run 52067787662](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52067787662) · Cobalt 100 · 4 logical processors · 16374 MiB · NEON

Individual Overall scores in execution order were 21547.5, 21409.8, 21257.3, 21493.3.
Peak working set in MiB for the entire benchmark in that order was 589.2, 589.1, 589.2, 588.8. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.3.8 | Median 1.3.9 | Time change | p95 1.3.8 | p95 1.3.9 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 62.81 | 62.96 | +0.2% | 63.27 | 63.37 |
| JPEG 24 MP progressive | 154.52 | 154.63 | +0.1% | 155.98 | 164.31 |
| JPEG 48 MP baseline | 119.11 | 119.96 | +0.7% | 120.56 | 122.63 |
| PNG 4 MP RGB | 8.51 | 8.56 | +0.6% | 8.53 | 8.60 |
| PNG 12 MP RGBA | 58.76 | 59.28 | +0.9% | 59.14 | 59.71 |
| WebP 4 MP lossless | 5.64 | 5.63 | -0.2% | 5.66 | 5.66 |
| WebP 12 MP lossy | 122.87 | 123.01 | +0.1% | 123.91 | 123.59 |
| HEIC 12 MP 8-bit | 152.05 | 152.26 | +0.1% | 153.02 | 154.00 |
| HEIC 48 MP 10-bit | 550.38 | 556.23 | +1.1% | 551.67 | 559.78 |
| AVIF 4 MP 8-bit | 201.02 | 202.45 | +0.7% | 202.11 | 203.03 |
| AVIF 12 MP 10-bit | 649.87 | 656.02 | +0.9% | 660.87 | 656.89 |
| JPEG XL 12 MP lossy | 174.71 | 176.00 | +0.7% | 175.57 | 177.23 |
| JPEG XL 24 MP lossless | 446.84 | 449.86 | +0.7% | 454.15 | 461.11 |
| BMP 12 MP | 6.13 | 6.54 | +6.8% | 6.31 | 6.72 |
| BMP 48 MP | 24.91 | 26.07 | +4.7% | 26.23 | 26.63 |
| JPEG 256 px | 20.84 | 20.90 | +0.3% | 20.89 | 20.95 |
| PNG 256 px | 56.22 | 56.41 | +0.3% | 56.33 | 56.51 |
| WebP 256 px | 127.72 | 127.33 | -0.3% | 132.94 | 129.19 |
| HEIC 256 px | 174.75 | 176.65 | +1.1% | 175.07 | 177.28 |
| AVIF 256 px | 205.05 | 206.93 | +0.9% | 205.50 | 207.44 |
| JPEG XL 256 px | 178.06 | 178.83 | +0.4% | 180.61 | 179.90 |
| GIF 256 px | 0.94 | 0.98 | +4.0% | 0.99 | 1.06 |
| Animated WebP 256 px | 11.52 | 11.57 | +0.4% | 11.64 | 11.64 |
| APNG 256 px | 7.24 | 7.43 | +2.7% | 7.32 | 7.60 |
| BMP 256 px | 7.67 | 8.23 | +7.3% | 7.81 | 8.44 |
| GIF 800 x 600 | 2.89 | 2.96 | +2.3% | 2.93 | 3.03 |
| Animated WebP 1080p | 27.66 | 27.31 | -1.3% | 27.77 | 27.57 |
| APNG 1080p | 25.32 | 25.43 | +0.4% | 25.47 | 25.49 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 65.9223 ms
200 MP, 600004112 bytes, peak read 480000, 256px 77.9835 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 225.238 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 112.474 ms
Large raster tests passed
```

### macOS Apple silicon (arm64)

[Actions run 52067787660](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52067787660) · Apple M1 (Virtual) · 3 logical processors · 7168 MiB · NEON

Individual Overall scores in execution order were 26475.3, 30652.5, 27039.9, 27355.1.
Peak working set in MiB for the entire benchmark in that order was 1088.8, 1097.2, 1099.1, 1097.6. This includes the generated in-memory suite.

Lower times are better. Each column is the average of the corresponding reported timing from the two runs, in milliseconds.

| Case | Median 1.3.8 | Median 1.3.9 | Time change | p95 1.3.8 | p95 1.3.9 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 55.11 | 55.23 | +0.2% | 64.08 | 93.64 |
| JPEG 24 MP progressive | 142.03 | 133.12 | -6.3% | 153.44 | 157.41 |
| JPEG 48 MP baseline | 118.33 | 109.05 | -7.8% | 133.48 | 133.68 |
| PNG 4 MP RGB | 7.79 | 7.35 | -5.7% | 10.01 | 9.41 |
| PNG 12 MP RGBA | 69.37 | 66.66 | -3.9% | 73.73 | 70.41 |
| WebP 4 MP lossless | 2.03 | 1.80 | -11.6% | 3.50 | 2.35 |
| WebP 12 MP lossy | 105.29 | 102.86 | -2.3% | 115.06 | 108.66 |
| HEIC 12 MP 8-bit | 121.80 | 107.26 | -11.9% | 148.68 | 138.07 |
| HEIC 48 MP 10-bit | 427.55 | 453.26 | +6.0% | 464.61 | 501.53 |
| AVIF 4 MP 8-bit | 151.20 | 132.73 | -12.2% | 175.90 | 166.55 |
| AVIF 12 MP 10-bit | 479.71 | 408.19 | -14.9% | 487.20 | 416.85 |
| JPEG XL 12 MP lossy | 125.24 | 110.13 | -12.1% | 130.45 | 125.50 |
| JPEG XL 24 MP lossless | 612.10 | 413.08 | -32.5% | 668.94 | 510.86 |
| BMP 12 MP | 3.81 | 3.99 | +4.6% | 4.23 | 4.22 |
| BMP 48 MP | 12.80 | 13.04 | +1.9% | 14.34 | 14.39 |
| JPEG 256 px | 20.64 | 18.66 | -9.6% | 26.82 | 22.48 |
| PNG 256 px | 57.99 | 60.00 | +3.5% | 64.61 | 76.51 |
| WebP 256 px | 95.67 | 99.19 | +3.7% | 106.07 | 136.45 |
| HEIC 256 px | 102.92 | 98.57 | -4.2% | 105.57 | 104.79 |
| AVIF 256 px | 147.71 | 130.41 | -11.7% | 169.70 | 166.85 |
| JPEG XL 256 px | 127.48 | 128.55 | +0.8% | 168.42 | 140.66 |
| GIF 256 px | 1.07 | 0.90 | -16.0% | 1.10 | 1.17 |
| Animated WebP 256 px | 3.40 | 4.57 | +34.6% | 4.48 | 5.96 |
| APNG 256 px | 5.46 | 6.08 | +11.3% | 8.23 | 7.12 |
| BMP 256 px | 4.42 | 3.54 | -19.8% | 5.43 | 4.44 |
| GIF 800 x 600 | 3.11 | 2.47 | -20.5% | 4.99 | 3.66 |
| Animated WebP 1080p | 12.49 | 11.40 | -8.7% | 15.60 | 19.27 |
| APNG 1080p | 25.76 | 26.96 | +4.7% | 65.35 | 46.99 |

Synthetic sequential 256 px thumbnail measurements with a generated 24-bit source, excluding disk I/O, follow. Peak read measures a single input transfer.

```text
100 MP, 300004112 bytes, peak read 510000, 256px 56.4561 ms
200 MP, 600004112 bytes, peak read 480000, 256px 62.4261 ms
1000 MP, 3000004112 bytes, peak read 450000, 256px 196.692 ms
500 MP, 1500004112 bytes, peak read 450000, 256px 98.5083 ms
Large raster tests passed
```

## CPV-2 repeat on Apple silicon

The [same Apple silicon runner](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52067787660) used the opposite order with the same reference and release code. Its CPU was Apple M1 (Virtual) with 3 logical processors. Individual Overall scores in 1.3.9, 1.3.8, 1.3.8, 1.3.9 order were 33367.3, 32655.1, 31707.8, 32798.6. The two hosted measurements do not isolate the effects of CPU scheduling or memory pressure.

| System | Photo | Thumbnail | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| macOS arm64 (reverse order) | 27233.90 → 27517.00 (+1.0%) | 33366.43 → 36852.83 (+10.4%) | 120591.51 → 129658.42 (+7.5%) | 32181.47 → 33082.92 (+2.8%) |

| Case | Median 1.3.8 | Median 1.3.9 | Time change | p95 1.3.8 | p95 1.3.9 |
| --- | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 48.96 | 45.02 | -8.1% | 56.47 | 49.14 |
| JPEG 24 MP progressive | 123.29 | 116.79 | -5.3% | 128.88 | 139.04 |
| JPEG 48 MP baseline | 89.60 | 99.03 | +10.5% | 100.72 | 121.97 |
| PNG 4 MP RGB | 5.85 | 6.62 | +13.0% | 6.03 | 8.05 |
| PNG 12 MP RGBA | 59.69 | 63.30 | +6.1% | 65.30 | 74.49 |
| WebP 4 MP lossless | 1.66 | 1.63 | -2.2% | 1.85 | 1.78 |
| WebP 12 MP lossy | 93.29 | 89.61 | -3.9% | 95.23 | 91.88 |
| HEIC 12 MP 8-bit | 94.13 | 90.50 | -3.9% | 102.22 | 98.76 |
| HEIC 48 MP 10-bit | 348.92 | 338.19 | -3.1% | 367.98 | 361.39 |
| AVIF 4 MP 8-bit | 121.64 | 105.45 | -13.3% | 154.49 | 111.60 |
| AVIF 12 MP 10-bit | 373.85 | 377.63 | +1.0% | 405.01 | 402.58 |
| JPEG XL 12 MP lossy | 106.38 | 103.59 | -2.6% | 109.79 | 109.87 |
| JPEG XL 24 MP lossless | 408.57 | 422.23 | +3.3% | 426.56 | 441.70 |
| BMP 12 MP | 3.29 | 3.07 | -6.8% | 3.88 | 3.60 |
| BMP 48 MP | 13.96 | 11.93 | -14.5% | 14.87 | 13.29 |
| JPEG 256 px | 19.68 | 16.98 | -13.7% | 21.24 | 17.69 |
| PNG 256 px | 56.23 | 49.95 | -11.2% | 59.80 | 51.80 |
| WebP 256 px | 96.20 | 80.46 | -16.4% | 101.02 | 89.92 |
| HEIC 256 px | 93.01 | 80.75 | -13.2% | 97.08 | 91.68 |
| AVIF 256 px | 115.46 | 108.77 | -5.8% | 121.35 | 111.72 |
| JPEG XL 256 px | 109.51 | 104.99 | -4.1% | 119.41 | 111.50 |
| GIF 256 px | 0.81 | 0.63 | -22.2% | 0.99 | 0.65 |
| Animated WebP 256 px | 3.67 | 3.49 | -4.9% | 4.80 | 3.57 |
| APNG 256 px | 5.49 | 4.58 | -16.5% | 6.07 | 4.87 |
| BMP 256 px | 3.01 | 3.47 | +15.0% | 3.98 | 3.58 |
| GIF 800 x 600 | 2.28 | 2.30 | +0.9% | 2.41 | 2.44 |
| Animated WebP 1080p | 12.87 | 10.78 | -16.2% | 14.25 | 11.66 |
| APNG 1080p | 25.84 | 22.56 | -12.7% | 27.97 | 28.29 |

## Apple silicon with per-file interleaving

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52067787660) on the Apple silicon qualification machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 1.3.8, 1.3.9, 1.3.9, 1.3.8 order for each input separately, with a fresh process per case and version. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). Repeated opens of eligible stills use the viewer cache. The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 1.3.8 sum (ms) | 1.3.9 sum (ms) | Change in sum | Geometric change |
| --- | ---: | ---: | ---: | ---: | ---: |
| Repeated photo open | 15 | 1213.15 | 1213.82 | +0.1% | +4.9% |
| 96 px | 10 | 499.47 | 485.03 | -2.9% | +0.3% |
| 128 px | 10 | 497.25 | 479.65 | -3.5% | -0.4% |
| 256 px | 10 | 496.17 | 483.97 | -2.5% | -2.8% |
| 512 px | 10 | 534.26 | 518.12 | -3.0% | -3.2% |
| 1024 px | 10 | 563.06 | 569.05 | +1.1% | -0.3% |
| All thumbnails | 50 | 2590.21 | 2535.83 | -2.1% | -1.3% |

Maximum individual process peak RSS in execution order (MiB) was 381.7, 381.7, 381.7, 383.0. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 1.3.8 → 1.3.9 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 0.34 → 0.40 | 19.41 → 23.11 | 18.10 → 20.83 | 19.11 → 18.17 | 28.52 → 28.27 | 46.84 → 52.98 |
| JPEG 24 MP progressive | 119.84 → 125.92 | — | — | — | — | — |
| JPEG 48 MP baseline | 82.34 → 80.66 | — | — | — | — | — |
| PNG 4 MP RGB | 0.07 → 0.08 | — | — | — | — | — |
| PNG 12 MP RGBA | 0.46 → 0.60 | 49.21 → 54.06 | 47.16 → 52.88 | 53.17 → 54.82 | 47.76 → 53.63 | 52.12 → 50.60 |
| WebP 4 MP lossless | 0.15 → 0.15 | — | — | — | — | — |
| WebP 12 MP lossy | 0.20 → 0.14 | 78.48 → 76.08 | 75.50 → 76.59 | 78.36 → 71.88 | 84.53 → 74.53 | 91.36 → 82.84 |
| HEIC 12 MP 8-bit | 0.12 → 0.13 | 94.24 → 96.26 | 114.81 → 93.71 | 94.17 → 101.38 | 110.66 → 98.93 | 106.82 → 122.11 |
| HEIC 48 MP 10-bit | 495.99 → 469.46 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 0.08 → 0.10 | 130.21 → 126.63 | 125.29 → 123.14 | 137.50 → 124.31 | 138.53 → 141.42 | 130.71 → 122.95 |
| AVIF 12 MP 10-bit | 0.15 → 0.14 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 0.11 → 0.16 | 114.25 → 95.11 | 101.98 → 98.15 | 98.13 → 98.28 | 105.85 → 103.34 | 107.16 → 109.88 |
| JPEG XL 24 MP lossless | 451.59 → 479.02 | — | — | — | — | — |
| GIF 800 x 600 | — | 0.38 → 0.37 | 0.39 → 0.38 | 0.55 → 0.52 | 0.91 → 0.79 | 0.30 → 0.28 |
| Animated WebP 1080p | — | 4.30 → 4.39 | 4.26 → 4.42 | 4.67 → 4.58 | 5.58 → 5.35 | 6.96 → 6.60 |
| APNG 1080p | — | 4.68 → 4.85 | 4.91 → 4.89 | 4.89 → 5.00 | 6.18 → 6.07 | 7.39 → 7.36 |
| BMP 12 MP | 11.67 → 11.92 | 4.31 → 4.18 | 4.86 → 4.66 | 5.62 → 5.04 | 5.72 → 5.78 | 13.40 → 13.45 |
| BMP 48 MP | 50.04 → 44.95 | — | — | — | — | — |

The five thumbnail sizes use the same files for both versions. Timing depends on host load.

## Apple silicon with per-file interleaving in reverse order

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52067787660) on the Apple silicon qualification machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 1.3.9, 1.3.8, 1.3.8, 1.3.9 order for each input separately, with a fresh process per case and version. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). Repeated opens of eligible stills use the viewer cache. The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 1.3.8 sum (ms) | 1.3.9 sum (ms) | Change in sum | Geometric change |
| --- | ---: | ---: | ---: | ---: | ---: |
| Repeated photo open | 15 | 1210.03 | 1161.94 | -4.0% | +12.4% |
| 96 px | 10 | 542.80 | 555.96 | +2.4% | -3.2% |
| 128 px | 10 | 547.40 | 568.63 | +3.9% | +2.2% |
| 256 px | 10 | 562.06 | 557.69 | -0.8% | +2.1% |
| 512 px | 10 | 559.59 | 603.44 | +7.8% | +7.0% |
| 1024 px | 10 | 646.73 | 653.83 | +1.1% | +6.4% |
| All thumbnails | 50 | 2858.58 | 2939.56 | +2.8% | +2.8% |

Maximum individual process peak RSS in execution order (MiB) was 381.7, 383.1, 381.7, 383.1. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 1.3.8 → 1.3.9 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 0.51 → 0.40 | 24.09 → 26.94 | 20.78 → 24.81 | 22.94 → 25.86 | 38.11 → 45.87 | 69.52 → 75.48 |
| JPEG 24 MP progressive | 160.54 → 186.40 | — | — | — | — | — |
| JPEG 48 MP baseline | 154.14 → 146.13 | — | — | — | — | — |
| PNG 4 MP RGB | 0.07 → 0.13 | — | — | — | — | — |
| PNG 12 MP RGBA | 0.58 → 0.70 | 71.53 → 76.67 | 88.19 → 76.18 | 80.22 → 77.04 | 88.47 → 78.02 | 82.02 → 76.64 |
| WebP 4 MP lossless | 0.14 → 0.18 | — | — | — | — | — |
| WebP 12 MP lossy | 0.21 → 0.21 | 90.07 → 106.90 | 86.48 → 112.66 | 94.76 → 104.43 | 97.38 → 107.40 | 103.34 → 119.90 |
| HEIC 12 MP 8-bit | 0.06 → 0.12 | 104.95 → 98.36 | 94.99 → 100.64 | 112.76 → 94.59 | 97.96 → 116.11 | 110.77 → 111.27 |
| HEIC 48 MP 10-bit | 361.20 → 334.51 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 0.06 → 0.10 | 129.22 → 124.94 | 129.13 → 128.47 | 122.44 → 127.38 | 109.34 → 127.11 | 127.55 → 124.34 |
| AVIF 12 MP 10-bit | 0.15 → 0.15 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 0.13 → 0.11 | 105.18 → 105.81 | 109.29 → 107.94 | 110.31 → 108.51 | 106.41 → 106.71 | 115.52 → 108.46 |
| JPEG XL 24 MP lossless | 450.34 → 416.72 | — | — | — | — | — |
| GIF 800 x 600 | — | 0.75 → 0.52 | 0.82 → 0.81 | 1.49 → 1.39 | 1.91 → 2.35 | 0.34 → 0.61 |
| Animated WebP 1080p | — | 5.21 → 4.85 | 4.99 → 4.99 | 4.62 → 5.40 | 6.09 → 6.59 | 8.42 → 7.15 |
| APNG 1080p | — | 5.64 → 5.57 | 5.66 → 5.32 | 5.51 → 6.11 | 6.45 → 6.55 | 7.83 → 8.92 |
| BMP 12 MP | 13.28 → 13.44 | 6.17 → 5.41 | 7.07 → 6.82 | 7.02 → 6.98 | 7.46 → 6.73 | 21.43 → 21.05 |
| BMP 48 MP | 68.62 → 62.64 | — | — | — | — | — |

This run used the final code on the Apple silicon qualification runner. Individual timings depend on host load.

## Second Apple silicon host • macOS 15

The [macOS 15 build](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52067787662) passed 191 tests in addition to the main matrix. The shipping package uses the macOS 26 build targeting macOS 15. These runs on a separate VM are kept separate from that build’s results. The same CPU name can describe hosts with different system load, memory pressure and compiler versions.

| Platform | Runs per version | Photo | Thumbnails | Animation | Overall |
| --- | ---: | ---: | ---: | ---: | ---: |
| macOS Apple silicon (arm64) | 4 | 22,073.3 → 22,556.8 (+2.19%) | 27,491.1 → 27,798.8 (+1.12%) | 96,382.9 → 83,609.6 (-13.25%) | 26,128.1 → 26,220.5 (+0.35%) |

The animation score decreased by 13.25% on this host. The GIF 800 × 600 medians across four runs were 2.634, 2.615, 2.999 and 2.854 ms in 1.3.8, and 2.852, 11.278, 3.323 and 2.917 ms in 1.3.9. The slowest candidate run had a 42.773 ms p95. It remains in the reported mean. Neither the measurements nor the different OS versions isolate the cause.

### Selected CPV-2 timings on Apple silicon

The table uses the mean of the reported per-run medians and p95 values for each CPV-2 case on Apple M1 (Virtual). Each version has 4 runs. A negative time change means less time. The two run orders and all other cases appear below.

| Input | 1.3.8 ms | 1.3.9 ms | Time change | p95 ms, 1.3.8 → 1.3.9 |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 53.38 | 49.66 | -7.0% | 61.03 → 57.18 |
| JPEG 24 MP progressive | 158.08 | 146.50 | -7.3% | 170.28 → 155.14 |
| JPEG 48 MP baseline | 118.27 | 108.36 | -8.4% | 133.10 → 114.45 |
| PNG 4 MP RGB | 7.74 | 7.62 | -1.6% | 8.86 → 9.47 |
| PNG 12 MP RGBA | 66.92 | 65.57 | -2.0% | 70.27 → 68.11 |
| WebP 4 MP lossless | 2.43 | 2.49 | +2.3% | 3.20 → 3.33 |
| WebP 12 MP lossy | 93.90 | 91.89 | -2.1% | 97.29 → 96.60 |
| JPEG 256 px | 19.60 | 17.39 | -11.3% | 24.48 → 20.10 |
| PNG 256 px | 55.59 | 54.76 | -1.5% | 59.07 → 61.09 |
| WebP 256 px | 97.40 | 99.03 | +1.7% | 104.04 → 104.48 |
| HEIC 256 px | 113.69 | 116.70 | +2.7% | 125.89 → 131.10 |
| AVIF 256 px | 136.32 | 136.20 | -0.1% | 145.79 → 149.15 |
| JPEG XL 256 px | 131.27 | 135.63 | +3.3% | 158.97 → 150.25 |
| GIF 256 px | 1.16 | 1.26 | +8.3% | 1.61 → 1.83 |
| Animated WebP 256 px | 5.33 | 4.98 | -6.6% | 7.05 → 7.06 |
| APNG 256 px | 7.48 | 7.14 | -4.6% | 8.90 → 8.61 |
| BMP 256 px | 4.69 | 4.52 | -3.6% | 5.11 → 5.95 |
| GIF 800 x 600 | 2.78 | 5.09 | +83.5% | 3.35 → 13.83 |
| Animated WebP 1080p | 16.40 | 17.46 | +6.5% | 17.73 → 18.89 |
| APNG 1080p | 30.02 | 30.23 | +0.7% | 32.89 → 33.04 |

### HEIC, AVIF and PNG thumbnails from files on Apple silicon

The 12 MP HEIC (8-bit), 4 MP AVIF (8-bit) and 12 MP PNG (RGBA) files went through the thumbnail function used by Quick Look. The table combines both run orders. Each cell shows milliseconds for 1.3.8 → 1.3.9 and the relative time change. The first request at each size runs in a process that has already opened the photo. The two right columns average the per-run medians and p95 values from nine additional requests at 256 px and five at each other size. All fifty thumbnail outputs from the ten-file test set matched byte for byte across versions in both orders.

| Format and edge | First request | Repeat median | Repeat p95 |
| --- | ---: | ---: | ---: |
| HEIC 96 px | 116.85 → 109.54 (-6.3%) | 116.51 → 105.81 (-9.2%) | 125.02 → 112.88 (-9.7%) |
| HEIC 128 px | 111.02 → 105.33 (-5.1%) | 114.63 → 109.41 (-4.6%) | 123.49 → 114.53 (-7.3%) |
| HEIC 256 px | 113.38 → 114.85 (+1.3%) | 111.98 → 108.82 (-2.8%) | 127.52 → 116.98 (-8.3%) |
| HEIC 512 px | 118.29 → 103.80 (-12.2%) | 114.67 → 111.19 (-3.0%) | 124.17 → 119.14 (-4.0%) |
| HEIC 1024 px | 125.10 → 112.45 (-10.1%) | 122.80 → 123.63 (+0.7%) | 133.87 → 137.42 (+2.7%) |
| AVIF 96 px | 147.57 → 119.10 (-19.3%) | 134.64 → 132.06 (-1.9%) | 146.81 → 139.59 (-4.9%) |
| AVIF 128 px | 131.78 → 131.10 (-0.5%) | 132.48 → 124.77 (-5.8%) | 170.35 → 131.77 (-22.6%) |
| AVIF 256 px | 139.47 → 135.75 (-2.7%) | 126.01 → 130.21 (+3.3%) | 151.74 → 138.84 (-8.5%) |
| AVIF 512 px | 166.83 → 126.43 (-24.2%) | 126.17 → 122.84 (-2.6%) | 158.12 → 127.82 (-19.2%) |
| AVIF 1024 px | 136.21 → 123.79 (-9.1%) | 144.72 → 134.06 (-7.4%) | 167.84 → 137.96 (-17.8%) |
| PNG 96 px | 49.60 → 51.52 (+3.9%) | 50.21 → 52.36 (+4.3%) | 51.27 → 54.13 (+5.6%) |
| PNG 128 px | 52.05 → 51.88 (-0.3%) | 50.64 → 50.32 (-0.6%) | 55.70 → 51.82 (-7.0%) |
| PNG 256 px | 50.00 → 51.76 (+3.5%) | 49.67 → 52.44 (+5.6%) | 52.44 → 55.68 (+6.2%) |
| PNG 512 px | 52.77 → 52.24 (-1.0%) | 52.19 → 51.16 (-2.0%) | 53.98 → 51.78 (-4.1%) |
| PNG 1024 px | 52.52 → 52.07 (-0.9%) | 51.50 → 50.54 (-1.9%) | 55.08 → 54.25 (-1.5%) |

## Apple silicon with per-file interleaving

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52067787662) on the Apple silicon qualification machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 1.3.8, 1.3.9, 1.3.9, 1.3.8 order for each input separately, with a fresh process per case and version. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). Repeated opens of eligible stills use the viewer cache. The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 1.3.8 sum (ms) | 1.3.9 sum (ms) | Change in sum | Geometric change |
| --- | ---: | ---: | ---: | ---: | ---: |
| Repeated photo open | 15 | 1217.17 | 1253.85 | +3.0% | +1.1% |
| 96 px | 10 | 532.20 | 532.90 | +0.1% | -2.1% |
| 128 px | 10 | 519.72 | 526.85 | +1.4% | +3.1% |
| 256 px | 10 | 524.90 | 527.62 | +0.5% | +1.5% |
| 512 px | 10 | 554.46 | 556.37 | +0.3% | -1.1% |
| 1024 px | 10 | 618.25 | 608.13 | -1.6% | -7.7% |
| All thumbnails | 50 | 2749.54 | 2751.88 | +0.1% | -1.3% |

Maximum individual process peak RSS in execution order (MiB) was 384.0, 384.9, 384.1, 384.7. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 1.3.8 → 1.3.9 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 0.46 → 0.47 | 16.63 → 21.98 | 16.66 → 20.70 | 16.66 → 21.07 | 32.10 → 35.20 | 55.05 → 52.75 |
| JPEG 24 MP progressive | 141.25 → 144.08 | — | — | — | — | — |
| JPEG 48 MP baseline | 91.20 → 90.89 | — | — | — | — | — |
| PNG 4 MP RGB | 0.06 → 0.06 | — | — | — | — | — |
| PNG 12 MP RGBA | 0.69 → 0.69 | 52.89 → 52.14 | 51.17 → 51.91 | 51.57 → 53.12 | 54.43 → 51.84 | 52.82 → 50.82 |
| WebP 4 MP lossless | 0.13 → 0.11 | — | — | — | — | — |
| WebP 12 MP lossy | 0.17 → 0.19 | 87.26 → 89.25 | 88.08 → 97.86 | 88.47 → 87.52 | 88.75 → 102.02 | 96.22 → 96.54 |
| HEIC 12 MP 8-bit | 0.06 → 0.07 | 100.19 → 99.28 | 99.94 → 99.01 | 99.15 → 101.06 | 99.81 → 100.16 | 115.69 → 111.25 |
| HEIC 48 MP 10-bit | 363.51 → 359.89 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 0.06 → 0.05 | 126.96 → 115.95 | 120.12 → 116.07 | 122.98 → 116.77 | 117.64 → 119.44 | 121.15 → 121.76 |
| AVIF 12 MP 10-bit | 0.15 → 0.14 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 0.14 → 0.15 | 127.51 → 133.72 | 123.94 → 121.52 | 124.98 → 127.45 | 136.49 → 122.77 | 136.95 → 135.34 |
| JPEG XL 24 MP lossless | 546.64 → 580.16 | — | — | — | — | — |
| GIF 800 x 600 | — | 1.17 → 0.73 | 0.66 → 0.69 | 1.37 → 1.33 | 1.88 → 1.53 | 0.76 → 0.41 |
| Animated WebP 1080p | — | 6.75 → 6.00 | 6.19 → 6.40 | 6.40 → 6.08 | 8.08 → 7.31 | 11.64 → 9.70 |
| APNG 1080p | — | 6.11 → 7.80 | 7.07 → 5.95 | 6.21 → 6.27 | 7.87 → 8.38 | 9.95 → 11.00 |
| BMP 12 MP | 15.20 → 14.59 | 6.72 → 6.05 | 5.88 → 6.75 | 7.11 → 6.95 | 7.40 → 7.73 | 18.02 → 18.56 |
| BMP 48 MP | 57.46 → 62.30 | — | — | — | — | — |

The five thumbnail sizes use the same files for both versions. Timing depends on host load.

## Apple silicon with per-file interleaving in reverse order

[Warm-file comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52067787662) on the Apple silicon qualification machine. The harness writes generated CPV-2 data to disk once and invokes the macOS Media and thumbnail functions in 1.3.9, 1.3.8, 1.3.8, 1.3.9 order for each input separately, with a fresh process per case and version. Full frames matched by CRC32 and dimensions. For the 50 thumbnail combinations the job compared all pixel bytes, dimensions and alpha flags.

Times exclude file generation, the first read, verification, drawing, Finder cache hits and process launch. Each case contributes the mean of the two run medians (five timed reads per run, nine for the 256 px edge). Repeated opens of eligible stills use the viewer cache. The last column is the geometric mean of the individual new/old time ratios expressed as a change. Negative means faster. Summed milliseconds measure one complete pass over the indicated set.

| Set | Cases | 1.3.8 sum (ms) | 1.3.9 sum (ms) | Change in sum | Geometric change |
| --- | ---: | ---: | ---: | ---: | ---: |
| Repeated photo open | 15 | 1229.11 | 1193.07 | -2.9% | +2.8% |
| 96 px | 10 | 582.82 | 569.01 | -2.4% | +0.7% |
| 128 px | 10 | 590.97 | 562.74 | -4.8% | -0.3% |
| 256 px | 10 | 575.11 | 589.46 | +2.5% | +3.2% |
| 512 px | 10 | 589.34 | 579.03 | -1.8% | -1.8% |
| 1024 px | 10 | 706.61 | 668.06 | -5.5% | -3.1% |
| All thumbnails | 50 | 3044.84 | 2968.30 | -2.5% | -0.3% |

Maximum individual process peak RSS in execution order (MiB) was 383.6, 384.0, 384.9, 384.1. Shared-host timing varies. The file results and CPV-2 throughput scores measure different operations.

### Warm-file breakdown

Each cell shows 1.3.8 → 1.3.9 in milliseconds. A dash means the operation is outside this photo and thumbnail set.

| Input | Photo | 96 px | 128 px | 256 px | 512 px | 1024 px |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 0.46 → 0.45 | 16.01 → 16.19 | 19.85 → 18.60 | 16.35 → 16.46 | 31.29 → 28.95 | 47.10 → 46.76 |
| JPEG 24 MP progressive | 144.08 → 144.20 | — | — | — | — | — |
| JPEG 48 MP baseline | 90.50 → 96.00 | — | — | — | — | — |
| PNG 4 MP RGB | 0.06 → 0.07 | — | — | — | — | — |
| PNG 12 MP RGBA | 0.67 → 0.72 | 47.54 → 52.57 | 50.10 → 48.73 | 47.78 → 51.75 | 49.94 → 50.48 | 50.18 → 50.25 |
| WebP 4 MP lossless | 0.17 → 0.12 | — | — | — | — | — |
| WebP 12 MP lossy | 0.21 → 0.30 | 88.20 → 98.67 | 96.04 → 94.45 | 99.44 → 106.43 | 95.08 → 92.69 | 117.28 → 105.48 |
| HEIC 12 MP 8-bit | 0.09 → 0.10 | 132.83 → 112.35 | 129.32 → 119.81 | 124.80 → 116.58 | 129.53 → 122.23 | 129.92 → 136.01 |
| HEIC 48 MP 10-bit | 363.17 → 363.75 | — | — | — | — | — |
| AVIF 4 MP 8-bit | 0.06 → 0.06 | 142.33 → 148.18 | 144.83 → 133.48 | 129.03 → 143.65 | 134.71 → 126.23 | 168.29 → 146.36 |
| AVIF 12 MP 10-bit | 0.15 → 0.15 | — | — | — | — | — |
| JPEG XL 12 MP lossy | 0.12 → 0.13 | 137.61 → 122.53 | 131.77 → 128.77 | 137.86 → 134.16 | 123.98 → 134.57 | 155.47 → 144.31 |
| JPEG XL 24 MP lossless | 558.24 → 514.88 | — | — | — | — | — |
| GIF 800 x 600 | — | 0.60 → 0.64 | 0.69 → 0.96 | 1.03 → 1.09 | 1.49 → 1.63 | 0.44 → 0.40 |
| Animated WebP 1080p | — | 5.62 → 5.84 | 5.78 → 5.67 | 5.70 → 6.57 | 7.96 → 7.36 | 9.63 → 9.82 |
| APNG 1080p | — | 5.84 → 5.88 | 5.79 → 5.84 | 5.99 → 5.80 | 7.78 → 7.40 | 9.78 → 10.08 |
| BMP 12 MP | 14.80 → 14.92 | 6.22 → 6.15 | 6.81 → 6.45 | 7.12 → 6.96 | 7.60 → 7.49 | 18.51 → 18.57 |
| BMP 48 MP | 56.33 → 57.21 | — | — | — | — | — |

This run used the final code on the Apple silicon qualification runner. Individual timings depend on host load.

### Opening files on macOS 15

The 15 files contain the generated CPV-2 photo streams written to disk under extensionless names. The two orders each contribute two runs per version. Each run starts a separate process per input. The first open includes the file read and production Media constructor with an empty viewer cache. The filesystem cache stays enabled. Repeated opens can use the viewer cache. A repeat is the median of the next five opens. The test excludes executable launch, display conversion to Core Graphics and drawing. Full image dimensions and CRC32 agree on every open. Quick Look checks all output bytes independently.

Each input below shows the mean of four first opens and the mean of four repeat medians in milliseconds. The total is a sum across the 15 inputs. The total percentage compares the sums. Negative percentages mean less time.

| Input | First 1.3.8 | First 1.3.9 | Change | Repeat 1.3.8 | Repeat 1.3.9 | Change |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 55.780 | 69.666 | +24.894% | 0.460 | 0.461 | +0.328% |
| JPEG 24 MP progressive | 154.057 | 151.586 | -1.604% | 142.664 | 144.140 | +1.034% |
| JPEG 48 MP baseline | 93.044 | 95.581 | +2.727% | 90.847 | 93.445 | +2.860% |
| PNG 4 MP RGB | 11.504 | 12.093 | +5.119% | 0.059 | 0.064 | +8.708% |
| PNG 12 MP RGBA | 48.142 | 47.984 | -0.329% | 0.678 | 0.706 | +4.101% |
| WebP 4 MP lossless | 6.464 | 6.564 | +1.542% | 0.151 | 0.118 | -21.778% |
| WebP 12 MP lossy | 93.671 | 94.650 | +1.045% | 0.190 | 0.246 | +29.781% |
| HEIC 12 MP 8-bit | 126.557 | 111.545 | -11.862% | 0.076 | 0.088 | +16.774% |
| HEIC 48 MP 10-bit | 400.855 | 375.606 | -6.299% | 363.341 | 361.819 | -0.419% |
| AVIF 4 MP 8-bit | 129.457 | 122.066 | -5.710% | 0.062 | 0.058 | -7.055% |
| AVIF 12 MP 10-bit | 417.941 | 418.175 | +0.056% | 0.151 | 0.146 | -3.687% |
| JPEG XL 12 MP lossy | 127.627 | 140.052 | +9.735% | 0.128 | 0.137 | +6.911% |
| JPEG XL 24 MP lossless | 601.020 | 540.106 | -10.135% | 552.439 | 547.518 | -0.891% |
| BMP 12 MP | 28.367 | 27.104 | -4.454% | 14.998 | 14.756 | -1.611% |
| BMP 48 MP | 80.330 | 77.686 | -3.291% | 56.898 | 59.757 | +5.024% |
| **Total** | 2374.816 | 2290.463 | -3.552% | 1223.143 | 1223.460 | +0.026% |

The following table keeps the four runs separate. Runs 1 and 2 put the new version first in the four-process comparison for each file. Runs 3 and 4 put the old version first. Each cell is a sum over the 15 inputs in milliseconds. The median gives the middle of the four run totals. Relative variation is the population standard deviation divided by the mean.

| Operation | Version | Run 1 | Run 2 | Run 3 | Run 4 | Median | Relative variation |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| First | 1.3.8 | 2462.49 | 2210.36 | 2429.54 | 2396.88 | 2413.21 | 4.12% |
| First | 1.3.9 | 2477.07 | 2190.47 | 2367.60 | 2126.72 | 2279.03 | 6.08% |
| Repeat | 1.3.8 | 1167.26 | 1290.97 | 1199.41 | 1234.93 | 1217.17 | 3.75% |
| Repeat | 1.3.9 | 1207.14 | 1179.01 | 1299.09 | 1208.60 | 1207.87 | 3.70% |

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.3.9) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52070593970)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files matched. The Windows updater selected the corresponding setup file for each architecture from 1.3.8 and skipped the update from 1.3.9.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.3.9-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.9/ClassicPhotoViewer-1.3.9-Windows-ARM64-source.zip) | 1712343 | `0b1f43475ffd02d5c68c7e2c1cbba64770e301aa156b1f0b12b2a293e1242cc8` |
| [ClassicPhotoViewer-1.3.9-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.9/ClassicPhotoViewer-1.3.9-Windows-x64-AMD64-source.zip) | 1714513 | `94049f6854c64006efdf00ce11e041ef983f176b88cfacbb989e86ccd0d6f242` |
| [ClassicPhotoViewer-1.3.9-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.9/ClassicPhotoViewer-1.3.9-macOS-Apple-silicon-arm64-source.zip) | 1556826 | `77fd98cb5fd3d553e84d04dacfa4887cdf01c42f342a005bd6427e499f1c0eca` |
| [ClassicPhotoViewer-1.3.9-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.9/ClassicPhotoViewer-1.3.9-macOS-Apple-silicon-arm64.pkg) | 6027156 | `a94b7330da63c6a974e9b86be0dd3bf5d8fe7898c1ee00ed1d54fead9ae438d4` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.9/ClassicPhotoViewerSetup-arm64.exe) | 12658176 | `98d4dc7788fe00257971dee45222b7d0a12e69bd5f4576d603c67035dd33ca78` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.3.9/ClassicPhotoViewerSetup.exe) | 13595648 | `a11d66ec8654c5ba0f04b2218ef8b0e3e7f791bb29e3d8f06d5a5fe78d158e7e` |
