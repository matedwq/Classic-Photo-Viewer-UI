# JPEGSnoop decoder reuse audit (2026-12-09)

Source: matedwq/JPEGSnoop main, pinned commit ee6e05fa57b52b21e4ed14e35a35f3d104d6d25a. Read-only review; no source imported or changes to JPEGSnoop.

## JPEG — high-value reuse candidates
- source/ImgDecode.cpp/.h: legacy scan Huffman decoding, dequantization, IDCT, YCbCr-to-RGB, bitmap output. MFC/DocLog/WindowBuf/Dib dependencies must be removed, not linked into CPV.
- source/JfifDecode.cpp/.h: JFIF markers, DQT/DHT/SOF/SOS, EXIF and ICC parsing. Lines 4875–4883 explicitly restrict supported pixel-decode modes to SOF0/SOF1 and record SOF2 progressive as unsupported. Single-scan limitation also stated in ImgDecode.h.
- source/JpegIdctAvx2.cpp/.h: isolated legacy floating-point inverse DCT with parity checker and requirement for runtime AVX2 check. DC/level-shift handled separately by original algorithm; not a standalone complete IDCT until adapted and tested.
- source/JpegCarver.cpp/.h, JpegIntegrity, JpegRepair: structural/forensic helpers, not a new complete pixel decoder. Exclude export/repair/logging from viewer.
- P2.1a audit and isolate strict in-memory baseline sequential JPEG, grayscale and subsampling; P2.1b qualification against independent test-only decoders; P2.1c progressive/multiscan and broader variants, then SIMD qualification with scalar fallback. Substage details may be refined after audit. No claim that existing source is a drop-in decoder.

## Other formats
- PngRecovery: native structural parser/CRC/APNG sequence, WIC default-image verification. CPV already has its own inflate and RGB/RGBA pixel decode; adapt parsing ideas and fixtures, extend indexed/grayscale/16-bit/Adam7/APNG later.
- TiffDngRecovery and CameraRawRecovery: native container/IFD traversal and range validation, WIC pixel checks (RAW codec may be unavailable). Reuse bounded parsing concepts, not disk-writing recovery/traversal spill.
- WebpRecovery: RIFF parser; actual x64 decoding uses static libwebp. Not a native in-house VP8/VP8L implementation.
- HeifAvifRecovery: BMFF parsing and validation. HeifBuiltinDecoder dynamically loads libheif (with HEVC/AV1 backends), or WIC. No self-contained in-house HEVC/AV1 decoder confirmed.
- GIF/JXL not established by this main-tree audit.

## Constraints
No JPEGSnoop EXE/DLL, MFC, libwebp, libheif, WIC or GDI+ decoding in production viewer. WIC/external implementations allowed only for independent test oracles. GPL-2.0-or-later source headers, LICENSE.txt contains GPL v2; preserve original copyright/license and comply with applicable GPL obligations before source reuse/distribution. Source adaptation/license decision remains pending; no copied GPL code in this commit. All decoding read-only from bounded spans to BGRA; no carving exports or repair side effects. Current UI roadmap continues P1.2e, P1.2f, P1.3 before P2.1.

## Implementation decision (2026-12-09)
Implement the viewer's decoders independently from technical knowledge and format specifications. The source review is research only; do not transplant JPEGSnoop source or remove existing copyright/license notices. No GPL source imported. The earlier P2.1a adaptation wording means independent implementation, not copying legacy code. Any actual licensed reuse would require a separate review and compliance.
