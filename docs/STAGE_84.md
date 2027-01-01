# Stage 84 · Classic Photo Viewer UI 1.7.9

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.7.9) · [Roadmap](ROADMAP_AFTER_1.7.0.md) · [Source under test](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/aa6e745b5d86af2f539eca558c21230dcebc8cd2e06e51b3f24aaa033ca57753)

The tables compare 1.7.8 → 1.7.9. Lower latency and memory are better. Higher GPix/s and benchmark scores are better. The viewer, thumbnail providers and benchmark still use the project's own native C++ code. The CPV-2 default, CPV-3 option, benchmark inputs, timing scope and scoring are unchanged.

## What changed in practice

* **Large files on macOS 26.7.3.** First display took 152.254 → 146.107 ms for ten JPEGs (−4.04%) and 12.246 → 11.475 ms for nine complete PNGs (−6.30%). Four JPEGs and seven PNGs improved. On macOS 15 the corresponding time reductions were 5.39% and 6.44%.
* **Which JPEGs benefit.** Two JPEGs have restart intervals (hashes starting with c97c80 and aaf4b6). Together they took 217.084 → 167.589 ms on macOS 26 (−22.80%). The other eight took 139.333 → 141.182 ms (+1.33%). On the separate 100-file sets on this host, ordinary JPEG time rose 1.02% and PNG time fell 2.99%.
* **Pixels and thumbnails.** On macOS 26, decoding large buffers in memory took 10.93% less time for JPEG and 10.87% less for PNG. Their 256 px thumbnails took 4.71% longer for JPEG and 14.23% less time for PNG. The scalar and default output fingerprints agreed across Windows AMD64, Windows ARM64 and both Apple systems for all 19 complete images and their thumbnails.
* **RAW.** All 49 timed files opened on all four hosts. Full sensor development time on macOS 26 fell 2.89%, while thumbnail time rose 2.15%. The five selected DNG thumbnails took 18.71% longer on this host. Other hosts and camera groups varied.
* **Broader performance.** CPV-2 overall scores changed by +2.64% on Windows AMD64 and −0.04% on Windows ARM64. On macOS 26 the initial and independent runs lost 12.04% and 20.82%. The 32-trial control gained 2.02% on macOS 26 and 0.41% on macOS 15. Its median difference between consecutive scores from the same build was 10.61% and 9.10% respectively. This variation rules out a reliable claim of overall improvement. A separate test with 32 alternating pairs per case measured increases of 1.65%, 0.14% and 0.48% in photo, thumbnail and animation times on this system. The 72 real animation loops took 3.90% less time. These panels measure different work. The first-display results do not imply a general speedup.

## RAW

The third DNG opcode list supports required MapTable, MapPolynomial, DeltaPerRow, DeltaPerColumn, ScalePerRow and ScalePerColumn operations for supported Bayer and linear RGB sources. Corrections use active-area coordinates, selected channels and row and column pitch. The reader preserves their order relative to the supported gain map and geometric warp. Stored sensor values are unchanged. Sensor-based thumbnails evaluate the colour corrections on the reduced linear image.

The [stage tests](../tests/stage84_tests.cpp) use a synthetic Bayer capture to compare six ways of setting a channel to zero at full size and at 14 px, on each channel. They also check coordinates before and after an identity warp and reject invalid channel indices. These controls exercise specific operations. They are separate from the real camera regression and do not establish support for every camera or arbitrary combinations of mandatory opcodes.

The [sensor inventory](stage84-sensors.csv) covers 530 camera records. **522 records** (521 distinct inputs in 13 formats) matched the sensor reference and produced identical full-image and 256 px thumbnail fingerprints in 1.7.8 and 1.7.9. These include 103 DNGs. The 8 unavailable sources remain unverified. The original host returned HTTP 503 for seven DNG files and one PEF. This inventory overlaps the timed and public sets.

Files were checked by length and SHA-256 against the [original inventory](stage80-sensors.csv). The native probe recorded SHA-256 of unpacked samples against the stored sensor reference. Separate display checks compared dimensions, thumbnail source and rolling pixel digests. These checks used offline captures and a 230-record [supplementary replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53143416022) with the [same two camera probes](../tools/stage82_sensors.py). They test consistency on available inputs. The new correction operations were tested on explicitly constructed sensor planes. Colour accuracy on every camera, every proprietary compression mode and full DNG opcode coverage remain open.

| Host | Full sensor image, ms | 256 px RAW thumbnail, ms | 256 px JPEG preview path, ms | Faster thumbnails |
| --- | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 153.454 → 153.470 (+0.01%) | 12.239 → 12.364 (+1.02%) | 10.554 → 10.587 (+0.32%) | 22/49 |
| Windows ARM64 | 135.546 → 134.939 (-0.45%) | 14.381 → 14.419 (+0.26%) | 12.633 → 12.671 (+0.30%) | 23/49 |
| macOS 15 arm64 | 184.121 → 184.361 (+0.13%) | 12.456 → 13.136 (+5.46%) | 10.700 → 11.298 (+5.59%) | 15/49 |
| macOS 26 arm64 | 220.382 → 214.011 (-2.89%) | 14.117 → 14.420 (+2.15%) | 11.925 → 12.242 (+2.66%) | 21/49 |

The [camera tests](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53143415919) used [49 real originals](stage80-camera-inputs.jsonl) with pinned lengths and SHA-256 values. The [comparison driver](../tools/stage81_cameras.py) ran the binaries in opposite orders on each file. The table gives geometric means of per-file averages. All 196 pairs matched in source selection, requested byte count, thumbnail dimensions, full dimensions and pixel hashes. The same 49 image and poster hashes also matched across the four hosts. Independent scalar runs also matched the candidate on each host. See [file-level timings and hashes](stage84-camera-comparison.csv). The JPEG column covers 44 files. Three GPR and two DNG files use other paths.

The [additional panel](stage84-additional.csv) covers 57 different files outside the 530-record inventory, including 32 RAW, 16 CRW, seven CR2, one MDC and one MOS. All 57 produced a full viewer image and a thumbnail, with identical size, thumbnail path and pixel fingerprints across both versions and the scalar control. See the [source manifest](stage80-additional.csv). These checks use retained input bytes on Linux AMD64.

The separate [mobile DNG panel](stage84-mobile.csv) includes 33 captures from [Temporarium](https://huggingface.co/datasets/Temporarium/HDR_Photos_VAE_Training_DNG) outside both inventories above. On Linux AMD64 the sensor SHA-256, developed image fingerprint, thumbnail route and thumbnail fingerprint agreed between builds for every file. This is a consistency test. It does not establish absolute colour accuracy.

A separate native test on Linux AMD64 compared 17 equivalent DNG correction sequences at full size and thumbnail edges of 9, 14, 36, 48 and 256 px. Scaling by 0.5 before adding 0.125 matched the polynomial 0.5x + 0.125. Reversing the order matched 0.5x + 0.0625 and produced a different image. The checks included a gain map, identity warp, nonzero table endpoints and row and column corrections.

## Scientific, geospatial and texture images

**FITS.** The native HCOMPRESS reader decodes direct and quadtree bit planes, signs, scale and inverse H-transform for integer data. The compressed [M13 observation](https://github.com/astropy/astropy/blob/859c5de8489f6e115d2672aff21be24dacd377b3/astropy/io/fits/hdu/compressed/tests/data/m13_hcomp.fits) opened for the first time. All 90,000 unpacked signed samples matched the [uncompressed FITS](https://github.com/astropy/astropy/blob/859c5de8489f6e115d2672aff21be24dacd377b3/astropy/io/fits/hdu/compressed/tests/data/m13.fits). Both produced the same full image and all five thumbnails. The implementation limits a tile to 16,777,216 samples, at least two samples per axis and up to 32 bits per integer. Floating-point HCOMPRESS and optional smoothing remain outside this path.

**DICOM and JPEG-LS.** The reader can identify an end-of-image marker split across fragments with an empty offset table. JPEG-LS can obtain its height from DNL at the end of the first scan. Regression tests include a missing DNL and two split RGB frames. The five unresolved JPEG-LS inputs include four deliberate malformed streams. DICOM datasets without pixels are reported separately. The viewer has no medical certification.

**XISF and ND2.** The XISF reader fetches only overlapping unshuffled compressed subblocks for an individual volume slice, including planar channels split inside a block. ND2 keeps acquisition groups separate and uses fixed-size copies for common widths. All 106 ND2 stacks were tested.

**NITF and GeoTIFF.** NITF accepts single-block M8 JPEG 2000 with supported mask layouts. A GeoTIFF RGB no-data marker applies when all three components match. Padded sentinel strings are accepted. The separate geospatial check used 105 BigTIFF files selected by GeoTIFF collection URL. Both versions agreed on full images, five thumbnail requests and rejection status. 85 of 105 produced all six images.

**Basis Universal, KTX2 and ASTC.** The reader keeps separate colour and opacity predictions for supported ETC1S arrays and follows KTX2 P-frame dependencies. 3D ASTC decodes only the selected slab, distributes independent rows and reuses identical adjacent blocks. Support for unusual intermediate encodings, including XUASTC and XUBC7, remains incomplete. A passing inventory does not validate every compression profile or every new branch.

### Paired plane replay

The [native probe](../tools/stage73_planes.cpp) requested each indexed plane at full size and again at 96, 128, 256, 512 and 1024 px on Linux AMD64. A plane counts after all six requests succeed. Open means at least one complete plane. The final column counts files with every indexed plane complete. All 30,530 previously complete planes retained identical dimensions and aggregate BGRA fingerprints at every size. The 30,531 complete planes in this version represent 152,655 reduced checks. The [per-file ledger](stage84-planes.csv) includes rejected inputs. 192 inputs without complete planes include damaged streams, unsupported encodings, non-image data and controls.

| Format | Inputs | Open 1.7.8 | Open 1.7.9 | No pixel data | Planes 1.7.8 | Planes 1.7.9 | All planes 1.7.9 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| ASTC | 100 | 83 | 83 | 0 | 148 | 148 | 83 |
| BASIS | 87 | 52 | 52 | 0 | 171 | 171 | 52 |
| CZI | 4 | 4 | 4 | 0 | 5 | 5 | 4 |
| DCM | 147 | 116 | 116 | 26 | 148 | 148 | 116 |
| DDS | 115 | 112 | 112 | 0 | 1,049 | 1,049 | 112 |
| FITS | 154 | 111 | 112 | 0 | 957 | 958 | 112 |
| ICS | 4 | 4 | 4 | 0 | 20 | 20 | 4 |
| JLS | 29 | 24 | 24 | 0 | 24 | 24 | 24 |
| KTX | 104 | 104 | 104 | 0 | 653 | 653 | 104 |
| KTX2 | 104 | 93 | 93 | 0 | 805 | 805 | 93 |
| LIF | 3 | 3 | 3 | 0 | 361 | 361 | 3 |
| MAP | 19 | 2 | 2 | 0 | 45 | 45 | 2 |
| ND2 | 106 | 106 | 106 | 0 | 15,303 | 15,303 | 106 |
| NII | 10 | 10 | 10 | 0 | 255 | 255 | 10 |
| NII.GZ | 100 | 100 | 100 | 0 | 7,767 | 7,767 | 100 |
| NITF | 135 | 89 | 89 | 0 | 125 | 125 | 89 |
| NRRD | 15 | 15 | 15 | 0 | 2,422 | 2,422 | 15 |
| OME.TIF | 1 | 1 | 1 | 0 | 15 | 15 | 1 |
| OME.TIFF | 3 | 3 | 3 | 0 | 56 | 56 | 3 |
| PGF | 1 | 1 | 1 | 0 | 1 | 1 | 1 |
| SVS | 3 | 2 | 2 | 0 | 2 | 2 | 2 |
| WSQ | 2 | 2 | 2 | 0 | 2 | 2 | 2 |
| XISF | 198 | 188 | 188 | 0 | 196 | 196 | 188 |
| **TOTAL** | 1,444 | 1,225 | 1,226 | 26 | 30,530 | 30,531 | 1,226 |

The [independent stream check](stage84-stream.csv) used the [thumbnail provider probe](../tools/stage42_replay.cpp) on all 1,338 non-ND2 inputs and the 105 geospatial controls. 1,225 of 1,443 supplied five thumbnails. One 93,560,064-byte uncompressed XISF exceeded the generic 64 MiB stream allowance. Retesting both builds with the top-level provider setting for large flat images produced identical results at all six sizes. The 106 ND2 cases used the stack reader or the in-memory legacy directory in the plane replay. These panels overlap the general compatibility inventory.

### Additional format review

The [research ledger](stage84-research.csv) records 78 public inputs with their URLs, lengths and SHA-256 values. Both builds rejected all 78 in the viewer and five independent thumbnail requests. These are unsupported profiles. This test does not establish corruption. No new file associations were added. All decoding remains local and in native C++.

| Format | Technical review and remaining work |
| --- | --- |
| JPEG AI | [ISO/IEC 6048](https://jpeg.org/jpegai/) covers learned compression. [T.840.4](https://www.itu.int/rec/T-REC-T.840.4-202606-I/en) specifies conformance. The [reference software page](https://jpeg.org/jpegai/software.html) links to an implementation. Independently usable parameters, distribution terms, verified bitstreams and numerical reference outputs are still required for a native reader. |
| VVC in HEIF | [H.266](https://www.itu.int/rec/T-REC-H.266/en) requires a separate picture decoder. The 666-byte vvic case from [the container review](STAGE_78.md) failed at all sizes. The common mif1 brand provides no evidence that the payload is HEVC. |
| ECW | Six images were rechecked. The [Library of Congress](https://www.loc.gov/preservation/digital/formats/fdd/fdd000648.shtml) records partial disclosure. The [SDK route](https://gdal.org/en/stable/drivers/raster/ecw.html) would introduce a vendor dependency. A documented native wavelet reader and independent colour checks are missing. |
| MrSID | Six MG2 and MG3 files were rechecked. The [format description](https://www.loc.gov/preservation/digital/formats/fdd/fdd000031.shtml) and [developer information](https://www.extensis.com/support/developers) describe a vendor SDK. Header detection does not render a raster. |
| Rive | Replayed 57 public timelines and objects from the [earlier study](STAGE_81.md). The [runtime export guide](https://rive.app/docs/editor/exporting/exporting-for-runtime) describes authoring and export. A native parser still needs independent object, property, layout, interpolation and state machine validation. |
| SAI 1 | All eight legacy files were rechecked. The [vendor notes](https://www.systemax.jp/en/sai/faq_spec.html) and the [SAI2 specification](https://github.com/photopea/SAI2-specification) do not establish the SAI 1 layer format. |
| Casio BAY | The [capture guide](https://www.inweb.ch/foto/rawformat.html) and [QV series comparison](https://www.ixbt.com/digimage/casioraw.shtml) describe model-dependent layouts with 8- and 10-bit samples. A matching camera original and reference development are still needed. Synthetic packed rows cannot establish the mosaic phase or colour. |
| Phase One CAP | [PRONOM](https://pronom.nationalarchives.gov.uk/fmt/1060) lists CAP and CAPTURE. An original with verified pixels is still missing. Existing Phase One IIQ images exercise another container. |
| OBM | The search did not establish a camera, unambiguous file signature, layout and reference rendering for this label. |
| Pentax PTX | The [Pentax original collection](https://www.rawsamples.ch/index.php/en/pentax) and [packing description](https://www.panix.com/~johnf/raw/) cover PEF and DNG. No verified PTX capture was located. |
| PXN | The [Logitech Fotoman Pixtura attribution](https://github.com/KostaJovanovic/Universal-File-Analyser/blob/7cf8307b8d85f4c7529d4f200a350a300f673fc9/web/formats/id/pxn.html) is a lead. A verified original, sample packing, camera calibration and colour reference are missing. |
| Rawzor RWZ | The [vendor](https://rawzor.com/rawzor/) describes lossless storage. The public [signature](https://github.com/theseus-rs/file-type/blob/main/test_data/wikidata/wikidata-28205424-signature-0.rwz) has only six bytes. The [independent format notes](https://github.com/Hawkynt/PNGCrushCS/blob/eb0a56fd6ab5471b24c65a1ae315ca666cb8fbdf/docs/RAWZOR-SPEC.md) discuss headers and previews. No complete original pair was available for byte-exact restoration of the underlying sensor file. |

The [image archive index](https://sembiance.com/fileFormatSamples/image/) was also checked. The live raw.pixls.us inventory returned HTTP 503. Existing pinned camera inputs and offline captures were replayed separately. Availability and distribution conclusions are limited to the material reviewed for this release.

## Large photos and pixel processing

Independent baseline JPEG restart intervals can run on up to four workers. The path checks the restart sequence and exact entropy consumption and returns to ordinary decoding when the boundaries are unsuitable. The transform, colour conversion and resolution stay the same. A separate experiment to decode pairs of AC codes together regressed on several inputs in the [first Apple run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53141508762) and was removed before qualification.

The Apple silicon DEFLATE reader uses an 11-bit prefix and batches short literals within a row. The native PNG filters process RGB and RGBA channels in parallel for 8-bit and 16-bit samples. Tests compare all five scanline filters with unfiltered references at full size and thumbnail size. They also compare a 2,045 × 1,535 restart-coded JPEG with a serial scalar decode.

### First display with public originals

The [Apple replay](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53143416123) used separate processes for every request. Timing starts inside the [native helper](../tools/stage72_open.cpp) just before the viewer opens the file and ends when it has selected the first image. This includes reads and decoding. Process startup, hashing and display refresh are excluded. The OS file cache was left intact. Dimensions, the preview flag and a digest over all pixel bytes must match in both versions on the same host.

The [selection script](../tools/stage72_original.py) took the ten largest eligible files by byte length for each of six formats from the compatibility list. It timed eight alternating pairs per file. The second panel uses 100 JPEG, 100 PNG and 100 WebP originals from the existing holdout, with four alternating pairs per file. Both panels were fixed before timing. Rows show geometric means of file medians. A preview counts as a first image only. Downloads that failed digest or size verification cannot contribute to timings. [File-level comparisons](stage84-open.csv) identify each input and its outcome.

The two panels contain 360 distinct files. On both systems 358 opened with matching full-frame fingerprints, with no initial previews. The other two have expected partial results in the [compatibility updates](../tests/compatibility_updates.json). Both versions returned a partial image for tiger_3layer_3res_layer1.png and lossless_color_transform.webp, so both files are excluded from the timings. The WebP is three bytes shorter than the length recorded in its RIFF header.

| Apple host | Panel | File type | Timed / selected | Initial previews | First display, ms | Faster |
| --- | --- | --- | ---: | ---: | ---: | ---: |
| 15.8.3 | large | JPG | 10/10 | 0 | 123.873 → 117.192 (-5.39%) | 4 |
| 15.8.3 | large | PNG | 9/10 | 0 | 10.965 → 10.259 (-6.44%) | 6 |
| 15.8.3 | large | WEBP | 9/10 | 0 | 7.789 → 7.845 (+0.72%) | 3 |
| 15.8.3 | large | HEIC | 10/10 | 0 | 629.146 → 628.273 (-0.14%) | 5 |
| 15.8.3 | large | AVIF | 10/10 | 0 | 284.311 → 283.914 (-0.14%) | 7 |
| 15.8.3 | large | JXL | 10/10 | 0 | 182.073 → 181.260 (-0.45%) | 6 |
| 15.8.3 | large | ALL | 58/60 | 0 | 90.340 → 88.549 (-1.98%) | 31 |
| 15.8.3 | original | JPEG | 100/100 | 0 | 4.013 → 4.103 (+2.26%) | 36 |
| 15.8.3 | original | PNG | 100/100 | 0 | 1.916 → 1.939 (+1.16%) | 55 |
| 15.8.3 | original | WEBP | 100/100 | 0 | 4.491 → 4.448 (-0.97%) | 48 |
| 15.8.3 | original | ALL | 300/300 | 0 | 3.257 → 3.283 (+0.81%) | 139 |
| 26.7.3 | large | JPG | 10/10 | 0 | 152.254 → 146.107 (-4.04%) | 4 |
| 26.7.3 | large | PNG | 9/10 | 0 | 12.246 → 11.475 (-6.30%) | 7 |
| 26.7.3 | large | WEBP | 9/10 | 0 | 9.060 → 9.112 (+0.57%) | 2 |
| 26.7.3 | large | HEIC | 10/10 | 0 | 772.523 → 774.213 (+0.22%) | 4 |
| 26.7.3 | large | AVIF | 10/10 | 0 | 307.240 → 314.366 (+2.32%) | 3 |
| 26.7.3 | large | JXL | 10/10 | 0 | 224.882 → 222.614 (-1.01%) | 5 |
| 26.7.3 | large | ALL | 58/60 | 0 | 106.157 → 104.709 (-1.36%) | 25 |
| 26.7.3 | original | JPEG | 100/100 | 0 | 5.252 → 5.305 (+1.02%) | 45 |
| 26.7.3 | original | PNG | 100/100 | 0 | 2.126 → 2.062 (-2.99%) | 57 |
| 26.7.3 | original | WEBP | 100/100 | 0 | 5.287 → 5.301 (+0.27%) | 52 |
| 26.7.3 | original | ALL | 300/300 | 0 | 3.893 → 3.871 (-0.58%) | 154 |

### Large JPEG and PNG buffers

The [four-host comparison](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53145032033) uses the same 20 large JPEG and PNG originals. The [native probe](../tools/stage84_photos.cpp) decodes bytes in memory, checks the full image and separately measures a 256 px thumbnail from the source bytes. The time excludes disk I/O, process startup and fingerprinting. Results are geometric means of per-file medians from eight alternating pairs per input. Complete inputs must agree in both versions and with the scalar control on all four hosts. Cases with no complete result in either build are excluded. See the [measurements and pixel fingerprints](stage84-photo-codecs.csv). These are separate tests from first display.

| Host | Format | Complete | Decode, ms | 256 px thumbnail, ms |
| --- | --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | JPG | 10/10 | 241.158 → 202.183 (-16.16%) | 66.969 → 66.553 (-0.62%) |
| Windows x64 (AMD64) | PNG | 9/10 | 13.783 → 13.118 (-4.82%) | 13.744 → 13.353 (-2.84%) |
| Windows ARM64 | JPG | 10/10 | 220.245 → 174.809 (-20.63%) | 54.066 → 53.636 (-0.80%) |
| Windows ARM64 | PNG | 9/10 | 12.496 → 12.284 (-1.70%) | 11.868 → 11.673 (-1.65%) |
| macOS 15 arm64 | JPG | 10/10 | 125.604 → 113.297 (-9.80%) | 58.084 → 57.896 (-0.32%) |
| macOS 15 arm64 | PNG | 9/10 | 11.383 → 10.443 (-8.25%) | 10.927 → 9.591 (-12.22%) |
| macOS 26 arm64 | JPG | 10/10 | 175.238 → 156.088 (-10.93%) | 69.377 → 72.644 (+4.71%) |
| macOS 26 arm64 | PNG | 9/10 | 14.709 → 13.110 (-10.87%) | 14.578 → 12.503 (-14.23%) |

### Transform controls

### WebP and JPEG XL

The lossless WebP decoder reuses signed colour coefficients across each block. It can process independent scanlines in parallel. On ARM64 it uses NEON for the green additions and for saturating JPEG XL modular channels to bytes. For compatible integer JPEG XL planes the viewer computes the final transfer value once per possible code. Matrix ICC, HDR and associated-alpha processing still follow their own paths.

The [C++ probe](../tools/stage83_transforms.cpp) uses three deterministic 1,603 × 1,001 inputs. The first two measure decoding a VP8L payload with two colour transforms and a modular JPEG XL codestream. The last one isolates conversion from decoded 12-bit planes. It excludes entropy decoding. Each comparison uses the same input and complete output digest for 32 alternating pairs after two warm-ups. The table gives the median on each system. The [raw measurements](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53143416037) and [digests](stage84-transforms.csv) are independent of CPV-2.

| Host | VP8L, ms | Modular JPEG XL, ms | 12-bit JPEG XL colour only, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 5.856 → 5.813 (-0.74%) | 10.786 → 10.740 (-0.43%) | 7.249 → 7.207 (-0.57%) |
| Windows ARM64 | 2.288 → 2.284 (-0.16%) | 3.626 → 3.646 (+0.55%) | 3.656 → 3.649 (-0.18%) |
| macOS 15 arm64 | 2.489 → 2.553 (+2.60%) | 3.530 → 3.427 (-2.91%) | 3.938 → 3.951 (+0.32%) |
| macOS 26 arm64 | 2.263 → 2.091 (-7.57%) | 2.646 → 2.793 (+5.56%) | 3.830 → 3.695 (-3.54%) |

### Animated WebP

| Host | First frame, ms | Loop, ms | Faster loop medians |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 18.354 → 18.452 (+0.53%) | 78.781 → 78.792 (+0.01%) | 12/24 |
| Windows ARM64 | 12.915 → 12.878 (-0.28%) | 46.809 → 46.812 (+0.01%) | 12/24 |
| macOS 15 arm64 | 10.772 → 10.724 (-0.44%) | 53.152 → 52.919 (-0.44%) | 13/24 |
| macOS 26 arm64 | 10.475 → 10.257 (-2.08%) | 50.529 → 49.820 (-1.40%) | 14/24 |

Each row covers 24 animations and 1,267 frames with eight alternating pairs per input. These are geometric means of per-file medians. The loop time includes preparation and advancing the frame. It excludes display delays and verification. Workers may prepare future rectangles during readback.

### Apple timing controls

The GIF columns use 24 real files and the separate three-frame queue control. The last two columns cover 40 real file provider inputs. First means the first 256 px request in a process. The next four requests share that process.

| Host | GIF first frame, ms | GIF loop, ms | GIF rolling median, ms | First 256 px, ms | Four more sizes, ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | 1.672 → 1.684 (+0.72%) | 4.691 → 4.650 (-0.88%) | 1.909 → 1.819 (-4.75%) | 7.072 → 6.882 (-2.68%) | 5.837 → 5.784 (-0.91%) |
| macOS 26 | 1.492 → 1.514 (+1.46%) | 4.621 → 4.646 (+0.54%) | 1.065 → 1.064 (-0.07%) | 7.677 → 7.671 (-0.08%) | 6.068 → 6.039 (-0.49%) |

## Performance

The [scores](stage84-scores.csv) average the two ABBA runs of each version. The [28 individual cases](stage84-performance.csv) include GPix/s, the mean of process medians and the mean of p95 timings. The scalar control checks dispatch separately. Benchmarks generate their inputs in memory before timing. Hosted runners have variable load. Small changes in either direction can reflect scheduling. The data describe these machines and do not guarantee equal changes on other CPUs.

| Host and CPU | Photo score | Thumbnail score | Animation score | Overall score | Peak MiB |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) · AMD EPYC 7763 64-Core Processor | 20408.8 → 20872.6 (+2.27%) | 34908.2 → 35530.1 (+1.78%) | 136760.5 → 145513.3 (+6.40%) | 26043.5 → 26730.8 (+2.64%) | 538.1 → 538.6 (+0.09%) |
| Windows ARM64 · Cobalt 100 | 28369.2 → 28274.5 (-0.33%) | 39025.4 → 40046.0 (+2.62%) | 199777.5 → 199231.4 (-0.27%) | 35600.8 → 35588.0 (-0.04%) | 543.0 → 544.6 (+0.29%) |
| macOS 15 arm64 · Apple M1 (Virtual) | 30836.1 → 34232.3 (+11.01%) | 53832.8 → 46828.6 (-13.01%) | 184431.7 → 120396.5 (-34.72%) | 38934.5 → 39929.8 (+2.56%) | 755.0 → 797.7 (+5.65%) |
| macOS 26 arm64 · Apple M1 (Virtual) | 49516.8 → 44642.2 (-9.84%) | 56789.5 → 48359.6 (-14.84%) | 263122.7 → 197825.6 (-24.82%) | 59289.6 → 52151.7 (-12.04%) | 903.9 → 903.8 (-0.01%) |

### Independent Apple repeat

Two [fresh Apple workers](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53143817322) rebuilt exactly the same two revisions. Each ran CPV-2 in ABBA then BAAB order. A denotes 1.7.8 and B denotes 1.7.9. These means of four scores per version are separate from the first measurements above. See [all 16 runs](stage84-apple-repeat.csv). Results from virtual machines include scheduling effects.

| System | Photo score | Thumbnail score | Animation score | Overall score |
| --- | ---: | ---: | ---: | ---: |
| macOS 15 arm64 | 35144 → 35068 (-0.21%) | 51809 → 48910 (-5.60%) | 169119 → 175557 (+3.81%) | 42728 → 42569 (-0.37%) |
| macOS 26 arm64 | 48167 → 37421 (-22.31%) | 50806 → 45595 (-10.26%) | 232276 → 186988 (-19.50%) | 56569 → 44793 (-20.82%) |

### Apple variation between consecutive runs

After observing large score differences in both runs above, the [additional control](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53148538075) ran 32 unchanged CPV-2 trials per machine in the fixed order AABB BAAB ABBA BBAA ABBA BBAA AABB BAAB. A is 1.7.8 and B is 1.7.9. The first column of results uses all 16 scores per version. Adjacent pairs use trials 1 and 2, 3 and 4, and so on. Eight mixed pairs compare versions, with each build running first four times. Eight same-build pairs measure the median of the higher score divided by the lower score minus one. This describes repeatability. It does not estimate a confidence interval. [All scores and rates](stage84-paired.csv) are available separately.

| System | Score | Geometric mean 1.7.8 → 1.7.9 | Adjacent pairs improved | Median change, identical builds |
| --- | --- | ---: | ---: | ---: |
| 15.8.3 | photo | 33949 → 33651 (-0.88%) | 4/8 | 7.27% |
| 15.8.3 | thumbnail | 49948 → 51328 (+2.76%) | 5/8 | 7.59% |
| 15.8.3 | animation | 156072 → 169800 (+8.80%) | 6/8 | 20.42% |
| 15.8.3 | overall | 41100 → 41270 (+0.41%) | 4/8 | 9.10% |
| 26.7.3 | photo | 52484 → 52952 (+0.89%) | 3/8 | 13.59% |
| 26.7.3 | thumbnail | 60591 → 64515 (+6.47%) | 5/8 | 6.79% |
| 26.7.3 | animation | 262110 → 280137 (+6.88%) | 5/8 | 17.72% |
| 26.7.3 | overall | 62533 → 63798 (+2.02%) | 4/8 | 10.61% |



### CPV-2 timing controls

| Host | GIF 800 × 600, ms | GIF 256 px, ms | PNG 256 px, ms | HEIC 256 px, ms | AVIF 256 px, ms | JPEG XL 256 px, ms |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 2.014 → 1.820 (-9.63%) | 0.199 → 0.190 (-4.82%) | 53.283 → 53.187 (-0.18%) | 115.405 → 114.823 (-0.50%) | 201.197 → 195.928 (-2.62%) | 30.175 → 29.923 (-0.84%) |
| Windows ARM64 | 1.169 → 1.155 (-1.19%) | 0.246 → 0.197 (-19.93%) | 62.089 → 60.963 (-1.81%) | 99.966 → 100.268 (+0.30%) | 155.239 → 154.778 (-0.30%) | 20.329 → 20.375 (+0.22%) |
| macOS 15 arm64 | 1.332 → 1.884 (+41.40%) | 0.100 → 0.097 (-3.03%) | 37.147 → 34.214 (-7.90%) | 85.122 → 105.475 (+23.91%) | 97.748 → 123.232 (+26.07%) | 21.219 → 24.847 (+17.10%) |
| macOS 26 arm64 | 0.900 → 0.979 (+8.83%) | 0.116 → 0.372 (+220.28%) | 37.904 → 42.171 (+11.26%) | 67.641 → 64.840 (-4.14%) | 101.698 → 108.099 (+6.29%) | 19.929 → 26.757 (+34.26%) |

### Real animations

The [selector](../tools/stage77_motion.py) samples 24 GIF, 24 animated WebP and 24 APNG files across the retained test sets. The [native probe](../tools/stage77_motion.cpp) alternated reference and candidate, using eight pairs per input. It checked the decoded outputs and frame counts. Entries below are geometric means of per-file medians. The [individual results](stage84-real-motion.json) include all 72 file hashes and timings per host.

| Host and input | Frames | Thumbnail, ms | First frame, ms | Loop, ms |
| --- | ---: | ---: | ---: | ---: |
| Windows AMD64 GIF | 1233 | 0.572 → 0.572 (+0.09%) | 5.281 → 5.268 (-0.25%) | 10.931 → 10.948 (+0.15%) |
| Windows AMD64 WEBP | 1267 | 6.184 → 6.192 (+0.13%) | 18.354 → 18.452 (+0.53%) | 78.781 → 78.792 (+0.01%) |
| Windows AMD64 APNG | 1692 | 0.763 → 0.776 (+1.79%) | 38.118 → 39.127 (+2.65%) | 39.185 → 40.203 (+2.60%) |
| Windows AMD64 ALL | 4192 | 1.392 → 1.401 (+0.67%) | 15.460 → 15.610 (+0.97%) | 32.315 → 32.611 (+0.92%) |
| Windows ARM64 GIF | 1233 | 0.491 → 0.496 (+1.13%) | 2.908 → 2.906 (-0.07%) | 5.413 → 5.378 (-0.64%) |
| Windows ARM64 WEBP | 1267 | 5.065 → 5.065 (-0.01%) | 12.915 → 12.878 (-0.28%) | 46.809 → 46.812 (+0.01%) |
| Windows ARM64 APNG | 1692 | 0.874 → 0.867 (-0.80%) | 42.313 → 42.419 (+0.25%) | 43.161 → 43.262 (+0.24%) |
| Windows ARM64 ALL | 4192 | 1.295 → 1.297 (+0.10%) | 11.669 → 11.665 (-0.03%) | 22.197 → 22.167 (-0.13%) |
| macOS 15 GIF | 1233 | 0.265 → 0.262 (-1.02%) | 1.672 → 1.684 (+0.72%) | 4.691 → 4.650 (-0.88%) |
| macOS 15 WEBP | 1267 | 3.169 → 3.131 (-1.19%) | 10.772 → 10.724 (-0.44%) | 53.152 → 52.919 (-0.44%) |
| macOS 15 APNG | 1692 | 0.627 → 0.589 (-6.03%) | 37.924 → 34.667 (-8.59%) | 38.420 → 35.174 (-8.45%) |
| macOS 15 ALL | 4192 | 0.807 → 0.785 (-2.77%) | 8.807 → 8.555 (-2.86%) | 21.238 → 20.532 (-3.33%) |
| macOS 26 GIF | 1233 | 0.220 → 0.232 (+5.40%) | 1.492 → 1.514 (+1.46%) | 4.621 → 4.646 (+0.54%) |
| macOS 26 WEBP | 1267 | 2.649 → 2.646 (-0.09%) | 10.475 → 10.257 (-2.08%) | 50.529 → 49.820 (-1.40%) |
| macOS 26 APNG | 1692 | 0.646 → 0.617 (-4.62%) | 46.060 → 41.229 (-10.49%) | 46.761 → 41.868 (-10.46%) |
| macOS 26 ALL | 4192 | 0.722 → 0.723 (+0.15%) | 8.963 → 8.619 (-3.84%) | 22.185 → 21.320 (-3.90%) |

### Alternating in-memory controls

The [timing worker](../tools/stage70_interleave.cpp) ran 32 pairs per case. It checks the input and output outside the timer. Windows used three animated formats. Apple silicon also repeated ten thumbnail and three photo inputs. See [Windows pairs](stage84-interleave.json) and [Apple pairs](stage84-applepairs.json).

| Host and input | Median, ms | p95, ms | Faster trials out of 32 |
| --- | ---: | ---: | ---: |
| Windows AMD64 GIF | 2.563 → 2.533 (-1.16%) | 3.528 → 3.347 (-5.13%) | 19 |
| Windows AMD64 WebP | 13.066 → 13.219 (+1.17%) | 31.211 → 20.702 (-33.67%) | 20 |
| Windows AMD64 APNG | 33.747 → 33.610 (-0.40%) | 40.506 → 45.778 (+13.02%) | 20 |
| Windows ARM64 GIF | 1.603 → 1.623 (+1.20%) | 1.745 → 1.787 (+2.40%) | 11 |
| Windows ARM64 WebP | 5.521 → 5.491 (-0.55%) | 6.005 → 6.234 (+3.81%) | 21 |
| Windows ARM64 APNG | 22.796 → 22.797 (+0.01%) | 23.128 → 26.590 (+14.97%) | 16 |

| Host and task | Median, ms | p95, ms | Faster trials out of 32 |
| --- | ---: | ---: | ---: |
| macOS 15 GIF animation | 1.691 → 1.720 (+1.75%) | 2.379 → 2.406 (+1.14%) | 14 |
| macOS 15 Animated WebP animation | 7.938 → 8.007 (+0.86%) | 10.010 → 10.289 (+2.79%) | 10 |
| macOS 15 APNG animation | 21.791 → 21.263 (-2.42%) | 24.017 → 25.716 (+7.07%) | 25 |
| macOS 15 JPEG XL thumbnail | 21.441 → 21.067 (-1.74%) | 27.019 → 28.114 (+4.05%) | 19 |
| macOS 15 all animation cases | 6.638 → 6.641 (+0.05%) | — | — |
| macOS 15 all photo cases | 46.866 → 46.902 (+0.08%) | — | — |
| macOS 15 all thumbnail cases | 10.545 → 10.935 (+3.70%) | — | — |
| macOS 26 GIF animation | 0.808 → 0.822 (+1.68%) | 1.040 → 1.035 (-0.45%) | 16 |
| macOS 26 Animated WebP animation | 4.115 → 4.163 (+1.15%) | 6.248 → 8.501 (+36.06%) | 15 |
| macOS 26 APNG animation | 19.465 → 19.203 (-1.35%) | 23.354 → 20.934 (-10.36%) | 23 |
| macOS 26 JPEG XL thumbnail | 22.835 → 22.858 (+0.10%) | 26.272 → 24.333 (-7.38%) | 18 |
| macOS 26 all animation cases | 4.015 → 4.035 (+0.48%) | — | — |
| macOS 26 all photo cases | 38.337 → 38.968 (+1.65%) | — | — |
| macOS 26 all thumbnail cases | 9.993 → 10.007 (+0.14%) | — | — |

### Isolated first request

The [fresh-process test](../tools/stage78_first.py) made one 256 px request in each new [native worker](../tools/stage78_first.cpp). Timing begins inside the process before opening the file. It excludes executable launch, Finder scheduling and display. Each version ran eight times per file in balanced order. The result includes file access and decoding, with no previous thumbnails in the process. The operating system may have cached file bytes. The two versions agreed on the dimensions, alpha and pixel digest of every pair. The [same test](../tools/stage78_first.py) compared eight cached sizes with fresh stream decodes byte for byte. See the [per-file measurements](stage84-first.json).

The figures use the geometric mean of per-file medians. The 95th percentile pools all observations in each row. This set contains HEIC, JPEG XL, animated WebP and APNG.

| System and input | Files | First request, ms | p95, ms | Faster file medians |
| --- | ---: | ---: | ---: | ---: |
| macOS 15 HEIC | 8 | 52.313 → 52.971 (+1.26%) | 893.908 → 910.964 (+1.91%) | 5 |
| macOS 15 JXL | 8 | 166.255 → 167.126 (+0.52%) | 546.423 → 606.130 (+10.93%) | 4 |
| macOS 15 WEBP | 12 | 2.721 → 2.753 (+1.20%) | 5.188 → 7.259 (+39.92%) | 3 |
| macOS 15 APNG | 12 | 0.873 → 0.823 (-5.79%) | 1.266 → 1.364 (+7.74%) | 11 |
| macOS 15 ALL | 40 | 7.955 → 7.870 (-1.07%) | 590.555 → 588.963 (-0.27%) | 23 |
| macOS 26 HEIC | 8 | 68.210 → 68.535 (+0.48%) | 1156.708 → 1151.985 (-0.41%) | 4 |
| macOS 26 JXL | 8 | 185.097 → 184.461 (-0.34%) | 572.396 → 517.379 (-9.61%) | 4 |
| macOS 26 WEBP | 12 | 3.199 → 3.236 (+1.15%) | 7.400 → 7.696 (+4.00%) | 6 |
| macOS 26 APNG | 12 | 0.808 → 0.778 (-3.76%) | 1.027 → 1.332 (+29.72%) | 10 |
| macOS 26 ALL | 40 | 8.789 → 8.721 (-0.78%) | 656.354 → 660.017 (+0.56%) | 24 |

## Apple file provider and viewer on original files

The [macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53143817341) and [macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53143817313) jobs launched a fresh native helper for each input, build and trial in balanced order. The [probe](../tools/stage76_mac.cpp) calls the same file provider as the Quick Look extension. It times 256 px, an immediate repeat, then 96, 128, 512 and 1,024 px. File reads are included. The operating system file cache was not flushed. Finder, extension start-up and physical scanout are outside these numbers. Each animation then goes through the viewer with native row packing. Timing includes preparing and advancing one entire loop, excluding scheduled sleeps and verification. All six thumbnails and every displayed frame and delay contribute to the digest.

The [input selector](../tools/stage76_mac.py) checks lengths and SHA-256 on the 40 public inputs. The table uses geometric means of four-trial per-file medians in ms. The p95 column pools all first requests in the row. Peak resident memory in MiB covers the entire process for that file. [Per-file results](stage84-provider.json) include all timed sizes.

| Host | Public files | First 256 px, ms | First p95, ms | Repeat, ms | First frame, ms | Loop, ms | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | 8 HEIC | 55.314 → 56.032 (+1.3%) | 998.511 → 1000.493 (+0.2%) | 22.407 → 22.449 (+0.2%) | — | — | 125.5 → 126.4 (+0.7%) |
| macOS 15 | 8 JPEG XL | 154.169 → 153.904 (-0.2%) | 392.397 → 407.408 (+3.8%) | 0.222 → 0.217 (-1.9%) | — | — | 73.5 → 73.4 (-0.1%) |
| macOS 15 | 12 WebP | 2.283 → 2.219 (-2.8%) | 7.827 → 4.569 (-41.6%) | 0.050 → 0.046 (-7.1%) | 7.661 → 7.390 (-3.5%) | 45.226 → 44.535 (-1.5%) | 25.7 → 25.7 (-0.0%) |
| macOS 15 | 12 APNG | 0.713 → 0.665 (-6.7%) | 1.478 → 0.798 (-46.0%) | 0.027 → 0.025 (-6.9%) | 37.060 → 33.483 (-9.7%) | 37.547 → 33.929 (-9.6%) | 20.5 → 20.4 (-0.1%) |
| macOS 26 | 8 HEIC | 61.398 → 62.568 (+1.9%) | 910.625 → 1302.740 (+43.1%) | 24.795 → 23.754 (-4.2%) | — | — | 102.5 → 102.7 (+0.1%) |
| macOS 26 | 8 JPEG XL | 185.149 → 182.850 (-1.2%) | 535.346 → 459.521 (-14.2%) | 0.304 → 0.293 (-3.6%) | — | — | 70.7 → 70.8 (+0.2%) |
| macOS 26 | 12 WebP | 2.226 → 2.341 (+5.1%) | 7.564 → 5.063 (-33.1%) | 0.083 → 0.083 (+0.2%) | 6.668 → 6.740 (+1.1%) | 34.593 → 35.480 (+2.6%) | 23.1 → 23.3 (+0.7%) |
| macOS 26 | 12 APNG | 0.793 → 0.749 (-5.6%) | 1.069 → 0.941 (-12.0%) | 0.034 → 0.034 (+0.8%) | 40.263 → 36.935 (-8.3%) | 40.914 → 37.602 (-8.1%) | 21.5 → 21.5 (+0.2%) |

### Fixed inputs in the same file provider

The four CPV-2 inputs were generated in a separate process and used as files in the same test. A new helper was launched for each trial. Values are medians.

| Host | Input | First 256 px, ms | Immediate repeat, ms | Whole loop, ms | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: |
| macOS 15 | HEIC | 62.179 → 62.147 (-0.1%) | 0.092 → 0.086 (-6.4%) | — | 110.3 → 110.0 (-0.2%) |
| macOS 15 | JPEG XL | 22.536 → 22.978 (+2.0%) | 0.120 → 0.131 (+9.4%) | — | 60.2 → 63.3 (+5.1%) |
| macOS 15 | WebP | 2.640 → 2.747 (+4.1%) | 1.317 → 1.339 (+1.7%) | 3.732 → 4.133 (+10.7%) | 57.5 → 57.5 (+0.0%) |
| macOS 15 | APNG | 4.332 → 4.280 (-1.2%) | 0.053 → 0.054 (+0.5%) | 19.430 → 18.346 (-5.6%) | 40.6 → 40.7 (+0.3%) |
| macOS 26 | HEIC | 89.906 → 83.646 (-7.0%) | 0.133 → 0.135 (+1.4%) | — | 57.1 → 57.1 (+0.0%) |
| macOS 26 | JPEG XL | 17.623 → 19.303 (+9.5%) | 0.141 → 0.141 (-0.4%) | — | 29.5 → 29.6 (+0.1%) |
| macOS 26 | WebP | 2.999 → 3.147 (+4.9%) | 1.497 → 1.564 (+4.4%) | 3.123 → 3.484 (+11.6%) | 58.4 → 58.4 (+0.0%) |
| macOS 26 | APNG | 5.528 → 4.811 (-13.0%) | 0.135 → 0.094 (-30.4%) | 20.598 → 19.929 (-3.3%) | 40.8 → 40.9 (+0.3%) |

### Multiple sizes from one original

| Host and format | Files | First 256 px, ms | First p95, ms | Repeat, ms | Four other sizes, ms | Peak MiB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| macOS 15 JXL | 8 | 154.169 → 153.904 (-0.17%) | 392.397 → 407.408 (+3.83%) | 0.222 → 0.217 (-1.86%) | 197.984 → 198.846 (+0.44%) | 73.481 → 73.387 (-0.13%) |
| macOS 15 HEIC | 8 | 55.314 → 56.032 (+1.30%) | 998.511 → 1000.493 (+0.20%) | 22.407 → 22.449 (+0.19%) | 945.721 → 957.073 (+1.20%) | 125.522 → 126.379 (+0.68%) |
| macOS 15 APNG | 12 | 0.713 → 0.665 (-6.74%) | 1.478 → 0.798 (-46.03%) | 0.027 → 0.025 (-6.92%) | 0.164 → 0.162 (-1.25%) | 20.452 → 20.435 (-0.08%) |
| macOS 15 WEBP | 12 | 2.283 → 2.219 (-2.79%) | 7.827 → 4.569 (-41.62%) | 0.050 → 0.046 (-7.06%) | 0.665 → 0.646 (-2.85%) | 25.705 → 25.704 (-0.00%) |
| macOS 26 JXL | 8 | 185.149 → 182.850 (-1.24%) | 535.346 → 459.521 (-14.16%) | 0.304 → 0.293 (-3.58%) | 228.131 → 224.161 (-1.74%) | 70.714 → 70.846 (+0.19%) |
| macOS 26 HEIC | 8 | 61.398 → 62.568 (+1.91%) | 910.625 → 1302.740 (+43.06%) | 24.795 → 23.754 (-4.20%) | 913.902 → 920.468 (+0.72%) | 102.548 → 102.678 (+0.13%) |
| macOS 26 APNG | 12 | 0.793 → 0.749 (-5.56%) | 1.069 → 0.941 (-12.02%) | 0.034 → 0.034 (+0.82%) | 0.175 → 0.174 (-0.63%) | 21.474 → 21.524 (+0.23%) |
| macOS 26 WEBP | 12 | 2.226 → 2.341 (+5.14%) | 7.564 → 5.063 (-33.07%) | 0.083 → 0.083 (+0.20%) | 0.662 → 0.660 (-0.30%) | 23.114 → 23.267 (+0.66%) |

## Thumbnail latency

The [native thumbnail probe](../tools/stage69_thumb.cpp) uses ten distinct in-memory CPV-2 inputs and the actual 256 px thumbnail stream decoder. A is 1.7.8 and B is 1.7.9. Two ABBA BAAB blocks give eight processes per version on the same virtual Mac. Each process generates its inputs before timing. It decodes each input once and then five more times. Checking the output pixels is outside the timer. The first decode per input is reported separately and does not include app startup, file I/O or Finder scheduling. The other 40 observations give the median and the nearest-rank p95. Each pair must agree on dimensions and all output digests. A negative percentage means less time.

The aggregate is the geometric mean of the ten format medians, so each format has equal weight. These timings and the [individual measurements](stage84-posters.json) are separate from CPV-2 scores.

### [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53143817341)

| Input | First median, ms | Warm median, ms | Warm p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG | 12.685 → 12.709 (+0.2%) | 12.421 → 12.539 (+1.0%) | 16.578 → 14.039 (-15.3%) | 4 |
| PNG | 31.396 → 34.011 (+8.3%) | 30.858 → 33.234 (+7.7%) | 43.411 → 35.739 (-17.7%) | 1 |
| WebP | 78.918 → 82.277 (+4.3%) | 78.510 → 77.934 (-0.7%) | 84.906 → 91.969 (+8.3%) | 4 |
| HEIC | 66.058 → 65.396 (-1.0%) | 64.967 → 66.112 (+1.8%) | 71.365 → 77.503 (+8.6%) | 4 |
| AVIF | 82.575 → 86.699 (+5.0%) | 84.755 → 85.755 (+1.2%) | 93.931 → 100.339 (+6.8%) | 3 |
| JPEG XL | 23.857 → 23.880 (+0.1%) | 22.918 → 22.518 (-1.7%) | 26.175 → 32.527 (+24.3%) | 5 |
| GIF | 0.206 → 0.201 (-2.2%) | 0.113 → 0.110 (-2.1%) | 0.170 → 0.464 (+172.5%) | 4 |
| Animated WebP | 2.044 → 2.128 (+4.2%) | 1.995 → 2.021 (+1.3%) | 3.768 → 4.306 (+14.3%) | 3 |
| APNG | 4.371 → 4.443 (+1.6%) | 4.490 → 4.499 (+0.2%) | 5.187 → 6.887 (+32.8%) | 5 |
| BMP | 4.682 → 4.776 (+2.0%) | 4.321 → 4.267 (-1.2%) | 5.516 → 6.653 (+20.6%) | 5 |
| **Geometric mean** | 11.341 → 11.590 (+2.2%) | 10.518 → 10.591 (+0.7%) | 13.470 → 15.953 (+18.4%) | |

### [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53143817313)

| Input | First median, ms | Warm median, ms | Warm p95, ms | Faster process medians out of 8 |
| --- | ---: | ---: | ---: | ---: |
| JPEG | 13.055 → 13.953 (+6.9%) | 13.028 → 13.130 (+0.8%) | 15.030 → 18.311 (+21.8%) | 4 |
| PNG | 36.358 → 34.269 (-5.7%) | 35.386 → 34.014 (-3.9%) | 48.142 → 45.287 (-5.9%) | 4 |
| WebP | 86.037 → 78.407 (-8.9%) | 80.339 → 73.876 (-8.0%) | 94.723 → 96.903 (+2.3%) | 4 |
| HEIC | 82.588 → 66.586 (-19.4%) | 59.628 → 58.239 (-2.3%) | 86.312 → 97.127 (+12.5%) | 3 |
| AVIF | 93.465 → 87.653 (-6.2%) | 93.925 → 88.764 (-5.5%) | 136.244 → 123.411 (-9.4%) | 4 |
| JPEG XL | 22.245 → 25.031 (+12.5%) | 22.531 → 22.382 (-0.7%) | 33.282 → 36.759 (+10.4%) | 4 |
| GIF | 0.184 → 0.187 (+2.0%) | 0.107 → 0.105 (-2.0%) | 0.143 → 0.140 (-2.6%) | 4 |
| Animated WebP | 1.771 → 1.640 (-7.4%) | 1.575 → 1.485 (-5.7%) | 2.899 → 2.396 (-17.3%) | 5 |
| APNG | 4.296 → 4.303 (+0.2%) | 4.686 → 4.452 (-5.0%) | 8.751 → 7.094 (-18.9%) | 5 |
| BMP | 4.319 → 4.928 (+14.1%) | 4.561 → 4.365 (-4.3%) | 7.153 → 6.371 (-10.9%) | 4 |
| **Geometric mean** | 11.551 → 11.356 (-1.7%) | 10.533 → 10.143 (-3.7%) | 15.290 → 14.889 (-2.6%) | |

## Retained images on Apple silicon

The [surface probe](../tools/stage58_surface.cpp) opens three stills and three generated animations. For animations it keeps all 12 published pictures alive until the player has been released, then checks them. Each version ran in eight processes, alternating ABBA BAAB twice. Every process ran one warm-up and five timed iterations per input. The [individual results](stage84-held.json) separate decoding, advancing and creating Core Graphics images. Totals exclude verification and display delays. Component medians need not add up to the median total.

| System | Input | Decode, ms | Advance and publish, ms | Total median, ms | Total p95, ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| macOS 15 | JPEG | 35.033 → 38.476 (+9.83%) | — | 35.033 → 38.476 (+9.83%) | 45.268 → 45.154 (-0.25%) |
| macOS 15 | PNG | 35.494 → 37.071 (+4.44%) | — | 35.494 → 37.071 (+4.44%) | 43.656 → 59.105 (+35.39%) |
| macOS 15 | WebP | 75.432 → 75.208 (-0.30%) | — | 75.432 → 75.208 (-0.30%) | 91.736 → 96.059 (+4.71%) |
| macOS 15 | GIF | 1.657 → 1.696 (+2.36%) | 0.022 → 0.021 (-2.93%) | 1.680 → 1.725 (+2.69%) | 2.308 → 2.049 (-11.23%) |
| macOS 15 | Animated WebP | 3.597 → 3.565 (-0.90%) | 9.336 → 8.157 (-12.63%) | 13.093 → 11.830 (-9.64%) | 18.477 → 21.014 (+13.73%) |
| macOS 15 | APNG | 19.614 → 18.545 (-5.45%) | 8.958 → 8.267 (-7.71%) | 28.602 → 26.899 (-5.95%) | 34.867 → 33.301 (-4.49%) |
| macOS 26 | JPEG | 40.876 → 39.566 (-3.21%) | — | 40.876 → 39.566 (-3.21%) | 56.040 → 54.496 (-2.76%) |
| macOS 26 | PNG | 38.921 → 41.717 (+7.18%) | — | 38.921 → 41.717 (+7.18%) | 61.279 → 68.028 (+11.01%) |
| macOS 26 | WebP | 79.724 → 77.468 (-2.83%) | — | 79.724 → 77.468 (-2.83%) | 124.267 → 111.960 (-9.90%) |
| macOS 26 | GIF | 1.131 → 1.262 (+11.50%) | 0.037 → 0.030 (-17.85%) | 1.181 → 1.291 (+9.38%) | 2.018 → 2.889 (+43.20%) |
| macOS 26 | Animated WebP | 3.290 → 3.361 (+2.13%) | 4.955 → 4.672 (-5.72%) | 8.245 → 8.415 (+2.05%) | 12.044 → 13.558 (+12.57%) |
| macOS 26 | APNG | 18.598 → 23.882 (+28.41%) | 4.692 → 5.348 (+13.97%) | 23.469 → 29.523 (+25.79%) | 40.472 → 36.638 (-9.47%) |

### Sequential decoder control

The [single-playback test](../tools/stage55_motion.cpp) measured preparation plus frame advancement without the presentation queue. The median covers 36 repeats per version on each Apple host. The two versions agreed on the pixel digest. This control shows the difference between decoding one stream in a tight loop and preparing three frames ahead.

| Host | GIF, ms | WebP, ms | APNG, ms |
| --- | ---: | ---: | ---: |
| macOS 15 | 1.821 → 1.745 (-4.19%) | 4.329 → 4.676 (+8.04%) | 18.839 → 20.508 (+8.86%) |
| macOS 26 | 0.919 → 0.646 (-29.77%) | 3.225 → 2.903 (-9.99%) | 16.190 → 16.664 (+2.93%) |

## Playback with three frames of lookahead

The [rolling queue probe](../tools/stage68_window.cpp) retains the current image and three successors. It checks the pixels of each outgoing frame before release and checks the last four after releasing the player and its buffer cache. It includes advances, provider creation and recycling. Copying pixels back for verification is outside the timer. The 12-frame runs use 40 timed samples per format and version in the same order as the retained-frame experiment above. The first of six iterations per process is a warm-up. All 48 iterations per format and version must match the same frame fingerprints as the retained-frame test. The probe measures preparation work, excluding actual display refresh and the requested delays.

The [individual queue timings](stage84-queue.json) include all timed iterations. The final Apple build can reuse one allocation per open animation when it is between 256 KiB and 8 MiB. Core Graphics must have released the last provider reference. Live pictures remain immutable. The [lifetime test](../tests/stage68_buffers.cpp) also checks cross-thread release, size changes and holding a picture past stream destruction. A Linux x64 build of that test passed with AddressSanitizer and UndefinedBehaviorSanitizer. The application and frame tests ran on Apple silicon.

| System | Input | Total median, ms | Total p95, ms | Advance and create frames, median ms | Faster process medians out of 8 |
| --- | --- | ---: | ---: | ---: | ---: |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53143817341) | GIF | 1.909 → 1.819 (-4.7%) | 2.549 → 2.333 (-8.5%) | 0.030 → 0.029 (-3.3%) | 5 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53143817341) | WebP | 8.894 → 8.737 (-1.8%) | 11.928 → 11.877 (-0.4%) | 5.146 → 5.088 (-1.1%) | 4 |
| [macOS 15.8.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53143817341) | APNG | 23.386 → 23.383 (-0.0%) | 29.906 → 29.972 (+0.2%) | 4.479 → 4.546 (+1.5%) | 5 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53143817313) | GIF | 1.065 → 1.064 (-0.1%) | 1.620 → 1.737 (+7.2%) | 0.035 → 0.039 (+11.8%) | 3 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53143817313) | WebP | 8.417 → 8.051 (-4.4%) | 11.189 → 10.543 (-5.8%) | 4.407 → 4.160 (-5.6%) | 4 |
| [macOS 26.7.3](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53143817313) | APNG | 24.641 → 23.895 (-3.0%) | 30.365 → 30.156 (-0.7%) | 4.460 → 4.360 (-2.2%) | 3 |

## Viewer launch and focused timing

The [launch test](../tools/stage25_startup.py) opens the same generated 1920 × 1080 BMP in a fresh viewer process each time. Each job records the first launch of 1.7.8 and 1.7.9, then alternates them in five blocks of old, new, new, old. Windows measures the time to the window title containing the file name. The macOS measurement includes the full application self-test and exit. These are different operations. Compare versions only within a row. The first invocation can benefit from filesystem caching and is a single observation. [All launches](stage84-startup.json) are in milliseconds.

| Host | First, ms | Subsequent median, ms | Subsequent maximum, ms |
| --- | ---: | ---: | ---: |
| Windows x64 (AMD64) | 77.68 → 92.02 (+18.47%) | 77.38 → 74.73 (-3.43%) | 86.92 → 82.12 (-5.52%) |
| Windows ARM64 | 68.84 → 60.70 (-11.82%) | 58.27 → 57.42 (-1.45%) | 59.94 → 60.36 (+0.69%) |
| macOS 15 arm64 | 1210.95 → 719.49 (-40.58%) | 248.99 → 258.07 (+3.65%) | 639.82 → 552.28 (-13.68%) |
| macOS 26 arm64 | 802.55 → 349.97 (-56.39%) | 440.89 → 372.82 (-15.44%) | 729.10 → 601.81 (-17.46%) |

The [focused decoder test](../tests/stage33_focus.cpp) ran twice per build. Each entry is the mean of the two process medians in milliseconds. Each workload produced one fingerprint across versions and architectures. [Inputs and fingerprints](stage84-repeat.json) accompany the table.

| Host | PNG thumbnail | HEIC thumbnail | GIF | Animated WebP | APNG |
| --- | ---: | ---: | ---: | ---: | ---: |
| Windows x64 (AMD64) | 51.875 → 52.859 (+1.90%) | 116.433 → 115.787 (-0.56%) | 2.055 → 2.105 (+2.44%) | 8.952 → 8.908 (-0.49%) | 24.701 → 24.632 (-0.28%) |
| Windows ARM64 | 62.034 → 62.465 (+0.70%) | 101.496 → 101.723 (+0.22%) | 1.594 → 1.569 (-1.58%) | 5.547 → 5.606 (+1.05%) | 22.968 → 24.526 (+6.79%) |
| macOS 15 arm64 | 39.584 → 40.541 (+2.42%) | 79.704 → 96.725 (+21.35%) | 1.607 → 1.735 (+8.01%) | 9.386 → 8.092 (-13.78%) | 27.849 → 25.068 (-9.99%) |
| macOS 26 arm64 | 33.561 → 32.980 (-1.73%) | 53.672 → 61.699 (+14.96%) | 0.821 → 0.912 (+11.10%) | 3.818 → 3.138 (-17.82%) | 16.226 → 16.901 (+4.16%) |

## Release checks

Release binaries were built from [the candidate](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/aa6e745b5d86af2f539eca558c21230dcebc8cd2e06e51b3f24aaa033ca57753).

* The [Clang jobs on Linux x64 and ARM64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53143817285) each ran 16 suites with AddressSanitizer and UndefinedBehaviorSanitizer. All 32 completed. Leak detection was disabled.
* [Windows AMD64 and ARM64, Linux x64 and ARM64](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53143817340), [macOS 15](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53143817341) and [macOS 26](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53143817313) ran 1,390 CTest invocations without failures or skips. Counts by host are Windows x64 (AMD64) 235, Windows ARM64 235, macOS 15 arm64 231, Linux x64 229, Linux ARM64 229, macOS 26 arm64 231. Linux validates the shared code. It has no release package.
* [The four animation shards](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53143415918), [the two full Windows checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53143817359) and the two Apple jobs each covered 681 GIF, 651 animated WebP and 532 APNG files. Each system checked 1,864 loops with 112,439 frames plus five thumbnail sizes, as well as the previous raster and regional checks. These sets overlap. Counts refer to separate tests.
* [Vector and animation checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53143416028) matched 1,443 recorded results and 111 SVGA controls.
* [The 2,736-file public regression](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53143415934) reproduced 2,422 recorded outcomes in the first pass. [The replay ledger](stage84-public-rechecks.csv) records the 314 remaining inputs, lengths, SHA-256 identifiers and mirror results. Rechecks brought the total to 2,651. The 85 missing originals were unavailable from the source and verified mirrors. They remain untested in this run. Reproduced outcomes include expected refusals.
* [Windows source kits](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53143817292) and the Apple jobs also compiled independently exported sources. [Installer lifecycle tests](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53147637573) covered installation of 1.7.8, upgrade to 1.7.9 and removal on four hosts. The Windows checks include Explorer registration. The Apple package includes the viewer and Quick Look extension. The public release contains three installers and three architecture-specific source kits only.

Windows packages are unsigned. The macOS application and Quick Look extension are ad hoc signed. The installer has no Developer ID signature or Apple notarization. The Windows ARM64 host does not measure a physical Snapdragon laptop. Apple measurements use virtual Apple silicon hosts. Manual interaction on individual devices remains outside these automated checks.

## Published packages

[Production tag](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/1.7.9) · [Publication checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/53151776306)

The release job compared the production tree with the tag, verified each source package and checked the downloaded installers against the digests from qualification. All six published files were downloaded again through their public URLs. Their SHA-256 and byte lengths matched. The three downloaded source kits also matched the verified export file by file. The Windows updater selected the corresponding setup file for each architecture from 1.7.8 and skipped the update from 1.7.9.

| Package | Bytes | SHA-256 |
| --- | ---: | --- |
| [ClassicPhotoViewer-1.7.9-Windows-ARM64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.9/ClassicPhotoViewer-1.7.9-Windows-ARM64-source.zip) | 1992259 | `d018d2fea784bac70b4ea75702afe0332dea62ac53a3ef1b55d821e7f71a5121` |
| [ClassicPhotoViewer-1.7.9-Windows-x64-AMD64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.9/ClassicPhotoViewer-1.7.9-Windows-x64-AMD64-source.zip) | 1992932 | `4191e67ad1fba3d38ae6a4c4a5a46073fa38bad0191adaf45716e4b15eb9358d` |
| [ClassicPhotoViewer-1.7.9-macOS-Apple-silicon-arm64-source.zip](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.9/ClassicPhotoViewer-1.7.9-macOS-Apple-silicon-arm64-source.zip) | 1847802 | `c4f56f5f18ee34334204b2595a7e91411a74c717ae51e8f64a2f833f48751ebf` |
| [ClassicPhotoViewer-1.7.9-macOS-Apple-silicon-arm64.pkg](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.9/ClassicPhotoViewer-1.7.9-macOS-Apple-silicon-arm64.pkg) | 6387496 | `6755dd8c8d8a2e910cdb25cada325c67372949435b6fdcac47c176965d97cb6b` |
| [ClassicPhotoViewerSetup-arm64.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.9/ClassicPhotoViewerSetup-arm64.exe) | 13962240 | `4153acc0a0d021c07bf48543b9c717974a49770cf09b982634bd5465e585b873` |
| [ClassicPhotoViewerSetup.exe](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/1.7.9/ClassicPhotoViewerSetup.exe) | 14700544 | `109910ddac981bda167574ed3cb5dfd82e08be4ecf52e349fc5f3e775edf40a7` |
