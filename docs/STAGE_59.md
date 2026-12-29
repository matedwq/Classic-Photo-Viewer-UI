# Stage 59 · Classic Photo Viewer UI 1.5.4

[Stable downloads](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.5.4) · [Development branch](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/stage59-1.5.4) · [Roadmap](ROADMAP_AFTER_1.5.0.md)

Windows x64 (AMD64), Windows ARM64 and macOS 15+ on Apple silicon share the native C++23 sensor readers. The build uses no system RAW service or third-party image decoder. External readers used for independent sample checks are confined to the test environment. The [registry](../src/format_registry.hpp) contains 249 file extensions.

## Changes and field results

A separate viewer run identifies embedded previews. A successful thumbnail or an image with the expected dimensions alone cannot establish that the sensor was decoded. For example, the JPEG preview in sample 883 already had the same dimensions as the final 5,796 × 3,870 crop.

| Affected public files | 1.5.3 | 1.5.4 |
| --- | --- | --- |
| Canon 883, 884, 885, 4178, 4181 | JPEG preview | Develop 16-, 24- and 32-bit floating-point Bayer samples, including Deflate with horizontal byte-plane prediction |
| Sigma fp L 6949 and fp 7273 | JPEG preview | Decode the 14-bit sensor and apply a shared gain map inside the specified rectangle |
| Canon 2204 and 2671 | Open and thumbnail failed | Read paired-row CinemaDNG when tables precede the frame header |
| Sigma fp 7279 and 7282 | Open and thumbnail failed | Recognise the fixed 12-byte trailer on packed 10-bit strips |
| Nexus 5X 1110, X8SE 2989 and HM NOTE 1LTE 3974 | Open and thumbnail failed | Handle the observed orientation and directory anomalies on identified writers |
| Huawei 3472 and Nikon LS-5000 3721 | Full display, no thumbnail | Seek to calibrated bands in uncompressed 16-bit sensor or scanner strips without loading the whole file |
| Sony ILCE-7RM3 3255 | Exceeded the general input limit | Read four-channel Pixel Shift ARQ and use a bounded JPEG read for the thumbnail |

### Sensor integrity

* **Sony ARQ.** The 340,873,216-byte file contains 8,000 × 5,320 sites and four 14-bit samples per site. The viewer checks the model, directory, crop, levels, strip length and end of file, then reads 32 rows at a time. It retains both green readings as a sum with matching black and white levels until normalisation. The recorded crop is 7,952 × 5,304. All four stored channels matched the independent RGBG plane after reordering. Every output sensor triplet matched the corresponding red, green sum and blue. The 256 px thumbnail required 389,639 bytes of reads. Other ARQ bodies and 16-exposure layouts remain unverified.
* **DNG.** Each of the five newly developed floating-point captures contains 23,384,000 sites. An independent extraction using a separate Deflate reader, cumulative byte-plane reconstruction and numeric conversion produced the same binary32 SHA-256 on every capture. The existing uncompressed FP24 file 4183 also matched. The nine other newly developed DNGs matched independently unpacked 16-bit words. These checks precede white balance, colour conversion and display quantisation.
* **Canon.** The corpus includes C-RAW 3280 and the labelled Dual Pixel crop 4691. Files 4643, 4693 and 5636 contain two equal-sized full-resolution CRX tracks. The primary sensor plane in each matched an independent unpacking. The viewer develops the primary exposure. It does not offer post-capture refocusing or parallax adjustment. A separate EOS 5D Mark IV CR2 check (980) and the EOS R5 Mark II file 7881 also matched.
* **Nikon and Sony.** Samples 7738 and 6886 exercise the Nikon high-efficiency streams at approximately three and five bits per site. Lossless Sony examples include 7828, 7829, 7830, 7833 and 7834. Sensor hashes make differences in packing or predictor state visible even when the thumbnail is unchanged.
* **Other cameras.** The replay includes Fujifilm X-Trans and GFX, Panasonic RW2, Leica RWL, OM high-resolution captures and ORI companions, Pentax Pixel Shift, Hasselblad 3FR and FFF, Phase One IIQ, Sigma X3F and mobile DNG. For Apple and Samsung captures, the tests cover the recorded DNG layouts. A phone model alone cannot establish which application or computational photography mode produced the file.
* **Foveon.** For Quattro samples 1111, 2494, 5540 and 6756, direct 1.5.3 replays distinguish earlier changes to the developed image from this release. Sensor, display and 256 px thumbnail hashes match 1.5.3. An external reader interpolates sparse colour planes and replaces selected phase-detection samples before exposing them. The viewer preserves measured values for development. A sensor match is not a guarantee of matching proprietary colour processing.

### Reader boundaries

Floating-point input is accepted only on the supported Bayer layouts. Nonfinite values and unsupported predictor/compression combinations fail validation. The Sigma tile exception allows at most 1 KiB of trailing zeros after an exact end marker. Predictive state resets per padded row. The [generated C++ tests](../tests/stage59_tests.cpp) include signed zero-subfile tags, negative values, subnormals, all three predictor strides, short input, nonfinite values, invalid strips and an invalid large ARQ declaration.

The large DNG thumbnail path requires contiguous, individually checked 16-bit rows. It reads complete horizontal samples in centred bands aligned with the colour pattern. The original 64 MiB shell input budget stays in effect. For the Sigma fp L sample 6949 the reader keeps the 295,181-byte path up to 512 px. A 1,024 px request selects a larger verified JPEG and reads 28,337,922 bytes to produce 1,024 × 681 pixels. Full display still develops the original raster. A memory-only request over the budget can be refused while Explorer or Quick Look succeeds using the seekable file.

The catalogue also lists a Light L16 DNG (2153) above the standard 256 MiB buffered input limit. It is outside the replay count. The large Sony route is restricted to the verified ARQ layout.

### Unverified formats

The [raw.pixls.us catalogue](https://raw.pixls.us/), [RAWSamples](https://rawsamples.ch/index.php/en/), [file format samples](https://sembiance.com/fileFormatSamples/image/) and targeted repository searches did not establish valid original Casio BAY, Phase One CAP, OBM, Pentax PTX, PXN or Rawzor RWZ images. Casio CAM, Pentax PEF and Phase One IIQ are separate formats. A [six-byte signature](https://github.com/theseus-rs/file-type/blob/main/test_data/wikidata/wikidata-28205424-signature-0.rwz) and the [Rawzor product page](https://rawzor.com/rawzor/) do not establish a decodable bitstream. These six extensions remain unregistered.

## Camera coverage

The [camera ledger](stage59-cameras.csv) records 53,216,056,678 bytes across 1,657 distinct files. We repeated the 1,201 earlier inputs and added 456. Of the 1,657, **1,655 produced sensor data, a developed image and a 256 px thumbnail**. Two more files, 3839 and 3978, contain JPEG data under a DNG extension and followed the ordinary JPEG path. They are excluded from the sensor count. The metadata distinguishes 1364 camera and mode labels among the RAW files. The count includes spelling variations and does not measure the number of supported camera models.

| Sensor format | Files |
| --- | ---: |
| RW2 | 402 |
| NEF | 277 |
| DNG | 259 |
| ARW | 206 |
| RAF | 151 |
| CR3 | 110 |
| ORF | 93 |
| PEF | 42 |
| IIQ | 35 |
| RWL | 20 |
| ORI | 19 |
| X3F | 18 |
| 3FR | 11 |
| FFF | 11 |
| ARQ | 1 |

* The sensor column records the width, height and number of stored channels before development. The ledger identifies 780 independent sample matches, 5 independent float conversions and one verified green sum. A further 869 entries have a prior sensor fingerprint only. The display and thumbnail columns contain separate BGRA fingerprints. Full sensor support here means successful unpacking and display of a tested layout. It cannot be inferred for untested capture modes.
* The [thumbnail ledger](stage59-thumbnails.csv) contains **305 successful seekable reads** on 61 inputs at 96, 128, 256, 512 and 1,024 px. Counts in the read column include repeated ranges. The largest source can be much larger than the bytes read for a thumbnail.
* The three supported platforms also ran the 26-file subset, with separate measurements on macOS 15 and 26. All 26 sensor dimensions and sample hashes agreed across hosts and with the full replay. For each host, only files with matching developed pixels and thumbnails on both versions entered the timing comparison. The eight other timings are separate.

## Regression beyond cameras

The sets below overlap. Each count refers to its own manifest. The native checks compare the specified pixels, frame order, dimensions and outcomes, including expected limits. The test sets include intentionally invalid inputs.

* The [public replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52448990120) compared [2,736 distinct files](../tests/compatibility_corpus.jsonl) totalling 35,712,662,275 bytes. The runners reported 57 download failures and 26 length mismatches. The jobs flag every unavailable file for review and remain marked failed. A [local replay](stage59-public-rechecks.csv) checked the original length and SHA-256 of all 83, then repeated both operations on the final build. **All 2,736 recorded outcomes matched**. There were 2,718 display and thumbnail successes, including 31 partial images, four base layers and two posters. The other 18 reproduced known rejections.
* The [previous raster holdout](stage58-holdout.jsonl) had 2,653 images. All matched the [1.5.3 outcomes](stage58-outcomes.tsv) and the saved display and thumbnail fingerprints where available. This includes 16 partial results and 76 known rejections. These were previously seen inputs.
* For [GIF, animated WebP and APNG](../tools/stage48_playback.cpp), serial and buffered results matched for **112,439 frames in 1,864 files**. The [initial list](stage48-motion.jsonl), [additional files](stage48-additional.jsonl) and [Stage 55 set](stage55-motion.jsonl) include 681 GIFs, 651 WebPs and 532 APNGs. Frame checks include the duration and the first loop boundary. This is an internal consistency test.
* All 79 AVIF and 27 JPEG XL [conformance inputs](stage47-public.jsonl) matched the 1.5.3 geometry and fingerprints at six sizes. The scalar and automatic paths agreed on 100 additional JPEG XL cases, including nine rejections. The separate playback probes checked nine AVIF sequences, eight animated JPEG XL files and two progressive stills. The [magnification test](../tools/stage57_zoom.cpp) compared four adjacent tiles against a single request at 4×, 8× and 16× for 131 inputs. Two AVIF grids retained the recorded alpha or colour selection error.
* All 106 [Nikon ND2](stage54-nd2.jsonl) plane and thumbnail comparisons matched. For 1,193 scientific, medical and texture cases the results matched 1.5.3, including 1,013 displays and 1,012 first-size thumbnails. The dedicated stream test also passed for the large [XISF](stage43-xisf.jsonl).
* The [document suite](stage53-documents.jsonl) covered 3,155 records with 2,047 PDFs. It reproduced 2,599 displayed results and 556 known rejections for the tested views. Other pages, embedded fonts and zoom levels may differ.
* All 1,443 [vector and motion cases](stage51-vectors.jsonl) matched in the [four-part replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52450280181), including exact rejection messages. A further 256 [artwork](stage52-artwork.jsonl) and 558 [layered](stage52-layers.jsonl) files matched. The 773 layered cases include 496 layered renders, 247 merged images, 21 previews, six ordinary images and three known rejections.

The [Windows and portable tests](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52448990158), [macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52448990208), [macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52448990162), [Windows source rebuilds](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52448990117) and [folder checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52449862037) used the same production sources. The 256 px and larger DNG requests were rechecked after the final preview selection change. Replays completed earlier for independent codecs remain part of the evidence.

## Camera performance

The [camera job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52448990152) and [macOS 26 follow-up](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52451766644) use the [26-file manifest](stage59-camera-inputs.jsonl). The two releases run on the same host with the same compiler. The probe times a 256 px thumbnail and a full display separately. File transfer, stdin loading and the output digest are outside the timer. Each working pair runs four times per version, alternating the order. Values are geometric means of per-file medians across 18 common inputs. Lower times are faster. Display and thumbnail dimensions and BGRA fingerprints must agree within each pair.

| System | Open, ms | Thumbnail, ms |
| --- | ---: | ---: |
| Windows ARM64 | 249.78 → 249.28 (-0.2%) | 18.20 → 18.11 (-0.5%) |
| macOS 15 arm64 | 352.39 → 348.31 (-1.2%) | 17.49 → 16.51 (-5.6%) |
| Windows x64 (AMD64) | 626.72 → 627.09 (+0.1%) | 25.46 → 25.63 (+0.7%) |
| macOS 26 arm64 | 307.00 → 303.52 (-1.1%) | 14.39 → 14.94 (+3.8%) |

All comparisons show 1.5.3 → 1.5.4. Different host hardware and short runs limit precision. The paired results below keep slow cases visible.

### Windows ARM64 camera files

| Capture | Open, ms | Thumbnail, ms |
| --- | ---: | ---: |
| RWL 807 | 57.38 → 57.41 (+0.1%) | 28.52 → 28.48 (-0.1%) |
| RAF 864 | 195.48 → 197.85 (+1.2%) | 20.95 → 20.87 (-0.4%) |
| X3F 1111 | 278.89 → 288.93 (+3.6%) | 8.68 → 8.44 (-2.9%) |
| RW2 1392 | 105.89 → 104.68 (-1.1%) | 20.37 → 20.32 (-0.2%) |
| RAF 1435 | 566.80 → 570.85 (+0.7%) | 31.30 → 31.52 (+0.7%) |
| IIQ 1972 | 220.20 → 219.68 (-0.2%) | 2.21 → 2.15 (-2.9%) |
| 3FR 2058 | 261.32 → 262.52 (+0.5%) | 5.07 → 5.25 (+3.5%) |
| PEF 2471 | 589.45 → 546.66 (-7.3%) | 68.73 → 68.52 (-0.3%) |
| CR3 3280 | 367.03 → 370.80 (+1.0%) | 58.91 → 59.00 (+0.2%) |
| ORI 3802 | 293.23 → 290.66 (-0.9%) | 17.61 → 17.36 (-1.4%) |
| DNG 4264 | 154.55 → 152.40 (-1.4%) | 65.38 → 65.20 (-0.3%) |
| CR3 4643 | 232.52 → 233.77 (+0.5%) | 42.77 → 42.56 (-0.5%) |
| CR3 4691 | 135.20 → 134.79 (-0.3%) | 31.34 → 31.04 (-1.0%) |
| ORF 5284 | 809.03 → 808.52 (-0.1%) | 17.27 → 17.23 (-0.2%) |
| NEF 6886 | 226.12 → 225.93 (-0.1%) | 8.19 → 8.05 (-1.7%) |
| NEF 7738 | 216.11 → 214.77 (-0.6%) | 4.69 → 4.65 (-0.8%) |
| DNG 7783 | 317.21 → 324.40 (+2.3%) | 28.72 → 28.70 (-0.1%) |
| ARW 7828 | 342.98 → 339.34 (-1.1%) | 10.85 → 10.80 (-0.5%) |
### macOS 15 arm64 camera files

| Capture | Open, ms | Thumbnail, ms |
| --- | ---: | ---: |
| RWL 807 | 66.55 → 71.47 (+7.4%) | 24.87 → 19.30 (-22.4%) |
| RAF 864 | 241.33 → 205.69 (-14.8%) | 15.01 → 13.82 (-7.9%) |
| X3F 1111 | 318.64 → 292.25 (-8.3%) | 5.87 → 6.25 (+6.5%) |
| RW2 1392 | 124.55 → 126.36 (+1.4%) | 14.79 → 13.65 (-7.7%) |
| RAF 1435 | 720.94 → 862.17 (+19.6%) | 36.00 → 36.51 (+1.4%) |
| IIQ 1972 | 294.12 → 285.06 (-3.1%) | 1.98 → 1.78 (-10.1%) |
| 3FR 2058 | 280.69 → 329.24 (+17.3%) | 2.58 → 2.65 (+2.7%) |
| PEF 2471 | 1462.87 → 1571.59 (+7.4%) | 81.17 → 88.32 (+8.8%) |
| CR3 3280 | 409.25 → 389.30 (-4.9%) | 76.97 → 77.27 (+0.4%) |
| ORI 3802 | 490.81 → 467.34 (-4.8%) | 23.94 → 24.27 (+1.4%) |
| DNG 4264 | 317.50 → 278.59 (-12.3%) | 93.70 → 85.89 (-8.3%) |
| CR3 4643 | 393.23 → 356.27 (-9.4%) | 47.26 → 42.53 (-10.0%) |
| CR3 4691 | 216.92 → 198.82 (-8.3%) | 32.39 → 33.25 (+2.7%) |
| ORF 5284 | 1163.93 → 1044.44 (-10.3%) | 21.45 → 17.23 (-19.7%) |
| NEF 6886 | 293.50 → 255.66 (-12.9%) | 10.44 → 6.93 (-33.6%) |
| NEF 7738 | 336.35 → 346.02 (+2.9%) | 3.71 → 3.06 (-17.5%) |
| DNG 7783 | 380.69 → 498.58 (+31.0%) | 36.23 → 37.87 (+4.5%) |
| ARW 7828 | 531.61 → 498.72 (-6.2%) | 6.09 → 7.59 (+24.6%) |
### Windows x64 (AMD64) camera files

| Capture | Open, ms | Thumbnail, ms |
| --- | ---: | ---: |
| RWL 807 | 159.02 → 161.52 (+1.6%) | 30.57 → 30.72 (+0.5%) |
| RAF 864 | 455.03 → 448.27 (-1.5%) | 23.39 → 23.02 (-1.6%) |
| X3F 1111 | 585.26 → 573.46 (-2.0%) | 15.73 → 15.36 (-2.4%) |
| RW2 1392 | 279.43 → 287.82 (+3.0%) | 21.45 → 21.26 (-0.9%) |
| RAF 1435 | 1618.92 → 1625.06 (+0.4%) | 44.36 → 44.61 (+0.6%) |
| IIQ 1972 | 660.12 → 661.00 (+0.1%) | 3.80 → 4.12 (+8.4%) |
| 3FR 2058 | 673.52 → 677.33 (+0.6%) | 10.38 → 10.24 (-1.3%) |
| PEF 2471 | 1267.47 → 1269.90 (+0.2%) | 97.62 → 98.86 (+1.3%) |
| CR3 3280 | 829.38 → 835.46 (+0.7%) | 81.91 → 82.47 (+0.7%) |
| ORI 3802 | 705.43 → 710.44 (+0.7%) | 24.74 → 24.53 (-0.9%) |
| DNG 4264 | 365.07 → 350.55 (-4.0%) | 102.16 → 102.14 (0.0%) |
| CR3 4643 | 595.74 → 599.12 (+0.6%) | 59.19 → 59.16 (-0.1%) |
| CR3 4691 | 348.83 → 355.26 (+1.8%) | 43.60 → 43.65 (+0.1%) |
| ORF 5284 | 1745.51 → 1762.02 (+0.9%) | 23.87 → 24.09 (+0.9%) |
| NEF 6886 | 594.83 → 591.15 (-0.6%) | 17.12 → 17.76 (+3.8%) |
| NEF 7738 | 568.49 → 570.24 (+0.3%) | 5.24 → 5.33 (+1.7%) |
| DNG 7783 | 898.07 → 886.35 (-1.3%) | 40.43 → 40.41 (0.0%) |
| ARW 7828 | 875.83 → 873.52 (-0.3%) | 10.58 → 10.78 (+1.9%) |
### macOS 26 arm64 camera files

| Capture | Open, ms | Thumbnail, ms |
| --- | ---: | ---: |
| RWL 807 | 66.40 → 65.37 (-1.6%) | 19.35 → 21.30 (+10.1%) |
| RAF 864 | 201.82 → 200.80 (-0.5%) | 15.58 → 15.61 (+0.2%) |
| X3F 1111 | 253.44 → 272.66 (+7.6%) | 2.95 → 2.84 (-3.7%) |
| RW2 1392 | 107.87 → 104.25 (-3.4%) | 12.32 → 12.58 (+2.1%) |
| RAF 1435 | 669.69 → 691.95 (+3.3%) | 34.54 → 33.45 (-3.2%) |
| IIQ 1972 | 237.48 → 243.88 (+2.7%) | 1.50 → 2.38 (+58.5%) |
| 3FR 2058 | 258.37 → 264.27 (+2.3%) | 1.56 → 1.71 (+9.7%) |
| PEF 2471 | 1643.95 → 1279.24 (-22.2%) | 67.69 → 70.90 (+4.7%) |
| CR3 3280 | 328.81 → 330.36 (+0.5%) | 71.20 → 66.58 (-6.5%) |
| ORI 3802 | 351.68 → 353.25 (+0.4%) | 17.20 → 17.14 (-0.4%) |
| DNG 4264 | 212.67 → 233.68 (+9.9%) | 82.75 → 92.14 (+11.3%) |
| CR3 4643 | 403.22 → 415.75 (+3.1%) | 47.53 → 41.74 (-12.2%) |
| CR3 4691 | 262.94 → 253.91 (-3.4%) | 36.99 → 34.99 (-5.4%) |
| ORF 5284 | 983.16 → 893.13 (-9.2%) | 16.71 → 17.54 (+5.0%) |
| NEF 6886 | 262.54 → 258.16 (-1.7%) | 7.52 → 8.10 (+7.8%) |
| NEF 7738 | 237.30 → 243.74 (+2.7%) | 2.96 → 2.96 (+0.1%) |
| DNG 7783 | 319.40 → 318.56 (-0.3%) | 31.03 → 30.73 (-1.0%) |
| ARW 7828 | 464.86 → 435.59 (-6.3%) | 5.64 → 6.03 (+6.9%) |
### Additional camera cases

These timings use one 1.5.4 run per input. The old reader could fail, fall back to a JPEG or miss a thumbnail. Comparing the elapsed time of those outcomes would mix different work.

| Input | Display | Thumbnail | Windows ARM64 open / thumbnail, ms | macOS 15 arm64 open / thumbnail, ms | Windows x64 (AMD64) open / thumbnail, ms | macOS 26 arm64 open / thumbnail, ms |
| --- | --- | --- | ---: | ---: | ---: | ---: |
| DNG 885 | 5796 × 3870 | 256 × 171 | 193.76 / 35.70 | 265.82 / 39.32 | 503.46 / 56.77 | 214.11 / 33.83 |
| DNG 2204 | 1920 × 818 | 256 × 109 | 29.76 / 31.96 | 28.74 / 30.64 | 51.07 / 62.81 | 28.00 / 29.02 |
| ARQ 3255 | 7952 × 5304 | 256 × 171 | 203.21 / 11.97 | 472.46 / 15.67 | 551.86 / 12.28 | 203.83 / 6.48 |
| DNG 3472 | 7280 × 5456 | 256 × 192 | 188.47 / 14.23 | 256.14 / 17.18 | 501.92 / 42.08 | 198.77 / 11.77 |
| DNG 3721 | 5354 × 3622 | 256 × 173 | 67.29 / 21.88 | 130.03 / 35.16 | 209.99 / 72.48 | 83.89 / 19.95 |
| DNG 6949 | 9520 × 6328 | 256 × 192 | 2750.89 / 4.19 | 3722.20 / 2.25 | 5873.88 / 4.66 | 2474.38 / 1.97 |
| DNG 7273 | 6000 × 4000 | 256 × 171 | 1105.29 / 121.17 | 1245.45 / 133.61 | 2353.05 / 175.37 | 985.99 / 131.58 |
| DNG 7282 | 3840 × 2160 | 256 × 144 | 485.63 / 493.94 | 467.10 / 440.79 | 909.57 / 933.37 | 350.79 / 391.98 |

## Reading the timings

The main gain is access to sensor data and thumbnail coverage. On the 18 comparable RAW captures, opening and thumbnail times on both Windows machines moved by less than 1%. On macOS 15, opening time decreased by 1.2% and thumbnail time by 5.6%. On macOS 26, opening time decreased by 1.1% and thumbnail time increased by 3.8%. Some DNG layouts still require full sensor development to produce an icon. The 256 px request on input 7282 took 0.39–0.93 seconds across the four hosts. On the larger input 6949, the viewer could read a small JPEG in 2–5 ms for the same request.

* **General throughput.** CPV-2 animation scores fell on Windows x64 (−7.4%) and Windows ARM64 (−5.3%) in the two runs per build. Photo scores rose 1.7% and 0.3% respectively. The benchmark and animation decoders are unchanged. The measurements establish the differences observed on the runners. They cannot isolate the cause.
* **Apple silicon.** With a file at process launch, the geometric mean of 15 first-display medians fell from 214 to 187 ms on macOS 15 and from 511 to 430 ms on macOS 26. The pooled p95 on macOS 26 increased from 855 to 1,014 ms. In an already open window on that host, the mean rose by 1.8%. On public files, HEIC opened about 2% faster on both hosts, while JPEG XL took 5–6% longer.
* **Animation timing.** On macOS 26, preparing 12 surfaces was faster for GIF, slower for APNG and animated WebP. The short presentation check had fewer delays in the middle of the distribution. The longer check found 73 deadlines missed by more than 5 ms, up from 58 in 1,152 transitions. Hosted timing does not establish physical display latency.
* **Directory navigation.** Two first lookups on Windows ARM64 took 19.69 and 5.58 ms in 1.5.3 and 507.22 and 4.96 ms in 1.5.4. The single slow lookup dominates the mean. The median time to select the next file using the index stayed close to 0.001 ms.

## Native regression

| Host | CTest passed | Failed or skipped |
| --- | ---: | ---: |
| Windows x64 (AMD64) | 211 | 0 |
| Windows ARM64 | 211 | 0 |
| macOS 15 arm64 | 207 | 0 |
| Linux x64 | 205 | 0 |
| Linux ARM64 | 205 | 0 |
| macOS 26 arm64 | 207 | 0 |
| **Total** | **1246** | **0** |

The two Linux builds exercise the portable core. Each installed-platform job also verifies the HEIF fixtures in a separate pass. The same production source is exported in three standalone packages and built independently.

## Performance

The reference is 1.5.3. Each pair uses the same host and toolchain. CPV-2 Standard uses automatic SIMD and thread selection. No benchmark data or scoring rules changed. Each Windows build ran twice and each Apple build four times in alternating order. Each host also checked all 28 cases in scalar mode on 1.5.4. Points are arithmetic means across the runs. Higher scores are better. Small differences on shared runners may reflect system load.

| Host | CPU | Photo | Thumbnails | Animation | Overall | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | AMD EPYC 7763 64-Core Processor | 19255.04 → 19585.99 (+1.7%) | 23237.86 → 22821.82 (-1.8%) | 95117.64 → 88079.01 (-7.4%) | 23017.44 → 23114.18 (+0.4%) | 538.21 → 537.95 (0.0%) |
| Windows ARM64 | Cobalt 100 | 26885.06 → 26961.90 (+0.3%) | 30680.03 → 30333.54 (-1.1%) | 139575.25 → 132174.07 (-5.3%) | 32119.97 → 31979.70 (-0.4%) | 542.07 → 542.09 (+0.0%) |
| macOS 15 arm64 | Apple M1 (Virtual) | 35182.98 → 36045.58 (+2.5%) | 43127.94 → 42866.72 (-0.6%) | 161039.43 → 160181.21 (-0.5%) | 41797.77 → 42487.59 (+1.7%) | 806.14 → 808.28 (+0.3%) |
| macOS 26 arm64 | Apple M1 (Virtual) | 42524.76 → 40797.07 (-4.1%) | 47884.98 → 44977.74 (-6.1%) | 185368.73 → 176768.24 (-4.6%) | 49846.44 → 47675.34 (-4.4%) | 905.51 → 908.56 (+0.3%) |

## Thumbnail requests from files on Apple silicon

These tests use the same C++ function as Quick Look. The 12 MP PNG contains RGBA pixels and uses the Sub filter. The HEIC and AVIF thumbnail cases are 12 MP and 4 MP respectively, both 8-bit. JPEG XL is 12 MP lossy. The labels correspond to CPV-2 inputs 4, 7, 9 and 11. Each size was requested in four runs per version with two run orders. The first request includes reading the file. The next nine requests at 256 px and five at every other size provide the median and p95. Each column is an arithmetic mean over the runs. SD measures variation between the four medians. All times are in milliseconds. Lower times are better. The filesystem cache stays enabled. Finder cache hits, drawing and application startup are outside this test. Each output bitmap is compared byte for byte.

| Host | File and edge | First request | Repeat median | Repeat p95 | SD |
| --- | --- | ---: | ---: | ---: | ---: |
| macOS 15 arm64 | PNG 96 px | 33.30 → 34.23 (+2.8%) | 0.47 → 0.48 (+4.2%) | 0.78 → 0.82 (+5.4%) | 0.03 → 0.10 |
| macOS 15 arm64 | PNG 128 px | 32.08 → 32.52 (+1.4%) | 0.42 → 0.56 (+32.0%) | 0.75 → 0.90 (+20.3%) | 0.04 → 0.16 |
| macOS 15 arm64 | PNG 256 px | 32.40 → 34.92 (+7.8%) | 0.48 → 0.49 (+0.8%) | 0.91 → 0.73 (-19.0%) | 0.07 → 0.06 |
| macOS 15 arm64 | PNG 512 px | 33.07 → 34.59 (+4.6%) | 0.57 → 0.67 (+17.9%) | 0.77 → 0.93 (+20.5%) | 0.12 → 0.35 |
| macOS 15 arm64 | PNG 1024 px | 35.35 → 37.63 (+6.5%) | 0.87 → 0.83 (-5.1%) | 1.07 → 1.16 (+8.2%) | 0.11 → 0.12 |
| macOS 15 arm64 | HEIC 96 px | 107.21 → 89.87 (-16.2%) | 0.0136 → 0.0193 (+41.602%) | 0.0861 → 0.0953 (+10.722%) | 0.00 → 0.01 |
| macOS 15 arm64 | HEIC 128 px | 82.17 → 81.46 (-0.9%) | 0.0194 → 0.0287 (+47.882%) | 0.0772 → 0.0945 (+22.500%) | 0.00 → 0.03 |
| macOS 15 arm64 | HEIC 256 px | 78.46 → 83.69 (+6.7%) | 0.0174 → 0.0178 (+2.394%) | 0.0929 → 0.0803 (-13.650%) | 0.00 → 0.00 |
| macOS 15 arm64 | HEIC 512 px | 76.48 → 85.17 (+11.4%) | 0.0274 → 0.0536 (+95.177%) | 0.14 → 0.23 (+67.3%) | 0.00 → 0.04 |
| macOS 15 arm64 | HEIC 1024 px | 93.15 → 90.33 (-3.0%) | 0.33 → 0.42 (+28.8%) | 0.45 → 0.52 (+15.2%) | 0.13 → 0.18 |
| macOS 15 arm64 | AVIF 96 px | 101.58 → 114.97 (+13.2%) | 102.64 → 109.48 (+6.7%) | 110.20 → 118.62 (+7.6%) | 3.10 → 9.99 |
| macOS 15 arm64 | AVIF 128 px | 106.77 → 111.82 (+4.7%) | 108.78 → 120.61 (+10.9%) | 120.62 → 147.55 (+22.3%) | 8.61 → 9.13 |
| macOS 15 arm64 | AVIF 256 px | 105.54 → 103.31 (-2.1%) | 107.53 → 110.44 (+2.7%) | 116.09 → 131.33 (+13.1%) | 7.88 → 11.21 |
| macOS 15 arm64 | AVIF 512 px | 107.49 → 119.43 (+11.1%) | 103.75 → 114.51 (+10.4%) | 114.89 → 124.84 (+8.7%) | 1.99 → 5.54 |
| macOS 15 arm64 | AVIF 1024 px | 108.26 → 114.67 (+5.9%) | 107.84 → 115.55 (+7.1%) | 111.12 → 123.52 (+11.2%) | 2.20 → 5.27 |
| macOS 15 arm64 | JPEG XL 96 px | 22.10 → 20.59 (-6.9%) | 0.0358 → 0.0380 (+6.141%) | 0.12 → 0.16 (+29.3%) | 0.00 → 0.00 |
| macOS 15 arm64 | JPEG XL 128 px | 25.61 → 20.04 (-21.7%) | 0.0499 → 0.0383 (-23.279%) | 0.16 → 0.13 (-19.3%) | 0.01 → 0.01 |
| macOS 15 arm64 | JPEG XL 256 px | 20.42 → 20.22 (-1.0%) | 0.0383 → 0.0369 (-3.597%) | 0.16 → 0.20 (+18.5%) | 0.00 → 0.00 |
| macOS 15 arm64 | JPEG XL 512 px | 25.23 → 20.36 (-19.3%) | 0.0516 → 0.0518 (+0.383%) | 0.19 → 0.20 (+10.0%) | 0.00 → 0.01 |
| macOS 15 arm64 | JPEG XL 1024 px | 32.55 → 26.79 (-17.7%) | 0.31 → 0.29 (-4.1%) | 0.50 → 0.45 (-8.7%) | 0.06 → 0.05 |
| macOS 26 arm64 | PNG 96 px | 30.05 → 28.55 (-5.0%) | 0.24 → 0.24 (-2.8%) | 0.56 → 0.57 (+1.4%) | 0.03 → 0.07 |
| macOS 26 arm64 | PNG 128 px | 29.50 → 29.37 (-0.5%) | 0.30 → 0.24 (-17.3%) | 0.50 → 0.55 (+9.9%) | 0.09 → 0.07 |
| macOS 26 arm64 | PNG 256 px | 30.99 → 29.52 (-4.7%) | 0.23 → 0.22 (-6.0%) | 0.79 → 0.79 (-0.8%) | 0.03 → 0.04 |
| macOS 26 arm64 | PNG 512 px | 30.22 → 28.77 (-4.8%) | 0.30 → 0.26 (-12.4%) | 0.52 → 0.54 (+3.7%) | 0.05 → 0.03 |
| macOS 26 arm64 | PNG 1024 px | 32.55 → 32.40 (-0.5%) | 0.42 → 0.47 (+11.2%) | 1.00 → 1.24 (+24.3%) | 0.02 → 0.12 |
| macOS 26 arm64 | HEIC 96 px | 56.37 → 58.84 (+4.4%) | 0.0156 → 0.0203 (+30.549%) | 0.0977 → 0.0972 (-0.491%) | 0.00 → 0.01 |
| macOS 26 arm64 | HEIC 128 px | 55.67 → 59.05 (+6.1%) | 0.0166 → 0.0196 (+18.021%) | 0.0895 → 0.0881 (-1.547%) | 0.00 → 0.00 |
| macOS 26 arm64 | HEIC 256 px | 63.35 → 65.90 (+4.0%) | 0.0182 → 0.0266 (+45.994%) | 0.0919 → 0.1205 (+31.086%) | 0.00 → 0.01 |
| macOS 26 arm64 | HEIC 512 px | 65.17 → 64.97 (-0.3%) | 0.0434 → 0.0382 (-12.131%) | 0.23 → 0.23 (-1.7%) | 0.01 → 0.01 |
| macOS 26 arm64 | HEIC 1024 px | 72.29 → 69.26 (-4.2%) | 0.1086 → 0.0879 (-19.027%) | 0.22 → 0.16 (-28.4%) | 0.04 → 0.00 |
| macOS 26 arm64 | AVIF 96 px | 100.58 → 114.78 (+14.1%) | 94.73 → 107.63 (+13.6%) | 108.01 → 116.72 (+8.1%) | 4.22 → 16.72 |
| macOS 26 arm64 | AVIF 128 px | 113.21 → 108.22 (-4.4%) | 106.03 → 106.26 (+0.2%) | 115.59 → 114.02 (-1.4%) | 19.43 → 8.15 |
| macOS 26 arm64 | AVIF 256 px | 101.59 → 104.53 (+2.9%) | 95.52 → 108.66 (+13.8%) | 105.46 → 121.69 (+15.4%) | 3.53 → 16.85 |
| macOS 26 arm64 | AVIF 512 px | 103.06 → 110.99 (+7.7%) | 97.23 → 106.98 (+10.0%) | 103.37 → 116.82 (+13.0%) | 2.77 → 10.03 |
| macOS 26 arm64 | AVIF 1024 px | 99.54 → 106.59 (+7.1%) | 106.84 → 102.63 (-3.9%) | 119.53 → 112.74 (-5.7%) | 9.27 → 8.41 |
| macOS 26 arm64 | JPEG XL 96 px | 18.90 → 16.70 (-11.6%) | 0.0409 → 0.0420 (+2.700%) | 0.14 → 0.13 (-8.9%) | 0.01 → 0.01 |
| macOS 26 arm64 | JPEG XL 128 px | 18.60 → 18.25 (-1.9%) | 0.0377 → 0.0529 (+40.331%) | 0.12 → 0.16 (+30.1%) | 0.00 → 0.03 |
| macOS 26 arm64 | JPEG XL 256 px | 24.71 → 21.70 (-12.2%) | 0.0403 → 0.0406 (+0.647%) | 0.15 → 0.16 (+6.7%) | 0.00 → 0.00 |
| macOS 26 arm64 | JPEG XL 512 px | 17.27 → 20.55 (+18.9%) | 0.0570 → 0.0557 (-2.193%) | 0.19 → 0.20 (+2.4%) | 0.01 → 0.01 |
| macOS 26 arm64 | JPEG XL 1024 px | 23.18 → 25.07 (+8.1%) | 0.14 → 0.12 (-10.1%) | 0.64 → 0.62 (-3.9%) | 0.03 → 0.01 |

### Variation in CPV-2 animation scores

These are all individual scores, rounded to the nearest point. The first group ran in the order 1.5.3, 1.5.4, 1.5.4, 1.5.3. Mac hosts also ran a second group with the order reversed. Each column lists a version’s runs in chronological order. Neither the fastest nor the slowest run was discarded.

| Host | 1.5.3 | 1.5.4 |
| --- | ---: | ---: |
| Windows AMD64 | 96,202, 94,033 | 87,795, 88,363 |
| Windows ARM64 | 139,618, 139,533 | 126,537, 137,811 |
| macOS 15 | 156,567, 136,614, 158,366, 192,611 | 165,474, 192,654, 122,962, 159,634 |
| macOS 26 | 173,155, 191,252, 198,000, 179,068 | 184,287, 166,660, 182,327, 173,799 |

### Extra CPV-2 comparison on macOS 26

The first four pairs all scored lower overall in 1.5.4. A [second job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52451766644) ran the same tests with four more pairs on a separate macOS 26 host. Each set used the order A B B A B A A B, with A denoting 1.5.3. The last row gives the arithmetic means of all eight scores per version. These measurements are from virtual machines. The timing of physical displays is outside this test.

| Set | Photo | Thumbnails | Animation | Overall |
| --- | ---: | ---: | ---: | ---: |
| First job | 42,525 → 40,797 (-4.06%) | 47,885 → 44,978 (-6.07%) | 185,369 → 176,768 (-4.64%) | 49,846 → 47,675 (-4.36%) |
| Second job | 48,251 → 51,843 (+7.44%) | 54,633 → 53,391 (-2.27%) | 231,958 → 204,761 (-11.73%) | 57,155 → 59,367 (+3.87%) |
| All pairs | 45,388 → 46,320 (+2.05%) | 51,259 → 49,184 (-4.05%) | 208,663 → 190,764 (-8.58%) | 53,501 → 53,521 (+0.04%) |

## Startup and long sessions

Startup uses the actual executables with the same generated 1920×1080 24-bit BMP. The first pair is listed separately. Ten subsequent launches per version alternate in balanced pairs. The file system cache was not flushed. These are process-level measurements on hosted machines, without a physical cold boot. Windows measures process creation to publication of the image title, sampled by polling. macOS times the built-in AppKit self-test through exit, including image and thumbnail preparation, zoom, display and opening the benchmark UI. Compare versions within one system only. With ten warmed measurements, nearest-rank p95 is the slowest launch.

| Platform | First 1.5.3 → 1.5.4 (ms) | Warm median (ms) | Warm p95 (ms) |
| --- | ---: | ---: | ---: |
| Windows AMD64 | 85.68 → 92.96 | 76.96 → 80.76 | 89.36 → 90.46 |
| Windows ARM64 | 62.10 → 54.13 | 51.99 → 51.92 | 54.80 → 91.65 |
| macOS 15 arm64 | 761.91 → 283.33 | 191.28 → 168.35 | 273.34 → 176.64 |
| macOS 26 arm64 | 835.36 → 492.25 | 682.99 → 412.88 | 795.23 → 651.69 |

The native 1.5.4 test process repeatedly decodes a 640×360 BMP and generates a thumbnail at one of five sizes (96, 128, 256, 512, 1024). It checks every full frame and every thumbnail byte against the first cycle of that size. Windows reports peak working set and macOS reports peak RSS. These are process high-water marks during this workload. The test does not cover every possible long-running UI or codec session.

| Platform | 100 cycles (MiB) | 500 cycles | 1,000 cycles | Total (ms) |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 7.86 | 7.91 | 7.91 | 1032.88 |
| Windows ARM64 | 9.39 | 9.43 | 9.43 | 615.892 |
| macOS 15 arm64 | 8.23 | 9.89 | 9.89 | 332.561 |
| macOS 26 arm64 | 6.28 | 6.28 | 6.28 | 347.201 |

## Binary sizes

KiB, 1.5.3 → 1.5.4. The extension column measures the Explorer DLL or the executable in the Quick Look extension. macOS uses the system package mechanism. The size comparison uses the 1.5.3 package from macOS 15 and the 1.5.4 package from macOS 15. Each startup comparison uses the same host and toolchain for both versions.

| Platform | Viewer | Extension | Installer | Uninstaller |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 | 6946.0 → 6962.0 | 4822.5 → 4836.0 | 13247.0 → 13276.5 | 461.5 → 461.5 |
| Windows ARM64 | 6630.5 → 6645.0 | 4492.0 → 4503.5 | 12587.5 → 12613.5 | 461.0 → 461.0 |
| macOS 15 arm64 | 5973.2 → 5990.5 | 5302.3 → 5319.2 | 5768.7 → 5791.1 | — |

## Navigation in large folders

The [folder test](../tools/stage53_folder.cpp) populates a separate temporary folder for each run with 10,000 supported file names in eight formats, 1,000 unsupported files and 100 directories named like images. The files are empty. The test measures the native selectors without file decoding. It checks both neighbours, wraparound in both directions and list updates after insertion and rename. Windows may reuse its directory index while the change watch remains valid. The Mac reader scans the folder and keeps the two nearest entries.

The [Windows job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52445514043) and both Apple jobs run the two versions twice each in balanced order. In milliseconds, the first column is the mean first lookup, followed by the median and nearest-rank p95 of the 80 following lookups per version. The last column averages the first lookup after each change. Neither selector changed in this release. These first lookups are too variable to establish a change in performance.

| Host | First | Following | Following p95 | After change |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 5.5983 → 5.4954 | 0.0010 → 0.0010 | 0.0011 → 0.0011 | 4.9111 → 5.0233 |
| Windows ARM64 | 12.6334 → 256.0910 | 0.0011 → 0.0010 | 0.0017 → 0.0013 | 5.0080 → 4.3232 |
| macOS 15 arm64 | 16.3428 → 15.5947 | 13.9857 → 14.0216 | 15.8518 → 16.4123 | 15.6409 → 15.3452 |
| macOS 26 arm64 | 17.8174 → 16.2404 | 14.4764 → 14.3098 | 17.3136 → 16.2433 | 16.8991 → 14.8171 |

## Large raster and animation checks

The [large raster test](../tests/large_raster_tests.cpp) streams generated 24-bit BMP input. The table shows a single 256 px thumbnail request per size and version in ms. Maximum read size did not increase and stayed at or below 510,000 bytes. The same suite verifies full-size crops, an overview and viewport access. These single timings indicate scale and can vary substantially.

| Host | 100 MP | 200 MP | 500 MP | 1,000 MP |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 64.32 → 66.44 | 82.28 → 82.29 | 126.81 → 133.07 | 273.84 → 257.77 |
| Windows ARM64 | 62.08 → 64.80 | 79.04 → 79.87 | 114.33 → 114.00 | 227.74 → 227.42 |
| macOS 15 arm64 | 37.25 → 34.29 | 52.81 → 44.80 | 80.72 → 74.34 | 142.93 → 149.81 |
| macOS 26 arm64 | 35.22 → 35.68 | 48.63 → 43.01 | 89.82 → 85.36 | 182.74 → 155.79 |

The [frame test](../tests/stage28_render.cpp) times in-memory rendering. Each value in ms is the average of the two per-run medians. Pixel fingerprints matched in every rendering, focus and colour probe. This measures rendering cost separately from playback pacing.

| Host | GIF | APNG | WebP | SVG motion | Lottie motion |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 0.339 → 0.344 | 0.161 → 0.162 | 0.453 → 0.440 | 1.168 → 1.169 | 0.285 → 0.273 |
| Windows ARM64 | 0.360 → 0.362 | 0.114 → 0.113 | 0.427 → 0.429 | 0.787 → 0.782 | 0.059 → 0.059 |
| macOS 15 arm64 | 0.304 → 0.357 | 0.074 → 0.149 | 0.235 → 0.285 | 0.499 → 0.505 | 0.077 → 0.063 |
| macOS 26 arm64 | 0.321 → 0.317 | 0.104 → 0.091 | 0.322 → 0.318 | 0.579 → 0.539 | 0.088 → 0.078 |

In the [Apple surface test](../tests/stage34_apple.cpp), the animation player advances through 12 GIF frames. The test retains the first 12 surfaces across 16 further loops, releases the player and verifies all retained pixels. Values are the median of four per-run medians and of four per-run maxima, in ms per loop.

| Host | Median | Maximum |
| --- | ---: | ---: |
| macOS 15 arm64 | 0.006 → 0.007 | 4.733 → 3.250 |
| macOS 26 arm64 | 0.006 → 0.006 | 5.438 → 3.492 |

## Animation presentation on Apple silicon

The [AppKit check](../tools/stage55_clock.cpp) records each assignment of the front image in an instrumented build. The probe reads the index carried by the published surface since the worker can already be ahead of it. Pixel readback and checksums run after timing. It holds playback paused, then records when the front image changes relative to its scheduled deadline over two full loops. Both versions run twice each in A B B A order on each OS. Each row covers 48 transitions per version. The checks reject early transitions, missing frames, a changed frame while paused or mismatched frame CRCs across builds or loops. These are application publication times on hosted Macs. Physical panel scanout, refresh cadence and power use are outside this measurement. Lower is better.

| Host | Animation | Median lateness ms | p95 ms | Over 5 ms |
| --- | --- | ---: | ---: | ---: |
| macOS 15 | GIF | 0.230 → 0.517 (+124.5%) | 1.316 → 1.453 (+10.4%) | 1 → 1 |
| macOS 15 | WebP | 0.985 → 0.296 (-69.9%) | 2.025 → 1.755 (-13.4%) | 0 → 0 |
| macOS 15 | APNG | 0.282 → 0.293 (+4.0%) | 0.868 → 0.945 (+9.0%) | 0 → 0 |
| macOS 15 | **Combined** | 0.525 → 0.358 (-31.8%) | 1.491 → 1.271 (-14.8%) | 1 → 1 |
| macOS 26 | GIF | 0.698 → 0.748 (+7.1%) | 14.533 → 17.442 (+20.0%) | 4 → 4 |
| macOS 26 | WebP | 0.687 → 0.256 (-62.7%) | 1.695 → 0.697 (-58.9%) | 0 → 0 |
| macOS 26 | APNG | 0.321 → 0.290 (-9.7%) | 1.698 → 1.059 (-37.6%) | 0 → 0 |
| macOS 26 | **Combined** | 0.585 → 0.383 (-34.5%) | 1.872 → 1.818 (-2.9%) | 4 → 4 |

### Preparation and memory

The [split measurement](../tools/stage55_motion.cpp) uses the same three 12-frame CPV-2 sequences in native C++. Each version runs in four processes with nine measurements per sequence per process. The table compares the 1.5.3 and 1.5.4 viewer paths, including compact-frame expansion. Prepare includes the player and the first image. Active time sums preparation and the next eleven advances inside each run, with no waiting, drawing or hashing on the clock. RSS is the median resident size sampled with the player alive after the last frame. It includes allocator state from earlier sequences. CPV-2 timing in the separate table uses the public decoders and the unchanged benchmark rules. Both paths must match every recorded image digest. Expanding compact rows shifts some work to later frames on the worker queue. Percentage changes are omitted for baselines below 0.01 ms.

| Host | Sequence | Prepare ms | Eleven advances ms | Active median ms | Active p95 ms | RSS MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | GIF | 1.949 → 1.511 (-22.5%) | 0.771 → 0.808 (+4.9%) | 2.962 → 2.505 (-15.4%) | 5.515 → 5.128 (-7.0%) | 24.250 → 23.391 (-3.5%) |
| macOS 15 | WebP | 16.694 → 16.494 (-1.2%) | 4.529 → 4.174 (-7.9%) | 20.354 → 20.570 (+1.1%) | 26.135 → 137.965 (+427.9%) | 105.273 → 103.688 (-1.5%) |
| macOS 15 | APNG | 24.174 → 25.396 (+5.1%) | 3.402 → 3.825 (+12.4%) | 27.450 → 29.519 (+7.5%) | 41.123 → 45.022 (+9.5%) | 148.750 → 151.375 (+1.8%) |
| macOS 26 | GIF | 1.312 → 1.407 (+7.3%) | 0.654 → 0.520 (-20.5%) | 2.130 → 2.295 (+7.8%) | 19.186 → 4.219 (-78.0%) | 18.422 → 16.828 (-8.7%) |
| macOS 26 | WebP | 9.503 → 8.476 (-10.8%) | 2.992 → 2.341 (-21.8%) | 12.763 → 11.667 (-8.6%) | 18.757 → 15.971 (-14.9%) | 85.008 → 85.023 (+0.0%) |
| macOS 26 | APNG | 23.575 → 21.648 (-8.2%) | 2.723 → 2.747 (+0.9%) | 26.826 → 25.468 (-5.1%) | 46.815 → 31.600 (-32.5%) | 123.273 → 123.344 (+0.1%) |

### Extended presentation check on macOS 26

A [separate timing job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52449862012) used the same two source commits and AppKit entry point on a separate macOS 26.7.3 runner (Apple M1 (Virtual)). It started 16 processes per version in four blocks of A B B A B A A B. Each process ran two loops of each animation. All 1,152 transitions per version matched the index and pixel CRC of the original check. No frame changed early. The table keeps the two measurements separate. Each format has 384 observations per build. The last column counts process pairs where the median delay was lower in 1.5.4.

| Animation | Median lateness ms | p95 ms | p99 ms | Over 5 ms | Lower medians out of 16 |
| --- | ---: | ---: | ---: | ---: | ---: |
| GIF | 0.095 → 0.104 | 17.398 → 14.924 | 375.420 → 387.314 | 24 → 23 | 7 |
| Animated WebP | 0.081 → 0.091 | 12.731 → 16.957 | 43.842 → 87.086 | 23 → 35 | 6 |
| APNG | 0.087 → 0.088 | 1.697 → 1.774 | 16.913 → 82.471 | 11 → 15 | 9 |
| **Combined** | 0.089 → 0.093 | 5.625 → 12.869 | 197.749 → 201.765 | 58 → 73 | 7 |

## Paired frame handoff on macOS 26

The [macOS 26.7.3 job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52448990162) alternated the two versions on the same Apple silicon runner in A B B A and B A A B blocks. The [probe](../tools/stage58_surface.cpp) ran eight processes per build, six repetitions per input in each process. The first repetition warms up and is included in the correctness check. The tables cover the remaining 40 measurements per input and version. Samples are generated in memory. The first three rows are photo decodes. The next three measure the sum of preparation, eleven advances and twelve display surface creations through the Mac viewer code. The last three isolate the CPV-2 native decoder path including advances. Readback and input preparation are outside the timer. This separate run is excluded from CPV-2 scores. Lower times are better.

| Input | Total median, ms | Total p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: |
| JPEG 12 MP | 52.251 → 50.719 (-2.9%) | 65.673 → 62.841 (-4.3%) | 5 |
| PNG 12 MP | 36.397 → 36.009 (-1.1%) | 42.813 → 45.906 (+7.2%) | 4 |
| WebP 12 MP | 77.611 → 77.192 (-0.5%) | 114.738 → 103.263 (-10.0%) | 3 |
| GIF | 2.156 → 1.961 (-9.0%) | 3.499 → 3.066 (-12.4%) | 5 |
| Animated WebP | 12.942 → 13.206 (+2.0%) | 17.867 → 16.053 (-10.2%) | 3 |
| APNG | 24.847 → 26.866 (+8.1%) | 30.658 → 37.649 (+22.8%) | 1 |
| GIF decoder | 1.635 → 1.603 (-2.0%) | 2.803 → 3.273 (+16.8%) | 5 |
| WebP animation decoder | 5.658 → 5.964 (+5.4%) | 8.187 → 6.969 (-14.9%) | 2 |
| APNG decoder | 20.631 → 21.977 (+6.5%) | 25.772 → 28.337 (+10.0%) | 2 |

| Animation | Prepare, ms | Advance, ms | Create 12 surfaces, ms |
| --- | ---: | ---: | ---: |
| GIF | 1.087 → 1.113 (+2.4%) | 0.851 → 0.785 (-7.7%) | 0.040 → 0.035 (-12.5%) |
| Animated WebP | 8.025 → 7.946 (-1.0%) | 0.004 → 0.004 (+11.2%) | 4.674 → 5.134 (+9.8%) |
| APNG | 20.370 → 21.343 (+4.8%) | 0.003 → 0.005 (+45.8%) | 4.494 → 4.914 (+9.4%) |

Each phase has its own median. Their sum can differ from the median of the totals. The test retained all twelve providers, released the player reference, then read back and fingerprinted every frame. The outputs matched across both versions and all repetitions. Timing excludes screen scanout and waiting for frame deadlines.

## Time to first display

The [test entry point](../tools/stage52_paint.cpp) calls the original AppKit setup, asynchronous file-open queue, frame preparation and view drawing. The test uses a disposable checkout. The release contains no timing entry point. The command-line test supplies a file at process entry. The deferred test supplies the name through a test environment variable and requests the file immediately after AppKit finishes launching. Earlier tests which passed the file on the command line could let AppKit request it ahead of the test callback. This version checks that there has been no earlier request. Compare versions within this run. It reports both the total time and the portion after the request. The ready-window test pumps the event loop for 350 ms before requesting the first file. For each scenario and input, eight fresh processes run in a balanced order. Each cell gives the median of four times in ms per version. Timing starts inside the C++ entry point and ends when the AppKit display call returns. The filesystem cache stays enabled. This excludes earlier loader work and physical monitor latency.

The summary is the geometric mean of 15 per-file medians. A separate pooled p95 uses the nearest rank across the 60 individual times per build and scenario. The additional GIF row covers its first frame and stays outside both aggregates. Lower times are better.

### macOS 15 arm64

[First display measurements](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52448990208)

| Input | File at launch | Deferred file, full startup | Deferred file, after request | Ready window, after request |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 174.09 → 165.06 (-5.19%) | 215.88 → 182.64 (-15.40%) | 60.57 → 58.01 (-4.22%) | 63.57 → 43.76 (-31.17%) |
| JPEG 24 MP progressive | 250.16 → 214.82 (-14.13%) | 320.47 → 279.80 (-12.69%) | 168.68 → 172.26 (+2.12%) | 164.88 → 166.09 (+0.73%) |
| JPEG 48 MP baseline | 205.65 → 186.32 (-9.40%) | 230.25 → 199.52 (-13.34%) | 84.90 → 87.48 (+3.04%) | 84.57 → 86.40 (+2.16%) |
| PNG 4 MP RGB | 184.73 → 162.25 (-12.17%) | 180.51 → 149.84 (-16.99%) | 42.11 → 40.89 (-2.89%) | 15.81 → 12.45 (-21.25%) |
| PNG 12 MP RGBA | 209.91 → 174.87 (-16.69%) | 181.24 → 192.11 (+5.99%) | 51.96 → 62.88 (+21.02%) | 61.04 → 58.23 (-4.61%) |
| WebP 4 MP lossless | 190.29 → 169.67 (-10.83%) | 189.06 → 163.80 (-13.36%) | 50.72 → 44.63 (-12.02%) | 7.72 → 9.04 (+17.07%) |
| WebP 12 MP lossy | 197.17 → 173.41 (-12.05%) | 234.42 → 210.28 (-10.30%) | 91.22 → 94.25 (+3.32%) | 99.57 → 96.53 (-3.05%) |
| HEIC 12 MP 8-bit | 201.64 → 151.57 (-24.83%) | 218.31 → 209.17 (-4.19%) | 79.53 → 85.71 (+7.76%) | 87.74 → 88.69 (+1.08%) |
| HEIC 48 MP 10-bit | 404.98 → 375.70 (-7.23%) | 507.68 → 449.90 (-11.38%) | 360.48 → 330.52 (-8.31%) | 316.20 → 307.11 (-2.87%) |
| AVIF 4 MP 8-bit | 166.44 → 156.74 (-5.83%) | 262.19 → 241.62 (-7.84%) | 116.74 → 118.44 (+1.45%) | 119.42 → 120.21 (+0.66%) |
| AVIF 12 MP 10-bit | 271.82 → 284.82 (+4.78%) | 378.42 → 370.18 (-2.18%) | 242.43 → 240.60 (-0.75%) | 234.85 → 228.72 (-2.61%) |
| JPEG XL 12 MP lossy | 223.29 → 168.00 (-24.76%) | 196.93 → 163.27 (-17.09%) | 51.21 → 53.44 (+4.36%) | 35.52 → 40.85 (+15.02%) |
| JPEG XL 24 MP lossless | 220.46 → 184.62 (-16.26%) | 213.09 → 196.03 (-8.00%) | 67.14 → 68.88 (+2.59%) | 48.49 → 48.93 (+0.90%) |
| GIF 800 x 600 | 195.25 → 167.19 (-14.37%) | 174.80 → 152.93 (-12.51%) | 42.65 → 39.69 (-6.93%) | 7.27 → 8.46 (+16.39%) |
| BMP 12 MP | 187.69 → 144.40 (-23.06%) | 162.49 → 145.90 (-10.21%) | 40.70 → 42.66 (+4.82%) | 22.19 → 19.98 (-9.95%) |
| BMP 48 MP | 207.30 → 189.33 (-8.67%) | 187.93 → 142.02 (-24.43%) | 50.87 → 44.51 (-12.50%) | 47.14 → 42.83 (-9.14%) |
| **Geometric mean** | 214.28 → 186.93 (-12.76%) | 233.08 → 207.38 (-11.02%) | 81.97 → 82.25 (+0.34%) | 62.75 → 60.32 (-3.88%) |
| **Pooled p95** | 369.29 → 355.83 (-3.64%) | 445.03 → 403.58 (-9.31%) | 305.83 → 301.39 (-1.45%) | 299.81 → 292.71 (-2.37%) |

The 64 launches with a command-line file generated 64 open requests in 1.5.3 and 64 in 1.5.4. Every deferred or ready-window launch generated exactly one request. All 16 display dimensions and pixel CRCs matched between builds in every scenario on this host.

### macOS 26 arm64

[First display measurements](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52448990162)

| Input | File at launch | Deferred file, full startup | Deferred file, after request | Ready window, after request |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 565.34 → 395.05 (-30.12%) | 403.83 → 459.02 (+13.67%) | 176.24 → 143.11 (-18.80%) | 124.60 → 121.89 (-2.18%) |
| JPEG 24 MP progressive | 658.35 → 577.64 (-12.26%) | 596.12 → 514.96 (-13.61%) | 325.64 → 259.82 (-20.21%) | 272.78 → 270.92 (-0.68%) |
| JPEG 48 MP baseline | 753.80 → 657.46 (-12.78%) | 1128.97 → 1136.43 (+0.66%) | 293.06 → 267.49 (-8.73%) | 259.93 → 270.64 (+4.12%) |
| PNG 4 MP RGB | 416.35 → 374.20 (-10.12%) | 345.01 → 246.83 (-28.46%) | 68.47 → 75.26 (+9.91%) | 37.72 → 41.73 (+10.64%) |
| PNG 12 MP RGBA | 510.76 → 408.78 (-19.97%) | 475.59 → 315.83 (-33.59%) | 191.82 → 130.89 (-31.76%) | 111.98 → 114.06 (+1.86%) |
| WebP 4 MP lossless | 391.88 → 319.44 (-18.49%) | 271.51 → 257.72 (-5.08%) | 69.39 → 72.83 (+4.96%) | 36.31 → 39.06 (+7.59%) |
| WebP 12 MP lossy | 406.95 → 339.79 (-16.50%) | 441.64 → 344.50 (-21.99%) | 192.23 → 141.49 (-26.40%) | 167.20 → 161.54 (-3.39%) |
| HEIC 12 MP 8-bit | 422.27 → 325.24 (-22.98%) | 395.82 → 400.80 (+1.26%) | 155.46 → 140.76 (-9.45%) | 125.22 → 135.28 (+8.03%) |
| HEIC 48 MP 10-bit | 1348.07 → 1201.25 (-10.89%) | 1553.27 → 1488.12 (-4.19%) | 559.79 → 490.38 (-12.40%) | 546.98 → 475.34 (-13.10%) |
| AVIF 4 MP 8-bit | 434.99 → 433.46 (-0.35%) | 471.01 → 392.14 (-16.75%) | 194.91 → 145.97 (-25.11%) | 143.27 → 143.12 (-0.11%) |
| AVIF 12 MP 10-bit | 494.30 → 409.03 (-17.25%) | 494.33 → 475.27 (-3.86%) | 280.77 → 274.88 (-2.10%) | 279.92 → 274.47 (-1.95%) |
| JPEG XL 12 MP lossy | 357.11 → 293.52 (-17.81%) | 280.37 → 263.74 (-5.93%) | 95.19 → 100.19 (+5.25%) | 77.70 → 88.04 (+13.31%) |
| JPEG XL 24 MP lossless | 455.72 → 355.41 (-22.01%) | 436.50 → 386.89 (-11.37%) | 198.54 → 168.47 (-15.15%) | 139.20 → 137.35 (-1.33%) |
| GIF 800 x 600 | 294.34 → 250.69 (-14.83%) | 376.36 → 322.95 (-14.19%) | 101.84 → 68.00 (-33.23%) | 22.19 → 20.09 (-9.48%) |
| BMP 12 MP | 418.73 → 335.30 (-19.92%) | 391.30 → 366.99 (-6.21%) | 136.37 → 104.20 (-23.58%) | 71.03 → 75.16 (+5.82%) |
| BMP 48 MP | 535.09 → 524.05 (-2.06%) | 640.81 → 602.41 (-5.99%) | 322.01 → 314.26 (-2.41%) | 249.89 → 254.69 (+1.92%) |
| **Geometric mean** | 511.13 → 429.87 (-15.90%) | 491.35 → 441.14 (-10.22%) | 186.67 → 163.16 (-12.60%) | 137.56 → 140.08 (+1.84%) |
| **Pooled p95** | 855.37 → 1013.58 (+18.50%) | 1237.68 → 1391.94 (+12.46%) | 495.52 → 443.72 (-10.45%) | 459.10 → 432.44 (-5.81%) |

The 64 launches with a command-line file generated 64 open requests in 1.5.3 and 64 in 1.5.4. Every deferred or ready-window launch generated exactly one request. All 16 display dimensions and pixel CRCs matched between builds in every scenario on this host.

### macOS file timings across both test orders

The cells show sums of per-input means in milliseconds for 1.5.3 → 1.5.4. Lower is better. Each host used 15 photo files and 10 thumbnail inputs, with four independent runs per version for each case. The thumbnail columns use repeated requests. The last column includes all 50 combinations of input and size. The filesystem cache stays enabled. Process launch and drawing are excluded. The first open includes the file read and image construction. The repeat column uses the median of the next five opens.

| Host | First open | Repeat open | 256 px | All sizes |
| --- | ---: | ---: | ---: | ---: |
| macOS 15 | 1241.4 → 1302.8 (+4.94%) | 578.0 → 574.5 (-0.62%) | 223.0 → 223.0 (-0.02%) | 1180.9 → 1229.3 (+4.10%) |
| macOS 26 | 1234.7 → 1265.7 (+2.51%) | 427.6 → 434.4 (+1.59%) | 203.1 → 210.6 (+3.69%) | 1108.2 → 1156.4 (+4.35%) |

## Apple silicon file and thumbnail latency

The interleaved comparison uses the [desktop file interfaces](../tools/stage25_mac_io.cpp) in fresh processes. The four generated CPV-2 files are identical for both versions. No input generation, comparison, process start or drawing time is in these measurements. OS cache stays on. For each file the two builds alternate in a balanced order with six processes per version. The JPEG XL decoding changes in this run are identical to the release. Subsequent scientific container changes are included in full regression.

Each cell shows 1.5.3 → 1.5.4 in milliseconds unless noted. First open includes reading the file. Repeat uses the next five opens in the same process. A 64 MiB decoded-image budget means the large files generally require another decode. The first thumbnail measurement at each size is a cache miss. Repeat times include rereading and comparing the complete compressed file before returning a cached bitmap. A new Quick Look process or another file can prevent reuse.

### macOS 15

[Measurements on this host](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52448990208)

| Input | First open | First open p95 | Repeat open | Peak RSS MiB |
| --- | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 67.62 → 69.15 (+2.27%) | 79.35 → 80.63 (+1.61%) | 0.0705 → 0.0871 (+23.42%) | 176.98 → 176.94 (-0.03%) |
| HEIC 48 MP, 10-bit | 284.21 → 278.25 (-2.10%) | 312.90 → 296.62 (-5.20%) | 283.3225 → 271.8515 (-4.05%) | 355.09 → 356.06 (+0.28%) |
| JPEG XL 12 MP, VarDCT | 26.13 → 23.19 (-11.24%) | 28.82 → 26.52 (-7.98%) | 0.1436 → 0.1477 (+2.90%) | 124.68 → 123.12 (-1.25%) |
| JPEG XL 24 MP, Modular | 27.71 → 29.66 (+7.02%) | 31.34 → 31.41 (+0.23%) | 27.8256 → 25.0373 (-10.02%) | 108.70 → 108.51 (-0.17%) |

| Thumbnail | px | First request | First p95 | Repeat | Repeat p95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 96 | 75.21 → 73.05 (-2.86%) | 100.98 → 80.23 (-20.55%) | 0.0134 → 0.0135 (+0.62%) | 0.0727 → 0.0810 (+11.44%) |
| HEIC 12 MP, 8-bit | 128 | 77.86 → 70.49 (-9.46%) | 116.79 → 103.87 (-11.06%) | 0.0137 → 0.0146 (+6.40%) | 0.0764 → 0.0841 (+10.14%) |
| HEIC 12 MP, 8-bit | 256 | 72.02 → 70.74 (-1.77%) | 94.74 → 108.55 (+14.57%) | 0.0166 → 0.0163 (-1.88%) | 0.1110 → 0.0967 (-12.95%) |
| HEIC 12 MP, 8-bit | 512 | 75.74 → 71.63 (-5.44%) | 123.70 → 93.70 (-24.25%) | 0.0286 → 0.0284 (-0.80%) | 0.1300 → 0.1403 (+7.95%) |
| HEIC 12 MP, 8-bit | 1024 | 78.18 → 76.75 (-1.84%) | 96.21 → 86.65 (-9.94%) | 0.2168 → 0.2373 (+9.43%) | 0.3628 → 0.3530 (-2.68%) |
| JPEG XL 12 MP, VarDCT | 96 | 27.38 → 24.31 (-11.21%) | 29.14 → 29.13 (-0.02%) | 0.0367 → 0.0342 (-6.65%) | 0.1364 → 0.1205 (-11.66%) |
| JPEG XL 12 MP, VarDCT | 128 | 26.83 → 24.71 (-7.89%) | 29.66 → 32.78 (+10.51%) | 0.0368 → 0.0357 (-2.95%) | 0.1391 → 0.1267 (-8.88%) |
| JPEG XL 12 MP, VarDCT | 256 | 26.95 → 22.73 (-15.65%) | 31.51 → 27.10 (-14.01%) | 0.0400 → 0.0372 (-6.98%) | 0.1729 → 0.1546 (-10.59%) |
| JPEG XL 12 MP, VarDCT | 512 | 28.39 → 25.14 (-11.44%) | 29.63 → 34.60 (+16.77%) | 0.0496 → 0.0573 (+15.44%) | 0.2035 → 0.2514 (+23.53%) |
| JPEG XL 12 MP, VarDCT | 1024 | 33.57 → 33.63 (+0.17%) | 40.37 → 38.03 (-5.78%) | 0.3242 → 0.2639 (-18.60%) | 0.4312 → 0.3849 (-10.75%) |

Median across processes. At six observations the nearest-rank p95 of first requests is the maximum. Repeat p95 is the median of the within-process p95 values. Peak RSS includes the benchmark harness and its checks. All four image fingerprints matched. All ten thumbnail outputs matched byte for byte across all runs.

### macOS 26

[Measurements on this host](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52448990162)

| Input | First open | First open p95 | Repeat open | Peak RSS MiB |
| --- | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 60.17 → 60.36 (+0.32%) | 65.99 → 65.46 (-0.81%) | 0.0776 → 0.0724 (-6.72%) | 136.57 → 136.59 (+0.01%) |
| HEIC 48 MP, 10-bit | 247.05 → 235.03 (-4.86%) | 264.36 → 291.82 (+10.39%) | 212.5360 → 207.2705 (-2.48%) | 346.62 → 346.63 (+0.00%) |
| JPEG XL 12 MP, VarDCT | 18.25 → 17.56 (-3.77%) | 22.60 → 21.82 (-3.44%) | 0.1245 → 0.1215 (-2.38%) | 111.23 → 111.22 (-0.01%) |
| JPEG XL 24 MP, Modular | 26.22 → 26.78 (+2.12%) | 30.09 → 28.60 (-4.98%) | 19.5976 → 18.9659 (-3.22%) | 108.42 → 107.73 (-0.64%) |

| Thumbnail | px | First request | First p95 | Repeat | Repeat p95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| HEIC 12 MP, 8-bit | 96 | 50.13 → 51.08 (+1.89%) | 56.88 → 51.92 (-8.71%) | 0.0149 → 0.0147 (-1.11%) | 0.0909 → 0.0795 (-12.62%) |
| HEIC 12 MP, 8-bit | 128 | 51.46 → 49.71 (-3.40%) | 55.58 → 52.77 (-5.05%) | 0.0153 → 0.0146 (-4.89%) | 0.0820 → 0.0750 (-8.56%) |
| HEIC 12 MP, 8-bit | 256 | 52.27 → 51.68 (-1.13%) | 58.78 → 53.53 (-8.93%) | 0.0178 → 0.0165 (-7.25%) | 0.1000 → 0.0838 (-16.17%) |
| HEIC 12 MP, 8-bit | 512 | 49.27 → 49.71 (+0.90%) | 56.83 → 52.18 (-8.19%) | 0.0287 → 0.0291 (+1.60%) | 0.1973 → 0.1977 (+0.25%) |
| HEIC 12 MP, 8-bit | 1024 | 56.64 → 55.61 (-1.82%) | 62.26 → 58.95 (-5.31%) | 0.0799 → 0.0817 (+2.30%) | 0.1651 → 0.1659 (+0.48%) |
| JPEG XL 12 MP, VarDCT | 96 | 15.97 → 15.90 (-0.39%) | 18.51 → 22.47 (+21.36%) | 0.0350 → 0.0369 (+5.60%) | 0.1203 → 0.1132 (-5.86%) |
| JPEG XL 12 MP, VarDCT | 128 | 16.17 → 16.74 (+3.52%) | 19.42 → 22.13 (+13.91%) | 0.0363 → 0.0380 (+4.47%) | 0.1322 → 0.1305 (-1.32%) |
| JPEG XL 12 MP, VarDCT | 256 | 18.60 → 17.95 (-3.50%) | 25.77 → 23.42 (-9.15%) | 0.0368 → 0.0363 (-1.42%) | 0.1459 → 0.1369 (-6.13%) |
| JPEG XL 12 MP, VarDCT | 512 | 15.55 → 16.62 (+6.90%) | 20.02 → 25.31 (+26.37%) | 0.0532 → 0.0496 (-6.62%) | 0.1765 → 0.1799 (+1.96%) |
| JPEG XL 12 MP, VarDCT | 1024 | 21.11 → 23.14 (+9.62%) | 30.95 → 25.78 (-16.71%) | 0.1219 → 0.1202 (-1.37%) | 0.4919 → 0.4362 (-11.33%) |

Median across processes. At six observations the nearest-rank p95 of first requests is the maximum. Repeat p95 is the median of the within-process p95 values. Peak RSS includes the benchmark harness and its checks. All four image fingerprints matched. All ten thumbnail outputs matched byte for byte across all runs.

### Public HEIC and JPEG XL files on macOS 15

The [Apple job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52448990208) reads [public samples](../tests/compatibility_corpus.jsonl) with the [file probe](../tools/stage53_files.cpp). It verifies their SHA-256, then compares four fresh processes per version per file in balanced order. The image and thumbnail dimensions and CRC-32, plus the thumbnail alpha flag, must agree on all eight opens. The repeated thumbnail must match the first byte for byte. The first eight samples cover small and large HEIF containers with and without separate thumbnails. The JPEG XL examples include modular predictors, colour spaces, HDR metadata and a preview. These samples are separate from the generated CPV-2 scores.

| Input SHA-256 prefix | Size | Open ms | 256 px ms | Repeat 256 px ms |
| --- | ---: | ---: | ---: | ---: |
| HEIC 8deae321c3b6 | 4000×1848 | 166.70 → 165.68 (-0.61%) | 8.72 → 8.07 (-7.44%) | 0.2842 → 0.3656 (+28.63%) |
| HEIC 381c81913d9f | 8000×6000 | 962.01 → 909.96 (-5.41%) | 1013.02 → 1074.80 (+6.10%) | 1010.4610 → 1017.0090 (+0.65%) |
| HEIC 85b3098fb5b0 | 4242×2828 | 369.44 → 354.74 (-3.98%) | 422.34 → 331.29 (-21.56%) | 0.3320 → 0.3050 (-8.12%) |
| HEIC d4ca85af5574 | 4032×3024 | 713.09 → 730.13 (+2.39%) | 8.83 → 10.00 (+13.26%) | 8.0340 → 10.2158 (+27.16%) |
| HEIC 183072b6bdb7 | 3024×4032 | 902.25 → 862.67 (-4.39%) | 885.04 → 863.97 (-2.38%) | 880.9670 → 854.3475 (-3.02%) |
| HEIC 4a604f5f28de | 3000×4000 | 155.34 → 154.36 (-0.63%) | 4.47 → 4.44 (-0.65%) | 4.3926 → 3.9018 (-11.17%) |
| HEIC 6a185aa94b51 | 7008×4672 | 1889.36 → 1800.08 (-4.73%) | 97.50 → 102.77 (+5.40%) | 99.5272 → 100.4079 (+0.88%) |
| HEIC 7d677d740f93 | 3024×4032 | 546.76 → 555.11 (+1.53%) | 586.37 → 602.92 (+2.82%) | 604.2820 → 599.4595 (-0.80%) |
| JXL 69d2f377330a | 2268×1512 | 424.50 → 442.69 (+4.29%) | 457.39 → 475.68 (+4.00%) | 0.6288 → 0.8519 (+35.48%) |
| JXL e1772c603a30 | 2268×1512 | 379.35 → 412.10 (+8.63%) | 371.85 → 415.95 (+11.86%) | 0.6183 → 0.6335 (+2.46%) |
| JXL a30abf0a98a7 | 2268×1512 | 377.68 → 437.92 (+15.95%) | 373.35 → 448.05 (+20.01%) | 0.5653 → 0.6198 (+9.64%) |
| JXL b86339533a63 | 2268×1512 | 564.69 → 513.27 (-9.11%) | 563.57 → 551.42 (-2.16%) | 0.5320 → 0.5567 (+4.65%) |
| JXL f626d866323d | 2268×1512 | 482.50 → 539.92 (+11.90%) | 517.11 → 501.36 (-3.05%) | 0.8953 → 0.7438 (-16.92%) |
| JXL fc2f06a2c3ef | 2268×1512 | 185.41 → 202.52 (+9.23%) | 24.29 → 19.09 (-21.42%) | 0.1820 → 0.1930 (+6.03%) |
| JXL 9ecb01bed20c | 2268×1512 | 171.36 → 182.22 (+6.34%) | 171.76 → 159.70 (-7.02%) | 0.3217 → 0.1871 (-41.83%) |
| JXL 0ff5da49a712 | 2268×1512 | 102.75 → 103.27 (+0.50%) | 101.91 → 102.80 (+0.87%) | 0.1998 → 0.3204 (+60.38%) |
| **HEIC geometric mean** | 8 inputs | 528.83 → 518.15 (-2.02%) | 96.39 → 95.35 (-1.08%) | 25.4910 → 26.3510 (+3.37%) |
| **JXL geometric mean** | 8 inputs | 292.85 → 309.58 (+5.71%) | 230.14 → 229.44 (-0.30%) | 0.4325 → 0.4473 (+3.42%) |

### Public HEIC and JPEG XL files on macOS 26

The [Apple job](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52448990162) reads [public samples](../tests/compatibility_corpus.jsonl) with the [file probe](../tools/stage53_files.cpp). It verifies their SHA-256, then compares four fresh processes per version per file in balanced order. The image and thumbnail dimensions and CRC-32, plus the thumbnail alpha flag, must agree on all eight opens. The repeated thumbnail must match the first byte for byte. The first eight samples cover small and large HEIF containers with and without separate thumbnails. The JPEG XL examples include modular predictors, colour spaces, HDR metadata and a preview. These samples are separate from the generated CPV-2 scores.

| Input SHA-256 prefix | Size | Open ms | 256 px ms | Repeat 256 px ms |
| --- | ---: | ---: | ---: | ---: |
| HEIC 8deae321c3b6 | 4000×1848 | 138.61 → 139.84 (+0.89%) | 7.63 → 7.75 (+1.49%) | 0.1927 → 0.1927 (+0.03%) |
| HEIC 381c81913d9f | 8000×6000 | 944.82 → 902.70 (-4.46%) | 986.56 → 1000.12 (+1.37%) | 1000.8670 → 967.6850 (-3.32%) |
| HEIC 85b3098fb5b0 | 4242×2828 | 250.23 → 244.06 (-2.46%) | 245.11 → 225.73 (-7.91%) | 0.3023 → 0.2827 (-6.50%) |
| HEIC d4ca85af5574 | 4032×3024 | 573.09 → 581.24 (+1.42%) | 8.11 → 8.03 (-0.92%) | 7.9359 → 7.9367 (+0.01%) |
| HEIC 183072b6bdb7 | 3024×4032 | 840.45 → 842.94 (+0.30%) | 834.38 → 842.85 (+1.01%) | 828.9380 → 837.0645 (+0.98%) |
| HEIC 4a604f5f28de | 3000×4000 | 130.19 → 130.20 (+0.00%) | 4.10 → 3.97 (-3.03%) | 3.9368 → 3.7565 (-4.58%) |
| HEIC 6a185aa94b51 | 7008×4672 | 1962.97 → 1913.95 (-2.50%) | 104.52 → 104.81 (+0.28%) | 103.0205 → 104.6825 (+1.61%) |
| HEIC 7d677d740f93 | 3024×4032 | 615.04 → 560.33 (-8.90%) | 593.50 → 657.02 (+10.70%) | 590.3290 → 617.2855 (+4.57%) |
| JXL 69d2f377330a | 2268×1512 | 481.29 → 461.87 (-4.04%) | 470.65 → 443.69 (-5.73%) | 0.6602 → 0.6720 (+1.79%) |
| JXL e1772c603a30 | 2268×1512 | 478.24 → 453.45 (-5.18%) | 452.81 → 464.12 (+2.50%) | 0.5971 → 0.6053 (+1.37%) |
| JXL a30abf0a98a7 | 2268×1512 | 501.71 → 511.71 (+1.99%) | 532.81 → 528.97 (-0.72%) | 0.5187 → 0.6292 (+21.31%) |
| JXL b86339533a63 | 2268×1512 | 526.72 → 552.70 (+4.93%) | 542.61 → 567.87 (+4.66%) | 1.0406 → 0.7796 (-25.07%) |
| JXL f626d866323d | 2268×1512 | 438.50 → 487.20 (+11.10%) | 436.73 → 509.88 (+16.75%) | 0.6106 → 0.6049 (-0.93%) |
| JXL fc2f06a2c3ef | 2268×1512 | 147.99 → 153.53 (+3.75%) | 17.00 → 19.42 (+14.23%) | 0.1266 → 0.1460 (+15.34%) |
| JXL 9ecb01bed20c | 2268×1512 | 133.74 → 167.37 (+25.14%) | 132.66 → 156.86 (+18.24%) | 0.2263 → 0.2060 (-9.00%) |
| JXL 0ff5da49a712 | 2268×1512 | 130.69 → 142.18 (+8.80%) | 133.40 → 139.31 (+4.43%) | 0.2632 → 0.3355 (+27.43%) |
| **HEIC geometric mean** | 8 inputs | 472.42 → 462.89 (-2.02%) | 86.64 → 86.86 (+0.26%) | 23.4622 → 23.2374 (-0.96%) |
| **JXL geometric mean** | 8 inputs | 301.89 → 318.33 (+5.44%) | 230.95 → 245.93 (+6.49%) | 0.4206 → 0.4322 (+2.75%) |

## Opening files through the Apple viewer

The [file probe](../tools/stage25_mac_io.cpp) opens each input through the viewer’s native Media constructor. Each case ran in both orders, one alternating group per input. This is a different measurement from decoding the entire in-memory CPV-2 suite or starting the viewer and drawing through AppKit. Times are in ms. SD is the population standard deviation across four run medians. The repeated p95 is the mean of the slowest of five opens in each run.

### macOS 15 arm64 file reads

| File | First | Repeat median | Repeat p95 | SD |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 46.70 → 40.15 (-14.0%) | 0.49 → 0.49 (-0.2%) | 0.59 → 0.71 (+20.4%) | 0.04 → 0.03 |
| JPEG 24 MP progressive | 157.68 → 146.81 (-6.9%) | 143.39 → 137.85 (-3.9%) | 164.11 → 161.66 (-1.5%) | 11.07 → 8.50 |
| JPEG 48 MP baseline | 72.72 → 72.08 (-0.9%) | 62.86 → 66.57 (+5.9%) | 66.74 → 77.03 (+15.4%) | 6.21 → 6.53 |
| PNG 4 MP RGB | 18.05 → 6.40 (-64.5%) | 0.09 → 0.06 (-35.3%) | 0.15 → 0.10 (-35.7%) | 0.05 → 0.00 |
| PNG 12 MP RGBA | 37.15 → 43.39 (+16.8%) | 0.72 → 0.71 (-1.7%) | 0.82 → 0.92 (+12.6%) | 0.03 → 0.06 |
| WebP 4 MP lossless | 10.51 → 3.28 (-68.8%) | 0.11 → 0.14 (+32.4%) | 0.20 → 0.27 (+34.4%) | 0.01 → 0.03 |
| WebP 12 MP lossy | 90.70 → 82.73 (-8.8%) | 0.19 → 0.18 (-6.9%) | 0.29 → 0.34 (+15.2%) | 0.03 → 0.01 |
| HEIC 12 MP 8-bit | 101.64 → 92.72 (-8.8%) | 0.08 → 0.10 (+14.7%) | 0.11 → 0.25 (+137.5%) | 0.01 → 0.01 |
| HEIC 48 MP 10-bit | 290.71 → 361.43 (+24.3%) | 306.19 → 300.63 (-1.8%) | 334.48 → 381.81 (+14.2%) | 30.96 → 32.19 |
| AVIF 4 MP 8-bit | 110.72 → 103.08 (-6.9%) | 0.06 → 0.08 (+26.4%) | 0.11 → 0.14 (+29.6%) | 0.01 → 0.03 |
| AVIF 12 MP 10-bit | 184.69 → 189.06 (+2.4%) | 0.14 → 0.14 (-1.9%) | 0.18 → 0.22 (+20.9%) | 0.01 → 0.00 |
| JPEG XL 12 MP lossy | 26.03 → 25.65 (-1.5%) | 0.11 → 0.12 (+5.1%) | 0.17 → 0.16 (-10.2%) | 0.01 → 0.01 |
| JPEG XL 24 MP lossless | 30.61 → 32.16 (+5.1%) | 27.01 → 26.35 (-2.4%) | 32.77 → 30.82 (-6.0%) | 1.97 → 1.44 |
| BMP 12 MP | 15.80 → 18.94 (+19.9%) | 7.28 → 6.93 (-4.8%) | 9.32 → 7.70 (-17.4%) | 0.44 → 0.78 |
| BMP 48 MP | 47.69 → 84.91 (+78.0%) | 29.30 → 34.12 (+16.4%) | 37.87 → 44.98 (+18.8%) | 3.88 → 6.99 |

### macOS 26 arm64 file reads

| File | First | Repeat median | Repeat p95 | SD |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 62.31 → 72.50 (+16.4%) | 0.36 → 0.42 (+15.9%) | 0.79 → 2.00 (+153.3%) | 0.04 → 0.05 |
| JPEG 24 MP progressive | 172.58 → 155.30 (-10.0%) | 133.71 → 132.05 (-1.2%) | 148.49 → 143.98 (-3.0%) | 17.46 → 19.76 |
| JPEG 48 MP baseline | 69.45 → 69.91 (+0.7%) | 46.32 → 44.53 (-3.9%) | 56.64 → 53.18 (-6.1%) | 3.38 → 1.82 |
| PNG 4 MP RGB | 17.29 → 13.31 (-23.0%) | 0.06 → 0.06 (+3.4%) | 0.10 → 0.11 (+11.2%) | 0.00 → 0.01 |
| PNG 12 MP RGBA | 36.46 → 38.67 (+6.1%) | 0.47 → 0.45 (-4.9%) | 0.81 → 0.88 (+7.8%) | 0.01 → 0.03 |
| WebP 4 MP lossless | 9.34 → 7.91 (-15.3%) | 0.12 → 0.14 (+18.4%) | 0.21 → 0.20 (-2.1%) | 0.02 → 0.05 |
| WebP 12 MP lossy | 88.41 → 108.97 (+23.3%) | 0.22 → 0.18 (-15.9%) | 0.25 → 0.23 (-8.5%) | 0.03 → 0.02 |
| HEIC 12 MP 8-bit | 82.02 → 76.51 (-6.7%) | 0.10 → 0.09 (-6.4%) | 0.12 → 0.12 (+3.0%) | 0.02 → 0.02 |
| HEIC 48 MP 10-bit | 243.38 → 291.01 (+19.6%) | 208.13 → 217.17 (+4.3%) | 219.36 → 233.01 (+6.2%) | 8.55 → 7.75 |
| AVIF 4 MP 8-bit | 115.75 → 110.67 (-4.4%) | 0.07 → 0.09 (+22.8%) | 0.12 → 0.12 (-5.3%) | 0.01 → 0.02 |
| AVIF 12 MP 10-bit | 220.99 → 190.89 (-13.6%) | 0.16 → 0.16 (+2.7%) | 0.20 → 0.19 (-6.5%) | 0.02 → 0.02 |
| JPEG XL 12 MP lossy | 29.04 → 27.29 (-6.0%) | 0.14 → 0.13 (-7.7%) | 0.18 → 0.15 (-17.1%) | 0.02 → 0.01 |
| JPEG XL 24 MP lossless | 36.32 → 30.98 (-14.7%) | 19.18 → 19.78 (+3.1%) | 21.37 → 22.53 (+5.4%) | 0.80 → 0.60 |
| BMP 12 MP | 11.37 → 18.80 (+65.4%) | 4.03 → 4.60 (+14.4%) | 4.28 → 5.33 (+24.5%) | 0.61 → 0.61 |
| BMP 48 MP | 39.93 → 52.95 (+32.6%) | 14.58 → 14.59 (+0.1%) | 19.39 → 17.12 (-11.7%) | 2.22 → 1.70 |

## Reproducing the checks

Check out §stage59-1.5.4§ with a SHA-256 capable Git client. Use the [build instructions](RELEASE_1.5.4_README.md#build-the-self-contained-source) and enable testing on the development branch. The [archived workflows](../history/workflows) record host configuration, compiler settings and the baseline commit. The user-facing packages exclude the test corpora.

1. Configure with §cmake -S . -B build -DCMAKE_BUILD_TYPE=Release§, build with §cmake --build build --config Release§ and run §ctest --test-dir build -C Release --output-on-failure§. The [generated camera cases](../tests/stage59_tests.cpp) run without downloads.
2. Build the §stage49_camera§ target separately. Check the original length and SHA-256 from the ledger, then send the bytes on standard input. Use §--samples§ for the sensor hash, §--view§ for the display result and §--sizes§ for both thumbnail interfaces. Append §--arq§ for Sony ARQ. The program writes sample bytes to standard output and results to standard error. The sensor test writes little-endian samples in row order, with interleaved channels where present.
3. For paired measurements, build the same probe from the 1.5.3 development archive commit §2a12593f2178cdd4b29df8baea017d36edc29eefea65f81aaa27edfb9580d7f4§. The [camera runner](../tools/stage59_cameras.py) takes the paths to the old and new probes. Its downloads are limited to the checksummed public subset. The full camera ledger includes fewer than 100 examples of several uncommon formats.
4. The [compatibility runner](../tests/stage57_corpus.py) checks four shards. For any missing download, obtain the exact recorded source, verify its digest and run the same §compatibility_probe§ or §animated_corpus§. A different download at the same URL is insufficient. The [vector replay](../tools/stage59_vectors.py) likewise checks four parts against stored pixel or rejection records.

## CPV-2 by input

All 28 inputs are shown for each host. Values are means of the per-run statistics. SD is the population standard deviation of the per-run medians. Throughput is in GPix/s. Both versions report the recorded rate directly in this unit. The benchmark uses generated files in memory.

### Windows x64 (AMD64)

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 65.95 → 65.59 (-0.5%) | 74.89 → 74.36 (-0.7%) | 0.01 → 0.15 | 0.181955 → 0.182950 (+0.5%) |
| JPEG 24 MP progressive | 225.66 → 227.14 (+0.7%) | 240.66 → 241.52 (+0.4%) | 0.25 → 2.18 | 0.106355 → 0.105673 (-0.6%) |
| JPEG 48 MP baseline | 130.55 → 131.99 (+1.1%) | 141.58 → 154.43 (+9.1%) | 0.57 → 0.11 | 0.367672 → 0.363664 (-1.1%) |
| PNG 4 MP RGB | 11.83 → 11.74 (-0.7%) | 12.15 → 11.98 (-1.4%) | 0.00 → 0.03 | 0.338126 → 0.340648 (+0.7%) |
| PNG 12 MP RGBA | 68.97 → 66.94 (-2.9%) | 73.80 → 67.39 (-8.7%) | 1.04 → 0.01 | 0.174035 → 0.179269 (+3.0%) |
| WebP 4 MP lossless | 3.24 → 3.29 (+1.6%) | 3.39 → 3.33 (-1.9%) | 0.05 → 0.02 | 1.236107 → 1.216595 (-1.6%) |
| WebP 12 MP lossy | 136.44 → 137.01 (+0.4%) | 140.52 → 153.55 (+9.3%) | 0.08 → 0.13 | 0.087953 → 0.087584 (-0.4%) |
| HEIC 12 MP 8-bit | 129.19 → 118.43 (-8.3%) | 136.63 → 124.80 (-8.7%) | 12.83 → 1.32 | 0.093811 → 0.101336 (+8.0%) |
| HEIC 48 MP 10-bit | 553.92 → 511.47 (-7.7%) | 565.21 → 520.26 (-8.0%) | 48.08 → 3.62 | 0.087313 → 0.093852 (+7.5%) |
| AVIF 4 MP 8-bit | 220.23 → 221.90 (+0.8%) | 227.96 → 226.89 (-0.5%) | 0.36 → 0.99 | 0.018163 → 0.018027 (-0.8%) |
| AVIF 12 MP 10-bit | 446.39 → 439.11 (-1.6%) | 491.38 → 450.45 (-8.3%) | 8.90 → 0.77 | 0.026893 → 0.027328 (+1.6%) |
| JPEG XL 12 MP lossy | 34.51 → 34.30 (-0.6%) | 36.75 → 40.70 (+10.7%) | 0.06 → 0.16 | 0.347699 → 0.349838 (+0.6%) |
| JPEG XL 24 MP lossless | 87.32 → 90.29 (+3.4%) | 90.73 → 93.93 (+3.5%) | 1.75 → 0.20 | 0.274962 → 0.265804 (-3.3%) |
| BMP 12 MP | 8.50 → 7.95 (-6.5%) | 9.35 → 8.11 (-13.3%) | 0.41 → 0.05 | 1.415766 → 1.510214 (+6.7%) |
| BMP 48 MP | 31.01 → 31.54 (+1.7%) | 33.76 → 34.30 (+1.6%) | 0.12 → 0.39 | 1.548109 → 1.522242 (-1.7%) |
| JPEG 256 px | 20.94 → 20.85 (-0.4%) | 21.17 → 21.02 (-0.7%) | 0.07 → 0.04 | 0.002348 → 0.002358 (+0.4%) |
| PNG 256 px | 55.83 → 56.63 (+1.4%) | 55.92 → 58.21 (+4.1%) | 0.10 → 0.09 | 0.000880 → 0.000868 (-1.4%) |
| WebP 256 px | 143.74 → 144.93 (+0.8%) | 147.88 → 151.18 (+2.2%) | 0.03 → 2.26 | 0.000342 → 0.000339 (-0.8%) |
| HEIC 256 px | 124.01 → 125.94 (+1.6%) | 134.83 → 131.55 (-2.4%) | 0.20 → 1.15 | 0.000396 → 0.000390 (-1.5%) |
| AVIF 256 px | 222.59 → 224.18 (+0.7%) | 232.83 → 232.34 (-0.2%) | 1.46 → 0.24 | 0.000294 → 0.000292 (-0.7%) |
| JPEG XL 256 px | 40.45 → 39.88 (-1.4%) | 43.28 → 40.64 (-6.1%) | 0.47 → 0.32 | 0.001215 → 0.001233 (+1.4%) |
| GIF 256 px | 1.68 → 1.74 (+3.6%) | 1.72 → 1.80 (+4.6%) | 0.03 → 0.02 | 0.029228 → 0.028213 (-3.5%) |
| Animated WebP 256 px | 7.91 → 8.80 (+11.3%) | 7.99 → 9.75 (+22.0%) | 0.02 → 0.45 | 0.004661 → 0.004201 (-9.9%) |
| APNG 256 px | 8.40 → 8.66 (+3.1%) | 8.66 → 8.94 (+3.2%) | 0.06 → 0.11 | 0.004388 → 0.004255 (-3.0%) |
| BMP 256 px | 10.41 → 10.24 (-1.7%) | 10.68 → 11.06 (+3.6%) | 0.11 → 0.10 | 0.004721 → 0.004802 (+1.7%) |
| GIF 800 x 600 | 2.99 → 3.24 (+8.4%) | 3.24 → 3.65 (+12.6%) | 0.06 → 0.18 | 1.927250 → 1.783574 (-7.5%) |
| Animated WebP 1080p | 13.92 → 14.62 (+5.0%) | 14.85 → 16.41 (+10.5%) | 0.02 → 0.07 | 1.787088 → 1.702308 (-4.7%) |
| APNG 1080p | 34.03 → 37.77 (+11.0%) | 34.93 → 40.15 (+15.0%) | 0.57 → 1.98 | 0.731349 → 0.660639 (-9.7%) |

### Windows ARM64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 57.66 → 57.83 (+0.3%) | 58.45 → 58.92 (+0.8%) | 0.08 → 0.18 | 0.208107 → 0.207519 (-0.3%) |
| JPEG 24 MP progressive | 157.09 → 156.33 (-0.5%) | 157.70 → 159.10 (+0.9%) | 0.34 → 0.25 | 0.152776 → 0.153520 (+0.5%) |
| JPEG 48 MP baseline | 85.69 → 85.11 (-0.7%) | 86.76 → 85.72 (-1.2%) | 0.11 → 0.72 | 0.560132 → 0.564032 (+0.7%) |
| PNG 4 MP RGB | 8.53 → 8.46 (-0.8%) | 8.56 → 8.51 (-0.6%) | 0.05 → 0.03 | 0.469009 → 0.472835 (+0.8%) |
| PNG 12 MP RGBA | 55.99 → 55.91 (-0.1%) | 56.25 → 56.18 (-0.1%) | 0.05 → 0.05 | 0.214319 → 0.214637 (+0.1%) |
| WebP 4 MP lossless | 2.09 → 2.06 (-1.4%) | 2.12 → 2.08 (-1.7%) | 0.00 → 0.03 | 1.916678 → 1.944299 (+1.4%) |
| WebP 12 MP lossy | 83.04 → 83.06 (+0.0%) | 83.48 → 83.34 (-0.2%) | 0.12 → 0.10 | 0.144501 → 0.144471 (0.0%) |
| HEIC 12 MP 8-bit | 96.29 → 95.96 (-0.3%) | 100.59 → 96.37 (-4.2%) | 0.34 → 0.27 | 0.124623 → 0.125051 (+0.3%) |
| HEIC 48 MP 10-bit | 398.67 → 398.37 (-0.1%) | 399.34 → 400.06 (+0.2%) | 0.23 → 1.36 | 0.120399 → 0.120491 (+0.1%) |
| AVIF 4 MP 8-bit | 174.48 → 173.46 (-0.6%) | 175.30 → 173.75 (-0.9%) | 0.00 → 0.02 | 0.022925 → 0.023060 (+0.6%) |
| AVIF 12 MP 10-bit | 327.91 → 327.08 (-0.3%) | 328.61 → 327.68 (-0.3%) | 0.45 → 0.43 | 0.036595 → 0.036689 (+0.3%) |
| JPEG XL 12 MP lossy | 23.03 → 23.16 (+0.6%) | 23.22 → 23.30 (+0.4%) | 0.01 → 0.04 | 0.521069 → 0.518152 (-0.6%) |
| JPEG XL 24 MP lossless | 33.87 → 34.10 (+0.7%) | 35.34 → 36.00 (+1.9%) | 0.61 → 0.87 | 0.708732 → 0.704316 (-0.6%) |
| BMP 12 MP | 6.25 → 6.28 (+0.6%) | 6.44 → 6.33 (-1.7%) | 0.01 → 0.03 | 1.921376 → 1.909400 (-0.6%) |
| BMP 48 MP | 25.83 → 25.84 (+0.0%) | 26.18 → 28.45 (+8.7%) | 0.12 → 0.02 | 1.858238 → 1.857295 (-0.1%) |
| JPEG 256 px | 18.55 → 18.99 (+2.4%) | 18.61 → 19.52 (+4.9%) | 0.06 → 0.49 | 0.002649 → 0.002590 (-2.2%) |
| PNG 256 px | 53.38 → 54.56 (+2.2%) | 53.68 → 56.00 (+4.3%) | 0.25 → 0.20 | 0.000921 → 0.000901 (-2.2%) |
| WebP 256 px | 86.66 → 86.31 (-0.4%) | 87.27 → 88.89 (+1.9%) | 0.35 → 0.11 | 0.000567 → 0.000570 (+0.4%) |
| HEIC 256 px | 104.67 → 103.62 (-1.0%) | 105.08 → 103.89 (-1.1%) | 0.37 → 0.37 | 0.000470 → 0.000474 (+1.0%) |
| AVIF 256 px | 180.27 → 179.53 (-0.4%) | 180.66 → 179.90 (-0.4%) | 0.16 → 0.07 | 0.000364 → 0.000365 (+0.4%) |
| JPEG XL 256 px | 25.52 → 25.75 (+0.9%) | 26.10 → 26.16 (+0.2%) | 0.06 → 0.06 | 0.001926 → 0.001909 (-0.9%) |
| GIF 256 px | 0.92 → 0.91 (-1.6%) | 0.96 → 0.95 (-0.9%) | 0.01 → 0.02 | 0.053360 → 0.054232 (+1.6%) |
| Animated WebP 256 px | 6.35 → 6.33 (-0.4%) | 6.41 → 6.49 (+1.2%) | 0.03 → 0.00 | 0.005802 → 0.005822 (+0.3%) |
| APNG 256 px | 7.25 → 7.30 (+0.7%) | 7.37 → 7.39 (+0.3%) | 0.04 → 0.01 | 0.005086 → 0.005048 (-0.7%) |
| BMP 256 px | 7.74 → 8.53 (+10.2%) | 8.20 → 9.07 (+10.7%) | 0.04 → 1.00 | 0.006351 → 0.005843 (-8.0%) |
| GIF 800 x 600 | 1.97 → 2.25 (+13.9%) | 2.04 → 2.47 (+20.7%) | 0.01 → 0.22 | 2.922143 → 2.589293 (-11.4%) |
| Animated WebP 1080p | 6.72 → 6.93 (+3.1%) | 6.84 → 7.02 (+2.6%) | 0.04 → 0.26 | 3.703518 → 3.597090 (-2.9%) |
| APNG 1080p | 33.84 → 34.20 (+1.1%) | 34.18 → 34.80 (+1.8%) | 0.05 → 0.24 | 0.735352 → 0.727580 (-1.1%) |

### macOS 15 arm64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 40.91 → 41.97 (+2.6%) | 47.65 → 63.74 (+33.8%) | 6.40 → 4.51 | 0.301740 → 0.289164 (-4.2%) |
| JPEG 24 MP progressive | 138.76 → 151.24 (+9.0%) | 154.26 → 168.83 (+9.4%) | 13.86 → 14.80 | 0.174705 → 0.160217 (-8.3%) |
| JPEG 48 MP baseline | 72.06 → 73.83 (+2.5%) | 89.00 → 105.02 (+18.0%) | 12.63 → 15.37 | 0.687845 → 0.675335 (-1.8%) |
| PNG 4 MP RGB | 5.42 → 5.23 (-3.4%) | 6.09 → 6.22 (+2.1%) | 0.36 → 0.76 | 0.741877 → 0.780347 (+5.2%) |
| PNG 12 MP RGBA | 38.60 → 32.76 (-15.1%) | 44.02 → 36.76 (-16.5%) | 4.32 → 1.75 | 0.314777 → 0.367312 (+16.7%) |
| WebP 4 MP lossless | 1.54 → 1.53 (-0.7%) | 3.99 → 1.65 (-58.7%) | 0.20 → 0.05 | 2.634876 → 2.616068 (-0.7%) |
| WebP 12 MP lossy | 82.20 → 77.67 (-5.5%) | 90.50 → 84.50 (-6.6%) | 6.46 → 5.10 | 0.146952 → 0.155136 (+5.6%) |
| HEIC 12 MP 8-bit | 73.71 → 74.94 (+1.7%) | 81.86 → 87.31 (+6.7%) | 8.75 → 12.48 | 0.165150 → 0.163999 (-0.7%) |
| HEIC 48 MP 10-bit | 304.21 → 305.30 (+0.4%) | 329.89 → 336.51 (+2.0%) | 25.13 → 30.41 | 0.158842 → 0.158785 (0.0%) |
| AVIF 4 MP 8-bit | 115.88 → 108.71 (-6.2%) | 124.32 → 133.61 (+7.5%) | 16.73 → 11.97 | 0.035252 → 0.037243 (+5.6%) |
| AVIF 12 MP 10-bit | 228.65 → 208.06 (-9.0%) | 243.59 → 232.04 (-4.7%) | 33.66 → 11.70 | 0.053560 → 0.057861 (+8.0%) |
| JPEG XL 12 MP lossy | 21.48 → 20.34 (-5.3%) | 25.43 → 21.27 (-16.4%) | 3.17 → 2.02 | 0.571383 → 0.596123 (+4.3%) |
| JPEG XL 24 MP lossless | 27.79 → 26.55 (-4.4%) | 30.24 → 29.94 (-1.0%) | 3.80 → 2.58 | 0.879439 → 0.913493 (+3.9%) |
| BMP 12 MP | 6.06 → 5.60 (-7.6%) | 7.16 → 6.23 (-13.0%) | 1.40 → 0.50 | 2.090431 → 2.161121 (+3.4%) |
| BMP 48 MP | 28.20 → 24.70 (-12.4%) | 45.99 → 34.07 (-25.9%) | 4.86 → 3.40 | 1.745515 → 1.977158 (+13.3%) |
| JPEG 256 px | 17.50 → 16.51 (-5.6%) | 19.85 → 18.31 (-7.7%) | 0.90 → 0.46 | 0.002816 → 0.002979 (+5.8%) |
| PNG 256 px | 32.12 → 32.07 (-0.2%) | 33.07 → 33.64 (+1.7%) | 2.64 → 4.66 | 0.001541 → 0.001561 (+1.4%) |
| WebP 256 px | 85.69 → 82.87 (-3.3%) | 98.06 → 92.62 (-5.5%) | 7.73 → 3.31 | 0.000578 → 0.000594 (+2.7%) |
| HEIC 256 px | 79.91 → 73.49 (-8.0%) | 90.17 → 87.61 (-2.8%) | 16.33 → 8.71 | 0.000638 → 0.000677 (+6.1%) |
| AVIF 256 px | 109.21 → 105.83 (-3.1%) | 120.21 → 117.49 (-2.3%) | 14.04 → 7.07 | 0.000610 → 0.000622 (+2.0%) |
| JPEG XL 256 px | 23.11 → 23.92 (+3.5%) | 26.68 → 37.79 (+41.6%) | 3.72 → 2.63 | 0.002183 → 0.002083 (-4.6%) |
| GIF 256 px | 0.88 → 0.83 (-5.5%) | 1.25 → 1.14 (-9.4%) | 0.21 → 0.09 | 0.059761 → 0.059667 (-0.2%) |
| Animated WebP 256 px | 3.20 → 3.06 (-4.2%) | 3.84 → 3.94 (+2.6%) | 0.71 → 0.33 | 0.012088 → 0.012168 (+0.7%) |
| APNG 256 px | 4.97 → 6.01 (+21.1%) | 6.18 → 7.55 (+22.3%) | 0.49 → 1.18 | 0.007494 → 0.006380 (-14.9%) |
| BMP 256 px | 4.47 → 4.32 (-3.3%) | 5.05 → 4.50 (-10.9%) | 1.87 → 0.91 | 0.012896 → 0.012050 (-6.6%) |
| GIF 800 x 600 | 1.73 → 1.72 (-0.7%) | 2.41 → 2.35 (-2.7%) | 0.29 → 0.28 | 3.412619 → 3.422669 (+0.3%) |
| Animated WebP 1080p | 8.10 → 7.85 (-3.1%) | 9.07 → 9.07 (0.0%) | 1.15 → 0.97 | 3.136245 → 3.222298 (+2.7%) |
| APNG 1080p | 21.84 → 23.86 (+9.2%) | 24.98 → 27.93 (+11.8%) | 1.91 → 5.90 | 1.148819 → 1.096768 (-4.5%) |

### macOS 26 arm64

| Input | Median ms | p95 ms | SD ms | GPix/s |
| --- | ---: | ---: | ---: | ---: |
| JPEG 12 MP baseline | 39.35 → 44.43 (+12.9%) | 49.32 → 52.95 (+7.4%) | 5.47 → 7.15 | 0.310597 → 0.277836 (-10.5%) |
| JPEG 24 MP progressive | 133.42 → 139.98 (+4.9%) | 143.98 → 149.70 (+4.0%) | 12.84 → 7.12 | 0.181726 → 0.171897 (-5.4%) |
| JPEG 48 MP baseline | 54.68 → 67.65 (+23.7%) | 64.17 → 77.69 (+21.1%) | 3.77 → 7.56 | 0.881966 → 0.717603 (-18.6%) |
| PNG 4 MP RGB | 4.92 → 4.89 (-0.7%) | 5.37 → 5.29 (-1.4%) | 0.44 → 0.47 | 0.819578 → 0.826205 (+0.8%) |
| PNG 12 MP RGBA | 36.32 → 34.85 (-4.0%) | 42.99 → 42.88 (-0.3%) | 5.81 → 3.59 | 0.337846 → 0.348450 (+3.1%) |
| WebP 4 MP lossless | 0.88 → 0.76 (-13.1%) | 1.12 → 1.02 (-8.9%) | 0.31 → 0.13 | 5.153780 → 5.381770 (+4.4%) |
| WebP 12 MP lossy | 75.41 → 76.79 (+1.8%) | 80.93 → 84.99 (+5.0%) | 6.06 → 3.57 | 0.160249 → 0.156616 (-2.3%) |
| HEIC 12 MP 8-bit | 61.67 → 61.15 (-0.8%) | 67.90 → 71.41 (+5.2%) | 10.04 → 3.64 | 0.199594 → 0.196932 (-1.3%) |
| HEIC 48 MP 10-bit | 245.40 → 251.25 (+2.4%) | 297.51 → 308.63 (+3.7%) | 32.83 → 28.78 | 0.199128 → 0.193588 (-2.8%) |
| AVIF 4 MP 8-bit | 103.95 → 120.35 (+15.8%) | 131.00 → 132.40 (+1.1%) | 8.78 → 28.29 | 0.038762 → 0.034897 (-10.0%) |
| AVIF 12 MP 10-bit | 203.10 → 205.59 (+1.2%) | 217.92 → 227.66 (+4.5%) | 18.96 → 11.83 | 0.059605 → 0.058559 (-1.8%) |
| JPEG XL 12 MP lossy | 17.77 → 19.67 (+10.7%) | 21.25 → 21.95 (+3.3%) | 4.23 → 1.57 | 0.714752 → 0.613777 (-14.1%) |
| JPEG XL 24 MP lossless | 20.26 → 21.31 (+5.2%) | 22.12 → 22.62 (+2.3%) | 3.76 → 1.07 | 1.221757 → 1.128977 (-7.6%) |
| BMP 12 MP | 3.69 → 3.57 (-3.1%) | 4.55 → 4.08 (-10.4%) | 0.24 → 0.71 | 3.267258 → 3.503893 (+7.2%) |
| BMP 48 MP | 14.51 → 14.41 (-0.7%) | 16.56 → 18.17 (+9.7%) | 1.47 → 1.70 | 3.339303 → 3.380927 (+1.2%) |
| JPEG 256 px | 19.79 → 18.41 (-7.0%) | 21.25 → 20.61 (-3.0%) | 1.69 → 1.97 | 0.002504 → 0.002701 (+7.9%) |
| PNG 256 px | 31.18 → 32.98 (+5.8%) | 34.65 → 43.47 (+25.5%) | 2.42 → 3.92 | 0.001586 → 0.001512 (-4.7%) |
| WebP 256 px | 77.57 → 78.27 (+0.9%) | 80.92 → 90.20 (+11.5%) | 7.92 → 4.58 | 0.000640 → 0.000630 (-1.5%) |
| HEIC 256 px | 67.18 → 71.78 (+6.8%) | 85.53 → 78.91 (-7.7%) | 6.84 → 15.47 | 0.000740 → 0.000722 (-2.4%) |
| AVIF 256 px | 115.40 → 121.02 (+4.9%) | 125.95 → 148.72 (+18.1%) | 14.75 → 17.75 | 0.000578 → 0.000555 (-3.9%) |
| JPEG XL 256 px | 19.82 → 23.58 (+18.9%) | 23.02 → 26.10 (+13.4%) | 2.31 → 2.42 | 0.002514 → 0.002107 (-16.2%) |
| GIF 256 px | 0.68 → 0.80 (+17.9%) | 0.71 → 1.01 (+42.7%) | 0.22 → 0.18 | 0.079977 → 0.064445 (-19.4%) |
| Animated WebP 256 px | 1.62 → 2.29 (+41.9%) | 1.91 → 2.64 (+38.1%) | 0.30 → 0.53 | 0.023474 → 0.016815 (-28.4%) |
| APNG 256 px | 5.67 → 5.16 (-9.0%) | 6.80 → 5.80 (-14.8%) | 1.43 → 1.36 | 0.006839 → 0.007558 (+10.5%) |
| BMP 256 px | 4.08 → 4.07 (-0.3%) | 4.93 → 4.93 (+0.0%) | 0.45 → 0.60 | 0.012192 → 0.012393 (+1.6%) |
| GIF 800 x 600 | 1.65 → 1.53 (-7.3%) | 2.00 → 2.03 (+1.5%) | 0.29 → 0.19 | 3.577171 → 3.807085 (+6.4%) |
| Animated WebP 1080p | 5.40 → 6.37 (+18.0%) | 6.28 → 7.26 (+15.6%) | 0.34 → 0.50 | 4.628832 → 3.930682 (-15.1%) |
| APNG 1080p | 21.91 → 22.95 (+4.8%) | 23.52 → 29.32 (+24.6%) | 1.30 → 1.86 | 1.139903 → 1.091478 (-4.2%) |

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.5.4) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/52453012798)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files were downloaded again through their public URLs. Their SHA-256 and byte lengths matched. The three downloaded source kits also matched the verified export file by file. The Windows updater selected the corresponding setup file for each architecture from 1.5.3 and skipped the update from 1.5.4.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.5.4-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.4/ClassicPhotoViewer-1.5.4-Windows-ARM64-source.zip) | 1828049 | `f74853e7847a94a95d576663f1dd2dbf20da452568b960380765329226020e05` |
| [ClassicPhotoViewer-1.5.4-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.4/ClassicPhotoViewer-1.5.4-Windows-x64-AMD64-source.zip) | 1829018 | `7b05ae7817bf688bdb498a5447b258a6acfa171b316fd240d0c943d1b08cb891` |
| [ClassicPhotoViewer-1.5.4-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.4/ClassicPhotoViewer-1.5.4-macOS-Apple-silicon-arm64-source.zip) | 1677936 | `b80d5bb87346821b8327562fad5526a7549dc981219b46fd7467f2541ade2242` |
| [ClassicPhotoViewer-1.5.4-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.4/ClassicPhotoViewer-1.5.4-macOS-Apple-silicon-arm64.pkg) | 5930071 | `5d52e9587246a30a3bd03d61f8172268e65610191adff304ba5f20b1064098ee` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.4/ClassicPhotoViewerSetup-arm64.exe) | 12916224 | `9af05b4dde00d6342b4487466dc6898b88a6d03ab8ad8c43fbde6aa85afcd158` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.5.4/ClassicPhotoViewerSetup.exe) | 13595136 | `3c1e956823c88a0466dda55247006c7fe279258f33462ea3aec1c742d5e01cf2` |
