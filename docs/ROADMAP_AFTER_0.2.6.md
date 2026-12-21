# Closing image support gaps after 0.2.6

Batched development plan for the [existing roadmap](ROADMAP_0.1.5-0.3.0.md). Milestones describe work to qualify. Only a stable release report establishes shipped behavior.

Stage 1 shipped in [0.2.9 Stable](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.2.9). See the [qualification report and remaining limits](P5_17_NATIVE_ZOOM.md). Stage 2 shipped in [0.3.2 Stable](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.3.2). See the [photo, animation and color qualification report](P5_18_NATIVE_PHOTO.md). Stage 3 shipped in [0.3.5 Stable](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.3.5). See the [RAW, layered and specialist qualification report](P5_19_NATIVE_SPECIALIST.md). Keep the 4K frame budget and AI/XPS thumbnail timings on the performance list.

## Scope

Focus on photos, graphics, scans and animated images. Leave standalone video to MPC. Do not register MP4, WebM or GIFV, fetch links or add a media player. AVIF sequences, animated WebP, GIF, APNG and still images in existing containers remain in scope. Preserve comic support and defer archive expansion.

Keep the [project contract](PROJECT_PLAN.md). Use only in-house native C++23 for production decoding and rendering. Keep the Windows AMD64 portable EXE, optional thumbnail DLL and compact installer. No external viewers, system codecs, third-party decoder libraries, scripts or network content. Keep inputs read-only and bound work, memory and recursion.

## Baseline and triage

Start from the [0.2.6 qualification record](https://github.com/matedwq/Classic-Photo-Viewer-UI/blob/ac0fd105476bd321efe79044f6f136596243d1e47bef346b0f1a80b370dcd3dc/tests/native_release_stage.json), [document survey](P5_15_NATIVE_DOCUMENTS.md) and [scientific survey](P5_16_NATIVE_SCIENTIFIC.md). Freeze a copy of each baseline in the test record by revision. A matching result can be an expected rejection. A first page or poster can conceal missing content.

- Record display, thumbnail and full sequence or page results independently. Track full detail, embedded preview, poster, partial decode, unsupported profile, resource limit, damaged input and non-image separately. Recheck valid rejections with independent offline references.
- Give priority to valid files that fail, incorrect pixels, silent loss of frames, missing thumbnails and stalls. Add a reproducer and expected outcome before each fix. Do not commit personal images, metadata or document text.
- Examples to investigate include HEIC (169 opens and 167 thumbnails in 187), JXL (91 of 100) and DNG (99 of 104 with seven previews). For APNG, check the 19 poster results against expected playback. Do not assume all survey misses represent valid images.
- In the document survey, 77 of 100 PDF files produced a first view. Check fonts, text and graphics against a reference even when the file opens. The two DjVu misses in 32 were directory streams without local pages. Keep external references disabled.

## Three release batches

The intermediate version numbers below identify work packages. Run targeted tests as each package lands. Consolidate the entire batch before one full Linux and Windows qualification, audit and stable publication. Fix any blocking failure and requalify the changed build.

| Stage | Included work | Single stable release |
| --- | --- | --- |
| 1 | 0.2.7 through 0.2.9, including document rendering, scans and vector fidelity | 0.2.9 |
| 2 | 0.3.0 through 0.3.2, including photos, animation and color | 0.3.2 |
| 3 | 0.3.3 through 0.3.5, including RAW, layers and specialist formats | 0.3.5 |

## Work packages

| Version | Priority | Evidence for completion |
| --- | --- | --- |
| 0.2.7 | Smooth zoom for PDF and common visible-region rendering | Keep the cursor anchor stable. Redraw supported text and paths at output resolution. Compare crops, latency and memory against 0.2.6. |
| 0.2.8 | Scanned and mixed PDF, DjVu and large TIFF/BigTIFF | Resolve original image detail, masks and background levels. Reuse decoded data across pan and zoom. Compare with source samples, including bilevel scans. |
| 0.2.9 | Improve document accuracy and reuse the renderer for SVG/SVGZ, XPS/OXPS and supported AI/EPS/PS previews | Prioritize embedded glyphs, metrics, clipping, transparency, transforms and masks by observed failures. Retain a preview indication for approximations. No general PostScript interpreter. |
| 0.3.0 | Everyday and phone photos | Recheck JPEG, PNG, BMP, static WebP, HEIC/HEIF and AVIF. Fix valid failures and thumbnail mismatches first. Test orientation, color profiles, HDR conversions, damaged input and misleading extensions. |
| 0.3.1 | Animated images | Check AVIF inter-frame dependencies, GIF, APNG, WebP, MNG, ANI, animated SVG, Lottie and TGS. Compare all frames, duration, loops, blending and disposal. Distinguish a poster from playback. |
| 0.3.2 | High-fidelity stills and color | Prioritize JPEG XL, JPEG XR, JPEG 2000 and HDR profile gaps. Compare high-bit-depth samples, ICC handling, alpha and tone mapping with references. |
| 0.3.3 | Camera RAW | Rank by model, compression and preview-only cases. Check sensor dimensions and samples first, then black and white levels, demosaicing, white balance and color matrices. Include CR3, NEF, ARW, DNG, X-Trans, SRF and X3F. |
| 0.3.4 | Large and layered photos | Prioritize PSD/PSB, XCF, KRA, ORA and other preview-only cases. Verify merged output and native compositing independently, including masks, blend modes and memory limits. |
| 0.3.5 | Remaining specialist formats | Use the failure register to rank scientific images, microscopy, legacy rasters and textures. Retain visual-inspection-only limits. Require real reproducers before extending uncommon profiles. |

Performance and fast shell thumbnails apply at every milestone. Reorder lower-priority work when a common valid photo fails or a regression appears.

## Smooth zoom design

In 0.2.6 the document path in `src/main.cpp` obtains a raster from `ScenePlayback`. The PDF path in `src/document_print.inc` builds a page, and `src/documents.cpp` passes its supported drawing elements to the native SVG renderer. DjVu uses separate masks and backgrounds. The TIFF detail path already keeps an overview and reads a region with a margin. Borrow that behavior and move expensive document work outside painting.

1. Retain an immutable page description and resources for the current document. Add a region request with page-space bounds, exact device transform, clip, target size, rotation, DPI and generation. Cache interpreted commands and glyph outlines. Avoid reparsing the file on each wheel event.
2. Update the transform immediately around the pointer. Paint the latest available same-page pixels at the new transform and fill uncovered areas from the same-page overview. Keep this frame visible during work. Never clear the view to a blank intermediate frame.
3. Queue only visible regions, first around the pointer, then an optional narrow margin. Start by benchmarking 256 and 512 device-pixel tiles. Use consistent global sampling and overlap for anti-aliasing and filters. Preserve command order, group opacity and clipping across tile edges.
4. Run bounded workers with cancellation. Coalesce wheel bursts, cancel superseded work and discard results from a different source snapshot, page, transform, DPI, rotation or color mode. Keep the cache bounded by bytes, with priority for the current view. On pressure discard margins and older scales first.
5. Composite ready detail over the retained view in a back buffer. Present a complete frame in one operation. Never show checkerboards, seams, old-page tiles or a white or gray flash. Paint must not wait for I/O or decoding. On failure retain the correct page overview and indicate a preview.
6. For vector text and curves, rasterize at the requested display density. For scans, use original samples, a suitable pyramid level or DjVu foreground masks and background resolution. For mixed pages combine both at the same transform. If a stream needs sequential decoding, cache bounded strips or a decoded source within budget. Zoom cannot recover detail absent from a scan or correct an unsupported font.
7. Keep Explorer on a separate bounded first-page or representative-frame request. Do not spin up the interactive cache or render the entire sequence for a thumbnail.

### Acceptance tests for zoom

Provisional targets on recorded Windows AMD64 reference machines, measured separately for 1080p and 4K. Record CPU, display scale, storage, cache state, peak memory and p50/p95. Calibrate before setting release thresholds.

- Target p95 input-to-present within 16.7 ms at 60 Hz for an already visible page. Measure time to sharp detail separately. Aim for the first sharp central region within 100 ms after the final wheel event on typical warm pages. Report slow and cold cases separately.
- Exercise 25–1600% where supported, fractional zoom, repeated direction reversal, panning, rapid file and page changes, resize, rotation, fullscreen and monitor changes at 100–200% DPI. Inject delays and cancellation. Record frame sequences and verify no blank frame, stale content or visible seams. Keep the pointer anchor within one device pixel unless clamped at the boundary.
- Compare small-page crops against a full reference render at the same transform. Test fine type, thin diagonals, engineering drawings, transparency, mask boundaries, mixed scans and very large pages. Use independent offline references for fidelity. Increasing zoom at a fixed viewport must not allocate a full page at that zoom.
- Check that repeated back-and-forth zoom settles within the cache budget. Compare cold open, warm zoom, peak memory and 128/256/512 px thumbnail latency with the prior stable release.

## Release checks

Use the existing public corpus targets and timing budgets in the [roadmap](ROADMAP_0.1.5-0.3.0.md#performance-and-qualification). Count real, synthetic, corrupt and unavailable cases separately. Test scalar and AMD64 accelerated paths against identical reference output. Repeat full Linux and Windows regression, GUI, Explorer, read-only access, installer migration, clean-source audit and download verification before each stable release.
