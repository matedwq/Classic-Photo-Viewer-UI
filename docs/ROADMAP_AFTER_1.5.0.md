# Classic Photo Viewer UI · Plan after 1.5.0

One version per stage. Every stage covers Windows x64 (AMD64), Windows ARM64 and macOS arm64 (Apple silicon). The [1.5.0 report](STAGE_55.md) is the starting point. This is a work plan. Only measured, verified capabilities belong in the product description.

## Release sequence

| Stage | Stable target | Work and evidence |
| --- | --- | --- |
| 56 | 1.5.1 | Measure frame publication separately from decoding on macOS 15 and 26, especially GIF. Compare precise scheduling with display synchronisation. Bound lookahead and retained memory, stream long GIF, APNG and WebP sequences, speed up repeated Lottie, TGS and SVG animation. Check first photo and thumbnail regressions on Apple silicon and Windows ARM64. |
| 57 | 1.5.2 | AVIF sequences with AV1 references, hidden frames, alpha and multiple layers. Recheck all nine public sequences, including Chimera (17 of 95 frames in an early check), animated alpha stopping after the first picture and the order and count in poc_b_506387278. Cover layered HEIC, HEVC sequences, progressive and animated JPEG XL, high magnification and quick thumbnails. |
| 58 | 1.5.3 | JPEG, PNG, BMP, TIFF, GIF and WebP variants, rare encodings and colour models, signature detection, reliable partial recovery, region reads in panoramas over 100 MP and anonymised diagnostics. Reserve an independent blind set of common images. |
| 59 | 1.5.4 | Sensor data from Canon CR3, C-RAW and Dual Pixel, Nikon NEF HE and HE*, Sony lossless ARW, Fujifilm X-Trans and GFX, Panasonic RW2, Leica RWL, OM high resolution, Pentax Pixel Shift, Hasselblad, Phase One, Sigma Foveon, ProRAW and Samsung Expert RAW DNG. Seek genuine BAY, CAP, OBM, PTX, PXN and Rawzor RWZ originals. Validate full sensor renders separately from thumbnails and embedded previews. |
| 60 | 1.5.5 | Demosaicing, camera matrices including K25 and Sigma Quattro, ICC, CMYK, P3, Adobe RGB, Rec. 2020, JPEG XT residuals, Ultra HDR gain maps, PQ, HLG, JPEG XR, JPEG 2000, HTJ2K, EXR and ACES. Verify HDR on real Windows HDR and Apple EDR displays where available. |
| 61 | 1.5.6 | SVG and SVGZ, SMIL, safe CSS, masks and filters, Lottie, dotLottie and TGS effects, FLIF, MNG, JNG, BPG and SVGA. Evaluate Rive subject to specifications. Keep scripts and external downloads disabled. |
| 62 | 1.5.7 | Layer composition and colour in PSD, PSB, XCF, Krita, Affinity, CorelDRAW, PHOTO-PAINT, Procreate, Clip Studio, Sketch, Pixelmator and SAI 1 and 2. Test with the saved preview removed. Report merged and preview results separately. |
| 63 | 1.5.8 | PDF, DjVu, PostScript, EPS and XPS, embedded fonts, Cyrillic, transparency and shared dictionaries. Refine visible regions and adjacent pages without flashes. Improve DXF, EMF and WMF. Page Up and Page Down turn pages. Arrows and navigation buttons change files. |
| 64 | [1.5.9](STAGE_64.md) | Basis, ASTC, DDS and KTX2, FITS, XISF, DICOM, JPEG-LS, ND2, CZI, SVS, OME-TIFF, Leica LIF, ICS and IDS, PGF, NITF and WSQ. Investigate JPEG AI, ECW, MrSID and legacy formats after checking specifications, implementation rights and original samples. |
| 65 | [1.6.0](STAGE_65.md) | Compare the complete cycle against 1.5.0. Tune AMD64 SSE4.1, AVX2, FMA, BMI2, AVX-512 and VNNI with feature checks, Windows ARM64 NEON and dot product on Snapdragon, and Apple silicon core and cache use. Check peak memory and binary size. Sign and notarise only with available identities. |

## Targets and limits

* Grow from 248 extensions toward 265, from 451 camera modes toward 1,000 and from 18,677 linked digests toward 100,000 verified, distinct real files. Keep original sources, lengths and hashes where redistribution is restricted. Seek 100 real files per available format, 1,000 for popular ones and 500 per animation family. Record missing evidence and generated fixtures separately.
* Aim for 99.99% full display on valid mainstream blind inputs. Publish the actual numerator, denominator and failures. Check reference colours, geometry, transparency, ICC, HDR, loop boundaries, timing and disposal. Explicitly label previews, base layers and partial recovery.
* Target throughput gains of 20–30% for opening, 25–40% for thumbnails and 20–35% for animation, 20–30% lower peak memory and 5–10% smaller executables over the cycle. Preserve quality and report regressions. Measure cold and warm launches, real files, median and tail latency and presentation separately from throughput. Use paired runs on the same host. Hosted timing does not qualify a physical panel.
* Use only original native C++23 in the product and its codecs. Preserve the scalar reference and both benchmark suites. CPV-2 stays the default. CPV-3 is optional. General video playback and general archive browsing remain outside this cycle.

## Delivery

Branch each stage from `archive`, starting with `stage56-1.5.1`. Keep the branch. Run the full native regression, document corpus results, compare performance against the previous stable build, check the installer and independently rebuild the source packages. Publish the production tree on `main` and tag the same commit. Stable releases carry exactly the three architecture-labelled installers and the corresponding three source packages. Preserve tests, workflows, evidence, limitations and this roadmap in the development archive.
