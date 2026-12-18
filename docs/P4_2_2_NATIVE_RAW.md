# Native RAW, thumbnails and damaged image display

Development after [0.0.8.1](P4_2_1_COMPATIBILITY.md). The project version remains
0.0.8.1. The Windows test package is a development build. The portable EXE
does not register an Explorer provider.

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

The separate 100-file GIF and 100-file WebP groups include malformed
samples. 93 GIFs and 98 WebPs display and generate thumbnails. Rejections
are retained for GIFs with oversized geometry (1611, 1640, 1658), invalid
blocks or code streams (1608, 1635, 1681, 1682), an incomplete VP8L
stream (1763) and an invalid VP8L code-length limit (1776). The display
parser can ignore certain damaged metadata tails and alignment errors.
It passes only present data to the WebP decoder and still requires a
complete decoded image.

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
