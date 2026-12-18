# Classic Photo Viewer UI 0.0.8.2 Stable

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.8.2) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1a705c28ca3494588079d1b013d3dc02aca42b03888594993269de2e43edc1b7) · [Full qualification](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50234329322) · [Windows cameras](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50234329397) · [Upgrade](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50234329333) · [Audit](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50244897940)

Full verification included 148 Linux and 153 Windows native tests,
additional thumbnail tests, the installer suite and a machine upgrade
from 0.0.8.1. The 2,736-file replay matched all expected outcomes, including
unsupported and intentionally malformed inputs. See the
[per-format results](../tests/native_release_stage.json).
All 1,082 camera files across ten extensions displayed without a preview
fallback and generated thumbnails. The portable viewer does not register
an Explorer thumbnail provider. Use Setup for shell integration.

## Camera files

The 28 previous camera JPEG fallbacks now render from the recorded data.
The set contains 6 CR2, 1 CR3, 2 NEF, 1 ARW, 14 RAF, 1 ORF and 3 RW2 files.
Full size means the recorded mode, active crop and orientation. Canon
sRAW/mRAW and reduced Nikon modes cannot produce the larger full-sensor
capture that would have been recorded with a different camera setting.

The decoder handles Canon subsampled predictive JPEG and strip reordering,
Nikon HE/HE* slices, 14-bit compressed Bayer and X-Trans RAF strips, and
several earlier Fuji layouts. Other changes cover the Rebel XT model alias,
the PowerShot V1 and OM-3 profiles, optional Sony white balance metadata and
Panasonic sample coding. Profiles and validated bitstreams still bound
support. Results for one camera mode do not qualify other modes.

[Reference cases](../tests/native_recovery.json) pin the input and decoded
little-endian 16-bit sample hashes for these files and three additional
Canon originals. Tests check the sensor array, active render, properties
and viewer dispatch separately. The 29 non-HE arrays were checked
with rawpy 0.28.0 (LibRaw). Nikon Z 8 uses the published reference hash.
Z5 II was compared with an independent implementation. These checks cover
unpacking, without prescribing the final tone curve or color rendering.

Format, calibration and test references include
[LibRaw camera data](https://github.com/LibRaw/LibRaw/tree/master/src/tables),
[LibRaw decoders](https://github.com/LibRaw/LibRaw/tree/master/src/decoders),
[the Nikon HE format description and conformance vectors](https://github.com/lukaj99/ticoraw)
and [nikon-he](https://github.com/iamantonio/nikon-he). The application
and shell extension use native C++ without these libraries at runtime.

## Explorer

For two EOS R8 files and one EOS R5 Mark II file without a usable JPEG
the provider reads the reduced CRX track. Small requests can use the
low-frequency wavelet levels and combine RGGB samples before resizing.
The full viewer uses the main track. Other RAW thumbnails can still use
embedded JPEGs to minimize latency.

Median milliseconds for a 256-pixel thumbnail, six Release calls per file
with bytes already in memory on the Linux test host. The comparison is
against rendering the reduced track before the optimization. The stable
build failed to generate these three thumbnails. The measurements exclude
disk access, COM activation and the Explorer cache.

| Corpus index | Camera | Full processing of reduced track | Optimized |
|---|---|---:|---:|
| 123 | R8 | 35.5 | 18.7 |
| 193 | R8 | 38.3 | 22.0 |
| 200 | R5 Mark II | 67.9 | 11.8 |

## PNG recovery

Strict decoding runs first. For static, non-interlaced 8-bit RGB/RGBA,
the display path can use the continuous prefix of complete, filterable
rows from an incomplete or damaged IDAT stream. It requires a valid header
and retains the normal size limits. The viewer marks the result
`[Partial PNG]` and thumbnails use only the decoded area. No input is
rewritten. A bad checksum means some displayed pixels may already be
corrupt. The asset and animation decoders retain strict validation.

In a private set of 26 damaged files, 22 yielded between 1 and 1,332
rows and a thumbnail. Independent incremental zlib decompression and
Pillow reconstruction of those rows matched 17,352,728 BGRA pixels.
One eight-row area is fully transparent. Four files lacked the original
signature and header. Icons found inside unrelated data are ignored.
No private images are included in the repository.

## GIF and WebP

All 135 animated GIFs and 108 animated WebPs in the public survey complete
a playback cycle and generate thumbnails. One GIF and two WebPs have
visually identical frames. Tests distinguish successful decoding from
visible motion. GIF handling includes undersized screens, repeated headers,
duplicate loop records and literal-first LZW. Large animations can retain
indexed rectangles inside the existing 128 MiB budget. When a later frame
has missing palette entries below an out-of-range transparency code,
those missing colors are treated as transparent. No color is inferred.

In the separate 100-file groups, 97 GIFs and 100 WebPs decode and
generate thumbnails. The following table uses zero-based indices from
the public manifest. A partial frame can still contain corrupted pixels.

| File | Display result |
|---|---|
| 1608 | Seven complete 16×16 frames before the damaged section, played once |
| 1611 | First frame at 400×331 using the logical screen instead of the impossible frame dimensions |
| 1640 | A complete 30×30 rectangle without allocating the oversized canvas |
| 1681 | The independently decodable 4×2 frame after the broken block |
| 1763 | 95 complete 512-pixel rows of a lossless WebP. All 80 rows emitted by the independent incremental decoder matched |
| 1776 | One transparent pixel after bounding the code-length count to the alphabet size |

The visible pixels and alpha of all four GIF results matched independent
decoding of the isolated frames. Three damaged GIFs have no recoverable
image rows. File 1635 lacks a usable image descriptor, 1658 contains
repeated dictionary resets with no pixels and 1682 contains Unicode
replacement sequences in place of binary image data. Direct open retains
file inspection and checksums. These are excluded from decoded image
and thumbnail counts. The source files are never modified.

## Replay

The original [survey](../tests/compatibility_corpus.jsonl) is unchanged.
[Updated expectations](../tests/compatibility_updates.json) are keyed by
source SHA-256. Use `--historical` for the stable 0.0.8.1 binary.

```sh
ctest --test-dir build --output-on-failure
python tests/native_recovery.py build camera-cache --fetch
python tests/compatibility_replay.py build --fetch --group gif --group webp --group animated-gif --group animated-webp
```

For Windows use `build/Release` and add `--cr3-thumbnails --com` to the
RAW replay for the three COM cases at 96, 256 and 512 pixels. Python
3.11+ and curl are test tools only.
