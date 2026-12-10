# TIFF supported-profile boundary for 0.0.2.0 (P2.4e.4c)

Scope decision: close the current practical raster codec profile after mandatory P2.4f/P2.4g qualification; not a claim of universal TIFF compatibility. All decode code is native C++23. Reference libraries are test-only.

| Area | Qualified core scope |
| --- | --- |
| Container | Classic TIFF and BigTIFF, II/MM, first IFD, checked offsets |
| Storage | Strips/tiles, chunky/planar within listed codec/color combinations |
| Compression | 1,2,3,4,5,7,8,32773,32946 |
| Lossless colors | Unsigned gray1/2/4/8/16, indexed1/2/4/8, RGB/CMYK8/16 |
| Alpha | Explicit associated/unassociated gray/RGB8/16; WhiteIsZero unassociated only |
| JPEG7 | Baseline8-bit gray, RGB/CMYK chunky/planar, chunky YCbCr 1x1/2x1/2x2 with centered positioning, default coefficients and explicit full-range ReferenceBlackWhite |
| CCITT | MH, Group3 1D/mixed2D, Group4, no uncompressed extension |
| Orientation / FillOrder | 1–8, 1/2 with per-codec normalization |
| Predictor | 1 and 2 (LZW/DEFLATE8/16) |

Explicitly unsupported/deferred:
- Old JPEG6/OJPEG, legacy reversed LZW, JPEG nonbaseline/alpha/planar YCbCr, non-JPEG YCbCr, nondefault JPEG YCbCr ranges/position, unspecified/packed/indexed alpha, associated WhiteIsZero, spot inks, arbitrary signed/float sample types, Predictor3, other compression codes including private extensions.
- ICC color management and HDR/advanced sample representations, multipage UI: P6 (first IFD only now); CMYK uses conventional unprofiled conversion. More uncommon legacy profiles may be revisited after release, based on concrete incompatible files.
- >256MiB input and >256MiB BGRA canvas not supported; BigTIFF syntax does not imply >4GiB file support. P5 random access/memory budget. Existing per-block/group, expanded-work, fax and JPEG limits remain.
- Physical desktop visual parity, legacy OS launch, per-monitor DPI and artwork rights remain separate qualification/distribution gates.

P2.4e.4c scope review complete; P2.4f GUI and strict read-only mandatory; P2.4g final release qualification mandatory. User requested stable 0.0.2.0 Windows x64 after P2.4; no main promotion or release until complete. This scope decision is a development boundary, not user confirmation of every deferred format.

P2.4f.1 GUI and strict read-only PASS (run48459633511). Final P2.4g.1 candidate pending.

P2.4g.1a final qualification PASS (48470178512), 3412/3412 direct/dispatcher exact,237 malformed. P2.4 complete within declared profile. Private 0.0.2.0 release preparation.
