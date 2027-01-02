# Development archive

Use the current archive branch for development. It contains the original C++23 sources, native test probes, CMake configuration, regression manifests, release reports, platform export tools and prior GitHub Actions definitions. The production branch carries the unified build. A stage branch starts at the corresponding archive revision.

* Follow [the roadmap](ROADMAP_AFTER_1.8.0.md) and the most recent release report. The [1.8.4 report](STAGE_89.md) identifies the release code and results for stage 89. Use the release tag for the product sources. Use the stage branch for probes, manifests and test evidence.
* Build the viewer and native probes with CMake. Run CTest in Release mode. The [qualification workflow](../history/workflows/stage89-184-stable.yml) lists build flags and the [camera workflow](../history/workflows/stage89-sensors.yml) runs the native sensor comparison. Prior workflows contain their original commit and artifact IDs. Refresh these for a new release.
* Compare against the [camera inventory](stage80-sensors.csv) and [compatibility corpus](../tests/compatibility_corpus.jsonl). The [mirror list](../tests/stage88-mirrors.tsv) gives alternate locations for public files. Check byte length and SHA-256 before running a test. A different photo from the same camera is additional coverage.
* Run `python3 tools/stage88_sources.py /path/to/test-cache --local-index /tmp/cpv-index.json` from the repository root to index originals and gzip copies. Keep the resulting local paths private. For compressed inputs the reference hash covers the original bytes.
* Test photos, user attachments, local caches and temporary build products stay outside Git. Keep a local copy of irreplaceable test inputs when a source goes offline. Generated probes and installers can be rebuilt from the pinned revision.


## Restoring public camera tests

Use a disposable cache directory outside Git. A fresh checkout of this branch contains everything needed to build the release and the self-contained tests. The extended camera replays also need sample files.

* [The 1,000-file camera manifest](../tests/camera_corpus.jsonl) records HTTPS sources, lengths, SHA-256, expected sensor geometry and unpacked sample hashes. Build `camera_raw_tests` and use the [replay script](../tests/camera_corpus.py). For example, `python3 tests/camera_corpus.py build/camera_raw_tests /path/to/cache --format nef --limit 3 --fetch` fetches only the missing inputs for three Nikon cases. Adjust the executable path for multi-configuration builds.
* [The compatibility manifest](../tests/compatibility_corpus.jsonl) records full-view and thumbnail outcomes. Use the [public replay workflow](../history/workflows/stage89-corpus-stable.yml) to rebuild and run the native probes in shards. Validate an alternate URL against the pinned size and SHA-256 before using it. A failed download is an unavailable test input.
* [Stage 89 camera cases](../tests/stage89-cameras.jsonl) pin five additional modes. Build `stage49_camera` at the two revisions in the [paired camera workflow](../history/workflows/stage89-cameras-stable.yml). Run `python3 tools/stage89_cameras.py OLD_PROBE NEW_PROBE` from the repository root. The [capture ledger](stage89-capture-replay.csv) gives the sources and checksums for the wider replay.
* For [the sensor inventory](stage89-sensors.csv), keep local copies of any files whose providers are unavailable. Use the recorded hash of the decompressed original to identify an offline copy, independent of filename. The [source inventory utility](../tools/stage88_sources.py) reads the 530-camera inventory and compatibility manifest. It does not upload images.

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

Start a separate stage branch from the updated archive. Keep the product branch and the three exports in sync using [the export tool](../tools/port_sources.py). Check the release revision against the platform source manifests. Use the [upgrade and removal checks](../history/workflows/stage89-install.yml) on disposable systems before publishing. The [publication workflow](../history/workflows/publish-184.yml) verifies the product tag, source contents and exact installer digests. Its release-specific identifiers must be regenerated for the next version.
