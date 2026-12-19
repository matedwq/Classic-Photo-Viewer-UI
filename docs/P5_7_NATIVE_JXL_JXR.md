# Classic Photo Viewer UI 0.1.7 Stable

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.1.7) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/a40e78159749ea114203d0da0a94798b9188b63b7eaa6313057c8ea02528dcc9)

[Full regression](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50505325991) · [Windows installation](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50505325957) · [RAW and professional formats](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50505325998) · [Independent audit](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50515255215) · [Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50515420123)

## JPEG XL and JPEG XR

The viewer and Explorer thumbnail provider use the project's own native C++23 code. The Windows binaries do not load third-party or operating-system image codecs. Independent encoders and reference readers were used outside the products for qualification. The [release notes](RELEASE_0.1.7_README.md) identify the sources and licenses of fixed numerical tables.

### Coverage

- On the same [100 JPEG XL survey files](../tests/compatibility_corpus.jsonl), both first-image and 256 px thumbnail success rose from **24 to 91**. All previous successes were retained. An independent JPEG XL 0.11.2 reference reader also rejected the remaining nine inputs. A failed reference read alone does not establish why a file is invalid. No coverage claim is made for every possible codestream.
- JPEG XL gains matrix and grayscale ICC profiles, selected ICC v2 CMYK/Lab printer profiles, 16- and 32-bit floating-point inputs, spot colors, extra channels, progressive LF, custom radial bands, resampling, grain, splines, crops, patch operations and animation blending. Signed values are retained through supported high-depth layer compositions. CMYK layers can be combined before conversion to sRGB.
- The shell can stop after a suitable embedded preview or progressive level. If neither meets the constraints, it decodes the first useful image within shell budgets. Independent groups and rows use bounded parallelism. Spline batches preserve draw order per pixel.
- JPEG XR adds ink-channel handling, associated alpha, tile and macroblock quantizer selection, reduced-band shortcuts and a fast transfer path. SSE2 runs four inverse transforms in parallel and packs complete 8-bit RGB blocks in BGRA order. Edge and other output paths retain scalar handling. The target remains AMD64.

### Quality and limits

- The independent JPEG XL fixture suite passed 75 files and 79 frames locally. All 35 extracted profiles matched the reference bytes. On the 60-frame spline example, every displayed component was within one 8-bit level of the independent decode.
- All 750,000 color components of the 500 × 500 floating-point sample matched the reference after the same SDR clipping and rounding. The cropped 10-bit logo example was within one level. For the CMYK layer case, separately decoded inks and the embedded profile were converted with an independent color engine using relative colorimetric intent. The maximum difference was three levels and the mean absolute error was 0.0032 levels.
- Outputs are not universally pixel identical. For example, the grayscale restoration-filter sample had a maximum difference of 34 levels and a mean absolute error of 0.264. The 2048 × 2048 spline sample differed by two levels at one pixel. The output remains 8-bit SDR. Arbitrary ICC LUTs, custom filters and quantizers, some patch and layer combinations, subsampled extra channels and very large inputs remain subject to restrictions. JPEG XR ink conversion approximates print colors. The 100 new CMYKA tests compare to the stated ink arithmetic and do not establish printer color accuracy.

### Native performance

Linux, AMD EPYC 9V74, GCC 14.2 Release. The native compatibility probe timed decoding from memory and thumbnail generation separately. One warm-up pair per input was followed by six measured pairs alternating the executable order. Table values are arithmetic means of the per-file medians. The two versions produced identical display bytes on all 110 paired inputs. Timing excludes process startup, cold disk I/O, Explorer cache behavior and Windows UI latency.

| Paired inputs | Open 0.1.6 | Open 0.1.7 | 256 px 0.1.6 | 256 px 0.1.7 |
|---|---:|---:|---:|---:|
| 24 common JPEG XL files | 443.62 ms | 200.54 ms | 426.46 ms | 182.48 ms |
| 80 small JPEG XR files | 0.648 ms | 0.617 ms | 0.644 ms | 0.619 ms |
| 3 JPEG XR RGB8 patterns, 1024 × 768 | 47.77 ms | 46.95 ms | 19.85 ms | 17.20 ms |
| 3 JPEG XR FP16 patterns, 1024 × 768 | 99.54 ms | 74.90 ms | 23.54 ms | 18.81 ms |

For the 24 JPEG XL files, the 95th percentile of median open times fell from 1206 to 508 ms and thumbnail time from 1135 to 414 ms. Maximum per-input median process peak RSS was 152.35 MiB before and 152.74 MiB after. For the 80 small XR inputs, the same timing percentiles changed from 2.51 to 2.49 ms and 2.73 to 2.69 ms. Peak RSS was 13.62 MiB in both. The XR pattern sets are small, so modest differences may reflect machine load. Some individual files were slower.

Two newly supported progressive inputs averaged 35.84 ms for a thumbnail versus 762.62 ms for a full open. A large synthetic spline image still took 1.88 s for a thumbnail and 1.98 s to open. These are separate observations without a working 0.1.6 baseline.

### Regression

- Local CTest passed 156 of 156. The hash-checked replay matched all 2,736 expected outcomes, including negative cases, and returned 2,528 first images and 2,525 thumbnails. The replay retried 39 cases after the temporary filesystem filled. All retries matched. The professional corpus yielded 963 displays and 975 thumbnails from 1,071 inputs.
- JPEG XR passed 1,300 generated cases including [100 CMYKA images](../tests/p57_jxr.py). The [scalar and vector test](../tests/p57_jxr_transform.cpp) matched one million transforms and 8,192 BGRA output tiles.
- JPEG checks covered 400 header-gap variants and 144 groups of four coding variants at four decoding scales and three thumbnail sizes. The HEIF seekable path matched all 57 thumbnail comparisons across 19 files. Six independent HEIF sequences yielded 53 frames.
- All 300 animated WebP and 13 YTLR inputs opened and produced thumbnails. Independent pixel comparisons matched 17,403 WebP frames and 337 frames from seven animated YTLR inputs. Nine public AVIF tracks played 124 frames. The sensor replay returned displays and thumbnails for 100 X3F and two SRF files.
- The Windows and Linux runs, separate source and binary audit and publication records are linked above. [Machine-readable results](../tests/native_release_stage.json) include the asset checksums, build revision and test counts.

All five release assets were downloaded and verified against the audit hashes. The four product and source downloads also matched the published SHA256SUMS.txt. The source archive contained all 383 expected files byte for byte. The release tag and main branch resolved to the audited commit at publication.
