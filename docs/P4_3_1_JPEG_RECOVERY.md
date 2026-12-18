# Classic Photo Viewer UI 0.0.9.1 Stable

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.9.1) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/5e9a67014e5d474ec559cea0034dc463859a3cc41379a52197fc8621b3b62f94) · [Full qualification](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50269137903) · [Windows COM](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50269137812) · [Upgrade](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50269137824) · [Audit](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50281154933) · [Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50281315486)

## Standalone JPEG recovery

- Direct Open, drag and drop, Previous and Next can display a standalone
  JPEG that uses zero fill before correctly sequenced restart markers.
  The decoder checks the interval and restart marker before continuing.
- Manual navigation accepts complete MCU rows or a progressive image
  after all components have a complete DC pass. The viewer marks damaged
  images **[Partial JPEG]**. Missing pixels and detail cannot be restored.
  Timed slides, embedded previews and TIFF segments keep strict validation.
- Explorer uses the reduced native JPEG decoder for the same recoverable
  data. It preserves EXIF orientation and charges the original scan geometry
  against the shell budget even when only a few rows survive.

## Regression inputs

Nine privately supplied JPEGs were tested locally, without publishing
their contents. The following counts use the native viewer and thumbnail
entry points. Three thumbnail requests per file covered 96, 256 and 512 px.

| Result | 0.0.9 | 0.0.9.1 |
|---|---:|---:|
| Complete images | 0 | 1 |
| Partial images | 7 | 8 |
| No displayed image | 2 | 0 |
| Successful thumbnail requests | 0/27 | 27/27 |

The 720 × 1280 image matched the independent Pillow decode to a mean absolute
RGB channel error below 0.03 on an 8-bit scale. One progressive image retained
its full dimensions with incomplete detail. The seven other damaged files
yielded only complete rows. Some surviving data may itself be corrupted.
The originals matched a fresh extraction after testing.

All 200 public JPEG outcomes agreed with the expected results. In a separate
local comparison with 0.0.9, all 29 earlier JPEGs and 87 thumbnails matched
byte for byte. AddressSanitizer and UndefinedBehaviorSanitizer checks covered
all nine supplied files with the JPEG decoder at scales 1, 2, 4 and 8 and
the changed thumbnail path at all three requested sizes.

## Reproduction and scope

The Windows DLL checks use authored streams from
[the recovery fixtures](../tests/jpeg_recovery_shell.py). They cover EOF,
unexpected markers, restart padding, invalid progressive runs and interrupted
tables and scans. The Windows visual probe exercises manual navigation and
the distinction between explicit display and timed playback.

Run these commands from the development checkout with the probes built.
The last two tests download third-party inputs. The professional survey uses
ImageMagick for fixture generation only. See [the original survey](P4_3_PROFESSIONAL.md)
for the provenance, supported variants and known limitations.

```sh
python tests/jpeg_recovery_shell.py build
python tests/jpeg_recovery_shell.py build/Release --com
python tests/compatibility_replay.py build --fetch
python tests/professional_replay.py build survey-cache --fetch
```

The [verification record](../tests/native_release_stage.json) includes the
qualified revision, source manifest hash, checksums and per-format outcomes.

## Full regression

All 2,736 historical checks and the 1,071 professional inputs matched the
expected outcomes, including known rejections. Linux passed 149 native tests
and five thumbnail tests. Instrumented runs passed three DNG, 54 AV1/AVIF
and five thumbnail checks. Windows passed 154 native tests, six thumbnail
tests, 35 installer upgrade cases and all 12 HEIF performance cases.

The focused Windows run passed 23 tests and all 24 pixel comparisons
through the JPEG thumbnail DLL. Machine-level installation checks included
13 previous versions. Upgrade from 0.0.9 preserved the Unicode install path,
selected formats and thumbnail registration.
