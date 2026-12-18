# Classic Photo Viewer UI 0.1.0 Stable

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.1.0) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/3339cf9c3ad3fb11e53a39b2206b591c94a592a00abd5cb33d969847488939d2) · [Full qualification](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50285325218) · [Windows COM](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50285325348) · [Upgrade](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50285325224) · [Audit](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50298692107) · [Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50298858378)

## Windows x64 package sizes

| File | 0.0.9.1 bytes | 0.1.0 bytes |
|---|---:|---:|
| ClassicPhotoThumbnail-0.1.0-windows-x64.dll | 1671168 | 1706496 |
| ClassicPhotoViewer-0.1.0-windows-x64.exe | 3322880 | 3356160 |
| ClassicPhotoViewerSetup.exe | 6440960 | 6510080 |

## Performance

The benchmark compares the x64 Linux Release native libraries from 0.0.9.1
and 0.1.0 on the same host. There are two distinct public inputs per group
and four paired runs per input, alternating binary order and reversing the
file order twice. Timings include the first display raster and alpha scan
or the shell memory stream, decode and 256-pixel resize. Inputs are in
memory. The first call runs in a fresh process. Repeated time is the median
of three additional calls in that process. The table averages these values
and first-call process peak RSS. Disk cache, Windows painting and the
Explorer cache are outside these measurements.

All values run from **0.0.9.1 → 0.1.0**. The sample is small and includes
noisy results. Differences by format can go in either direction.

| Path | First call, ms | Repeated, ms | Peak RSS, MiB |
|---|---:|---:|---:|
| Display | 230.36 → 216.56 | 201.71 → 188.54 | 49.18 → 49.06 |
| Thumbnail | 119.53 → 104.43 | 109.71 → 92.87 | 25.78 → 25.61 |

Mean time for a repeated display decreased by 6.5% and thumbnail time by
15.3%. Mean process RSS fell by less than 1% on this mixed set. Repeated
RAF and AVIF display, among others, were slower on these inputs.

| Group | Display, ms | Thumbnail, ms | Display peak MiB | Thumbnail peak MiB |
|---|---:|---:|---:|---:|
| animated-gif | 152.15 → 138.41 | 6.50 → 6.63 | 39.04 → 39.05 | 12.69 → 12.72 |
| animated-webp | 795.38 → 760.41 | 11.73 → 12.80 | 88.93 → 88.90 | 9.00 → 9.00 |
| apng | 66.00 → 53.27 | 64.02 → 54.21 | 9.00 → 9.00 | 9.00 → 9.00 |
| arw | 189.15 → 185.92 | 39.70 → 28.09 | 72.00 → 72.04 | 26.31 → 26.35 |
| avif | 524.29 → 542.18 | 582.63 → 539.39 | 44.93 → 44.96 | 46.27 → 46.36 |
| bigtiff | 0.14 → 0.13 | 0.41 → 0.13 | 9.00 → 9.00 | 9.00 → 9.00 |
| bmp | 3.26 → 2.63 | 15.60 → 7.25 | 13.73 → 13.76 | 18.92 → 18.98 |
| cin | 5.92 → 6.47 | 6.15 → 4.38 | 9.00 → 9.00 | 9.00 → 9.00 |
| cr2 | 165.97 → 149.15 | 30.02 → 22.30 | 56.64 → 56.64 | 16.71 → 16.76 |
| cr3 | 467.40 → 453.83 | 61.86 → 51.69 | 121.27 → 124.14 | 26.76 → 26.85 |
| dng | 43.50 → 36.58 | 71.49 → 47.91 | 41.14 → 41.17 | 48.07 → 48.15 |
| dpx | 3.46 → 3.45 | 4.38 → 3.04 | 9.00 → 9.00 | 9.00 → 9.00 |
| exr | 134.00 → 70.27 | 86.11 → 51.29 | 9.00 → 9.00 | 9.00 → 9.00 |
| gif | 162.30 → 140.30 | 5.95 → 4.05 | 38.50 → 38.51 | 15.33 → 15.39 |
| hdr | 34.71 → 33.86 | 6.91 → 6.64 | 16.14 → 16.15 | 14.82 → 14.88 |
| heic | 631.92 → 613.32 | 616.27 → 559.31 | 91.73 → 91.90 | 56.10 → 56.19 |
| jpg | 666.23 → 562.23 | 253.48 → 164.79 | 99.31 → 99.38 | 15.82 → 15.85 |
| jxl | 454.23 → 438.34 | 453.49 → 465.14 | 74.49 → 74.46 | 75.29 → 75.42 |
| nef | 207.03 → 197.39 | 10.72 → 9.08 | 77.26 → 77.26 | 21.33 → 21.44 |
| nrw | 100.15 → 87.54 | 122.80 → 83.58 | 95.29 → 95.34 | 49.38 → 49.42 |
| orf | 36.59 → 34.38 | 63.81 → 45.07 | 34.69 → 34.64 | 41.84 → 41.93 |
| pef | 383.33 → 340.95 | 102.67 → 76.88 | 128.55 → 128.59 | 45.52 → 45.61 |
| png | 184.87 → 135.41 | 201.87 → 139.89 | 28.12 → 21.26 | 32.96 → 26.12 |
| psb | 5.79 → 5.31 | 5.83 → 3.99 | 9.42 → 9.39 | 14.04 → 14.12 |
| psd | 8.67 → 7.67 | 1.70 → 0.78 | 9.72 → 9.71 | 10.05 → 10.07 |
| raf | 225.58 → 261.54 | 32.12 → 25.22 | 53.66 → 53.66 | 26.33 → 26.40 |
| rw2 | 94.21 → 79.51 | 52.20 → 35.94 | 67.30 → 67.27 | 25.63 → 25.64 |
| srw | 221.43 → 217.10 | 163.21 → 110.55 | 125.54 → 125.51 | 48.92 → 49.00 |
| tga | 2.85 → 3.09 | 3.67 → 2.09 | 9.28 → 9.25 | 9.52 → 9.60 |
| tiff | 11.70 → 10.53 | 16.31 → 13.25 | 9.05 → 9.03 | 11.19 → 11.22 |
| webp | 270.92 → 273.51 | 307.49 → 303.57 | 33.85 → 33.86 | 35.25 → 35.30 |

### Large RGBA8 PNG

Separate synthetic horizontal color bands, filter 0, single IDAT, zlib level 2.
One pair per size, median of three repeats. These files exercise memory
pressure and long DEFLATE matches. They do not represent photographic PNG.
Both builds rejected a 10000 × 10000 RGBA8 image under their existing
pixel and decoded byte limits. No 100 MP speedup is claimed.

| Size | Display, ms | Thumbnail, ms | Display peak MiB | Thumbnail peak MiB |
|---|---:|---:|---:|---:|
| 4K | 175.91 → 60.54 | 255.15 → 64.67 | 65.61 → 34.12 | 65.80 → 34.51 |
| 12MP | 407.13 → 92.53 | 365.36 → 119.40 | 93.90 → 48.39 | 94.33 → 48.85 |
| 24MP | 310.18 → 175.25 | 316.41 → 184.75 | 94.73 → 94.64 | 9.00 → 9.00 |
| 8K | 458.36 → 245.83 | 365.20 → 244.17 | 130.00 → 129.98 | 9.00 → 9.00 |
| 48MP | 597.05 → 336.24 | 578.10 → 345.58 | 187.27 → 187.23 | 9.00 → 9.00 |

### Windows and reproduction

The Windows startup test alternates two executables eleven times each
and waits for input idle with an empty window. The ten subsequent trials
had median startup of 43.08 → 44.00 ms and median private memory of
5,287,936 → 5,292,032 bytes. The first launch took 74.70 → 42.25 ms in
fixed old-first order. It is sensitive to OS caching.

[Raw measurements](../tests/p5_measurements.csv) include input SHA-256
identities from the public compatibility and professional corpora. The two
hash columns are FNV-1a over the decoded BGRA bytes for parity testing only.
All 496 mixed comparisons and ten large-image comparisons matched in byte
count, alpha flag and pixel hash. The production application does not run
this benchmark or compute these hashes.

Build the two Release library sets, using the previous development release
746e5a0 and the qualified P5 revision. Compile
[the benchmark](../tests/p5_benchmark.cpp) with C++23, -O3, -DNDEBUG and
-ffp-contract=off, include src, and link libcpv_thumbnail_core.a,
libcpv_codec.a and pthread in that order. Define CPV_PREVIOUS only when
linking the earlier build. Arguments are the input path, edge (0 for
display or 256 for thumbnail) and 3 repeats.

## Scope and verification

- The renderer and shell provider remain native C++23. SSE2 alpha detection
  uses the x64 baseline. Exact opaque area resampling, owned bitmap reuse,
  compact checked progressive coefficients, short Huffman codes, streamed
  PNG rows, DEFLATE match copies, tiled HEIF rotation and shared Bayer
  row neighborhoods preserve the display math.
- New .jp2 and .j2k entries support a subset of JPEG 2000 Part 1, including
  common 8-bit grayscale, palette and RGB images. See the release README
  for limits. The independent test-only Pillow/OpenJPEG comparison used
  100 generated JP2 and 100 J2K cases. Reversible output must be exact,
  irreversible output within one code value. All nine private JPEG 2000
  files matched every reference BGRA byte at full size.
- The supplied archive went from four display results and no thumbnails
  to 30 display results and 90 thumbnails at 96, 256 and 512 pixels.
  Three damaged GIFs and nine PNGs use recovery paths. One further PNG
  contains a fragmented resource. Its 696 × 24 stream cannot be decoded.
  The viewer explicitly labels the separately CRC-validated embedded
  928 × 32 PNG. Its aspect matches, but its content may differ. The
  archive and images are excluded from the repository.
- All 153 local CTest cases passed. The instrumented modified modules
  completed 90 archive requests and 62 public requests under AddressSanitizer
  and UndefinedBehaviorSanitizer. For 29 prior JPEGs and 8 HEIC tests,
  display rasters and 111 thumbnails matched 0.0.9.1 byte for byte.
- The 2,736-file compatibility replay produced 2,259 displays and 2,250
  thumbnails. The only changed expectation was an RGB16 PNG with a
  duplicate IEND. Its recovered raster matched the single-IEND control
  hash, with byte-identical thumbnails at three sizes. The 1,071-file
  professional set (671 original and 400 generated) produced 963 displays
  and 975 thumbnails. Both surveys include unsupported and invalid inputs.
  No previous positive outcome was lost.
- The Windows upgrade job exercised 14 previous releases including
  0.0.9.1 with preserved user choices and uninstall verification.
