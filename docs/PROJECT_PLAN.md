# Classic Photo Viewer UI — Project Plan

Updated 2026-12-13. Active branch: P3.3_native_avif. Stable 0.0.4 remains untouched. Target after qualification: 0.0.5 Stable. This document supersedes prior milestone plans; history remains in Git and docs/HISTORY.md.

## Non-negotiable project requirements
- Native C++23, Windows AMD64, single EXE, static CRT, no external runtime codecs or Windows codec fallback. Linux portable core qualification. Only self-contained production sources: permanent compressed C++ graphics, no extraction from external binaries, no external asset store.
- Preserve approved UI, read-only source access (ACL, ADS, no side effects), on-demand checksums, existing metadata, all supported formats and performance. Obtain owner approval before changing UI.
- Third-party decoders/encoders only for independent development/test oracle, never linked into production. Keep notices and provenance accurate. Bounds for all untrusted inputs, checked arithmetic, bounded memory/work, explicit unsupported or invalid result, never a fabricated image.
- No Main or Releases changes during P3.3. Version remains 0.0.4 in the development build until a dedicated version/RC step; do not advertise AVIF until production decoding is proven.

## Baseline and reuse
0.0.4 Stable release and self-contained build: runs 49005224530, 49005224547, publication 49009096882. Post-release build migration 49010120928: Linux 81/81, Windows 82/82, 119/119 WIC pixel parity, source arrays 2/2 exact, icon exact, GUI/inspection PASS, EXE 1400320 bytes. HEIF large A/B cumulative geometric mean 1.593625 Linux and 1.514169 Windows relative to g2a baseline. All graphics unchanged. Existing bounded BMFF parser already recognizes avif/avis brands; item locations, properties, references, transforms, raster composition and metadata utilities are reusable after semantic audit. HEVC codec logic is not AV1 logic. Production image_decode currently explicitly rejects AV1 and sequences.

## P3.3 — Native AVIF stages and gates
| Stage | Deliverable | Mandatory exit gate |
| --- | --- | --- |
| P3.3a1 | Bounded AV1 low-overhead OBU framing | C++ unit tests on Linux/Windows, header/extension/LEB128/offset/count and truncation tests; no dispatch |
| P3.3a2.1 | Direct av01 primary, av1C, ispe/pixi/colr, ordered extent assembly, essential property gate and probe | Native CTest: synthetic split mdat/idat, configuration and malformed/unsupported cases; regressions |
| P3.3a2.2 | Independent real AVIF container qualification and compatibility fixes | Real independent AVIF corpora, exact item/extent/config checks, malformed and unsupported separation; HEIF regressions |
| P3.3b.1 | Native Sequence Header, reduced and ordinary, color config, tool flags; single operating point/no timing | Native CTest and independent sequence field comparison on 24 real AVIF files on both platforms |
| P3.3b.2 | Native still-keyframe Frame Header | Independent real header field traces and malformed checks |
| P3.3b.3 | Tile layout, quantization and segmentation | Independent exact traces, bounds and invalid inputs; expand operating point/timing support as required |
| P3.3c | Range decoder, CDF initialization/update, tile syntax, partition, intra mode, coefficient and scan logic | Independent symbol/coeff traces, exact values across block sizes and tile boundaries |
| P3.3d | Intra prediction, palette, CfL, intra block copy where valid, inverse quantization and integer transforms | Exact prediction/transform vectors, pre-filter YUV plane parity including lossless |
| P3.3e | Deblock, CDEF, super-resolution, restoration, film grain when applicable | Independent post-stage plane parity; explicit profile limits, no silent skip of active tools |
| P3.3f | Native still image reconstruction, 8/10/12-bit monochrome and 4:2:0/4:2:2/4:4:4 as valid for supported profiles | Exact decoded planar comparison against pinned dav1d/libaom; odd dimensions, tiles, lossless and real images; deterministic color conversion, explicit ICC/HDR policy |
| P3.3g | Alpha, grid, orientation/crop, derived items, color properties and supported layer selection | Exact independent container/raster comparisons; reject unsupported graph configurations |
| P3.3h | Production dispatch, AVIF extension handling, Properties, Checksums and read-only GUI | Real EXE opens verified AVIF files; ACL/ADS, navigation, zoom, rotation and checksums regression; no UI change without approval |
| P3.3i | Performance, memory, scalar/SIMD equivalence and malformed corpus | 4K/12MP 8/10-bit measurements and reproducible hashes, ASan/UBSan, no old-format regressions; report limitations |
| P3.3j | Scope/RC qualification | Mandatory native Windows/Linux regressions, independent real corpus, exact PE version/imports, single EXE and self-contained source archive; owner GUI review |
| 0.0.5 RC / Stable | Release | Only after owner approval; clean source tree, exact qualified binary, SHA256; separate release workflow |
| P3.4 | Native JPEG XL | Planned after AVIF; separate plan |
| P4 | Native DNG/RAW | Planned |
| P5 | Further performance / memory | Planned |

First release targets still AVIF, not general AV1 video. Animated AVIF/avis, arbitrary inter-frame references, progressive/multilayer sequences and full ICC/HDR tone mapping need separate explicit qualification; do not silently accept unsupported features. Plan to assess sequence/animation as P3.3 follow-up or separate milestone after still qualification. Scope expanded only when independently proven.

## Tools and source references
- Existing CMake + MSVC / Linux C++ compiler, CTest, established CI on self-hosted runners. Existing Python3 Linux test harness only; no new Windows Python dependency.
- Normative references: [AV1 bitstream specification](https://aomediacodec.github.io/av1-spec/), [AVIF specification](https://aomediacodec.github.io/av1-avif/), [AV1 ISOBMFF binding](https://aomediacodec.github.io/av1-isobmff/). Pin reference revision and oracle tool versions before real-corpus tests.
- Plan independent encoders libavif/avifenc, libaom and decoders dav1d/libaom; use test-only external tools, record command line/version/hash, known-answer YUV planes before BGRA conversion. No oracle dependency in production. P3.3a2.2 uses test-only FFmpeg/libaom, ffprobe and both dav1d/libaom decoders, records executable and library hashes/version before corpus generation, and requires identical tool identity afterwards. Run 49076082163 failed because ffmpeg was absent. R1 provisions exact apt-resolved test packages locally, records package hashes and tool identity; no system installation. R2 adds discovered private library directories and mandatory ldd preflight for both tools. Cross-run fixed package lock and exact runner SDK remain unqualified; missing tools or unsafe dependency resolution fail the gate. Add AVIF probe and generators in P3.3a2 only as needed. No installation or system policy changes now.

## Current work
P3.3a1 PASS (49013897040); P3.3a2.1 PASS (49073012712); P3.3a2.2 FAIL (49076082163, missing reference ffmpeg); P3.3a2.2-R1 FAIL (49077325979, private libpulsecommon loader path); P3.3a2.2-R2 FAIL (49078479454; SDK starts, av1C/extradata oracle mismatch); P3.3a2.2-R3 PASS (49079036302); a2 direct primary scope closed. P3.3b.1 native Sequence Header TESTING. b.2 frame header, b.3 tiles/quantization/segmentation follow after PASS. No AVIF pixel decoding or UI dispatch yet. See CURRENT_STATE.md for exact stage.
