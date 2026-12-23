# Stage 16 · Classic Photo Benchmark · 0.7.4 Stable

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.7.4) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/0c9b204277c19219b2fff9549471d00194c4800cbfc6a585b106389431c8a50d) · [Qualified source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/74d120a1a58f932ee1b7706d67421e0d52602636bd7449128cf9dab97de6c8c1) · [Machine-readable test record](../tests/native_release_stage.json)

[Full qualification](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51312761182) · [Windows viewer](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51312761066) · [Upgrade tests](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51312761078) · [Audit](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51330861426) · [Expanded UI tests](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51330861702) · [Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51331590598)

## Using the benchmark

**F9** or **Benchmark** opens a native modal window. **Download data** checks the 11.6 MiB input pack and saves it to `%LOCALAPPDATA%\ClassicPhotoViewer`. **Load data** accepts a local copy for the session. A Custom BMP photo or thumbnail test can run without any pack. No personal photos, account, result upload or connection during timing are required.

![Standard results in the audited Windows executable](P5_32_BENCHMARK.png)

**Standard** warms each job once and measures five repetitions. **Extended** takes 21. **Custom** selects formats and job categories. **Stress Test** repeats the suite for a user-selected 1 to 1440 minutes, keeping the latest verified measurements without a rating. The last active operation can finish after the deadline. A worker publishes progress while the UI stays responsive. Stop and Close request cancellation between operations or frames. No scores are saved on failure or cancellation.

**Save report** writes JSON, CSV or TXT. **Compare** accepts complete non-stress JSON with the same schema, data hash, mode, selections and job identities. The change is 100 × (current rate / previous rate − 1). Reports can include different CPU policies. For reproducible comparisons, keep the machine, policy and background load fixed and compare several runs. Exported reports include CPU and memory information.

## Measurement protocol

**0.7.2** · [Project C++ scene generator](../src/benchmark_scene.hpp) and [offline frame writer](../tests/p532_scenes.cpp) produce landscape, city, portrait, night, graphic, transparency, high-entropy and motion data. The [fixed pack](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/fe3d1b1086f07593ff58ec1febaeaeaa1e5ce5e9df45e0c8a3c076202befa3d9/benchmarks/CPV-1.cpvbench) is stored on the development branch only. It is absent from the main source tree, release source ZIP, viewer, setup and Explorer DLL. It contains sixteen compressed streams in [manifest order](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/fe3d1b1086f07593ff58ec1febaeaeaa1e5ce5e9df45e0c8a3c076202befa3d9/benchmarks/CPV-1.json). The pack size is 12,127,416 bytes. Its required SHA-256 is `ff12bc606e81bb93f05fb303602d1bc3f17691d6d86f6d59cadcae5a16991ad0`. Source frames were encoded offline using ImageMagick, FFmpeg and a test HEIC wrapper. The viewer has no dependencies on them. BMP is generated locally in memory. The scenes exercise selected profiles of common formats. Performance varies with image content and compression.

**0.7.3** · [Timed operations](../src/benchmark_decode.hpp) use the native image decoder, the Explorer provider's thumbnail engine and the compositing players for GIF, WebP and APNG. A 256 px thumbnail preserves aspect ratio. Each animation plays 12 frames without delays. The clock excludes data preparation, I/O, warm-up and pixel verification. Full BGRA fingerprints including alpha, frame order and dimensions must match the fixed reference. Measurements omit folder browsing, the Explorer cache and display painting.

**Native Auto** uses normal helper policies. **Single Thread** disables helper work in tested paths. **Multi Thread** starts independent jobs together with nested helpers off, bounded by logical processors, available memory and eight workers. The reported rate uses the median batch throughput. Median and P95 are per-operation wall times in milliseconds. For animations the time covers the whole sequence. Optional SIMD policies are scoped to the run and inherited by decoder helpers. Scalar retains the AMD64 compiler baseline. AVX2 caps dispatch below AVX-512. Availability depends on the CPU and OS, and kernels use the supported instructions that apply to each operation. Memory is the viewer process working set sampled at output. Peak is the lifetime process peak.

**0.7.4** · Performance uses decimal MPix/s or GPix/s, counting output pixels. Rate additionally shows thumbnails per second or composited frames per second. Each blue bar occupies current rate / (current rate + reference rate) of its column. High-contrast mode retains the numeric values. The [reference](../src/benchmark_reference.hpp) comes from the previous stable decoder, measured on [Windows x64 with MSVC](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51308709353) on an AMD EPYC 9V45 VM with two cores and four logical CPUs. Calibration used one warm-up and the median of seven runs per job. A reference result scores 10,000.

The [scoring code](../src/benchmark.cpp) takes a geometric mean of throughput ratios within each family. The [weights](ROADMAP_AFTER_0.5.0.md#stage-16--classic-photo-benchmark--074) total 80% photos, 10% thumbnails and 10% animations. Only all 28 verified rows qualify for Overall. Category scores for partial selections apply only to those selected jobs.

## Measured Standard run

The audited EXE ran on INTEL(R) XEON(R) PLATINUM 8573C with 2 cores and 4 logical processors. Native Auto and automatic SIMD gave **5,903 overall**, 5,875 photo, 6,300 thumbnail and 5,748 animation. Peak viewer working set was 405.9 MiB. These are measurements on one hosted VM. The separate focused run in the test record used another session.

| Category | Input | Performance | Rate | Median ms | P95 ms |
|---|---|---:|---:|---:|---:|
| Photo | JPEG 12 MP baseline | 138.46 MPix/s | 138.46 MPix/s | 86.66 | 105.24 |
| Photo | JPEG 24 MP progressive | 82.28 MPix/s | 82.28 MPix/s | 291.69 | 314.48 |
| Photo | JPEG 48 MP baseline | 192.83 MPix/s | 192.83 MPix/s | 248.92 | 250.45 |
| Photo | PNG 4 MP RGB | 162.75 MPix/s | 162.75 MPix/s | 24.58 | 25.32 |
| Photo | PNG 12 MP RGBA | 159.09 MPix/s | 159.09 MPix/s | 75.43 | 78.22 |
| Photo | WebP 4 MP lossless | 208.86 MPix/s | 208.86 MPix/s | 19.15 | 19.60 |
| Photo | WebP 12 MP lossy | 16.74 MPix/s | 16.74 MPix/s | 717.04 | 719.79 |
| Photo | HEIC 12 MP 8-bit | 15.02 MPix/s | 15.02 MPix/s | 798.68 | 800.68 |
| Photo | HEIC 48 MP 10-bit | 18.02 MPix/s | 18.02 MPix/s | 2664.07 | 2694.50 |
| Photo | AVIF 4 MP 8-bit | 11.17 MPix/s | 11.17 MPix/s | 357.97 | 368.76 |
| Photo | AVIF 12 MP 10-bit | 7.19 MPix/s | 7.19 MPix/s | 1668.79 | 1672.32 |
| Photo | JPEG XL 12 MP lossy | 10.18 MPix/s | 10.18 MPix/s | 1179.14 | 1193.24 |
| Photo | JPEG XL 24 MP lossless | 8.41 MPix/s | 8.41 MPix/s | 2854.18 | 2891.37 |
| Photo | BMP 12 MP | 533.74 MPix/s | 533.74 MPix/s | 22.48 | 22.67 |
| Photo | BMP 48 MP | 537.43 MPix/s | 537.43 MPix/s | 89.31 | 89.96 |
| Thumbnail | JPEG 256 px | 1.84 MPix/s | 37.47 thumb/s | 26.69 | 26.88 |
| Thumbnail | PNG 256 px | 0.619 MPix/s | 12.59 thumb/s | 79.42 | 85.52 |
| Thumbnail | WebP 256 px | 0.067 MPix/s | 1.36 thumb/s | 737.89 | 740.10 |
| Thumbnail | HEIC 256 px | 0.060 MPix/s | 1.22 thumb/s | 819.78 | 843.99 |
| Thumbnail | AVIF 256 px | 0.178 MPix/s | 2.72 thumb/s | 368.22 | 390.20 |
| Thumbnail | JPEG XL 256 px | 0.042 MPix/s | 0.85 thumb/s | 1173.23 | 1182.15 |
| Thumbnail | GIF 256 px | 5.09 MPix/s | 103.64 thumb/s | 9.65 | 9.82 |
| Thumbnail | Animated WebP 256 px | 0.376 MPix/s | 10.19 thumb/s | 98.12 | 98.56 |
| Thumbnail | APNG 256 px | 1.92 MPix/s | 52.06 thumb/s | 19.21 | 19.40 |
| Thumbnail | BMP 256 px | 3.37 MPix/s | 68.58 thumb/s | 14.58 | 14.78 |
| Animation | GIF 800 x 600 | 73.13 MPix/s | 152.36 FPS | 78.76 | 85.14 |
| Animation | Animated WebP 1080p | 246.43 MPix/s | 118.84 FPS | 100.98 | 102.48 |
| Animation | APNG 1080p | 1.331 GPix/s | 641.71 FPS | 18.70 | 19.20 |

## Regression

- Local Release CTest passed 160 of 160. Windows passed 27 focused tests including 35 installer cases and 33,353 checks. Machine upgrades covered 46 prior versions including 0.7.1. Both full qualification jobs passed. The audited executable passed menu placement, F9, BMP without data, first download, cached restart, cancellation, Standard, local data loading, all three export formats, JSON comparison and rejection of incomplete JSON.
- All 28 jobs passed their pixel checks on Linux in Standard Auto, Extended AVX2, single-thread Scalar, concurrent AVX-512 and a one-minute stress run. The test harness checked reference normalization, incomplete selection, invalid reports, damaged data and cancellation.
- Public compatibility matched 2,736 expected outcomes. Display and thumbnail each succeeded for 2,711 files including 20 partial results, three base layers and two posters. The 25 known failures comprise nine JXL, six HEIC, five BMP, three GIF, one APNG and one AVIF. The professional survey covered 1,071 inputs with 1,038 displays and 1,039 thumbnails.
- Another 1,002 internet cases matched their prior outcomes, with 977 readable at five thumbnail sizes. All 1,689 vector and animation outcomes matched. The specialist comparison matched 1,962 results including one preview and 244 rejections. All 57 pinned samples matched, with 51 successes. All 8,985 thumbnail hashes on 1,797 rows including repeats matched 0.7.1.
- WebP matched 17,403 frames across 300 animations and 337 frames across seven certification animations. All 6,125 GIF delays matched. The same 19 GIF frames differed from the external reference as in 0.7.1. APNG covered 905 frames in 97 sequences including 18 recoveries. Nine public AVIF tracks covered 124 frames, with 300 additional generated AVIF sequences. JPEG checks covered 144 coding groups, 400 header-gap variants and 63 JPEG XT SDR bases. TIFF dispatch matched 3,412 cases and rejected 237 malformed inputs. Collections overlap.
- Audit compared all 461 clean files and the native viewer, setup and thumbnail binaries with the qualified source and build. All five release assets were downloaded and verified. The stable tag and main point to the same clean commit.
