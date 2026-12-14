# Classic Photo Viewer UI — Project Plan

Updated 2026-12-13. Active branch: P3.3_native_avif. Stable 0.0.4 remains untouched. Target after qualification: 0.0.5 Stable. This document supersedes prior milestone plans; history remains in Git and docs/HISTORY.md.

## Non-negotiable project requirements
- Native C++23, Windows AMD64, standalone single-EXE viewer, static CRT, no external runtime codecs or Windows codec fallback. The owner-approved 0.1.2 shell integration is a separate first-party native COM DLL, never a viewer runtime dependency; the optional native installer embeds its own payloads. Linux portable core qualification. Only self-contained production sources: permanent compressed C++ graphics, no extraction from external binaries, no external asset store.
- Preserve approved UI, read-only source access (ACL, ADS, no side effects), on-demand checksums, existing metadata, all supported formats and performance. Obtain owner approval before changing UI.
- Third-party decoders/encoders only for independent development/test oracle, never linked into production. Keep notices and provenance accurate. Bounds for all untrusted inputs, checked arithmetic, bounded memory/work, explicit unsupported or invalid result, never a fabricated image.
- No Main or Releases changes during P3.3. Version remains 0.0.4 in the development build until a dedicated version/RC step; do not advertise AVIF until production decoding is proven.

## Owner-approved release roadmap through 0.1.2

Each version has its own development stages, independent qualification, RC and owner-approved stable release. The roadmap defines intended scope, not a claim of current support. Detailed format variants, camera models, feature limits and performance targets must be specified and verified before each release. Do not silently substitute third-party production codecs or advertise unqualified features.

| Release | Milestone | Scope | Status |
| --- | --- | --- | --- |
| 0.0.4 | Native HEIF / HEIC | Existing qualified viewer, native codecs, properties and on-demand checksums | STABLE |
| 0.0.5 | P3.3 — Native AVIF | Native AV1 still-image decoding, AVIF item graph, alpha, color and transforms, integration, optimization and qualification | DEVELOPMENT |
| 0.0.6 | P3.4 — Native JPEG XL | Native Modular and VarDCT decoding, lossless/lossy, color/HDR and animation as independently qualified | PLANNED |
| 0.0.7 | P4.1 — Native DNG / RAW | Reusable native RAW core: DNG/TIFF structures, raw samples, CFA/Bayer, demosaicing, black/white levels, white balance, color, lossless JPEG and qualified compression variants | PLANNED |
| 0.0.8 | P4.2 — Camera RAW expansion | Extend RAW core to Canon CR2/CR3, Nikon NEF/NRW, Sony ARW, Fujifilm RAF, Olympus ORF, Panasonic RW2, Pentax PEF, Samsung SRW and other independently qualified camera formats | PLANNED |
| 0.0.9 | P4.3 — Professional formats | Candidate scope: PSD/PSB, OpenEXR, Radiance HDR, TGA, DPX/Cineon; exact format and feature list requires owner approval before implementation | PLANNED |
| 0.1.0 | P5 — Optimization and stabilization | Whole-core performance, SIMD dispatch and scalar parity, threading, memory, executable size, malformed-input safety, complete regression and large-image qualification | PLANNED |
| 0.1.1 | P6 — Native installer | Self-contained native C++ installer, Windows registration, supported file associations, default-app selection, repair/upgrade/uninstall; preserve portable viewer | PLANNED |
| 0.1.2 | P7 — Native Windows Thumbnail Provider | First-party C++23 COM DLL, shared native codec source, fast bounded thumbnail paths, Windows cache and isolated shell integration | PLANNED |

### 0.1.0 — Whole-project optimization
Measure cold/warm open time, decode and display latency, peak memory, throughput and binary size on reproducible corpora including 4K, 8K, 12/24/48/100 MP where applicable. Optimize scalar paths and dispatch to SSE2/SSE4.1/AVX2/AVX-512 only where supported and beneficial; never require a newer ISA unconditionally. Keep scalar/SIMD equivalence, bounded parallelism, native format parity, no change to the approved interface, read-only access, and checksums only on demand. Full Windows/Linux regressions and applicable sanitizers required before RC.

### 0.1.1 — Native installer and Windows registration
- Preserve the standalone portable `ClassicPhotoViewer.exe` (no installed DLL required for viewing). Offer separate `ClassicPhotoViewerSetup.exe`, written in native C++23 with static CRT and embedded first-party payloads.
- Register application capabilities, ProgIDs, supported extensions and Open With entries via documented Windows APIs/registry conventions. Offer the supported Windows default-app selection flow; never forge UserChoice hashes, bypass protected default associations, or overwrite another app's user choice without consent.
- Install only appropriate architecture payloads; provide upgrade/repair/uninstall with accurate ownership, rollback of partial registration, and safe removal of only our files/keys. Test clean installation, user/default association behavior, uninstall, upgrade, portable operation, and supported Windows configurations. No persistent service required.

### 0.1.2 — Native Windows Thumbnail Provider (owner-approved architecture)

The shell module is a separate **first-party native C++23 COM DLL**, not a third-party dependency. The single-EXE viewer requirement remains unchanged. Reuse the same maintained native codec source statically compiled into both binaries; no dependency of the viewer on the shell DLL and no duplicate independent codec implementation. Only documented Windows system APIs and static CRT; no third-party runtime codecs, WIC decoding fallback, .NET, Qt, MFC or ATL required.

Planned distribution:
- `ClassicPhotoViewer.exe` — independent portable viewer.
- `ClassicPhotoThumbnail.dll` — independent native COM thumbnail handler, installed only for shell integration.
- `ClassicPhotoViewerSetup.exe` — native self-contained installer embedding the viewer and the matching DLL payload(s).

COM contract and integration:
- Implement `IThumbnailProvider::GetThumbnail`, `IInitializeWithStream`, `IUnknown`, `IClassFactory`, and exports `DllGetClassObject` and `DllCanUnloadNow`. Use a project-owned CLSID and documented thumbnail-handler registration. Installation and uninstallation own registration; no requirement for a self-registering DLL.
- Read the supplied stream without modifying the original file, its ACL or ADS. Return a correctly sized HBITMAP and WTS_ALPHATYPE, preserving aspect ratio, orientation and transparency as applicable. Handle stream failures, COM lifetime, concurrent requests, cancellation where available, and unsupported/corrupt files explicitly.
- Preserve Windows' default isolated thumbnail-handler hosting (normally dllhost.exe); do not opt out of isolation or load the handler directly into Explorer by design. No always-running project-owned background process or service. Use the Windows thumbnail cache rather than a duplicate custom cache.
- AMD64 initial qualification; design for native ARM64 builds and corresponding shell architecture registration, with actual ARM64 support only advertised after independent native tests. Do not assume an AMD64 DLL can load into an ARM64 shell host.
- Register only independently qualified formats and only with user consent; preserve unrelated handlers and associations, including on upgrade/rollback/uninstall.

Fast thumbnail decode policy:
| Format family | Intended fast path |
| --- | --- |
| JPEG | Reduced IDCT / resolution-aware decode |
| PNG / APNG | Bounded streaming decode and resize; first appropriate frame |
| TIFF / DNG | Qualified embedded thumbnail or reduced-resolution IFD |
| WebP | Resolution-aware reconstruction/resize and appropriate first frame |
| HEIF / AVIF | Qualified embedded thumbnail item when available; native decode otherwise within budgets |
| JPEG XL | Native reduced/partial decode where valid and useful |
| Camera RAW | Validated embedded JPEG/preview, avoiding demosaicing when adequate |
| PSD / PSB | Qualified embedded preview or composite |
| Other formats | Native bounded thumbnail path as independently qualified |

Prefer the smallest suitable validated embedded preview; correct orientation/color/alpha and avoid full-resolution work when a safe fast path is available. Enforce checked geometry, bounded memory, input, work and concurrency, and release temporary resources on error. No on-demand checksum calculation during thumbnail generation. Never fabricate an image on failure; return an appropriate COM failure and let Windows handle fallback.

Proposed qualification stages (refine at P7 start):
| Stage | Deliverable | Mandatory gate |
| --- | --- | --- |
| P7.1 | Shared thumbnail core and bounded stream adapter | Native exact/reference thumbnail tests, dimensions/orientation/alpha, malformed files and resource budgets |
| P7.2 | Native COM DLL and class factory | ABI, reference counting, HBITMAP ownership, concurrent requests, unload, architecture and PE import checks |
| P7.3 | Fast paths by format | Embedded-preview validation, reduced decode parity, measured latency and memory on real and large images |
| P7.4 | Installer and Explorer registration | Real Windows isolated-host testing, cache, install/upgrade/uninstall/rollback, coexistence with other handlers |
| P7.5 | Security, performance and RC | Malformed corpus, isolation, no Explorer crashes/hangs, no source writes, no regression of portable viewer; owner approval before stable |

Numeric latency and memory thresholds are to be established from reproducible measurements before P7 performance qualification. All above are planned features, not claims of implemented or certified functionality.

## Qualification cadence (owner-approved)

Owner-approved CI cadence: FAST for isolated AV1 changes, builds AV1/AVIF targets and common static core on Linux/Windows, runs all native AV1/AVIF CTests and mandatory independent real corpus/negatives with same-run Windows parity. FULL on manual workflow_dispatch, shared/unclassified path or non-AV1 CMake changes, missing baseline history or classification failure. Cumulative diff against last FULL PASS 48fab6aa74f5b4d557c8021c2d76d22dd899da520faad8358ae0a4b931f0b828. Every prior full test and artifact preserved behind mode guards. Mandatory FULL at shared-core/dispatch integration, end P3.3 and exact RC/release qualification. FAST does not certify GUI, old-format performance or release EXE. Do not report skipped steps as PASS; baseline advances only after full qualification. Speedup not yet measured.

## Baseline and reuse
0.0.4 Stable release and self-contained build: runs 49005224530, 49005224547, publication 49009096882. Post-release build migration 49010120928: Linux 81/81, Windows 82/82, 119/119 WIC pixel parity, source arrays 2/2 exact, icon exact, GUI/inspection PASS, EXE 1400320 bytes. HEIF large A/B cumulative geometric mean 1.593625 Linux and 1.514169 Windows relative to g2a baseline. All graphics unchanged. Existing bounded BMFF parser already recognizes avif/avis brands; item locations, properties, references, transforms, raster composition and metadata utilities are reusable after semantic audit. HEVC codec logic is not AV1 logic. Production image_decode currently explicitly rejects AV1 and sequences.

## P3.3 — Native AVIF stages and gates
| Stage | Deliverable | Mandatory exit gate |
| --- | --- | --- |
| P3.3a1 | Bounded AV1 low-overhead OBU framing | C++ unit tests on Linux/Windows, header/extension/LEB128/offset/count and truncation tests; no dispatch |
| P3.3a2.1 | Direct av01 primary, av1C, ispe/pixi/colr, ordered extent assembly, essential property gate and probe | Native CTest: synthetic split mdat/idat, configuration and malformed/unsupported cases; regressions |
| P3.3a2.2 | Independent real AVIF container qualification and compatibility fixes | Real independent AVIF corpora, exact item/extent/config checks, malformed and unsupported separation; HEIF regressions |
| P3.3b.1 | Native Sequence Header, reduced and ordinary, color config, tool flags; single operating point/no timing | Native CTest and independent sequence field comparison on 24 real AVIF files on both platforms |
| P3.3b.2a | Native displayed-keyframe Frame Header prefix through CDF flags | Exact independent real header fields and tile-info bit cursor; synthetic geometry and malformed cases |
| P3.3b.3a.1 | Tile layout syntax | Uniform/nonuniform, exact independent layout and quantization cursor, 28 real AVIF on each OS |
| P3.3b.3b | Quantization, segmentation and delta parameters | Independent exact traces, bounds and invalid inputs |
| P3.3b.2b.1 | Remaining Frame Header: loop filter, CDEF, restoration, transform mode | Exact independent reference trace, grain-start cursor, active/disabled synthetic cases, 30 real AVIF per OS |
| P3.3b.2b.2 | Film grain syntax, trailing bits and frame-header alignment | Complete supported still-keyframe header and exact tile data boundary; expand operating point/timing support as required |
| P3.3b.3a.2 | Tile group and bounded payload extents | Exact tile-group coverage, lengths, offsets, malformed/unsupported classification |
| P3.3c.1 | Native range decoder / adaptive CDF arithmetic | Exact arithmetic-state vectors, malformed termination, per-real-tile independent prefix arithmetic; FAST |
| P3.3c.2a | Normative partition CDF bank and first tile root | 20 rows, full/edge/inferred decisions, independent spec arithmetic root model, LR deferred |
| P3.3c.2b.1 | Loop restoration unit syntax and partition after LR | Three LR CDFs, Wiener/SGRPROJ, independent spec model and all tile roots |
| P3.3c.2b.2 | First partition leaf, Segment ID/Skip, CDEF, Delta Q/LF | Context-zero CDFs, first block geometry and exact spec-model arithmetic parity on every tile |
| P3.3c.2b.3a | First block intra mode prefix: Y/UV modes, angles, CfL | Normative CDFs, per-tile arithmetic model and explicit IntraBC flag scope |
| P3.3c.2b.3b | Palette colors / Filter Intra at first leaf | Normative CDFs, first-leaf empty cache, exact model states |
| P3.3c.2b.3c.1 | First-leaf palette index maps to transform boundary | Exact map values, dimensions, range state, active real Y/UV maps, synthetic bounds |
| P3.3c.2b.3c.2a | First intra transform size | Exact TX depth, dimensions and range state, lossless and skipped intra branches |
| P3.3c.2b.3c.2b.1 | IntraBC integer displacement syntax and source validity | Exact fixed arithmetic vectors, persistent CDFs, tile/chroma/delay bounds; first-leaf IntraBC rejected |
| P3.3c.2b.3c.2b.2 | IntraBC variable TX groundwork | General candidate stack, valid active real IntraBC, external symbol traces and copy reconstruction remain mandatory in later traversal/reconstruction |
| P3.3c.3a.1 | General partition walker and tile partition contexts | Synthetic exact tree/range/callback order, full MI coverage, all partition shapes |
| P3.3c.3a.2a | Persistent intra block prefix | Neighbor-dependent skip/segment, current Q/LF and CDEF, real first-leaf replay |
| P3.3c.3a.2b.1 | Persistent intra mode CDF | 25 luma contexts, shared angles and persistent UV/CfL, first-leaf replay |
| P3.3c.3a.2b.2a | Persistent palette index CDF | All plane/size/context rows, fixed synthetic map and state parity |
| P3.3c.3a.2b.2b | Persistent palette mode/size/filter and color cache | Neighbor cache and mode contexts |
| P3.3c.3a.2b.2c | Persistent intra TX context | 12 CDF rows, 22 block sizes, neighbor dimensions and exact arithmetic states |
| P3.3c.3a.2b.3 | Integrated rolling neighbor state and leaf prefix | Restoration and partition callbacks, modes/palette/TX state; actual later-block qualification after residual syntax |
| P3.3c.3b.1a | Coefficient scan geometry and EOB | Normative scan digests, adaptive EOB CDF and exact arithmetic |
| P3.3c.3b.1b | Transform type and all_zero | Type-set legality, neighboring level/DC contexts and CDFs |
| P3.3c.3b.2a | Coefficient unsigned levels | Reverse scan, base/EOB/BR CDFs and exact state |
| P3.3c.3b.2b | Coefficient signs and Golomb | DC sign, forward sign/Golomb and neighboring level/DC state |
| P3.3c.3b.2c.1 | Integrated residual traversal | Plane/chunk geometry, skip and rolling DC/level state, exact synthetic parity |
| P3.3c.3b.2c.2a | Real residual diagnostic | Pinned independent pre-dequant traces, per-fixture mismatch report and cross-platform native trace parity |
| P3.3c.3b.2c.2b | Real residual qualification | Mandatory independent exact coefficient/geometry parity, palette presence and tile termination |
| P3.3c.3b.2c.3a | Independent palette qualification | Exact colors, selected cache counts and visible index maps against dav1d |
| P3.3c.3b.2c.3b.1 | IntraBC candidate stack | Normative spatial scans, weights, sorting and clamping |
| P3.3c.3b.2c.3b.2a | Active IntraBC prefix | Rolling MI records, displacement, variable TX, skip TX contexts |
| P3.3c.3b.2c.3b.2b | Active IntraBC residual | Inter TX type, transform tree, coefficient and chroma type map, skip |
| P3.3c.3b.2c.3b.3a | Real active IntraBC / Skip diagnostic | Independent block/displacement/skip traces, five targeted screen fixtures, mismatch and coverage report |
| P3.3c.3b.2c.3b.3b | Strict real IntraBC / Skip qualification | Correct divergences, enforce exact vector/transform/skip parity and termination |
| P3.3c.3+ | Block syntax, intra mode, coefficient and scan logic | Independent actual symbol/coeff traces, exact values across block sizes and tile boundaries; split as needed |
| P3.3d | Intra prediction, palette, CfL, intra block copy where valid, inverse quantization and integer transforms | Exact prediction/transform vectors, pre-filter YUV plane parity including lossless |
| P3.3d.1a | Native dequantization | Normative Q/QM tables, segment and delta Q, exact integer vectors |
| P3.3d.1b | Real dequantization qualification | Independent dequantized coefficient trace parity on 36 AVIF |
| P3.3d.2a | Native 4x4 inverse transforms | DCT/ADST/FLIPADST/identity, WHT, 8/10/12-bit exact synthetic vectors |
| P3.3d.2b | Independent real 4x4 inverse qualification | Actual residuals before pixel clipping, pinned dav1d, lossless and lossy coverage |
| P3.3d.2c | Native 8x8 and 4x8/8x4 inverse transforms | Synthetic vectors and exact independent actual residuals for three sizes |
| P3.3d.2d | Native 16-point inverse transforms | Five sizes, legal types, synthetic and independent actual residual parity |
| P3.3d.2e | Native 32-point inverse transforms | Five sizes, DCT/IDTX, synthetic and independent actual residual parity |
| P3.3d.2f | Native 64-point inverse transforms | Five final sizes, capped coefficient input, full residual output, independent actual parity |
| P3.3d.2g.1 | Independent inverse vector qualification | All 468 size/type/depth/lossless combinations against pinned actual scalar DSP |
| P3.3d.2g.1-R1 | Reference build and diagnostic repair | Explicit external prototypes; preserve compiler/link/runtime logs; unchanged strict vector gates |
| P3.3d.2g.2a | Targeted real inverse coverage search | Strict eight missing geometries and five 32-side IDTX shapes; independent selection and parity |
| P3.3d.2g.2b | Expanded rare transform encoder search | Replay 66 original candidates plus 108 explicit geometry/IDTX candidates; unchanged strict gates |
| P3.3d.2g.2b-R1 | Encoder API compatibility | Remove unsupported option; six actual SDK preflights; unchanged coverage gates |
| P3.3d.2g.2 | Targeted real inverse qualification | Close any remaining real coverage gaps; full gate before prediction |
| P3.3d.3a | Native basic intra prediction | Prepared edges, 10 modes including DC availability variants, 570 independent combinations, 13680 blocks |
| P3.3d.3b.1 | Unfiltered directional intra prediction | All 56 angles, 19 shapes, 3192 independent combinations, exact projection/interpolation |
| P3.3d.3b.2 | Directional edge filtering and upsampling | 12768 independent filter-enabled combinations, smooth context and partial extents |
| P3.3d.3c.1 | Native intra edge preparation | Mode fallback, substitution, extension, corner smoothing; 361152 independent cases |
| P3.3d.3c.2a | Raster-facing intra prediction | Tile bounds, ready map, saved top row, 55632 independent composed predictor cases |
| P3.3d.3c.2b.1 | Partition-derived intra edge permissions | Exact six-bit masks for every leaf of 47 real AVIF |
| P3.3d.3c.2b.2a | Transform-derived edge permissions | Exact actual predictor TX extension/availability flags in 47 real AVIF |
| P3.3d.3c.2b.2a-R1 | Ordinary intra Skip fixture qualification | Two fixed conforming AVIF, 640 actual skipped prediction records, 49 combined files |
| P3.3d.3c.2b.2b | Smooth neighbor context / raster integration | Derive smooth contexts and pass traversal metadata to raster prediction |
| P3.3d.3c.2b.2b-R1 | Paired disabled edge-filter qualification | 62 actual filter-disabled predictions incl 8 smooth Y/U/V; 50 AVIF |
| P3.3d.3d.1 | Native Filter Intra prepared-edge kernel | Five filters, 14 shapes, 210 independent combinations |
| P3.3d.3d.1-R1 | MSVC-compatible Filter Intra compile-time check | Same 40 normalized rows, unchanged runtime kernel; full cross-platform gate |
| P3.3d.3d.2 | Filter Intra raster integration / real qualification | Decoded mode, prepared edges and actual predictor samples |
| P3.3d.3e.1 | Native Palette prediction and TX integration | 1596 independent cases, real palette samples and visible TX coverage |
| P3.3d.3e.2a | Native CfL AC and prediction kernel | 5400 independent scalar DSP cases, exact signed AC and chroma pixels |
| P3.3d.3e.2b | CfL decoded raster integration / real replay | Shared luma origin, TX-rounded padding, readiness, alpha, real AC and pixels |
| P3.3d.3f.1 | Native IntraBC sample prediction and raster adapter | 1584 independent actual scalar MC cases, exact samples, source readiness |
| P3.3d.3f.2 | Real IntraBC prediction replay | Actual source geometry and pre-residual pixels, integer/half chroma coverage |
| P3.3d.3+ | Pixel reconstruction / remaining intra tools | Residual addition, pre-filter pixel parity including padded CfL |
| P3.3e | Deblock, CDEF, super-resolution, restoration, film grain when applicable | Independent post-stage plane parity; explicit profile limits, no silent skip of active tools |
| P3.3f | Native still image reconstruction, 8/10/12-bit monochrome and 4:2:0/4:2:2/4:4:4 as valid for supported profiles | Exact decoded planar comparison against pinned dav1d/libaom; odd dimensions, tiles, lossless and real images; deterministic color conversion, explicit ICC/HDR policy |
| P3.3g | Alpha, grid, orientation/crop, derived items, color properties and supported layer selection | Exact independent container/raster comparisons; reject unsupported graph configurations |
| P3.3h | Production dispatch, AVIF extension handling, Properties, Checksums and read-only GUI | Real EXE opens verified AVIF files; ACL/ADS, navigation, zoom, rotation and checksums regression; no UI change without approval |
| P3.3i | Performance, memory, scalar/SIMD equivalence and malformed corpus | 4K/12MP 8/10-bit measurements and reproducible hashes, ASan/UBSan, no old-format regressions; report limitations |
| P3.3j | Scope/RC qualification | Mandatory native Windows/Linux regressions, independent real corpus, exact PE version/imports, single EXE and self-contained source archive; owner GUI review |
| 0.0.5 RC / Stable | Release | Only after owner approval; clean source tree, exact qualified binary, SHA256; separate release workflow |
| P3.4 onward | Subsequent releases | See owner-approved release roadmap through 0.1.2 above |

First release targets still AVIF, not general AV1 video. Animated AVIF/avis, arbitrary inter-frame references, progressive/multilayer sequences and full ICC/HDR tone mapping need separate explicit qualification; do not silently accept unsupported features. Plan to assess sequence/animation as P3.3 follow-up or separate milestone after still qualification. Scope expanded only when independently proven.

## Tools and source references
- Existing CMake + MSVC / Linux C++ compiler, CTest, established CI on self-hosted runners. Existing Python3 Linux test harness only; no new Windows Python dependency.
- Normative references: [AV1 bitstream specification](https://aomediacodec.github.io/av1-spec/), [AVIF specification](https://aomediacodec.github.io/av1-avif/), [AV1 ISOBMFF binding](https://aomediacodec.github.io/av1-isobmff/). Pin reference revision and oracle tool versions before real-corpus tests.
- Plan independent encoders libavif/avifenc, libaom and decoders dav1d/libaom; use test-only external tools, record command line/version/hash, known-answer YUV planes before BGRA conversion. No oracle dependency in production. P3.3a2.2 uses test-only FFmpeg/libaom, ffprobe and both dav1d/libaom decoders, records executable and library hashes/version before corpus generation, and requires identical tool identity afterwards. Run 49076082163 failed because ffmpeg was absent. R1 provisions exact apt-resolved test packages locally, records package hashes and tool identity; no system installation. R2 adds discovered private library directories and mandatory ldd preflight for both tools. Cross-run fixed package lock and exact runner SDK remain unqualified; missing tools or unsafe dependency resolution fail the gate. Add AVIF probe and generators in P3.3a2 only as needed. No installation or system policy changes now.

## Current work
P3.3a1 PASS (49013897040); P3.3a2.1 PASS (49073012712); P3.3a2.2 FAIL (49076082163, missing reference ffmpeg); P3.3a2.2-R1 FAIL (49077325979, private libpulsecommon loader path); P3.3a2.2-R2 FAIL (49078479454; SDK starts, av1C/extradata oracle mismatch); P3.3a2.2-R3 PASS (49079036302); a2 direct primary scope closed. P3.3b.1 native Sequence Header PASS (49082332826). P3.3b.2a frame header prefix PASS (49086127055). P3.3b.3a.1 tile layout PASS (49089447737). P3.3b.3b quantization/segmentation PASS (49092631616). P3.3b.2b.1 filter/transform header PASS (49097255998). P3.3b.2b.2 film grain and alignment PASS (49102759844). P3.3b.3a.2 tile group extents FULL PASS (49106869943). P3.3c.1 range arithmetic and FAST/FULL CI FAST PASS (49112099883). P3.3c.2a partition bank/root syntax FAST PASS (49112929461). P3.3c.2b.1 restoration syntax and root after LR FAST PASS (49115441192). P3.3c.2b.2 first block prefix FAST PASS (49116289857). P3.3c.2b.3a intra mode prefix FAST PASS (49117198433). P3.3c.2b.3b palette colors/filter intra FAST FAIL (49118087198; Python oracle variable shadowing, Linux 15/15 CTests PASS, Windows skipped). P3.3c.2b.3b-R1 FAST PASS (49118715837; 15/15 CTests and 31/30 per OS, 43 tile origins, 34 Y/23 UV palettes, 4 V-delta). P3.3c.2b.3c.1 native palette index maps FAST PASS (49120122282; 16/16 and 31/30 per OS, 43 maps, 34 Y/23 UV). P3.3c.2b.3c.2a first intra transform size FAST PASS (49120889750; 17/17, 31/30 per OS, 43 TX states, 42 coded, 31 split). P3.3c.2b.3c.2b.1 integer IntraBC difference/source validity FAST PASS (49121877615; 18/18, 31/30 per OS, 60 synthetic reads, 11 classes and 4 joints; zero real frame permission). P3.3c.2b.3c.2b.2 variable TX tree groundwork FAST FAIL (49123080564; Linux 18/19, Windows skipped, reversed binary CDF update in synthetic oracle); R1 FAST PASS (49123477716; 19/19, 132 TX fixtures, 31/30 per OS); P3.3c.3a.1 general partition walker FAST PASS (49124216879; 20/20, 50 fixtures, 454 decisions, 31/30 per OS); P3.3c.3a.2a persistent intra block prefix FAST PASS (49126125233; 21/21, 48 fixtures, 4224 blocks, 31/30 per OS); .2b.1 persistent intra mode CDF FAST PASS (49127007637; 22/22, 20 fixtures, 2000 prefixes, 31/30 per OS); .2b.2a persistent palette index CDF FAST PASS (49127773294; 23/23, 672 maps, 68/70 rows, 31/30 per OS); .2b.2b persistent palette mode/color cache FAST PASS (49128989557; 24/24, 1008 prefixes, 31/30 per OS); .2b.2c persistent intra TX context FAST PASS (49130264956; 25/25, 6336 requests, 31/30 per OS); .2b.3 integrated tile prefix FAST PASS (49131778651; 26/26, 450 leaves, 80 LR units, zero active palettes, 31/30 per OS); P3.3c.3b.1a scan/EOB FAST FAIL (49132786081; Linux 27/27 and 31/30 PASS; Windows MSVC C2397 narrowing at av1_coeff_scan.cpp:125, tests not run); .1a-R1 explicit unsigned geometry conversion FAST PASS (49133294022; 27/27 and 31/30 per OS); .1b transform type/all_zero contexts FAST FAIL (49134210399; Linux missing namespace brace at av1_coeff_prefix.cpp:83, Windows skipped); .1b-R1 namespace closure FAST PASS (49134514337; 28/28 and 31/30 per OS); .3b.2a coefficient base/EOB/BR FAST PASS (49135892346; 29/29, 8880 requests, 31/30 per OS; base index 41 unreachable by normative formula); .3b.2b signs/Golomb and combined residual FAST PASS (49136761729; 30/30, 5328 requests, 31/30 per OS); .3b.2c.1 integrated residual traversal FAST PASS (49137977603; 31/31, 15010 transforms, 31/30 per OS); .3b.2c.2a independent dav1d coefficient trace diagnostic FAST PASS (49138961908; 31/31 exact files, 10069/10069 transforms, same-run Windows parity); .3b.2c.2b strict coefficient and termination FAST PASS (49140179657; 31/31 files, 10069/10069 transforms, 43/43 tiles, 657/362 palettes, zero skipped leaves); .3b.2c.3a independent palette FAST PASS (49141134964; 1381 color records, 1019 maps, 228480 indices, 816/298 cached colors); .3b.2c.3b.1 IntraBC spatial stack FAST FAIL (49142513923; Linux 30/31, Windows skipped; incorrect clamped fixture expectation identified); .3b.2c.3b.1-R1 FAST PASS (49143098955; 31/31 per OS, strict real gates); .3b.2c.3b.2a active IntraBC prefix/variable TX FAST PASS (49144311593; 31/31 per OS and strict real gates); .3b.2c.3b.2b inter residual FAST PASS (49145468905; 31/31 per OS and strict real gates); .3b.2c.3b.3a real IntraBC/skip diagnostic FAST FAIL (49146623164; strict baseline PASS, screen SDK PATH absent); .3b.2c.3b.3a-R1 FAST PASS (49147171455; 5/5 exact diagnostic, 242 IntraBC, 233 skip, 9 coded, 204 nonzero vertical; strict baseline PASS); .3b.2c.3b.3b strict targeted FAST PASS (49148347698; 36/36, 11845 transforms, 48 tiles, 242 IntraBC, 204 cross-row, 233 skip, 9 coded); P3.3d.1a native dequantization FAST PASS (49149459390; Linux/Windows 32/32, 36/36 real signed traces, 11845 transforms, 48 tiles); P3.3d.1b independent real dequantized coefficient qualification FAST PASS (49150438471; 32/32 per OS, 36/36 files, 11845/11845 transforms, 1524896 coefficient slots, 140854 nonzero); P3.3d.2a native 4x4 inverse transforms FAST PASS (49193198663; 33/33 per OS, 13056 blocks, 208896 synthetic residual samples, previous 36/36 real dequant); P3.3d.2b independent real 4x4 inverse transform qualification FAST PASS (49196201906; 33/33 per OS, 1617/1617 transforms, 25872 residual samples, 1568 lossless, 1211 all-zero); P3.3d.2c native 8x8 and 4x8/8x4 inverse transforms FAST PASS (49197739852; 33/33 per OS, 467/467 coded, 25856 samples, 5709 zero); P3.3d.2d native 16-point inverse transforms FAST PASS (49199362599; 33/33 per OS, 462/462 coded, 83712 samples; real 4x16 and 16x4 pending targeted coverage); P3.3d.2e native 32-point inverse transforms FAST PASS (49203475430; 33/33 per OS, 209/209 coded, 178176 samples; real 8x32,32x8 and IDTX pending); P3.3d.2f native 64-point inverse transforms FAST PASS (49204588684; 33/33 per OS, 1/1 coded 64x64, total 2756 exact coded, 317712 residuals, 9089 zero, 11845/11845 accounted; four 64-side rectangles remain real coverage obligations); P3.3d.2g.1 independent inverse vector qualification INFRASTRUCTURE FAIL (49205947922; Linux CTest 33/33, reference compile failed, Windows skipped); P3.3d.2g.1-R1 independent vectors FAST PASS (49206368170; 33/33 per OS, 468 combinations, 23868 blocks, 4115088 samples, same-run SHA256); P3.3d.2g.2a targeted real inverse coverage search COVERAGE FAIL (49209034635; Linux 33/33, 468 combos PASS, six exact files, 433 DQ, 122 coded inverse, 19264 samples, 6/8 shapes, 0/5 IDTX, Windows skipped); P3.3d.2g.2b expanded search COVERAGE FAIL (49209631445; all 108 new cases rejected by unsupported enable-tx-size-search, six exact original files, 17/19 real shapes, 0/5 target IDTX); P3.3d.2g.2b-R1 and final P3.3d.2g.2 inverse qualification FAST PASS (49210219194; 33/33 per OS, 47 exact real AVIF, 13478 DQ, 3386 coded, 436016 samples; 19/19 real geometries, 5/5 target IDTX, 468 independent combos); P3.3d.3a native basic intra prediction FAST PASS (49211696025; 34/34 per OS, 570/570 combos, 13680 blocks, 9780480 samples, previous 47 real AVIF and 468 inverse combos exact); P3.3d.3b.1 unfiltered directional intra prediction FAST PASS (49214099968; 35/35 per OS, 3192 combos, 19152 blocks, 13692672 samples, same-run SHA256); P3.3d.3b.2 filtered directional intra prediction FAST PASS (49215499640; 35/35 per OS, 12768 combos, 38304 blocks, 27385344 samples, same-run SHA256; all previous gates retained); P3.3d.3c.1 native intra edge preparation FAST PASS (49217407950; 36/36 per OS, 361152 cases, 34119360 edge samples, same-run SHA256); P3.3d.3c.2a raster-facing intra prediction FAST PASS (49220046525; 37/37 per OS, 55632 cases, 39773952 samples, same-run SHA256); P3.3d.3c.2b.1 partition-derived edge permissions FAST PASS (49221912902; 37/37 per OS, 47 real AVIF, 3513 exact leaf masks, 9 real and 11 synthetic masks, Windows same-run traces); P3.3d.3c.2b.2a transform-derived prediction edge permissions COVERAGE FAIL (49224376879; 37/37 Linux, 47 exact real files, 7567 exact ordinary predictions, zero ordinary skipped predictions, Windows skipped); P3.3d.3c.2b.2a-R1 deterministic ordinary intra Skip fixture qualification FAST PASS (49227874803; 37/37 per OS, 49 AVIF, 8207 exact predictions incl 640 ordinary Skip, same-run hashes); P3.3d.3c.2b.2b smooth neighbor context and decoded TX raster adapter COVERAGE FAIL (49230230570; 37/37 Linux, 49 exact AVIF, 8207 exact predictions, 463 smooth, no filter-disabled records, Windows skipped); P3.3d.3c.2b.2b-R1 paired disabled edge-filter qualification FAST PASS (49231537083; 37/37 per OS, 50 AVIF, 8269 predictions, 471 smooth, 62 disabled incl 8 smooth, Windows same-run traces); P3.3d.3d.1 native Filter Intra prepared-edge kernel BUILD FAIL (49233526524; Linux 38/38, 210 combinations, 5040 blocks, 1203840 exact samples, 50 AVIF and 8269 prediction records exact; Windows C2131 constexpr range-for evaluation); P3.3d.3d.1-R1 MSVC-compatible compile-time normalization check FAST PASS (49234702416; 38/38 per OS, 210 combos, 5040 blocks, 1203840 exact samples, same-run SHA256; 50 AVIF/8269 PE); P3.3d.3d.2 Filter Intra raster integration and real border replay FAST PASS (49237043384; 38/38 per OS, 3360 synthetic cases/802560 samples, 440 real calls/112800 samples in 19 AVIF, 5 modes, 3 depths, 38 saved top rows, same-run hashes); P3.3d.3e.1 native Palette prediction and TX integration FAST PASS (49239658742; 39/39 per OS, 1596 independent cases/1141056 samples, 36/50 real files, 2078 blocks/5203 TX/385024 samples, all depths/planes/palette sizes, same-run hashes); P3.3d.3e.2a native CfL AC and prediction kernel FAST PASS (49247101659; 40/40 per OS, 5400 cases, 1097280 AC + 1097280 predicted samples, same-run hashes); P3.3d.3e.2b decoded CfL geometry and real raster replay FAST PASS (49249686788; 40/40 per OS, 310 calls/31904 AC + 31904 pixels in 18 of 50 files, 25 alphas, 3 depths/layouts, 2 shared, 18 saved top, 0 padded; same-run hashes); P3.3d.3f.1 native IntraBC sample prediction and raster adapter TESTING; candidate stack, real active IntraBC and external symbol trace remain mandatory. No AVIF pixel decoding or UI dispatch yet. See CURRENT_STATE.md for exact stage.
