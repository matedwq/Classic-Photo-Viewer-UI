# Текущее состояние проекта

2026-12-10 — P3.1a Native WebP container, CI pending.

Stable [0.0.2.1](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.2.1) published SUCCESS [48476738597](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48476738597), clean main 36559a24d57ed481b7f2aa92d7a0ec2491e306debb33c4c47377e6aa670da865, qualified 48473012214, Windows/Linux29/29, owner manual UI PASS. EXE819200 bytes. Private release only, original artwork rights unresolved. Previous TIFF3412/3412,237 malformed; full regression retained.

# P3.1a — Native RIFF/WebP container

P3.1a implementation pending CI: native C++23 structural parser, offsets into immutable bytes, simple VP8/VP8L, VP8X, ICC/EXIF/XMP ranges, ALPH, ANIM/ANMF geometry, durations, loop count, blend/dispose. 256MiB input/canvas, 4096 frames, 65536 chunks. Checked sizes, little-endian arithmetic, zero padding, known reconstruction ordering, no duplicate images, dimensions/canvas checks. Conservative strict policy rejects trailing bytes and nonzero reserved fields; VP8L alpha hint advisory. No entropy/pixel validation, no WebP dispatch/UI extensions yet. Test-only libwebp encoder 24 static files, native synthetic structural/truncation/limit tests; 30 CTest expected and prior regression mandatory. Reference libraries not linked in production. Independent animation writer qualification later. Specs: https://developers.google.com/speed/webp/docs/riff_container and https://developers.google.com/speed/webp/docs/webp_lossless_bitstream_specification . Next P3.1b VP8L native lossless decode, then VP8 lossy, alpha, animation, GUI/read-only and final. Main stable0.0.2.1 untouched.

Owner explicit agreement 2026-12-10: ALL planned codecs in portable EXE first, then thumbnail module and installed suite. No system DLL reimplementation, no early COM/installer work. P5 performance foundations may support portable codecs; P7 integration only after codec scope complete.

[PROJECT_PLAN](PROJECT_PLAN.md) · [WINDOWS_INTEGRATION](WINDOWS_INTEGRATION.md) · [WEBP_PLAN](WEBP_PLAN.md) · [HANDOFF](HANDOFF.md)
