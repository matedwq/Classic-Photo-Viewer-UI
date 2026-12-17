# P4.2 — Classic Photo Viewer UI 0.0.8 Stable

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.8) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/b04cea1eefbe4e9cbb7532eb737557403521e3e147fe5a7dd7b1bb82631d0d96) · [Windows camera tests](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50127825639) · [Windows upgrade](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50127825506) · [Full checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50127825474) · [Audit](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50140664868) · [Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50140889165)

## Stable verification

The full run passed 148 native Linux tests and 153 native Windows tests,
plus five Linux and six Windows thumbnail tests. The separate Windows
camera job passed 18 focused tests and checked an original per extension.
The upgrade test covered 35 installer cases and migration from 0.0.7.4.
On the same Windows runner, median startup to input idle over 11 trials
was 55.0 ms for the candidate and 56.7 ms for the previous release.

[Release evidence](../tests/native_release_stage.json) records the manifest
hash for 347 production files and the five published assets.

## Camera coverage

The viewer reads sensor data in C++23. File extensions enable discovery,
association and the open dialog. Decoding uses the container signature,
camera identity, geometry and supported coding parameters. The profile
tables cover 325 distinct model strings with 334 entries, including aliases,
sensor sizes and firmware variants. A listed model can have other modes
that the viewer cannot decode. Nikon Z8 TicoRAW was checked separately
and rejected as unsupported. The viewer never uses a JPEG as a substitute
for an unsupported sensor layout.

## Public originals and timings

The [test manifest](../tests/camera_corpus.jsonl) pins 1,000 distinct originals,
24,825,691,548 bytes altogether. The three source columns give counts from
[raw.pixls.us](https://raw.pixls.us/), [rawsamples.ch](https://www.rawsamples.ch/)
and [Photography Blog](https://www.photographyblog.com/). All photographs remain
with their respective owners. The repository includes only URLs and test data.
Download availability and usage terms depend on each host.

Timings are median milliseconds on a four-CPU Linux Release build, one
file at a time with the bytes already in memory. Total is the median of
per-image unpack plus display conversion. The separate medians need
not add up to it. Thumbnail times use a 256-pixel request. These timings
exclude disk access, checksum verification, window drawing and process startup.

| Format | Model strings | Pixls | RawSamples | Photography Blog | Unpack | Render | Total | Thumbnail |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| ARW | 42 | 32 | 9 | 59 | 43.5 | 184.3 | 226.9 | 28.8 |
| CR2 | 40 | 30 | 8 | 62 | 266.7 | 155.5 | 434.4 | 110.5 |
| CR3 | 25 | 35 | 0 | 65 | 155.9 | 219.7 | 382.8 | 127.3 |
| NEF | 38 | 29 | 11 | 60 | 237.9 | 168.7 | 405.8 | 100.9 |
| NRW | 12 | 9 | 3 | 88 | 11.6 | 93.2 | 108.1 | 93.5 |
| ORF | 36 | 30 | 9 | 61 | 281.1 | 122.1 | 419.4 | 46.8 |
| PEF | 30 | 30 | 10 | 60 | 191.8 | 149.7 | 337.8 | 74.9 |
| RAF | 37 | 29 | 10 | 61 | 16.7 | 310.1 | 327.7 | 34.7 |
| RW2 | 43 | 30 | 10 | 60 | 35.7 | 129.0 | 165.0 | 35.5 |
| SRW | 22 | 24 | 7 | 69 | 124.4 | 173.3 | 318.4 | 220.0 |

The [replay tool](../tests/camera_corpus.py) compares raw unsigned 16-bit
samples with reference SHA-256 values measured with rawpy 0.28.0 and
LibRaw 0.22.2. For 993 inputs this covers the complete physical raster.
For seven inputs, three ARW, one CR2 and three NEF, repeated independent
reads varied in unused border bytes. Their manifest entries specify the exact
visible rectangle. The comparison includes every sample in that rectangle.
All 1,000 files also passed display geometry, Properties and original file
integrity checks. These tests do not claim a match with camera picture styles.

The Explorer decoder produced 999 thumbnails. The remaining uncompressed
Nikon D800 file exceeded the 64 MiB shell input limit. It passed full viewer
decoding and the explicit budget rejection test. Two EOS R8 HDR files had
a reduced CRX track instead of a JPEG. That track is decoded independently
for the thumbnail. A full-size fallback must fit the shell pixel limits.

## Parallel rendering comparison

In a separate local comparison the same sources were built with the RAW
worker limit set to one and with the release limit of four. For the first
three manifest entries per extension the test alternated the two builds,
discarded one warmup per image and used three more repetitions. Values
are medians of nine in-memory unpack plus render times in milliseconds.
The smaller subset and the 100-file corpus have different distributions.
A separate full BGRA comparison on the first entry per format matched
byte for byte across the two builds.

| Format | One worker | Up to four workers | Ratio |
| --- | ---: | ---: | ---: |
| ARW | 463.3 | 199.6 | 2.32× |
| CR2 | 634.1 | 464.5 | 1.37× |
| CR3 | 1087.5 | 344.5 | 3.16× |
| NEF | 320.5 | 113.2 | 2.83× |
| NRW | 278.5 | 174.2 | 1.60× |
| ORF | 783.8 | 291.8 | 2.69× |
| PEF | 545.9 | 322.7 | 1.69× |
| RAF | 311.0 | 212.0 | 1.47× |
| RW2 | 369.2 | 149.3 | 2.47× |
| SRW | 244.2 | 114.7 | 2.13× |

## Implementation and limitations

- CR2 restores vertical slices and paired scanlines after SOF3 prediction.
  A short-code prefix table accelerates DC decoding in CR2, DNG and Sony
  lossless tiles. CR3 handles separate sensor planes and tiled CRX data.
  The three-level C-RAW inverse transform includes dequantization, lifting
  and overlapping seams. Fifteen compact RAW examples matched the oracle.
- Nikon and Pentax share table-driven predictor decoding. Sony supports
  independent packed blocks, lossless tiles and 4:2:2 sampling on the
  RX1RM3. Nikon D1X interpolation accounts for rectangular sensor pixels.
- Fujifilm Bayer, X-Trans and Super CCD use separate sampling patterns.
  X-Trans interpolation uses 36 precomputed neighborhoods. Olympus uses
  packed or predictive rows, Panasonic has separate v4, v6 and v8 readers,
  and Samsung SRW3 keeps the spatial predictors in row order.
- Independent tiles, planes, stripes or output scanlines run with up to
  four workers. The renderer keeps a rolling set of rows in linear light.
  Display conversion uses black and white levels, a camera matrix and
  Bradford adaptation followed by the sRGB transfer function.
- Numeric color matrices and nominal levels were checked using independent
  reference metadata. P1100 and GX-1L use approximate related-sensor
  calibration from P1000 and \*ist DL2 respectively. Metadata support varies.
  If no usable gains are present, the renderer assumes daylight. ISO,
  temperature, camera-specific tone curves and firmware can affect color
  and shadow levels. Generic .raw and Canon CR2 mRAW/sRAW are outside scope.

## Reproduction

Build the development branch, then run the following commands. The first
corpus replay requires about 25 GB of disk space and downloads the originals.
Omit --fetch to replay a populated cache offline. --limit 1 runs one
input per extension. The tool verifies all downloaded bytes before decoding.

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release --target camera_raw_tests cr2_tests dng_tests
    ctest --test-dir build -C Release -R '^native_(camera_raw|cr2|dng)$' --output-on-failure
    python3 tests/camera_corpus.py build/camera_raw_tests /path/to/cache --fetch
    python3 tests/cr2_reference.py build/cr2_tests /path/to/canon --reference

For Visual Studio use the executables under build/Release. The optional
CR2 display reference requires rawpy and NumPy in a development environment.
The viewer and provider use no external RAW runtime.

## Additional checks

- A separate NumPy calculation of the same display model sampled 2,205,642
  RGB channel values on 16 images across all ten formats. The maximum absolute
  difference was one 8-bit level. The two original Canon fixtures were also
  checked across every display pixel.
- ASan and UBSan covered the DNG, CR2 and camera tests plus 19 real RAW
  files, including the RX1RM3, EOS R8, D1X, Super CCD and RW2 v8 paths.
- Local comparisons with 0.0.7.4 produced identical BGRA output on three
  HEIC and 29 JPEG files, including all 96 thumbnail comparisons.

## Tested model strings

### ARW

DSC-HX99, DSC-RX0, DSC-RX100, DSC-RX100M4, DSC-RX100M5, DSC-RX100M5A, DSC-RX100M6, DSC-RX10M2, DSC-RX10M3, DSC-RX1R, DSC-RX1RM3, DSLR-A100, DSLR-A200, DSLR-A290, DSLR-A330, DSLR-A350, DSLR-A550, DSLR-A580, DSLR-A700, ILCE-5100, ILCE-6000, ILCE-6300, ILCE-6400, ILCE-6400A, ILCE-7, ILCE-7C, ILCE-7M3, ILCE-7SM2, ILME-FX30, MODEL-NAME, NEX-3N, NEX-5, NEX-C3, SLT-A33, SLT-A35, SLT-A57, SLT-A58, SLT-A77V, ZV-1, ZV-E1, ZV-E10, ZV-E10M2.

### CR2

Canon EOS 1000D, Canon EOS 100D, Canon EOS 350D DIGITAL, Canon EOS 40D, Canon EOS 500D, Canon EOS 5D, Canon EOS 5D Mark II, Canon EOS 5D Mark III, Canon EOS 600D, Canon EOS 60D, Canon EOS 6D, Canon EOS 6D Mark II, Canon EOS 700D, Canon EOS 70D, Canon EOS 77D, Canon EOS 7D, Canon EOS 7D Mark II, Canon EOS 80D, Canon EOS DIGITAL REBEL XS, Canon EOS DIGITAL REBEL XTi, Canon EOS Kiss F, Canon EOS Kiss X4, Canon EOS Kiss X80, Canon EOS M10, Canon EOS M100, Canon EOS M6, Canon EOS REBEL T1i, Canon EOS Rebel T6i, Canon EOS Rebel T7i, Canon EOS-1D Mark III, Canon EOS-1D X, Canon EOS-1Ds Mark II, Canon EOS-1Ds Mark III, Canon PowerShot G1 X, Canon PowerShot G11, Canon PowerShot G3 X, Canon PowerShot G7 X, Canon PowerShot G9 X, Canon PowerShot S90, Canon PowerShot SX60 HS.

### CR3

Canon EOS 200D II, Canon EOS 250D, Canon EOS 850D, Canon EOS 90D, Canon EOS KISS M, Canon EOS M50, Canon EOS M50m2, Canon EOS R, Canon EOS R10, Canon EOS R100, Canon EOS R3, Canon EOS R5, Canon EOS R50, Canon EOS R50 V, Canon EOS R5m2, Canon EOS R6, Canon EOS R6 Mark III, Canon EOS R6m2, Canon EOS R7, Canon EOS R8, Canon EOS RP, Canon EOS Rebel SL3, Canon EOS-1D X Mark III, Canon PowerShot G5 X Mark II, Canon PowerShot G7 X Mark III.

### NEF

COOLPIX A, E5400, E5700, E8400, NIKON 1 J2, NIKON 1 S1, NIKON 1 V2, NIKON D1, NIKON D1H, NIKON D1X, NIKON D200, NIKON D2X, NIKON D2Xs, NIKON D300, NIKON D3100, NIKON D3200, NIKON D3500, NIKON D40, NIKON D500, NIKON D5100, NIKON D5200, NIKON D5300, NIKON D5500, NIKON D5600, NIKON D610, NIKON D70, NIKON D700, NIKON D7000, NIKON D7100, NIKON D7200, NIKON D750, NIKON D7500, NIKON D780, NIKON D800, NIKON Z 50, NIKON Z 6, NIKON Z 7, NIKON Z 7_2.

### NRW

COOLPIX A1000, COOLPIX B700, COOLPIX P1000, COOLPIX P1100, COOLPIX P330, COOLPIX P340, COOLPIX P6000, COOLPIX P7000, COOLPIX P7100, COOLPIX P7700, COOLPIX P7800, COOLPIX P950.

### ORF

C5060WZ, C7070WZ, C8080WZ, E-1, E-20,E-20N,E-20P, E-330, E-400, E-410, E-420, E-450, E-5, E-500, E-510, E-520, E-600, E-620, E-M1, E-M10, E-M10MarkII, E-M1MarkII, E-M1MarkIII, E-M5, E-P1, E-P3, E-P5, E-PL1, E-PL2, E-PL7, E-PL9, OM-1MarkII, SP350, SP550UZ, SP565UZ, TG-5, TG-7, XZ-2.

### PEF

GX-1L, PENTAX \*ist D, PENTAX \*ist DL, PENTAX \*ist DL2, PENTAX \*ist DS, PENTAX K-1, PENTAX K-1 Mark II, PENTAX K-3, PENTAX K-3 II, PENTAX K-3 Mark III, PENTAX K-3 Mark III Monochrome, PENTAX K-5, PENTAX K-5 II, PENTAX K-5 II s, PENTAX K-7, PENTAX K-70, PENTAX K-S1, PENTAX K-S2, PENTAX K-m, PENTAX K-r, PENTAX K-x, PENTAX K100D, PENTAX K100D Super, PENTAX K10D, PENTAX K110D, PENTAX K2000, PENTAX K200D, PENTAX K20D, PENTAX KF, PENTAX KP.

### RAF

FinePix E900, FinePix F550EXR, FinePix F900EXR, FinePix HS10 HS11, FinePix HS30EXR, FinePix S100FS, FinePix S200EXR, FinePix S3Pro, FinePix S5000, FinePix S5500, FinePix S5600, FinePix S6000fd, FinePix S6500fd, FinePix S7000, FinePix S9500, FinePix S9600, FinePix SL1000, FinePixS2Pro, X-A1, X-A10, X-A2, X-E1, X-E2, X-E2S, X-Pro1, X-T1, X-T10, X-T2, X10, X100S, X100T, X20, X30, X70, XF1, XQ1, XQ2.

### RW2

DC-FZ10002, DC-FZ45, DC-G100, DC-G95, DC-GX800, DC-GX880, DC-S1, DC-S1M2ES, DC-TZ200D, DC-TZ202, DC-TZ91, DC-TZ96, DMC-CM1, DMC-FZ100, DMC-FZ1000, DMC-FZ150, DMC-FZ200, DMC-FZ2000, DMC-FZ38, DMC-G1, DMC-G10, DMC-G6, DMC-G7, DMC-G70, DMC-G80, DMC-G85, DMC-GF1, DMC-GF2, DMC-GF3, DMC-GH2, DMC-GH4, DMC-GX1, DMC-GX7, DMC-GX85, DMC-LF1, DMC-LX100, DMC-LX3, DMC-LX7, DMC-TZ60, DMC-TZ70, DMC-TZ71, DMC-ZS40, DMC-ZS60.

### SRW

EK-GN120, EX1, EX2F, NX mini, NX1, NX10, NX100, NX1000, NX11, NX1100, NX20, NX200, NX2000, NX210, NX30, NX300, NX3000, NX300M, NX3300, NX5, NX500, WB2000.
