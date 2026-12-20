# Classic Photo Viewer UI 0.2.0 Stable

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.2.0) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/56596bc5c12b4ce3c6e99d87be0e47b57ee445d9bc25aec14706abaeec4ccfa2)

[Full regression](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50598805487) · [Windows installation](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50598805480) · [RAW and professional formats](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50598805485) · [Independent audit](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50606277452) · [Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50606421836)

## What changed

The portable viewer, installer and Explorer provider use our native C++23.
The [release README](RELEASE_0.2.0_README.md) describes the supported subsets.
The registration list grew from 95 to 102 extensions. The installer retains old choices.
Only recognised headers and supported recording modes enable sensor decoding.

* Phase One IIQ includes selected S and L back layouts. The code reads the
  indexed rows, predictors and black corrections. Leaf MOS supports selected
  uncompressed and two-component lossless JPEG streams. Hasselblad FFF
  includes 16-bit and differential layouts. Kodak support includes EasyShare
  KDC and DCS 65000 DCR data. ORI shares the Olympus reader. A generic RAW
  suffix can identify a Panasonic or Leica container only after validation.
* Additional Canon reduced CR2, CR3, Nikon HE, Sony, Fujifilm, Olympus,
  Panasonic and Leica profiles include alternate recording sizes.
  The table contains 204 additional camera/geometry entries plus 28 CR2
  layout entries. Entries can share a camera model. Selected RAF, ORF and FFF
  geometries use a higher sensor limit. X-Trans groups taps by channel and
  maps offsets to a five-line ring while preserving accumulation order.
* DNG adds selected required constant-defect correction, rectilinear warp
  and stage-three RGB gain maps. A three-row ring preserves the original
  defect neighbourhood. A reduced linear buffer serves thumbnail corrections.
  DJI version padding, Leica strip padding and selected SOF3 precision
  differences are handled explicitly.

## Additional camera survey

[454 SHA-256 pinned files](../tests/p60_raw_corpus.jsonl) from
[raw.pixls.us](https://raw.pixls.us/) span 21 extensions. Selection favoured
missing models and modes, excluding known corpus hashes. 394 were used
during development. The other 60 were tested after freezing the reader.
These counts describe these samples only. The public pool did not supply
100 distinct samples per new extension. One further CRW was unavailable.
Only URLs, camera and mode labels, hashes and results accompany the tests.

The [offline probe](../tests/p60_raw_probe.cpp) accepts a single file on stdin.
Its `--samples` mode writes the unpacked little-endian 16-bit words to stdout.
Compare SHA-256 directly for exact matches. For active comparisons use
the recorded raw height, raw width, crop height, crop width, top and left,
then the channels emitted by the probe. The independent test reference was
LibRaw 0.22.2 via rawpy 0.28.0, used offline for measurements and camera
calibration data. No external decoder or test dependency is linked into
the application, installer or provider.

| File suffix | Files | Sensor 0.1.9 | Sensor 0.2.0 | Any display 0.2.0 | Thumb 0.1.9 | Thumb 0.2.0 | Exact sensor | Active match |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 3FR | 6 | 0 | 6 | 6 | 0 | 6 | 6 | 0 |
| ARW | 42 | 4 | 40 | 41 | 41 | 41 | 39 | 1 |
| CR2 | 38 | 2 | 31 | 35 | 35 | 35 | 31 | 0 |
| CR3 | 35 | 30 | 34 | 35 | 35 | 35 | 34 | 0 |
| CRW | 17 | 1 | 1 | 1 | 1 | 1 | 1 | 0 |
| DCR | 5 | 0 | 5 | 5 | 0 | 5 | 5 | 0 |
| DNG | 24 | 9 | 20 | 22 | 19 | 22 | 19 | 1 |
| FFF | 11 | 0 | 11 | 11 | 0 | 11 | 11 | 0 |
| GPR | 5 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| IIQ | 35 | 0 | 11 | 15 | 35 | 35 | 11 | 0 |
| KDC | 5 | 0 | 5 | 5 | 0 | 5 | 5 | 0 |
| MDC | 1 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| MOS | 4 | 0 | 3 | 3 | 0 | 3 | 3 | 0 |
| NEF | 45 | 3 | 38 | 41 | 39 | 41 | 23 | 10 |
| ORF | 24 | 6 | 23 | 24 | 21 | 24 | 23 | 0 |
| ORI | 19 | 10 | 19 | 19 | 19 | 19 | 19 | 0 |
| PEF | 6 | 6 | 6 | 6 | 6 | 6 | 6 | 0 |
| RAF | 36 | 5 | 34 | 36 | 35 | 36 | 34 | 0 |
| RAW | 49 | 0 | 10 | 17 | 7 | 18 | 10 | 0 |
| RW2 | 35 | 1 | 34 | 35 | 35 | 35 | 34 | 0 |
| RWL | 12 | 0 | 9 | 12 | 3 | 12 | 9 | 0 |
| ALL | 454 | 77 | 340 | 369 | 331 | 390 | 323 | 12 |

All 340 sensor results also produced displays and thumbnails. The 323 exact
and 12 active matches are disjoint. Ten Nikon and one Sony comparison exclude
non-image margins. Apple ProRAW uses three active channels against a padded
four-channel reference. Five Nikon HE files had no independent reference.
The holdout set contributed 12 exact matches, including a Hasselblad X2D 100C.
There was no lost sensor or thumbnail success in the 454-file set.

The 369 displays include 17 explicitly labelled embedded previews and
12 ordinary JPEG or TIFF images found by signature. The latter include
Raspberry Pi JPEG files with appended data, four TIFF views in IIQ containers
and a JPEG using a DNG extension. The CRW success in the survey is a DNG
by signature. Neither these counts nor the thumbnails certify general
CRW or IIQ support. 85 files had no display and 64 had no thumbnail.
Remaining gaps include untagged dumps, many IIQ variants, some CR3, lossy
RAF and sRAW layouts, GPR and MDC. K25, BAY, CAP, EIP and R3D have no new
decoder. There is no general Pixel Shift fusion. Previously supported SRF,
X3F, NRW and SRW remain subject to their earlier layout limits.

Raw word equality measures unpacking. White balance, highlight handling,
demosaicing, lens correction and displayed colour are separate. Calibration
is approximate, especially for Nikon HE and GFX100RF family matrices.

## Time and memory

Linux x86-64, AMD EPYC 9V74, GCC 14 Release, shared VM. Three paired passes
over the same 535 earlier files, alternating version order and reversing
the initial order for the middle pass. Values below are medians across
the per-file medians. The first pass overlapped local regression.
The 256 px stream was backed by preloaded bytes. Full decode followed the
thumbnail. Times exclude startup, hashing and loading stdin. Pixel digests
matched for 535/535 full rasters and 535/535 thumbnails in every pass.

| Format | Files | Read MB 0.1.9 → 0.2.0 | Thumbnail ms | Full image ms |
|---|---:|---:|---:|---:|
| ARW | 58 | 21.33 → 0.74 | 29.45 → 20.17 | 170.07 → 172.84 |
| CR2 | 56 | 24.20 → 2.38 | 86.64 → 74.71 | 340.52 → 374.20 |
| CR3 | 57 | 27.17 → 2.77 | 94.99 → 87.14 | 270.20 → 280.14 |
| NEF | 57 | 25.73 → 0.33 | 18.48 → 6.12 | 323.08 → 318.06 |
| NRW | 35 | 26.48 → 2.35 | 79.61 → 69.27 | 82.74 → 89.97 |
| ORF | 56 | 14.19 → 1.16 | 41.20 → 33.43 | 302.38 → 316.16 |
| PEF | 56 | 16.00 → 3.00 | 55.80 → 51.92 | 263.34 → 263.49 |
| RAF | 55 | 25.76 → 0.76 | 33.10 → 22.09 | 284.37 → 208.99 |
| RW2 | 56 | 19.74 → 0.65 | 31.31 → 24.33 | 123.08 → 128.37 |
| SRW | 49 | 27.75 → 20.45 | 123.40 → 125.63 | 251.94 → 228.81 |
| ALL | 535 | 22.83 → 1.27 | 41.87 → 33.50 | 231.73 → 222.38 |

At p95 the thumbnail time was 162.84 → 153.73 ms and full-image
time was 549.89 → 577.66 ms. Full-image performance varied by group.
RAF improved while some medians increased, particularly CR2 and NRW.
The 15 ms thumbnail target is still unmet across the whole set. Measurements
include shared CPU scheduling and do not predict a specific Windows PC.

A separate [file-stream probe](../tests/p60_raw_file.cpp) used actual
positional reads for a first and second request in each fresh process.
The first request used a best-effort Linux cache eviction hint, with no
guarantee of cold storage. Peak RSS covers the whole thumbnail process
after both requests. This excludes Explorer startup, COM and the shell cache.

| Metric | Median 0.1.9 → 0.2.0 | p95 0.1.9 → 0.2.0 |
|---|---:|---:|
| First file read, ms | 74.00 → 39.88 | 266.46 → 183.08 |
| Repeated file read, ms | 45.48 → 34.43 | 197.47 → 166.38 |
| Peak thumbnail process RSS, MiB | 26.62 → 9.38 | 49.54 → 39.30 |

## Regression

* The 2,736-file compatibility run produced 2,688 displays including seven
  previews and 19 posters, and 2,686 thumbnails. Two changed outcomes
  were independently checked before recording them. YI M1 now displays
  5200 × 3902. Leica M10-R now develops a 7864 × 5200 crop instead of
  showing the 7840 × 5184 preview. Both full sensor arrays matched exactly.
* The separate professional corpus returned 963 displays and 975 thumbnails
  from 1,071 inputs. The 1,689 vector and animation outcomes matched
  0.1.9 including expected rejections. Playback included 76,479 frames.
  300 animated WebP comparisons covered 17,403 frames plus 337 YTLR frames.
  The sensor regression opened and thumbnailed 100 X3F and two SRF files.
* Local CTest passed 158/158. RAW synthetic tests passed under ASan and UBSan.
  JPEG checks covered 400 header gaps and 144 coding groups. TIFF dispatch
  matched 3,412 generated cases and rejected 237 malformed cases.
  The focused Windows installer run reached its timeout once and passed
  on retry with unchanged code and limits.
