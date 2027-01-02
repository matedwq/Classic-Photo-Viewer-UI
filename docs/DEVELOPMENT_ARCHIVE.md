# Development archive

Use the current archive branch for development. It contains the original C++23 sources, native test probes, CMake configuration, regression manifests, release reports, platform export tools and prior GitHub Actions definitions. The production branch carries the unified build. A stage branch starts at the corresponding archive revision.

* Follow [the roadmap](ROADMAP_AFTER_1.8.0.md) and the most recent release report. The [1.8.7 report](STAGE_92.md) identifies the release code and results for stage 92. Use the release tag for the product sources. Use the stage branch for probes, manifests and test evidence.
* Build the viewer and native probes with CMake. Run CTest in Release mode. The [qualification workflow](../history/workflows/stage92-187-stable.yml) lists build flags and the [camera workflow](../history/workflows/stage92-sensors.yml) runs the native sensor comparison. Prior workflows contain their original commit and artifact IDs. Refresh these for a new release.
* Compare against the [camera inventory](stage80-sensors.csv) and [compatibility corpus](../tests/compatibility_corpus.jsonl). The [mirror list](../tests/stage88-mirrors.tsv) gives alternate locations for public files. Check byte length and SHA-256 before running a test. A different photo from the same camera is additional coverage.
* Run `python3 tools/stage88_sources.py /path/to/test-cache --local-index /tmp/cpv-index.json` from the repository root to index originals and gzip copies. Keep the resulting local paths private. For compressed inputs the reference hash covers the original bytes.
* Test photos, user attachments, local caches and temporary build products stay outside Git. Keep a local copy of irreplaceable test inputs when a source goes offline. Generated probes and installers can be rebuilt from the pinned revision.


## Restoring public camera tests

Use a disposable cache directory outside Git. A fresh checkout of this branch contains everything needed to build the release and the self-contained tests. The extended camera replays also need sample files.

* [The 1,000-file camera manifest](../tests/camera_corpus.jsonl) records HTTPS sources, lengths, SHA-256, expected sensor geometry and unpacked sample hashes. Build `camera_raw_tests` and use the [replay script](../tests/camera_corpus.py). For example, `python3 tests/camera_corpus.py build/camera_raw_tests /path/to/cache --format nef --limit 3 --fetch` fetches only the missing inputs for three Nikon cases. Adjust the executable path for multi-configuration builds.
* [The compatibility manifest](../tests/compatibility_corpus.jsonl) records full-view and thumbnail outcomes. Use the [public replay workflow](../history/workflows/stage92-corpus-stable.yml) to rebuild and run the native probes in shards. Validate an alternate URL against the pinned size and SHA-256 before using it. A failed download is an unavailable test input.
* [Stage 90 camera cases](../tests/stage90-cameras.jsonl) pin five additional modes. Build `stage49_camera` at the two revisions in the [paired camera workflow](../history/workflows/stage92-cameras-stable.yml). Run `python3 tools/stage90_cameras.py OLD_PROBE NEW_PROBE` from the repository root. The [capture ledger](stage90-capture-replay.csv) gives the sources and checksums for the wider replay.
* For [the sensor inventory](stage92-sensors.csv), keep local copies of any files whose providers are unavailable. Use the recorded hash of the decompressed original to identify an offline copy, independent of filename. The [source inventory utility](../tools/stage88_sources.py) reads the 530-camera inventory and compatibility manifest. It does not upload images.

## Replaying animation and still-image tests

The [stage 92 tests](../tests/stage92_tests.cpp) exercise layered images, Rive, checksums and colour output. For the [layered project comparison](stage92-layered.csv), preserve the original and strip only the saved representations in a working copy. The [stack manifest](stage92-stack.csv) records the stronger CLIP and SAI 2 removals. Run the [native replay](../tools/stage42_replay.cpp) with `--artwork` on each input via standard input. The [grid comparison](../tools/stage62_colours.cpp) takes both filenames and reports the mean absolute RGB difference over white.

To reproduce the [Rive sample checks](stage92-rive-samples.csv), verify the size and SHA-256 of each public input. Use the lowercase hash and `.riv` as the filename. Link [the sampling tool](../tools/stage92_rive_probe.cpp) against the viewer's thumbnail and codec targets. From the input directory, pass filenames to the binary in batches. Compare frame and poster detail flags independently of the measured time. To check the [thumbnail stream results](stage92-shell-streams.csv), feed each Rive or VVC file to the native replay with `--compare-memory`.

Run the [stage 91 tests](../tests/stage91_tests.cpp) for TIFF, BigTIFF, CgBI, JPEG 2000, JPEG XR and nested Rive input. Keep strict format validation and display recovery separate. The [thumbnail tests](../tests/thumbnail_decode_tests.cpp) verify the last complete wavelet resolution at each JP2 cut. Eight [historical TIFF negatives](stage91-tiff-checks.csv) describe images that already opened in 1.8.5.

The [stage 90 checks](../tests/stage90_tests.cpp) generate Rive timelines and two-channel lossless JPEG in memory. CTest also exercises five original VVC stills. To verify the public VVC input, download and check the exact bytes recorded in the [sanitizer workflow](../history/workflows/stage92-sanitized-stable.yml), then run `build/stage90_tests vvc32.heif`.

The [VVC portability probe](../tools/stage92_vvc_portability.cpp) uses the same decoder and thumbnail core as the viewer. Link it with `cpv_thumbnail_core` and `cpv_install_common` and run `vvc_portability tests/stage92-vvc.hex vvc32.heif`. The first file contains 845 generated HEIF streams in hexadecimal. The second comes from the pinned external source above. Compare stdout with [the sample and display fingerprints](stage92-vvc-display.csv) after normalising line endings. The [cross-platform job](../history/workflows/stage92-vvc.yml) includes reproducible build and verification steps.

* The [animation workflow](../history/workflows/stage92-rive.yml) runs the SVGZ and Lottie control scenes on both builds. The [Rive replay](../tools/stage90_rive_replay.cpp) checks held samples, clocks, loop boundaries and five thumbnail sizes. [Input identities and observed coverage](stage92-research.csv) are stored separately from the files.
* The [Mac timing workflow](../history/workflows/stage92-mobile.yml) runs the same native RAW worker in balanced order on macOS 15 and 26. [Per-pair measurements](stage92-mobile.csv) cover both iPhone examples, the Leica M11, Samsung Expert RAW and all 49 thumbnail controls. Keep CPV-2 input generation, workload order and scoring fixed when comparing releases.
* Use [stage 92 VVC results](stage92-vvc-display.csv) for the 846 tested files and [stage 92 sensor results](stage92-sensors.csv) for the RAW baseline. The [previous report](STAGE_89.md) documents the change in mobile DNG colour rendering that preceded these performance changes.

## Checking camera colour and VVC

The registered `native_stage89_images` test includes the small VVC vectors and generates profile and restart data in memory. The [HDR](stage89-hdr.csv), [gain map](stage89-gain.csv) and [ICC and JPEG XT](stage89-profile.csv) tables have independent numerical probes. To reproduce them on Linux after building the Release libraries in `build`, run the following commands from the repository root.

```sh
ctest --test-dir build -R native_stage89_images --output-on-failure
for test in hdr gain profile
do
  g++ -std=c++23 -O3 -DNDEBUG -Isrc -Itests -Ibuild/generated "tools/stage89_$test.cpp" build/libcpv_codec.a -pthread -o "build/check-$test"
  "build/check-$test" > "build/$test.csv"
done
```

The optional [VVC replay tool](../tools/stage89_vvc_replay.cpp) also links against `libcpv_thumbnail_core.a` before `libcpv_codec.a`. Give it a list of local `.heif` stills. Each file requires a companion `.ref` with the same stem. The reference contains the visible Y, Cb and Cr samples in plane order as little-endian 16-bit words, omitting chroma for monochrome images. The [larger replay](stage89-vvc-display.csv) records hashes, dimensions and sample counts. Its input files and reference planes are outside the repository. Time measurements in the replay exclude the scalar checks.

## Releasing a subsequent stage

Start a separate stage branch from the updated archive. Keep the product branch and the three exports in sync using [the export tool](../tools/port_sources.py). Check the release revision against the platform source manifests. Use the [upgrade and removal checks](../history/workflows/stage92-install.yml) on disposable systems before publishing. The [publication workflow](../history/workflows/publish-187.yml) verifies the product tag, source contents and exact installer digests. Its release-specific identifiers must be regenerated for the next version.
