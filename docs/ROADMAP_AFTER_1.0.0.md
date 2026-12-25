# Classic Photo Viewer UI after 1.0.0

[1.0.0 qualification](STAGE_25.md) · [Format inventory](FORMAT_AUDIT_1.0.0.md) · [Previous roadmap](ROADMAP_AFTER_0.7.7.md)

## Principles

Keep the same version on Windows x64 (AMD64), Windows ARM64 and macOS Apple silicon (arm64). Share the project-owned C++23 decoders, colour, rendering and thumbnail code. Use platform-specific UI and CPU acceleration. Keep external readers, system codecs and runtime model downloads out of production. Independent reference tools belong in testing.

Test full detail, image orientation, transparency, frame order and timing, large files, cancellation, safety limits and all five thumbnail sizes. Distinguish a full decode from a stored preview, base layer, poster, recovered pixels and rejected data. Never promote a known negative to a successful decode without validating the output. Preserve the document Page Up/Down and file navigation conventions.

At each stable milestone run the regression suites and compare with the last stable on the same machines. Report variation, slowdowns, memory and untested hardware. Publish only three installers and three matching C++ source archives with explicit architecture labels. Preserve update compatibility and previous versions.

## Milestones

| Stage | Versions | Scope |
| --- | --- | --- |
| 26 | 1.0.1–1.0.3 | HEIC and HEIF prediction, AVIF and AV1 layers and sequences, JPEG XL references and failures. Reproduce the 18 known rejections and separate invalid streams from decoder gaps. |
| 27 | 1.0.4–1.0.6 | Professional RAW camera profiles, sensor unpacking, Bayer and X-Trans demosaicing, Foveon, white balance and colour. |
| 28 | 1.0.7–1.0.9 | SVG, Lottie, GIF, WebP, APNG and other animation profiles. Address partial images, compositing and frame deadlines. |
| 29 | 1.1.0–1.1.2 | HDR, gain maps, ICC, JPEG XR, JPEG XT residuals, JPEG 2000 and HTJ2K. |
| 30 | 1.1.3–1.1.5 | Photoshop, Affinity, Procreate, Corel and other layered artwork. Prioritize masks, effects and composites beyond stored previews. |
| 31 | 1.1.6–1.1.8 | PDF, DjVu, XPS and scans. Fonts, page traversal, image compression, transparency and visible-region redraw. |
| 32 | 1.1.9–1.2.1 | Missing photographic and specialist formats. Verify aliases, sample provenance and implementable specifications first. |
| 33 | 1.2.2–1.2.4 | CPU, memory, startup, navigation and thumbnail performance, especially Apple silicon and large rasters. |
| 34 | 1.2.5–1.2.7 | GIF playback and presentation on Apple silicon, folder navigation on Windows, cross-platform interoperability, package verification and native hardware comparisons. |
| 35 | 1.2.8–1.3.0 | HEIC depth, portrait mattes and gain maps, exact thumbnail reduction, Apple silicon throughput, native device coverage and release verification. Use publisher signing where verified identities are available. |

## Stage 35

* 1.2.8 — support HEIC depth and portrait auxiliaries shared by SDR and HDR renditions. Preserve native resolution and the existing alpha and tone map checks.
* 1.2.9 — handle larger HEIC indexes and odd image dimensions. Optimise ARM64 area filtering and avoid reading later APNG frames for a complete poster.
* 1.3.0 — compare with 1.2.7 on the same hosts. Check pixels, resource bounds, installer contents, architecture selection and source exports. Publish the [test results and remaining limits](STAGE_35.md).

## Corpus target

Grow toward 100,000 distinct real inputs. Track origin, file hash, actual decoded dimensions and pixel checks, thumbnail results, playback, peak memory and timings. Count generated fixtures, negative controls and repeated sizes separately. The baseline inventory of 13,773 distinct hashes with public URLs across 151 suffixes is an inventory rather than a count of passing tests.

## Stage 26

* 1.0.1 — classify HEIF container errors and extend HEVC sequence playback with independently verified reference handling.
* 1.0.2 — expand AV1 and AVIF coverage within bounded working sets. Compare layered output and animated frames with independent controls.
* 1.0.3 — qualify JPEG XL edge cases, optimize shared hot paths, run full cross-platform regression and publish the [qualification report](STAGE_26.md).
