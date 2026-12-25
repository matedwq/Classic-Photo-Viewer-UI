# Stage 29 · 1.1.0–1.1.2

## Changes in 1.1.2

* Fixed-point, half and float JPEG XR use the linear HDR surface for exposure and extended display. Grayscale ICC curves and additional ISO and Adobe gain maps are supported.
* The native JPEG XT reader can add full-sampling sequential 8/12-bit residuals for a subset of integer and profile C images. Other profiles retain the JPEG base. Thumbnails keep the inexpensive SDR path.
* JPEG 2000 and HTJ2K accept signed samples and lower precision. Animation and thumbnail work includes shorter GIF phrase expansion, exact area reduction and Apple silicon frame delivery.
