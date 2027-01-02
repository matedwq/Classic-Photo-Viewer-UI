# Development archive

Use the current archive branch for development. It contains the original C++23 sources, native test probes, CMake configuration, regression manifests, release reports, platform export tools and prior GitHub Actions definitions. The production branch carries the unified build. A stage branch starts at the corresponding archive revision.

* Follow [the roadmap](ROADMAP_AFTER_1.8.0.md) and the most recent release report. The [1.8.2 qualification](STAGE_87.md) identifies the baseline for stage 88.
* Build the viewer and native probes with CMake. Run CTest in Release mode. The [qualification workflow](../history/workflows/stage87-182-stable.yml) lists build flags and the [camera workflow](../history/workflows/stage87-sensors.yml) runs the native sensor comparison. Prior workflows contain their original commit and artifact IDs. Refresh these for a new release.
* Compare against the [camera inventory](stage80-sensors.csv) and [compatibility corpus](../tests/compatibility_corpus.jsonl). The [mirror list](../tests/stage88-mirrors.tsv) gives alternate locations for public files. Check byte length and SHA-256 before running a test. A different photo from the same camera is additional coverage.
* Run `python3 tools/stage88_sources.py /path/to/test-cache --local-index /tmp/cpv-index.json` from the repository root to index originals and gzip copies. Keep the resulting local paths private. For compressed inputs the reference hash covers the original bytes.
* Test photos, user attachments, local caches and temporary build products stay outside Git. Keep a local copy of irreplaceable test inputs when a source goes offline. Generated probes and installers can be rebuilt from the pinned revision.
