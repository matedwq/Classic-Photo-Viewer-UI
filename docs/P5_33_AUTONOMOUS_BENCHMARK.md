# Stage 17 · Classic Photo Benchmark CPV-2

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.7.7) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/bd74e52c1aa0d4562ffd8a5a9aa43052b7863264683c3f904056ced4b66a6ee3)

[Full qualification](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51339335380) · [Windows viewer](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51339335498) · [Upgrades](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51339335502) · [Independent audit](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51357304827) · [Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51358120949) · [Calibration](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/51338400512) · [Results and binary digests](../tests/native_release_stage.json)

![Classic Photo Benchmark after a complete Standard run](P5_33_BENCHMARK.png)

## Ordinary photo viewing

Only the Run command creates the benchmark worker. The viewer does not prepare a corpus at launch, on image load or on opening the benchmark dialog. New encoder objects are linked only into the viewer and development tools. The Explorer provider uses its existing decoder path. The portable EXE changed from 6,283,264 to 6,358,016 bytes.

The [Windows test](../tests/p531_window.cpp) alternated build order in 12 pairs of new processes on the same runner, without opening Benchmark. Each opened the same pinned JPEG, zoomed and stepped through the same BMP, PNG and JPEG in both directions. Medians include application work through WM_PAINT. Disk caches were not flushed. OS scheduling, virtual CPU speed and file cache state can affect small differences. Display scan-out is outside the test.

| Windows operation | 0.7.4 | 0.7.7 | Change |
|---|---:|---:|---:|
| First JPEG paint including process launch | 322.69 ms | 321.59 ms | -1.10 ms |
| Zoom | 44.58 ms | 44.81 ms | +0.23 ms |
| Next BMP | 68.81 ms | 69.36 ms | +0.55 ms |
| Next PNG | 341.09 ms | 340.16 ms | -0.93 ms |
| Wrap to JPEG | 273.06 ms | 272.13 ms | -0.93 ms |
| Previous PNG | 342.08 ms | 342.75 ms | +0.67 ms |
| Peak working set | 190.91 MiB | 190.91 MiB | +4 KiB |

## 0.7.5 · Generate and encode in RAM

[Integer scene generator](../src/benchmark_scene.hpp) · [Profile selection](../src/benchmark_encode.cpp) · [Encoded fingerprints](../src/benchmark_data.hpp)

Eight scenes cover landscape, city, portrait, graphic, transparency, night, high entropy and motion. The 18 encoded buffers total 221,534,323 bytes including two uncompressed BMPs. A custom selection prepares only the required inputs. Thumbnail and animation jobs reuse the same bytes. All buffers are local to a run. Normal, error and cancellation paths release them.

- JPEG uses integer 8×8 DCT, baseline or progressive scans and project entropy coding. PNG and APNG use Sub filtering and project DEFLATE. GIF uses palette quantization and LZW.
- WebP uses a VP8 intra profile and a VP8L profile with repeated-pixel runs. Animated WebP wraps 12 lossless frames. HEIC and AVIF use the project's still-image container writer, HEVC intra CABAC or AV1 range coding, in 8 and 10 bits.
- JPEG XL covers YCbCr VarDCT and lossless modular RGB with West prediction. BMP uses 24-bit rows. The encoders implement only the fixed benchmark profiles. In particular the HEVC and AV1 blocks use simplified prediction and DC residuals. Real camera workloads may differ substantially.
- External readers were used only for independent test validation. FFmpeg, the HEIF reader and Pillow decoded generated files. PNG, lossless WebP, lossless JPEG XL, both BMPs and all three animations were compared against the C++ source pixels with GIF palette conversion and BMP row order applied.

## 0.7.6 · Execution and measurement

Preparation verifies length and the full encoded byte fingerprint for every selected input. Warm-up and every measured sample must reproduce the pinned decoded pixel fingerprint. Animation verification covers all frames. Fingerprints detect accidental differences. They are not authentication. The [reference](../src/benchmark_reference.hpp) uses medians of seven warmed runs of the 0.7.4 decoder on Windows x64, AMD EPYC 9V74 with two virtual cores and four logical processors.

- **Auto (Viewer)** measures one input at a time with the viewer's normal internal parallelism. **Single Thread** disables project helper threads in tested decode paths.
- **Multi Thread (Batch)** starts independent jobs together, each using one decoder thread. Auto or a requested power of two from 2 to 64 is capped by hardware and half of available physical memory using a per-input estimate. Reports record the requested policy and actual worker count for each row.
- Standard and Custom warm up once and measure five samples per worker. Extended uses 21. Stress repeats for the requested duration and has no rating. Generation, compression, checks and warm-up are outside individual decoder timings. Batch rate spans the overlapping jobs, including any contention. Median and P95 are per-job latencies. Peak memory covers the entire process.
- Speed is shown in MPix/s or GPix/s. Thumbnail pixels count the scaled image. Animations also report FPS. The fixed reference scores 10,000. JPEG carries 20%, PNG and HEIC 15% each, WebP and AVIF 10% each, JPEG XL and BMP 5% each. Thumbnails and animations each contribute 10%. Each group uses equal logarithmic weights within it.
- Incomplete selections cannot produce an overall score. Compare only complete matching reports. The JSON reader checks suite, profile, mode, SIMD, execution policy, requested jobs, observed worker counts and workloads. It recomputes scores from rates. CPV-1 results cannot be compared to CPV-2.

## 0.7.7 · Audited executable

On AMD EPYC 7763 64-Core Processor with 2 cores and 4 logical processors, the audited portable application ran Standard with Auto (Viewer) and automatic SIMD. It spent 6.10 s preparing the test inputs and peaked at 601.0 MiB for the whole viewer. Scores apply to this runner and run only.

**Overall 8,568** · Photos 8,660 · Thumbnails 8,425 · Animations 8,002

| Category | Test | Performance | Rate | Median ms | P95 ms |
|---|---|---:|---:|---:|---:|
| Photo | JPEG 12 MP baseline | 152.72 MPix/s | 152.72 MPix/s | 78.57 | 79.01 |
| Photo | JPEG 24 MP progressive | 99.30 MPix/s | 99.30 MPix/s | 241.69 | 245.04 |
| Photo | JPEG 48 MP baseline | 233.54 MPix/s | 233.54 MPix/s | 205.53 | 207.53 |
| Photo | PNG 4 MP RGB | 193.57 MPix/s | 193.57 MPix/s | 20.66 | 23.06 |
| Photo | PNG 12 MP RGBA | 145.07 MPix/s | 145.07 MPix/s | 82.72 | 83.18 |
| Photo | WebP 4 MP lossless | 109.10 MPix/s | 109.10 MPix/s | 36.66 | 37.24 |
| Photo | WebP 12 MP lossy | 28.23 MPix/s | 28.23 MPix/s | 425.13 | 427.21 |
| Photo | HEIC 12 MP 8-bit | 33.19 MPix/s | 33.19 MPix/s | 361.52 | 364.34 |
| Photo | HEIC 48 MP 10-bit | 34.79 MPix/s | 34.79 MPix/s | 1379.77 | 1383.51 |
| Photo | AVIF 4 MP 8-bit | 10.62 MPix/s | 10.62 MPix/s | 376.47 | 378.71 |
| Photo | AVIF 12 MP 10-bit | 9.48 MPix/s | 9.48 MPix/s | 1265.18 | 1268.18 |
| Photo | JPEG XL 12 MP lossy | 34.12 MPix/s | 34.12 MPix/s | 351.69 | 360.23 |
| Photo | JPEG XL 24 MP lossless | 23.22 MPix/s | 23.22 MPix/s | 1033.63 | 1048.88 |
| Photo | BMP 12 MP | 1.107 GPix/s | 1106.51 MPix/s | 10.84 | 10.97 |
| Photo | BMP 48 MP | 1.134 GPix/s | 1133.63 MPix/s | 42.34 | 43.23 |
| Thumbnail | JPEG 256 px | 1.85 MPix/s | 37.64 thumb/s | 26.57 | 27.12 |
| Thumbnail | PNG 256 px | 0.410 MPix/s | 8.34 thumb/s | 119.85 | 120.39 |
| Thumbnail | WebP 256 px | 0.111 MPix/s | 2.26 thumb/s | 442.87 | 443.90 |
| Thumbnail | HEIC 256 px | 0.121 MPix/s | 2.46 thumb/s | 406.24 | 421.59 |
| Thumbnail | AVIF 256 px | 0.171 MPix/s | 2.61 thumb/s | 383.07 | 410.66 |
| Thumbnail | JPEG XL 256 px | 0.135 MPix/s | 2.75 thumb/s | 364.26 | 370.97 |
| Thumbnail | GIF 256 px | 7.16 MPix/s | 145.68 thumb/s | 6.86 | 6.95 |
| Thumbnail | Animated WebP 256 px | 0.919 MPix/s | 24.93 thumb/s | 40.11 | 40.61 |
| Thumbnail | APNG 256 px | 2.10 MPix/s | 56.88 thumb/s | 17.58 | 17.86 |
| Thumbnail | BMP 256 px | 3.42 MPix/s | 69.56 thumb/s | 14.38 | 14.53 |
| Animation | GIF 800 x 600 | 107.26 MPix/s | 223.47 FPS | 53.70 | 54.36 |
| Animation | Animated WebP 1080p | 73.10 MPix/s | 35.25 FPS | 340.42 | 346.98 |
| Animation | APNG 1080p | 191.25 MPix/s | 92.23 FPS | 130.11 | 130.74 |

## Regression

- All 160 local Release CTests passed. Both full qualification jobs passed. All 27 focused Windows tests passed, including 35 installer cases and 33,353 installer checks. Machine tests verified upgrades from 47 prior releases including 0.7.4. The audited application passed menu placement, F9, batch job selection, Custom, cancellation, Standard, the three export formats, matching JSON comparison and rejection of incomplete JSON.
- All 28 jobs passed on Linux in Standard Auto, Extended AVX2, single-thread Scalar, concurrent AVX-512 and a one-minute stress run. Linux and Windows matched all encoded and decoded fingerprints. Separate forward and reverse generation passes used address and undefined-behavior sanitizers.
- Public compatibility matched 2,736 expected outcomes. Display and thumbnail each succeeded for 2,711 files including 20 partial results, three base layers and two posters. The 25 known failures comprise nine JXL, six HEIC, five BMP, three GIF, one APNG and one AVIF. The professional survey covered 1,071 inputs with 1,038 displays and 1,039 thumbnails.
- Another 1,002 internet cases matched their prior outcomes, with 977 readable at five thumbnail sizes. All 1,689 vector and animation outcomes matched. The specialist comparison matched 1,962 results including one preview and 244 rejections. All 57 pinned samples matched, with 51 successes. All 8,985 thumbnail hashes on 1,797 rows including repeats matched 0.7.4.
- WebP matched 17,403 frames across 300 animations and 337 frames across seven certification animations. All 6,125 GIF delays matched. The same 19 GIF frames differed from the external reference as in 0.7.4. APNG covered 905 frames in 97 sequences including 18 recoveries. Nine public AVIF tracks covered 124 frames, with 300 additional generated AVIF sequences. JPEG checks covered 144 coding groups, 400 header-gap variants and 63 JPEG XT SDR bases. TIFF dispatch matched 3,412 cases and rejected 237 malformed inputs. Collections overlap.
- Audit compared all 470 clean files and the native viewer, setup and thumbnail binaries with the qualified source and build. All five release assets were downloaded and verified. The stable tag and main point to the same clean commit.
