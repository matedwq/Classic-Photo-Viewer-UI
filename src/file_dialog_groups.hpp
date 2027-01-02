#pragma once

namespace cpv {
// Win32 OPENFILENAME label/pattern pairs. The final literal terminator
// supplies the second NUL. The global view uses registered_patterns().
inline constexpr wchar_t file_dialog_groups[] =
    L"JPEG images (*.jpg;*.jpeg;*.jpe;*.jfif;*.jif;*.jfi;*.mpo;*.jps;*.insp;*.thm)\0*.jpg;*.jpeg;*.jpe;*.jfif;*.jif;*.jfi;*.mpo;*.jps;*.insp;*.thm\0"
    L"PNG / APNG images (*.png;*.apng;*.pns)\0*.png;*.apng;*.pns\0"
    L"GIF images (*.gif)\0*.gif\0"
    L"WebP images (*.webp)\0*.webp\0"
    L"HEIC / HEIF images (*.heic;*.heif;*.hif;*.heics;*.heifs;*.avci;*.avcs)\0*.heic;*.heif;*.hif;*.heics;*.heifs;*.avci;*.avcs\0"
    L"JPEG 2000 (*.jp2;*.j2k;*.jpc;*.j2c;*.jph;*.jhc)\0*.jp2;*.j2k;*.jpc;*.j2c;*.jph;*.jhc\0"
    L"JPEG XL images (*.jxl)\0*.jxl\0"
    L"AVIF images (*.avif;*.avis;*.avifs)\0*.avif;*.avis;*.avifs\0"
    L"Digital Negative (*.dng)\0*.dng\0"
    L"Camera RAW (*.cr2;*.cr3;*.nef;*.nrw;*.arw;*.arq;*.raf;*.orf;*.rw2;*.pef;*.srw;*.crw;*.mrw;*.sr2;*.rwl;*.erf;*.mef;*.3fr;*.srf;*.x3f;*.ori;*.raw;*.kdc;*.k25;*.dcr;*.dcs;*.drf;*.fff;*.mos;*.iiq;*.eip;*.gpr;*.mdc;*.ari;*.sti;*.cam)\0*.cr2;*.cr3;*.nef;*.nrw;*.arw;*.arq;*.raf;*.orf;*.rw2;*.pef;*.srw;*.crw;*.mrw;*.sr2;*.rwl;*.erf;*.mef;*.3fr;*.srf;*.x3f;*.ori;*.raw;*.kdc;*.k25;*.dcr;*.dcs;*.drf;*.fff;*.mos;*.iiq;*.eip;*.gpr;*.mdc;*.ari;*.sti;*.cam\0"
    L"Layered images and sprites\0*.psd;*.psb;*.xcf;*.xcfgz;*.xcfbz2;*.xcf.gz;*.xcf.bz2;*.xwd;*.sketch;*.pxm;*.pxd;*.kra;*.ora;*.clip;*.pspimage;*.psp;*.aseprite;*.ase;*.afphoto;*.afdesign;*.afpub;*.procreate;*.sai2;*.miff;*.cal;*.cals;*.qtif;*.qti;*.mdp;*.pdn;*.cpt;*.cdr\0"
    L"OpenEXR / Radiance (*.exr;*.hdr;*.rgbe;*.xyze;*.aces)\0*.exr;*.hdr;*.rgbe;*.xyze;*.aces\0"
    L"Targa (*.tga;*.vda;*.icb;*.vst)\0*.tga;*.vda;*.icb;*.vst\0"
    L"SIXEL, PIC, RLA and RPF\0*.six;*.sixel;*.pic;*.rla;*.rpf\0"
    L"DPX / Cineon (*.dpx;*.cin)\0*.dpx;*.cin\0"
    L"TIFF / BigTIFF (*.tif;*.tiff;*.btf;*.tf8;*.bigtiff)\0*.tif;*.tiff;*.btf;*.tf8;*.bigtiff\0"
    L"Bitmap images (*.bmp)\0*.bmp\0"
    L"Icons and cursors\0*.ico;*.cur;*.icns\0"
    L"Paintbrush\0*.pcx;*.dcx\0"
    L"Textures\0*.dds;*.ktx;*.ktx2;*.astc;*.pvr;*.pkm;*.vtf;*.blp;*.wal;*.wad;*.basis\0"
    L"Additional image formats\0*.qoir;*.sfw;*.sff;*.bpg;*.flif;*.jls;*.jpx;*.jpf;*.jpm;*.mj2;*.mjp2;*.jxs;*.wbmp;*.wbm;*.pict;*.pct;*.iff;*.ilbm;*.lbm;*.pcd;*.fpx;*.mac;*.macp;*.otb\0"
    L"Documents and comics\0*.pdf;*.djvu;*.djv;*.iw44;*.eps;*.epsf;*.ps;*.ai;*.xps;*.oxps;*.cbz;*.cbr;*.fb2\0"
    L"Scientific and medical images\0*.dcm;*.acr;*.dicom;*.ima;*.nii;*.img;*.nrrd;*.mrc;*.mrcs;*.map;*.czi;*.nd2;*.lif;*.ics;*.ids;*.ntf;*.nitf;*.wsq;*.pgf;*.svs;*.lsm;*.geotiff;*.geotif;*.nii.gz;*.hdr\0"
    L"Netpbm and float maps\0*.pbm;*.pgm;*.pgx;*.ppm;*.pnm;*.pam;*.pfm\0"
    L"Other raster images\0*.qoi;*.ff;*.sgi;*.rgb;*.rgba;*.bw;*.ras;*.sun;*.dib\0"
    L"FITS and XISF images\0*.fits;*.fit;*.fts;*.xisf\0"
    L"JPEG XR\0*.jxr;*.wdp;*.hdp\0"
    L"X bitmap and pixmap\0*.xbm;*.xpm\0"
    L"Scalable Vector Graphics\0*.svg;*.svgz;*.wmf;*.wmz;*.emz;*.cgm;*.emf;*.tvg;*.hpgl;*.plt;*.dxf\0"
    L"Animation and stickers\0*.ani;*.fli;*.flc;*.anim;*.mng;*.jng;*.json;*.lottie;*.svga;*.riv;*.tgs\0"
    L"AV1 key frames\0*.av1;*.obu;*.ivf\0"
    L"Brushes, legacy images and bilevel scans\0*.wpg;*.cut;*.viff;*.xv;*.fax;*.g3;*.gbr;*.gih;*.pat;*.abr;*.jbg;*.jbig;*.jb2;*.jbig2\0"
    L"All files\0*.*\0";
}
