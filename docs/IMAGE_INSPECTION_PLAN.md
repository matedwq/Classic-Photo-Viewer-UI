# P3.2h — Image Checksums and Properties

Owner requirement: 2026-12-11. Mandatory before 0.0.4 RC; after P3.2g. Applies to every format available in the portable viewer (BMP, JPEG, PNG/APNG, GIF, TIFF/BigTIFF, WebP and qualified HEIF/HEIC). Future formats should reuse the same common interfaces.

## User interface

- Right-click in the photo display area opens a native context menu with exactly two entries: `Checksums`, `Properties`. No additional editing, export, delete, or file management entries. No menu on toolbar; unavailable commands disabled when no source image is loaded. Keyboard context-menu invocation is supported for accessibility.
- Both dialogs must visually match the existing Classic Photo Viewer and About window: native Win32 controls, matching fonts, colors, background, margins, button styles and standard window framing. Follow the Windows 10 classic viewer reference and current theme/DPI handling. No new UI framework or visual redesign.
- English interface. Read-only, selectable values; text is not automatically selected when the window opens. Copy individual values and Copy All explicitly to clipboard; Close/Escape exits. No saving reports to disk.
- Dialogs are bound to a stable source-image/file snapshot; never display a prior image's metadata or digest after navigation. Existing zoom, pan, rotation, toolbar and animation remain unchanged. No visible stall while hashing, and no persistent cache or sidecar.

## P3.2h.1 — Streaming file checksums

Proposed initial mandatory algorithms: CRC-32/ISO-HDLC (IEEE), MD5, SHA-1, SHA-256, SHA-512. CRC-32 is a checksum; MD5 and SHA-1 are legacy compatibility identifiers, not secure authenticity checks. No claim that an unkeyed digest proves file authenticity.

Hash the entire original file byte stream, not decoded pixels, selected HEIF item, animation frame, thumbnail, filename or metadata-only bytes. Use native C++23 bounded-memory streaming implementations within the portable EXE, independent test oracles only; no external executables, runtime libraries, shell commands or OS codec use. Compute all requested digests in one read pass, preferably lazily only when Checksums is opened. Provide file name/size, algorithm labels, complete fixed-width hexadecimal values, progress/cancel and copy controls. No UI-thread blocking. Handle empty files in the hash core; use 64-bit byte counters for large files. Retain read-only file access, tie results to a stable file identity and snapshot; detect deletion/replacement/truncation/changes during calculation and cancel or clearly report the error instead of returning a stale successful digest.

Acceptance: known standard vectors including empty input, binary NULs, block/padding boundaries, chunk boundary permutations, large streamed input and independent Python hashlib/zlib or equivalent reference parity; exact digest equality, zero mismatches; cancel/I/O errors/file-change tests, no stale result; bounded memory and measured responsiveness. No source write access. No MD5/SHA-1 security endorsement.

## P3.2h.2 — Common image properties model

Build a common read-only metadata model from the file and existing native parsers/decoders. Use actual detected format and codec, not filename extension. Explicitly distinguish original/coded/visible/display dimensions and original sample precision from the internal 32-bit BGRA display raster. Show values when known; `Not available` or `Not applicable` otherwise. Do not fabricate metadata or claim unsupported parsing.

Required properties:
- File name, path, original file size with exact byte count plus IEC units (B, KiB, MiB, GiB as appropriate; 1 KiB = 1024 B), extension, detected format/container, codec/compression, file creation and last-modified timestamps when available.
- Width × height in pixels, megapixels, aspect ratio; distinguish coded size, visible size, EXIF/container orientation and current display rotation where applicable.
- Source bit depth per channel, channel count/color model, chroma subsampling, alpha/transparency; compression mode (lossy/lossless where known), codec profile and interlace/progressive status when meaningful.
- Format-specific fields where safely parsed: animation frame count, duration and loop count; multi-page TIFF page count/current page; HEIF primary item, grid dimensions, HEVC profile, bit depth, color matrix/range/chroma location; DPI, color profile identification, camera make/model, capture timestamp, ISO, shutter speed, aperture and focal length where present and supported. Metadata-only identification does not imply ICC/HDR rendering or full EXIF support.
- No metadata writes, no external location lookups or uploads. Existing bounded parsing and decode limitations remain. Missing fields do not prevent viewing. For animation, distinguish the source-file attributes from frame attributes.

Acceptance: fixture matrix covering every supported format and representative bit depths, lossless/lossy cases, alpha, orientation, animation/multi-page and metadata absence; compare values with independent reference tools and known fixture values, verify byte sizes and IEC boundaries (1023/1024/1048575/1048576), mislabeled extensions, malformed optional metadata, 64-bit sizes and read-only behavior. Explicitly report format-specific coverage and unsupported fields.

## P3.2h.3 — Native UI and strict read-only qualification

Integrate both commands into the actual GUI (photo area only), using the existing About/Classic Photo Viewer styling and common read-only model. Retain the existing single-EXE, static CRT, native Win32/GDI and supported OS constraints. Verify mouse and keyboard menu invocation, dialog layout, DPI scaling, value selection/copy, Close/Escape, file navigation, animated images, failed loads, cancellation, large-file hashing and correct dialog data across image changes. Compare screenshots/geometry with the current app style; manual owner visual check before RC. Preserve original file byte hashes, size, modification timestamps, directory listing and ADS; repeat existing normal and denied-write ACL tests. Clipboard copy is user-initiated only. No temporary file or sidecar output. Full previous codec regression, Windows/Linux core tests, PE import/size audit and responsiveness/memory benchmarks required.

## Release gate

P3.2h.1, .2 and .3 must pass before 0.0.4 RC. Then qualify RC with both new features plus all existing codec, UI, read-only and release checks; promote clean production sources and exact qualified AMD64 EXE only. No tests/tools/dev docs or external test dependencies in stable release. Main 0.0.3 remains untouched until the approved promotion. Continue P3.3 AVIF only after 0.0.4 Stable.

The algorithm list, Copy/Copy All, field grouping and exact substage labels are implementation choices proposed to make the owner's requirements measurable. They are not evidence of implemented or tested functionality.
