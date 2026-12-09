# P1.1 — Native UI and BMP baseline (0.0.1.0 development)

Implemented: Win32 window, file dialog, command-line and drag/drop opening, BMP folder navigation, fit/zoom, in-memory rotation, GDI pixel display, own 24/32-bit BI_RGB BMP decoder, CMake, decoder tests and CI.
Not yet implemented: exact classic toolbar artwork/layout, slideshow, panning, asynchronous load, DIB containers, other BMP variants, JPEG/PNG/etc., install/uninstall and associations, version resource, HDR, legacy OS qualification.
Initial safety budget: 256 MiB input and 256 MiB decoded pixels, not a final size limit.
Rotation is display-only; source files are never modified.
Build/test status: pending CI. No OS compatibility or release claim.
Next: inspect CI, qualify P1.1 and start native PNG/DEFLATE and JPEG core after UI baseline.
