# Format audit · 1.0.0

The Windows navigation, association and thumbnail registry has 222 distinct suffixes. The macOS viewer and Quick Look use the same registry. Eligibility means the reader may try a file. The stream signature, data variant, size limits and integrity determine the actual result. A preview or still does not establish full layer, sensor or animation decoding. See the [qualification report](STAGE_25.md) for measured results.

## Published lists

The [vendor snapshot](FORMAT_SOURCES_1.0.0.json) records literal lists, source pages and their SHA-256 digests. The comparison counts literal lowercase suffixes from vendor documentation. Separate aliases count separately. It includes optional plug-ins and preview-only reads. The table compares advertised coverage only. No competitor speed or accuracy was inferred.

| Viewer | Listed | Shared | Other | Scope |
| --- | ---: | ---: | ---: | --- |
| [IrfanView](https://www.irfanview.com/main_formats.htm) | 118 | 91 | 27 | Graphic rows marked Read, including plug-ins. Generic old formats and the audio/video section excluded. |
| [XnView](https://www.xnview.com/en/image_formats/) | 702 | 161 | 541 | Checked Read rows, including preview entries and non-photo containers. |
| [FastStone](https://www.faststone.org/FSViewerDetail.htm) | 34 | 34 | 0 | Introductory image and camera RAW lists. |
| [ImageGlass](https://imageglass.org/docs/supported-formats) | 90 | 77 | 13 | Open and RAW tables including optional components. Base64 text excluded. |
| [BandiView](https://www.bandisoft.com/bandiview/) | 40 | 40 | 0 | Named Trial and Pro entries plus the HDR list. |
| [Honeyview](https://www.bandisoft.com/honeyview/) | 28 | 28 | 0 | Image, animation and RAW lists, excluding archives. Discontinued. |

Animated PNG is counted as APNG in the Bandisoft lists. A different label can refer to a compatible stream. The XnView list spans many non-photo, platform-specific and preview formats.

## Gaps to investigate

* Test literal aliases such as ACR, IW44 and SUN against DICOM, DjVu and Sun raster fixtures before changing associations.
* Source camera samples for BAY, CAP, K25, OBM, PTX and PXN. Keep Rawzor RWZ separate pending a documented, independently testable compression stream.
* Qualify actual sensor and animation paths independently of the extension. Priorities include unusual HEVC/AV1 profiles, layered images with preview-only readers and edge cases in scanned documents.
* Proprietary ECW and MrSID and fingerprint WSQ remain outside the registry. No third-party decoder was introduced. Video, arbitrary executables and general archive extraction are outside the photo viewer scope.

### Suffixes from the shorter lists without a registry entry

* IrfanView — acr, awd, b3d, cam, clp, dll, dwg, dxf, ecw, exe, flv, hpgl, ics, iw44, mrsid, sff, sfw, sid, sif, sun, swf, ttf, txt, wbc, wbz, wsq, yuv.
* FastStone — none.
* ImageGlass — ari, bay, cap, eip, exif, gifv, k25, mjpeg, obm, ptx, pxn, r3d, rwz.
* BandiView — none.
* Honeyview — none.

## Registry and evidence

The Windows picker groups now cover all 222 registered suffixes including JIF, JFI, MPO, HIF and AVIFS. The extra patterns for Lottie JSON and compressed NIfTI are deliberately outside the broad association registry. A test checks the group union and its terminating NULs.

The test manifests contain 13,773 distinct SHA-256 values with public HTTP(S) source URLs ending in registered suffixes across 151 suffixes. This inventory falls short of the long-term goal of 100,000 unique real files. URL suffixes are imperfect evidence and some files are negative tests. A zero indicates no such URL in the manifest inventory. Generated tests, aliases, opaque download URLs and local-only samples can give additional coverage. This column is independent of the number replayed in this release.

The last column lists where a matching suffix appeared in the comparison. I = IrfanView, X = XnView, F = FastStone, G = ImageGlass, B = BandiView, H = Honeyview.

| Suffix | Registered description | MIME | URL hashes | Listed by |
| --- | --- | --- | ---: | --- |
| .3fr | Hasselblad RAW (3FR) | image/x-hasselblad-3fr | 9 | X G |
| .abr | Photoshop brush | image/x-abr | 1 | X |
| .aces | ACES image container | image/aces | 0 | — |
| .afdesign | Affinity Designer preview | image/x-afdesign | 0 | X |
| .afphoto | Affinity Photo preview (AFPHOTO) | image/x-afphoto | 2 | X |
| .afpub | Affinity Publisher preview | image/x-afpub | 0 | — |
| .ai | Illustrator document | application/postscript | 73 | I X |
| .ani | Animated cursor | application/x-navi-animation | 100 | I X |
| .anim | Amiga IFF ANIM | image/x-iff-anim | 0 | — |
| .apng | Animated PNG image | image/apng | 16 | X G B H |
| .arw | Sony RAW (ARW) | image/x-sony-arw | 263 | I X F G |
| .ase | Aseprite (ASE) | image/x-ase | 28 | — |
| .aseprite | Aseprite (ASEPRITE) | image/x-aseprite | 100 | — |
| .astc | ASTC texture | image/x-astc | 100 | — |
| .av1 | AV1 key frame | video/av1 | 0 | — |
| .avif | AVIF image | image/avif | 161 | I X G B |
| .avifs | AVIF sequence | image/avif-sequence | 1 | — |
| .avis | AVIF sequence | image/avif | 0 | — |
| .basis | Basis Universal texture | image/x-basis | 87 | — |
| .bigtiff | BigTIFF image | image/tiff | 0 | — |
| .blp | Blizzard texture | image/x-blp | 100 | X |
| .bmp | Bitmap image | image/bmp | 163 | I X F G B H |
| .bpg | Better Portable Graphics | image/x-bpg | 24 | X B H |
| .btf | BigTIFF image | image/tiff | 0 | — |
| .bw | SGI grayscale | image/sgi | 1 | X |
| .cal | CALS Group 4 scan | image/x-cals | 0 | X |
| .cals | CALS Group 4 scan | image/x-cals | 0 | X |
| .cbr | Comic book RAR | application/vnd.comicbook-rar | 6 | — |
| .cbz | Comic book ZIP | application/vnd.comicbook+zip | 27 | — |
| .cdr | CorelDRAW preview | application/vnd.corel-draw | 11 | X |
| .cgm | Computer Graphics Metafile | image/cgm | 0 | I X |
| .cin | Cineon image | image/x-cineon | 8 | I X |
| .clip | Clip Studio Paint preview (CLIP) | image/x-clip | 12 | X B |
| .cpt | Corel PHOTO-PAINT | image/x-corelphotopaint | 7 | I X |
| .cr2 | Canon RAW (CR2) | image/x-canon-cr2 | 245 | I X F G B H |
| .cr3 | Canon RAW (CR3) | image/x-canon-cr3 | 236 | I X F G |
| .crw | Canon RAW (CRW) | image/x-canon-crw | 36 | I X F G B H |
| .cur | Windows cursor | image/x-win-bitmap | 7 | I X F G |
| .cut | Dr Halo bitmap | image/x-cut | 0 | X G |
| .czi | Zeiss microscopy | image/x-czi | 4 | — |
| .dcm | DICOM | application/dicom | 147 | I X |
| .dcr | Kodak DCS RAW (DCR) | image/x-kodak-dcr | 5 | I X G |
| .dcs | Kodak DCS RAW | image/x-kodak-dcs | 0 | G |
| .dcx | Multipage Paintbrush | image/x-dcx | 2 | I X |
| .dds | DirectDraw Surface | image/vnd-ms.dds | 128 | I X G B H |
| .dib | Device-independent bitmap | image/bmp | 2 | I X G |
| .dicom | DICOM | application/dicom | 0 | X |
| .djv | DjVu document | image/vnd.djvu | 0 | X |
| .djvu | DjVu document | image/vnd.djvu | 32 | I X |
| .dng | Digital Negative (RAW) | image/x-adobe-dng | 167 | I X F G B H |
| .dpx | Digital Picture Exchange | image/dpx | 13 | I X |
| .drf | Kodak RAW (DRF) | image/x-kodak-drf | 0 | G |
| .emf | Enhanced metafile | image/emf | 100 | I X G |
| .emz | Compressed Enhanced Metafile | image/x-emz | 0 | X |
| .eps | Encapsulated PostScript | application/postscript | 100 | I X F |
| .epsf | Encapsulated PostScript | application/postscript | 0 | — |
| .erf | Epson RAW (ERF) | image/x-epson-erf | 3 | I X G |
| .exr | OpenEXR image | image/x-exr | 252 | I X G B |
| .fax | Group 3 fax | image/g3fax | 0 | X G |
| .fb2 | FictionBook | application/x-fictionbook+xml | 0 | — |
| .ff | farbfeld | image/x-farbfeld | 0 | — |
| .fff | Hasselblad RAW (FFF) | image/x-hasselblad-fff | 11 | X G |
| .fit | FITS image | image/fits | 0 | X |
| .fits | FITS image | image/fits | 154 | I X G |
| .flc | Autodesk Animator FLC | image/x-flc | 0 | X |
| .fli | Autodesk Animator FLI | image/x-fli | 0 | X |
| .flif | FLIF image | image/x-flif | 15 | I X G |
| .fpx | FlashPix | image/x-fpx | 47 | I X |
| .fts | FITS image | image/fits | 0 | X |
| .g3 | Group 3 fax | image/g3fax | 0 | I X |
| .gbr | GIMP brush | image/x-gbr | 42 | X |
| .geotif | GeoTIFF | image/tiff | 0 | — |
| .geotiff | GeoTIFF | image/tiff | 0 | — |
| .gif | GIF image | image/gif | 270 | I X F G B H |
| .gih | GIMP brush pipe | image/x-gih | 3 | X |
| .gpr | GoPro RAW | image/x-gopro-gpr | 5 | G |
| .hdp | JPEG XR | image/jxr | 0 | I X G |
| .hdr | Radiance HDR image | image/vnd.radiance | 115 | X G B |
| .heic | HEIC image | image/heic | 167 | I X F G B |
| .heif | HEIF image | image/heif | 21 | X G B |
| .hif | HEIF image | image/heif | 0 | G B |
| .icb | Targa ICB | image/x-tga | 0 | X |
| .icns | Apple icon | image/icns | 5 | X |
| .ico | Windows icon | image/x-icon | 28 | I X F G B |
| .iff | IFF bitmap | image/x-iff | 100 | I X |
| .iiq | Phase One RAW (IIQ) | image/x-phaseone-iiq | 35 | G |
| .ilbm | Amiga bitmap | image/x-ilbm | 27 | X |
| .ima | DICOM image | application/dicom | 0 | I X |
| .img | Analyze or PDS image | application/x-analyze | 0 | I X |
| .insp | Insta360 JPEG photo | image/jpeg | 0 | X |
| .ivf | AV1 IVF key frame | video/x-ivf | 0 | — |
| .j2c | JPEG 2000 codestream | image/j2c | 0 | X |
| .j2k | JPEG 2000 codestream | image/j2c | 6 | I X B H |
| .jb2 | JBIG2 | image/jbig2 | 49 | X |
| .jbg | JBIG | image/jbig | 0 | X |
| .jbig | JBIG | image/jbig | 1 | X |
| .jbig2 | JBIG2 | image/jbig2 | 1 | — |
| .jfi | JPEG image | image/jpeg | 0 | — |
| .jfif | JPEG image | image/jpeg | 0 | X G |
| .jhc | HTJ2K codestream | image/jphc | 0 | — |
| .jif | JPEG image | image/jpeg | 0 | X |
| .jls | JPEG-LS | image/x-jls | 29 | I X |
| .jng | JPEG Network Graphics | image/x-jng | 12 | I X |
| .jp2 | JPEG 2000 image | image/jp2 | 13 | I X G B H |
| .jpc | JPEG 2000 codestream | image/j2c | 0 | I X |
| .jpe | JPEG image | image/jpeg | 0 | X G |
| .jpeg | JPEG image | image/jpeg | 75 | I X F G B |
| .jpf | JPEG 2000 extended | image/x-jpf | 3 | X |
| .jpg | JPEG image | image/jpeg | 671 | I X G B H |
| .jph | High throughput JPEG 2000 | image/jph | 0 | — |
| .jpm | JPEG 2000 compound | image/x-jpm | 2 | I X |
| .jps | Stereo JPEG pair | image/jpeg | 1 | X |
| .jpx | JPEG 2000 extended | image/x-jpx | 2 | X |
| .jxl | JPEG XL image | image/jxl | 104 | I X F G B |
| .jxr | JPEG XR | image/jxr | 0 | I X G B H |
| .jxs | JPEG XS | image/x-jxs | 7 | — |
| .kdc | Kodak EasyShare RAW (KDC) | image/x-kodak-kdc | 5 | I X G |
| .kra | Krita (KRA) | image/x-kra | 59 | — |
| .ktx | Khronos texture | image/ktx | 104 | — |
| .ktx2 | Khronos texture 2 | image/ktx2 | 104 | — |
| .lbm | Amiga bitmap | image/x-lbm | 4 | I X |
| .lottie | dotLottie animation | application/zip+dotlottie | 70 | — |
| .lsm | Zeiss LSM | image/tiff | 0 | X |
| .mac | MacPaint | image/x-mac | 14 | X |
| .macp | MacPaint | image/x-macp | 0 | X |
| .map | MRC map | application/x-mrc | 19 | X |
| .mdc | Minolta RD 175 RAW | image/x-minolta-mdc | 1 | G |
| .mef | Mamiya RAW (MEF) | image/x-mamiya-mef | 1 | X G |
| .miff | MIFF image | image/x-miff | 102 | X |
| .mj2 | Motion JPEG 2000 | image/x-mj2 | 2 | — |
| .mjp2 | Motion JPEG 2000 | image/x-mjp2 | 0 | — |
| .mng | Multiple-image Network Graphics | video/x-mng | 9 | I X |
| .mos | Leaf RAW (MOS) | image/x-leaf-mos | 4 | I X G |
| .mpo | Multi-Picture JPEG | image/mpo | 6 | X |
| .mrc | MRC volume | application/x-mrc | 0 | X |
| .mrcs | MRC stack | application/x-mrc | 0 | — |
| .mrw | Minolta RAW (MRW) | image/x-minolta-mrw | 14 | I X F G |
| .nef | Nikon RAW (NEF) | image/x-nikon-nef | 253 | I X F G B H |
| .nii | NIfTI | application/x-nifti | 10 | — |
| .nrrd | NRRD | application/x-nrrd | 15 | — |
| .nrw | Nikon RAW (NRW) | image/x-nikon-nrw | 274 | I X F G B H |
| .obu | AV1 low-overhead stream | video/av1 | 0 | — |
| .ora | OpenRaster (ORA) | image/x-ora | 29 | X |
| .orf | Olympus RAW (ORF) | image/x-olympus-orf | 226 | I X F G B H |
| .ori | Olympus original RAW (ORI) | image/x-olympus-orf | 19 | X |
| .otb | Nokia bitmap | image/x-otb | 1 | X |
| .oxps | OpenXPS | application/oxps | 0 | — |
| .pam | Portable arbitrary map | image/x-portable-arbitrarymap | 9 | X |
| .pat | GIMP pattern | image/x-pat | 192 | X |
| .pbm | Portable bitmap | image/x-portable-bitmap | 14 | I X G |
| .pcd | Photo CD | image/x-pcd | 30 | I X |
| .pct | QuickDraw picture | image/x-pct | 18 | X |
| .pcx | Paintbrush | image/x-pcx | 5 | I X F G B H |
| .pdf | Portable Document Format | application/pdf | 2047 | I X F |
| .pdn | Paint.NET (PDN) | image/x-pdn | 14 | I |
| .pef | Pentax RAW (PEF) | image/x-pentax-pef | 206 | I X F G B H |
| .pfm | Portable float map | image/x-portable-floatmap | 2 | X |
| .pgm | Portable graymap | image/x-portable-graymap | 21 | I X G B H |
| .pic | Softimage PIC or Radiance | image/x-pic | 34 | X |
| .pict | QuickDraw picture | image/x-pict | 64 | I X |
| .pkm | Ericsson texture | image/x-pkm | 33 | — |
| .png | PNG image | image/png | 709 | I X F G B H |
| .pnm | Portable anymap | image/x-portable-anymap | 2 | X B H |
| .pns | Stereo PNG pair | image/png | 0 | — |
| .ppm | Portable pixmap | image/x-portable-pixmap | 33 | I X G B H |
| .procreate | Procreate preview | image/x-procreate | 0 | — |
| .ps | PostScript | application/postscript | 230 | I X |
| .psb | Photoshop large document | image/vnd.adobe.photoshop | 65 | X G |
| .psd | Photoshop document | image/vnd.adobe.photoshop | 244 | I X F G B H |
| .psp | PaintShop Pro (PSP) | image/x-psp | 5 | I X |
| .pspimage | PaintShop Pro (PSPIMAGE) | image/x-pspimage | 10 | X |
| .pvr | PowerVR texture | image/x-pvr | 104 | I |
| .qoi | Quite OK Image | image/qoi | 13 | I G B |
| .qti | QuickTime still image | image/x-quicktime | 0 | X |
| .qtif | QuickTime still image | image/x-quicktime | 0 | I X |
| .raf | Fuji RAW (RAF) | image/x-fuji-raf | 240 | I X F G B H |
| .ras | Sun raster | image/x-cmu-raster | 1 | I X |
| .raw | Panasonic and Leica RAW (RAW) | image/x-panasonic-raw | 49 | I X G |
| .rgb | SGI RGB | image/sgi | 4 | I X |
| .rgba | SGI RGBA | image/sgi | 1 | X |
| .rgbe | Radiance RGBE | image/vnd.radiance | 0 | — |
| .rla | Wavefront RLA | image/x-rla | 16 | X |
| .rpf | RPF color image | image/x-rpf | 0 | X |
| .rw2 | Panasonic RAW (RW2) | image/x-panasonic-rw2 | 237 | I X F G B H |
| .rwl | Leica RAW (RWL) | image/x-leica-rwl | 15 | I X F G |
| .sai2 | PaintTool SAI 2 preview | image/x-sai2 | 0 | — |
| .sgi | SGI image | image/sgi | 4 | I X |
| .six | DEC SIXEL | image/x-sixel | 4 | — |
| .sixel | DEC SIXEL | image/x-sixel | 2 | — |
| .sr2 | Sony RAW (SR2) | image/x-sony-sr2 | 1 | X F G B H |
| .srf | Sony RAW (SRF) | image/x-sony-srf | 2 | I X F G |
| .srw | Samsung RAW (SRW) | image/x-samsung-srw | 200 | I X F G |
| .svg | Scalable Vector Graphics | image/svg+xml | 1000 | I X F G B |
| .svgz | Compressed SVG | image/svg+xml | 100 | G |
| .svs | Aperio slide | image/tiff | 3 | — |
| .tf8 | BigTIFF image | image/tiff | 0 | — |
| .tga | Targa image | image/x-tga | 69 | I X F G B H |
| .tgs | Telegram animated sticker | application/x-tgsticker | 100 | — |
| .thm | Camera JPEG thumbnail | image/jpeg | 0 | — |
| .tif | TIFF image | image/tiff | 221 | I X G |
| .tiff | TIFF image | image/tiff | 109 | I X F G B H |
| .tvg | TinyVG vector | image/tinyvg | 0 | — |
| .vda | Targa VDA | image/x-tga | 0 | X |
| .viff | Khoros VIFF | image/x-viff | 1 | X G |
| .vst | Targa VST | image/x-tga | 0 | X |
| .vtf | Valve texture | image/x-vtf | 104 | X |
| .wad | WAD textures | image/x-wad | 15 | I X |
| .wal | WAL texture | image/x-wal | 11 | I X |
| .wbm | Wireless bitmap | image/x-wbm | 0 | X |
| .wbmp | Wireless bitmap | image/x-wbmp | 52 | I X |
| .wdp | JPEG XR | image/jxr | 0 | I X G |
| .webp | WebP image | image/webp | 562 | I X F G B H |
| .wmf | Windows metafile | image/wmf | 100 | I X F G |
| .wmz | Compressed Windows Metafile | image/x-wmz | 0 | X |
| .wpg | WordPerfect Graphics | image/x-wpg | 2 | X G |
| .x3f | Foveon RAW (X3F) | image/x-sigma-x3f | 100 | X F G |
| .xbm | X bitmap | image/x-xbitmap | 0 | I X G |
| .xcf | GIMP (XCF) | image/x-xcf | 100 | I X |
| .xpm | X pixmap | image/x-xpixmap | 0 | I X G |
| .xps | XML Paper Specification | application/vnd.ms-xpsdocument | 100 | — |
| .xv | XV thumbnail | image/x-xv | 0 | X G |
| .xyze | Radiance XYZE | image/vnd.radiance | 0 | — |
