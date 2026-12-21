# Classic Photo Viewer UI 0.3.8 Stable

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.3.8) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/6b814be9458d85b8ac766015a67a0ae9b14b386e5b8e380370914f45ec0a4397)

[Full regression](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50803733179) · [Windows installation](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50803733502) · [Camera and COM](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50803733135) · [Independent audit](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50819366550) · [Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50819756780) · [Measurements](../tests/native_release_stage.json)

## Stage 4 results

Production codecs and rendering remain project-written C++23. No new external dependencies or file associations. External decoders and libraries were used only to check test output offline. The installer, portable viewer and optional Explorer provider share the qualified sources.

| Distinct compatibility inputs | Files | 0.3.5 opened / thumbnails | 0.3.8 opened / thumbnails |
| --- | ---: | ---: | ---: |
| All | 2,736 | 2,697 / 2,697 | 2,710 / 2,710 |
| HEIC | 187 | 171 / 171 | 180 / 180 |
| BMP | 100 | 91 / 91 | 95 / 95 |
| APNG | 100 | 99 / 99 | 99 / 99 |
| AVIF | 100 | 99 / 99 | 99 / 99 |
| JPEG XL | 100 | 91 / 91 | 91 / 91 |
| GIF, still-image checks | 100 | 97 / 97 | 97 / 97 |

All 2,736 outcomes matched the checked expectations. The count of displayed files includes 20 partial results, two APNG posters and two HEIF base layers. A matched rejection is still a rejection. The other surveys below overlap this set and each other. They do not add up to a unique coverage total.

### 0.3.6 · Interaction, CPU and memory

- Manual folder navigation requests the next file in the same direction, including wraparound, when there are at least three files. One background worker warms at most 16 MiB in 256 KiB reads on fixed local drives. Direction changes and new opens invalidate stale requests. The reader checks for reparse points and offline or recall attributes. No speculative image decode, second full raster or cached stale file handle is needed. The actual open still performs normal snapshot checks. This cancellation applies to read-ahead between reads. A foreground decoder already executing on the UI thread can still take time to finish.
- The baseline JPEG reader handles ordinary entropy bytes in one step and avoids unnecessary AC coefficient work for the 8-bit DC-only thumbnail IDCT. PNG, APNG and scene containers share an eight-byte CRC loop. Selected large Bayer thumbnails reuse calibrated sensor levels. Opaque EXIF thumbnails integrate pixels in storage order and rotate the smaller output.
- The existing runtime dispatch covers x64 SSE2, SSSE3, AVX2 and AVX-512 paths where available. The new loops need no extra mandatory ISA. SSE4.1 and BMI2 were not required by these operations. AVX without AVX2 does not provide the wider integer operations needed here. Fused multiply-add can change rounding. The IEEE PNG checksum cannot use the SSE4.2 CRC32C instruction directly. The same arithmetic is used on the baseline path. Hardware-specific results apply only to exercised CPUs.
- In 2,048 opaque and transparent resize checks across all eight orientations the previous and current pixel fingerprints matched. A separate 4000×3000 opaque test with orientations 2 through 8 reduced median 256 px resize time from 60.69 to 23.86 ms. Navigation responsiveness and physical disk traffic were not measured on user hardware.

### 0.3.7 · Still images

- HEIF now handles a restricted compact mif3 HEIC layout, ordered identity-item transforms up to eight links, a missing direct-image ispe when the SPS defines it unambiguously, and certain empty or overlapping Exif ranges. Three crop and rotation chains matched independently transformed source rasters at 300×300, 720×1280 and 150×150. A 3072×4096 ICC grid with reserved color signaling uses a 601 matrix assumption. Only the independently decodable base layer is shown for the two selected multilayer cases. Enhancement-layer reconstruction is still limited.
- The remaining seven HEIC failures include a dependent-image profile, the 200 MP resource limit, malformed container tables, an invalid extent and damaged HEVC coefficients. Keep the resource limits. All 19 additional HEIF streaming and track checks matched the previous log, including 53 frames of six timed inputs.
- BMP now reads the first OS/2 bitmap array entry, 8-8-0 bitfields, linear signed 2.13 BGRA and an impossible palette count when all referenced indices fit. Invalid planes, invalid bit depth, out-of-range indices and malformed RLE still fail.
- The 17000×17000 AVIF exceeds the raster budget. The nine remaining JPEG XL rejections include incomplete streams, invalid directories, channel subsampling and invalid coding structures. The previous independent decoder checks also rejected these nine. The public AVIF and JPEG XL survey limits are unchanged. JPEG XR high-depth, color and transform checks and 20 independent lossless JPEG 2000 gray, alpha, RGB and 16-bit cases were replayed. All 20 JPEG 2000 comparisons were pixel-exact. These checks do not establish support for every channel, layer, filter or color profile.

### 0.3.8 · Animation

- APNG recovery tries physical data order before retrying a transposed pair. It can recover certain duplicate and misplaced controls and blocks, incorrect frame counts and incorrect heights for complete RGBA8 scanlines. Chunk CRC and zlib checks still apply. The strict decoder keeps rejecting invalid files. Only the display mode recovers data. Single-frame results do not run a timer. The canvas reuses PREVIOUS storage.
- Of 100 APNGs, 97 yielded 905 frames. Of these 97 files, 85 had multiple frames and 18 used recovery. Three of the nine former posters recovered two-frame sequences, six recovered a single frame. Two posters remain and one file has no image. Four frame comparisons differed by at most one channel level from the independent compositor. Delay and loop checks passed.
- All 6,125 frames and delays in 135 animated GIFs matched 0.3.5 byte for byte. Against Pillow all delays and 6,106 visible frames matched. The other 19 frames span five inputs with logical screen overflow, background transparency and disposal differences. FFmpeg agreed with our displayed result on the undersized and PREVIOUS examples. Three still-GIF probes failed on missing, invalid or truncated data.
- Streaming WebP and AVIF playback can take ownership of the input buffer. AVIF validates frame zero before transferring ownership to preserve the poster fallback. All 17,403 frames in 300 animated WebPs and 337 frames in seven animated YouTube test assets matched the independent reference. Nine public AVIF tracks played 124 frames. The predictive, timing and streaming AVIF tests and the JPEG XL animation suite passed.
- The 1,689-file vector and animation survey matched the prior output and timing fields across 76,479 frames. This includes SVG, Lottie, dotLottie and TGS. Unsupported effects and previous failures are included in the unchanged results. No scripts or external assets are executed.


## Performance and limits

The Linux comparison used GCC 14 Release builds from 0.3.5 main and the qualified 0.3.8 revision on the same shared AMD EPYC machine. We alternated order for six rounds on one logical CPU. The table gives median and p95 in milliseconds for the five subsequent runs pooled across inputs. Timing covers in-memory first display and native stream thumbnails. These runs include decoder work and exclude disk and UI latency. Peak RSS covers the whole group process. Concurrent tests, scheduler noise and differences in file complexity affect the tails. Small differences should not be treated as confirmed gains or losses.

All 115 shared inputs matched the prior first-image and thumbnail fingerprints at 96, 128, 256, 512 and 1024 pixels. They also matched for bytes read and thumbnail paths. New coverage such as the 64-bit BMP is excluded from paired times. The machine-readable results include input hashes, source dimensions, the path used at 256, stream bytes at each size and first-run timings. Repeated stream reads can exceed the file size.

| Group | Files | Open 0.3.5 | Open 0.3.8 | 256 px 0.3.5 | 256 px 0.3.8 | Peak MiB 0.3.5 / 0.3.8 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Nikon D3/D700 | 2 | 368.36 / 910.09 | 371.36 / 881.47 | 5.97 / 7.62 | 5.55 / 6.22 | 85.2 / 85.4 |
| HEIC 48 MP | 2 | 4442.67 / 5156.37 | 4328.68 / 5186.40 | 4192.28 / 5198.35 | 4148.48 / 4653.58 | 350.8 / 350.9 |
| Canon 5DS | 1 | 1622.34 / 1811.54 | 1450.17 / 1841.21 | 220.44 / 275.87 | 167.28 / 192.11 | 359.9 / 360.0 |
| Leica M8 | 1 | 182.43 / 229.14 | 173.45 / 233.67 | 31.71 / 46.51 | 18.05 / 26.51 | 72.7 / 72.8 |
| Other DNG | 2 | 290.58 / 742.27 | 263.18 / 730.33 | 70.28 / 121.15 | 71.26 / 176.45 | 43.8 / 43.9 |
| JPEG | 12 | 125.91 / 517.08 | 99.05 / 444.81 | 47.21 / 67.73 | 31.11 / 44.12 | 238.6 / 238.7 |
| PNG | 12 | 9.99 / 50.96 | 9.71 / 78.95 | 11.00 / 65.87 | 10.22 / 62.23 | 31.8 / 31.9 |
| GIF | 12 | 19.02 / 192.04 | 20.88 / 207.09 | 2.04 / 8.92 | 2.09 / 9.29 | 60.3 / 60.4 |
| APNG | 12 | 22.13 / 66.44 | 17.60 / 55.60 | 0.58 / 3.06 | 0.52 / 3.05 | 29.3 / 28.8 |
| WEBP | 12 | 11.92 / 435.71 | 11.30 / 408.18 | 3.87 / 398.36 | 4.47 / 412.48 | 87.5 / 87.6 |
| AVIF | 12 | 654.30 / 3407.62 | 633.44 / 3318.85 | 546.31 / 3228.76 | 532.95 / 3376.42 | 163.6 / 163.8 |
| JXL | 12 | 552.31 / 775.29 | 531.71 / 715.19 | 494.53 / 803.58 | 511.60 / 725.90 | 114.6 / 112.0 |
| HEIC | 12 | 828.64 / 1192.17 | 832.43 / 1238.47 | 43.44 / 944.91 | 45.20 / 936.81 | 155.6 / 158.4 |
| BMP | 11 | 0.06 / 0.66 | 0.06 / 0.65 | 0.07 / 1.87 | 0.07 / 1.97 | 12.0 / 12.0 |

### Provisional targets

The separate Windows measurements below come from the [previous COM job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50781878640) and the current focused job, with different hosted machines possible. These are single direct calls to the thumbnail DLL. The 48 MP HEIC and Leica results use Linux native probes with normal worker scheduling. Neither measures time spent by Explorer in the shell cache.

| 256 px request | 0.3.5 ms | 0.3.8 ms | Goal ms |
| --- | ---: | ---: | ---: |
| Nikon _DSC4175.NEF | 7.26 | 5.86 | 5 |
| Nikon DSC_2201.NEF | 6.54 | 5.48 | 5 |
| Canon EOS 5DS | 233.66 | 157.07 | 20 |
| Leica M8 | 25.38 | 18.94 | 15 |
| 48 MP HEIC without preview | 2532.42 | 2620.76 | 300 |

None of those provisional latency targets was reached. The 5DS sample provides a small 160×120 preview and an 8688×5792 JPEG. To preserve detail the 256 px thumbnail uses the latter. Both large HEICs still require HEVC reconstruction. With default scheduling the 12 other HEICs had a 256 px median of 39.01 ms against 42.92 ms before. On these samples there was no consistent acceleration for every format. The HEIC, WebP and GIF timing tails and high-resolution sensor memory use remain priorities.

On the 20 largest DNGs in the pinned set, one first run with a file cache eviction hint and three warm runs per version produced matching full sensor display fingerprints. A cache hint cannot guarantee a physical cold drive. With normal scheduling, warm median / p95 including file reads was 521 / 2345 ms before and 530 / 2087 ms now. Decode alone was 496 / 2316 ms before and 477 / 2070 ms now. The end-to-end 500 / 2000 ms targets remain unmet. Peak RSS was approximately 699 MiB for each build.

## Publication verification

The stable tag and main both resolved to `6b814be9458d85b8ac766015a67a0ae9b14b386e5b8e380370914f45ec0a4397` at publication. All five public downloads matched the audited byte counts and SHA-256 digests. The four payloads passed SHA256SUMS.txt verification. All 434 source files matched the qualified tree byte for byte.

## Other regression evidence

- All 158 local CTest cases passed. The focused Windows runs passed 26 and 16 tests and included COM, the Canon context menu and checksums, the installer, migration from 0.3.5, Unicode paths and uninstall. Full CI passed 154 Linux and 159 Windows native tests, six additional Windows thumbnail and COM tests, and 12 Windows HEIF performance cases. The JPEG XL pixel and animation run covered 75 files and 79 frames with zero failures. Address and undefined behavior sanitizer probes for changed paths completed 272 runs, including repeated inputs and negatives.
- The 454-camera survey matched 0.3.5, including 357 sensor results, 369 regular opens, eight labeled previews, 77 failures and 394 thumbnails. All 104 DNGs in the main survey displayed and produced thumbnails. The separate sensor replay included 100 X3F and two SRF inputs.
- The 1,071-file professional set had 1,038 displays and 1,039 thumbnails. No changes in the layered (514), legacy (441), scientific (352), texture (877), HDR (588) or document (668) comparisons. The 718 PDF and 860 FB2 page records matched the previous version. All 900 additional generated scientific cases matched.
- All 400 JPEG gap cases and 144 coding groups passed. The TIFF dispatch matrix matched 3,412 valid cases and rejected 237 malformed ones. The independent public replay returned 256 displays with thumbnails and 17 expected rejections. The main [corpus](../tests/compatibility_corpus.jsonl) and [updated outcomes](../tests/compatibility_updates.json) retain negative results.
- Coverage is below the long-term [roadmap](ROADMAP_AFTER_0.3.5.md) targets. The 2,736 entries include 200 JPEG, 100 PNG, 100 WebP, 100 APNG, 135 animated GIF and 108 animated WebP probes. Generated tests, overlapping surveys and the public samples are counted separately. Rare and damaged profiles remain possible.
