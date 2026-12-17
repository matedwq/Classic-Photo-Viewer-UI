# P4.2 — Camera RAW in 0.0.8

[Development build](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50113439040/artifacts/17144616387) · [Windows run](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/50113439040) · [Reference checks](../tests/cr2_reference.py)

Windows x64 portable viewer SHA-256 is `c06f635f64af96d7ec0c1a207ebbe88c3ea1a88f6b34223470c004740745c629`. This build exercises
the first CR2 profiles. It does not install an Explorer provider.

## P4.2.1 — Canon full-size Bayer CR2

| Camera and tested layout | Physical sensor | Display crop | Sensor values checked | Mean absolute RGB error |
| --- | --- | --- | ---: | ---: |
| EOS 350D DIGITAL, 12-bit, two components | 3516 × 2328 | 3456 × 2304 | 8,185,248 | 0.01264 |
| EOS 5D Mark II, 14-bit, four components, preproduction sample | 5792 × 3804 | 5616 × 3744 | 22,032,768 | 0.02069 |

The [native reader](../src/cr2.cpp) recognizes the CR2 v2 header before
generic TIFF dispatch. It checks model identifiers, sensor dimensions,
MakerNote bounds and ColorData layout. The shared lossless JPEG decoder
processes the strip in encoded order. The reader restores Canon vertical
slices, including a different final width. It applies the camera crop,
Bayer phase and as-shot white balance, then uses the DNG renderer for
linear interpolation, color conversion, orientation and sRGB output.

The viewer opens the sensor data. Properties reads camera and sensor
metadata. The thumbnail decoder can use an embedded JPEG after validating
geometry, orientation and resource limits. A full-sensor fallback must fit
the shell budgets. An oversized image without a usable preview may have
no thumbnail. The format list appends CR2 after DNG to preserve earlier
association indices and selected formats.

## Evidence and reproduction

The development reference uses rawpy 0.28.0 with LibRaw and NumPy. The
two publicly available test files are pinned by revision and SHA-256 in
the script. The nominal XYZ-to-camera matrices match the two numeric
`rgb_xyz_matrix` measurements. The 350D uses nominal black and white levels
of 256 and 4095. The 5D Mark II uses 1024 and 15600. White balance comes
from the file. No external decoder or fixture is part of the viewer.

Every physical sample matched LibRaw for both inputs. The independent
NumPy calculation uses the same crop, nominal levels and display model.
The maximum difference was one level per 8-bit channel. The comparison
checks this rendering algorithm, not a camera-specific picture style.
Linux passed 151 tests. Both real images, synthetic malformed inputs
and the shared DNG tests passed under ASan and UBSan. On Windows all
17 focused tests passed, including 35 installer scenarios. The separate
Windows reference test verified the full sensor hashes,
the cropped output sizes, Properties and embedded thumbnails at 96, 256
and 512 pixels. Source hashes are checked again after decoding.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target cr2_tests dng_tests
ctest --test-dir build -R 'native_(cr2|dng)$' --output-on-failure
python tests/cr2_reference.py build/cr2_tests build/canon --reference
```

The optional reference flag needs rawpy and NumPy. With no flag the test
uses pinned sensor hashes and the Python standard library.

## Remaining work

Only the camera IDs, model names and ColorData layouts in the table have
been checked. Other firmware layouts, regional model names and mRAW/sRAW
need separate qualification. Fixed black levels do not track sensor
temperature or optical-black variation. More CR2 profiles, CR3, Nikon,
Sony and other families on the [roadmap](PROJECT_PLAN.md) remain open.
A complete 0.0.8 release requires additional camera coverage, the Windows
upgrade and Explorer checks, and full independent qualification.
