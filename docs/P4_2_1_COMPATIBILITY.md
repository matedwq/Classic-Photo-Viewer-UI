# Classic Photo Viewer UI 0.0.8.1 Stable

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.8.1) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/9cffd63024367335b22f75a72d91baba7e139c5557669200deb52dbce52f5906) · [Windows cameras and dialogs](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50212304145) · [Windows upgrade](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50212304094) · [Full checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50212304093) · [Audit](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50223608292) · [Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50223751586)

## Stable verification

The full run passed 148 native Linux tests and 153 native Windows tests,
plus five Linux and six Windows thumbnail tests. The separate Windows camera
job passed 18 focused tests. The upgrade run covered 35 installer cases.
[Release evidence](../tests/native_release_stage.json) includes the manifest
digest for 347 production files and the five asset hashes.

## What the survey measures

The [manifest](../tests/compatibility_corpus.jsonl) contains 2,736 distinct
SHA-256 digests and public source URLs (35,712,662,275 bytes). No digest
appears in the [0.0.8 camera set](../tests/camera_corpus.jsonl). Downloads
include camera originals, ordinary web images, animation, deliberately
damaged fixtures, geospatial rasters and codec conformance samples.
The mix deliberately stresses unusual cases. Its success rate does not
predict the success rate for ordinary photographs.

The Linux native probe uses the same C++ opening and thumbnail routines
as the application. It checks dimensions and pixel storage. It does not
launch a Windows desktop for each file. The Windows checks below use
actual executables and the actual DLL. A successful display does not
by itself establish exact pixels, complete metadata or full animation.
The table counts one opening and one 256-pixel thumbnail attempt per file.
JPEG and JPG are aliases. The separate playback sets are excluded here.

**Opened** includes an explicitly identified embedded camera JPEG when
sensor development failed. **Preview** counts those cases within Opened.
A thumbnail may legitimately use a different representation than the viewer.
The 0.0.8 baseline uses the earlier C++ decode paths. For assets where
only the sensor or thumbnail failed, the successful operation still counts.

| Group | Files | Opened 0.0.8 | Opened 0.0.8.1 | Preview | Thumbs 0.0.8 | Thumbs 0.0.8.1 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| CR2 | 104 | 69 | 104 | 6 | 69 | 104 |
| CR3 | 100 | 93 | 100 | 1 | 91 | 97 |
| NEF | 104 | 69 | 104 | 2 | 69 | 104 |
| NRW | 174 | 174 | 174 | 0 | 174 | 174 |
| ARW | 100 | 51 | 100 | 1 | 51 | 100 |
| RAF | 100 | 61 | 100 | 14 | 61 | 100 |
| ORF | 100 | 78 | 100 | 1 | 78 | 100 |
| PEF | 100 | 98 | 100 | 0 | 97 | 100 |
| RW2 | 100 | 75 | 100 | 3 | 75 | 100 |
| SRW | 100 | 100 | 100 | 0 | 100 | 100 |
| DNG | 104 | 65 | 98 | 8 | 65 | 92 |
| JPG | 200 | 195 | 198 | 0 | 179 | 199 |
| PNG | 100 | 99 | 99 | 0 | 99 | 99 |
| APNG | 100 | 79 | 79 | 0 | 77 | 77 |
| GIF | 100 | 73 | 73 | 0 | 68 | 78 |
| WEBP | 100 | 91 | 91 | 0 | 91 | 91 |
| HEIC | 187 | 30 | 38 | 0 | 32 | 39 |
| AVIF | 100 | 49 | 56 | 0 | 48 | 55 |
| JXL | 100 | 24 | 24 | 0 | 24 | 24 |
| BMP | 100 | 15 | 83 | 0 | 15 | 83 |
| TIFF | 100 | 47 | 47 | 0 | 45 | 45 |
| BIGTIFF | 120 | 14 | 14 | 0 | 14 | 14 |

The viewer displayed 1,982 of 2,493 inputs in this table and produced
1,975 thumbnails. The changes added 333 displays and 353 thumbnails.
No baseline success became a rejection in this comparison. URLs, byte
lengths, digests, individual outcomes and rejection messages are in the
manifest. Original third-party files are excluded from the repository.

### Cameras and precision

* The ten camera RAW groups contain 1,082 new files. All displayed,
  including 28 labelled previews. There were 1,079 thumbnails. Restricting
  each group to its first 100 entries gives 1,000 displays, including 28
  labelled previews, and 997 thumbnails. DNG is counted separately.
* The new survey excludes 26 NRW files present in the prior corpus and
  files labelled CR2, NEF or DNG whose actual decoder was another format.
  Additional originals were obtained from DPReview and Photography Blog.
* The previous 1,000-file set independently passed the sensor hash,
  render and Properties checks again. The expected 64 MiB whole-buffer
  rejection remains a negative test. The stream path also produced
  96, 256 and 512 pixel thumbnails for that 77,312,000-byte D800 NEF.
* A further check on previously rejected or retained samples compared
  231 complete decoded sensor arrays with rawpy 0.28.0. All 231 matched.
  No equality claim is made for preview-only images. The native camera
  sources contain 447 calibration profiles with 429 distinct model labels.
* A three-exposure Pentax K-3 Mark III PEF contains equal-sized frames in
  IFD0 and two SubIFDs. Selecting IFD0 restores the reference sensor hash.
  [Pentax regression](../tests/pentax_replay.py) checks the full primary.
* [Canon regression](../tests/cr2_reference.py) covers the 350D, 5D Mark II,
  5DS and 5DS R. All sensor samples matched. The independent RGB calculation
  differed by at most one 8-bit level per channel. Both 5DS models display
  8,688 × 5,792 from an 8,896 × 5,920 sensor. The public 5DS motorcycle image
  is 67,127,952 bytes and has SHA-256
  `8d24674dc6845efd89fc0df8cc0f6a79a6fde891e26026dd52e35768ef6fa6b3`.
  This is also the digest of the complete
  [public sample1.cr2](https://filesamples.com/samples/image/cr2/sample1.cr2).
  The 5DS needed a camera profile and correct handling of two sensor rows
  per compressed scanline across slices. The entire file exceeds the
  provider's 64 MiB input budget by 19,088 bytes. The new stream path
  reads through the primary JPEG at byte offset 5,752,367 (exclusive).
* The [Windows menu test](../tests/cr2_menu.py) starts the viewer, posts a
  right-click, reads both command IDs from the live popup, closes the menu
  and dispatches those IDs. It checks 5DS properties and independently
  calculated CRC32, MD5, SHA1, SHA256 and SHA512 values. Source bytes must
  remain identical. File associations stay under Windows user control.

### Nikon timing and shell checks

All 50 NEFs from [MannyPhoto](https://www.mannyphoto.com/D700D3/) passed
sensor, display, Properties and thumbnail replay, including DSC_2201.NEF
and _DSC4175.NEF. The native DLL produced HBITMAPs at 96, 256 and 512
pixels for the two named NEFs and the Canon and Pentax fixtures. Installing
the optional provider is required. Existing third-party thumbnail slots
are preserved. Explorer can continue using a cached icon or another handler.

On the Windows runner the direct COM call for a 256-pixel thumbnail took
12.23 ms for DSC_2201.NEF and 13.86 ms for _DSC4175.NEF. These are single
measurements from the focused camera job and exclude Explorer UI time.

The following are local Linux median thumbnail times for the same 33 Nikon files
that both builds could open, one run per file and edge under concurrent
load. They measure the native thumbnail path. Explorer startup and cache
lookup take additional time. All 150 candidate requests succeeded.
Damaging the small optional Nikon JPEG selected the larger preview.

| Requested edge | 0.0.8 | 0.0.8.1 |
| --- | ---: | ---: |
| 96 | 72.60 ms | 5.54 ms |
| 256 | 81.27 ms | 9.35 ms |
| 512 | 88.71 ms | 19.09 ms |

### Playback and additional regression

The [animation probe](../tests/animated_corpus.cpp) steps every frame, checks
frame count and canvas size against the independent index, requires changing
pixels, checks the loop boundary and requests a thumbnail. Of 135 GIFs,
127 passed (6,098 frames). Of 108 WebPs, 106 passed (5,994 frames).
Seven GIF streams and one WebP were rejected. One file of each format
had no visible frame change. The two animated sets have no byte-for-byte
overlap with the regular GIF and WebP groups. These checks do not assert
an independent pixel comparison of every animation frame.

A separate photo matrix used 100 distinct 512 × 512 CID22 PNG images and
ten test-only encodings of each (JPEG, APNG, WebP, GIF, BMP, TIFF, BigTIFF,
JPEG XL, AVIF and HEIC). All 1,100 displays and thumbnails passed. This
matrix is separate from the original-file counts above. Three HEIC and 29
JPEG regression images and their 96 thumbnails were byte-identical to the
prior build. Local ASan/UBSan runs covered JPEG, camera RAW, CR2, stream
and thumbnail checks, including large files.

### Limits observed

* Three CR3 files from EOS R8 and EOS R5 Mark II open at full resolution
  but lack usable JPEG thumbnails within the provider's budgets. Their
  preview boxes contain HEVC. The provider keeps its raster limits.
* Six DNG variants remain rejected, including Lumia 1020, Blackmagic,
  a YI required opcode, Sigma fp and Galaxy S23+ examples. Some DNGs
  have no preview that meets the size and framing requirements.
* The 100 additional photographic JPEGs all displayed with thumbnails.
  In the original mixed group one invalid AC stream and one progressive
  memory-budget case remain rejected. The JPEG fix tolerates fill bits
  only after the final complete sequential MCU immediately before EOI.
* The HEIC and AVIF sets exercise out-of-scope coding modes, sequences,
  unsupported auxiliary layouts and HDR. Many JXL inputs use unsupported
  color profiles or frame layouts. Some malformed PNG, GIF, WebP, BMP and
  TIFF inputs remain rejected. The BigTIFF set includes 105 additional
  GeoTIFFs with scientific sample types, extra bands or large dimensions.
  All 105 were rejected. The independently encoded RGB BigTIFF photo set
  passed 100/100. All rejections are recorded in the manifest.

### Reproduction from the development branch

Build the test programs with CMake and run the following from the repository
root. Use the Release subdirectory on multi-configuration Windows builds.
Use the optional `--fetch` only when network access and bandwidth are
available. The compatibility script retrieves one file at a time, verifies
the digest and removes its temporary copy. A changed or missing source is
reported separately from a successful replay. The check compares recorded
outcomes, including known rejections.

```sh
cmake --build build --config Release --target compatibility_probe animated_corpus camera_raw_tests cr2_tests
python tests/compatibility_replay.py build --fetch
python tests/nikon_replay.py build build/nikon --all --fetch
python tests/cr2_reference.py build/cr2_tests build/canon --reference
python tests/pentax_replay.py build build/pentax --fetch
```

The optional independent Canon comparison uses rawpy and NumPy. The viewer
and shell provider remain native C++23 without external decoder libraries.
