# Classic Photo Viewer UI · Development archive

This branch keeps the full development tree for 1.8.2 and the roadmap for subsequent releases. [main](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/main) contains the shipping C++ sources, build files, licence and product overview. The two branches have independent histories.

## Roadmap after 1.8.0

[Stages 86–95](docs/ROADMAP_AFTER_1.8.0.md) cover 1.8.1 through 1.9.0. [Stage 86](docs/STAGE_86.md) covers first photo latency, JPEG, thumbnails, navigation and diagnostics. [Stage 87](docs/STAGE_87.md) covers image sequences, prediction, VVC header inspection, JPEG XL and thumbnails.

## Roadmap after 1.7.0

[Stage 76](docs/STAGE_76.md) covers 1.7.1, thumbnail generation, animation and qualification on all three platforms.

[Stages 76–85](docs/ROADMAP_AFTER_1.7.0.md) cover 1.7.1 through 1.8.0. The cycle starts with thumbnail generation, animation, memory and scheduling.

## Roadmap after 1.6.0

[Stages 66–75](docs/ROADMAP_AFTER_1.6.0.md) cover 1.6.1 through 1.7.0. [Stage 75](docs/STAGE_75.md) compares the complete cycle, GIF playback and shipping packages for 1.7.0. [Stage 74](docs/STAGE_74.md) covers format qualification, thumbnail reduction and GIF playback in 1.6.9. [Stage 73](docs/STAGE_73.md) covers scientific imagery, textures, medical objects and Apple silicon performance in 1.6.8. [Stage 72](docs/STAGE_72.md) covers document rendering, zoom and photo opening in 1.6.7. [Stage 71](docs/STAGE_71.md) covers layer reconstruction, thumbnails and animation in 1.6.6. [Stage 70](docs/STAGE_70.md) covers vector animation, MNG objects, JNG precision, playback and photo performance in 1.6.5. [Stage 69](docs/STAGE_69.md) covers colour, HDR, PDF text, thumbnails, Apple silicon playback and the 1.6.4 packages. [Stage 68](docs/STAGE_68.md) documents camera sensor checks, Apple silicon JPEG and animation performance and the 1.6.3 packages. [Stage 67](docs/STAGE_67.md) covers HEIF, AVIF, JPEG XL and the first AVC image modes. [Stage 66](docs/STAGE_66.md) covers JPEG and TIFF compatibility, thumbnail latency and animation on Apple silicon.

## Roadmap after 1.5.0

[Stages 56–65](docs/ROADMAP_AFTER_1.5.0.md) cover 1.5.1 through 1.6.0. [Stage 65](docs/STAGE_65.md) covers thumbnails, animation, DICOM efficiency and the cycle comparison. [Stage 64](docs/STAGE_64.md) covers scientific imaging, microscopy and textures. [Stage 63](docs/STAGE_63.md) covers document rendering, drawings, Kodak DC25 thumbnails and macOS presentation timing. [Stage 62](docs/STAGE_62.md) covers layered artwork, first photo display and thumbnails on Apple silicon. [Stage 61](docs/STAGE_61.md) covers vector animations, legacy image sequences, APNG and HDR gain maps. [Stage 60](docs/STAGE_60.md) covers camera colour, HDR and animation. [Stage 56](docs/STAGE_56.md) covers animation playback, bounded memory, first display and thumbnails. [Stage 57](docs/STAGE_57.md) covers AVIF sequence playback, HEIC and JPEG XL, partial image recovery and performance on Apple silicon. [Stage 58](docs/STAGE_58.md) covers common raster formats, PNG panorama detail, diagnostics and macOS 26 animation timing. [Stage 59](docs/STAGE_59.md) covers full sensor development, Sony Pixel Shift ARQ, additional DNG profiles and seekable thumbnails.

## Roadmap after 1.4.0

[Stages 46–55](docs/ROADMAP_AFTER_1.4.0.md) cover 1.4.1 through 1.5.0 on all three platforms. [Stage 46](docs/STAGE_46.md) covers HEIC, HEIF playback and Apple silicon PNG thumbnails. [Stage 47](docs/STAGE_47.md) covers AVIF, JPEG XL and Apple silicon performance. [Stage 48](docs/STAGE_48.md) covers large progressive JPEGs, row recovery, animations and JPEG XL. [Stage 49](docs/STAGE_49.md) covers camera sensor modes, Capture One EIP and PNG performance on Apple silicon. [Stage 50](docs/STAGE_50.md) covers RAW colour, HDR checks, PDF support, damaged image recovery and WebP, animation and thumbnail performance on Apple silicon. [Stage 51](docs/STAGE_51.md) covers SVG timelines, Lottie, TGS, FLIF, BPG, MNG and measurements of startup and PNG thumbnails on Apple silicon. [Stage 52](docs/STAGE_52.md) covers layered artwork, six new image extensions and first display after launch on Apple silicon. [Stage 53](docs/STAGE_53.md) covers document rendering, bilevel scans, hatches, zoom detail, HEIC and JPEG XL performance. [Stage 54](docs/STAGE_54.md) covers Nikon ND2 stacks, astronomy, DICOM, textures, rare format research, animation and first JPEG XL thumbnails on Apple silicon. [Stage 55](docs/STAGE_55.md) covers animation timing on macOS 26, frame storage, prefetch limits, executable size and the performance comparison with 1.4.0.

## Roadmap after 1.3.0

[Stages 36–45](docs/ROADMAP_AFTER_1.3.0.md) follow one version per stage on all three platforms. [Stage 45](docs/STAGE_45.md) covers 1.4.0 and adds a [benchmark suite dropdown](docs/ROADMAP_AFTER_1.3.0.md#benchmark-suite-selection). CPV-2 stays unchanged and selected by default. CPV-3 is optional.

## Continue development

1. Start a dedicated branch for each stage from this archive, for example `git switch -c stage61-1.5.6 origin/archive`. Keep each completed stage branch. Use a Git client with SHA-256 repository support.
2. Read the [current roadmap](docs/ROADMAP_AFTER_1.5.0.md), [1.5.6 qualification report](docs/STAGE_61.md) and [build instructions](docs/RELEASE_1.5.6_README.md#build-the-self-contained-source). The [previous roadmap](docs/ROADMAP_AFTER_1.0.0.md) and [1.0.0 format audit](docs/FORMAT_AUDIT_1.0.0.md) describe earlier snapshots.
3. Keep the application and codecs in native C++23. The shared code lives in `src`, CPU-specific paths in `src/arch` and platform integration in `ports`. Keep reference decoders and test dependencies outside the shipping targets.
4. Configure a native build with tests enabled. Use the corresponding native generator and architecture from the build instructions. The example below runs the portable suite on a Linux development machine.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCPV_BUILD_TESTS=ON
cmake --build build --parallel 4
ctest --test-dir build -C Release --output-on-failure
```

Some replays need external fixtures and independent test tools. See [tests](tests), [tools](tools) and the [archived qualification workflow](history/workflows/stage55-150.yml). The archived workflows are inactive. Their branch names, baselines, checksums, version numbers and publication steps belong to earlier builds. Adapt them for the new revision before enabling any jobs.

## Production handoff

- Test Windows x64 (AMD64), Windows ARM64 and macOS arm64. Compare the candidate with the previous stable build on the same hosts. Check thumbnail pixels, animation, startup, memory, packaging and update selection.
- `python3 tools/port_sources.py out` exports the three standalone source packages. `python3 tools/port_sources.py out --target unified` produces the combined production tree. Update the version and document paths when preparing subsequent releases.
- In a separate main worktree, update the exported production `src`, `ports`, `tools` and `CMakeLists.txt`. Keep the compact product README and combined licence. Check for removed files, preserve required copyright terms and compare the production code with the tested export. Keep reports, historical documents, tests and workflows here. Avoid merging the full archive history into main.
- Publish only the three installers and matching architecture-specific source packages. Preserve the Windows setup names used by the updater. Keep the full development revision reachable on this branch.

## Recovery

[Branch tips](history/branches.tsv) and [tags](history/tags.tsv) give the original names and full object IDs. To inspect an earlier branch, run `git switch --detach <commit>` with the corresponding ID. The archive commit connects all previous branch histories. The [development snapshot](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/11240dac7de50966b72931690c349ae4055dbf3b255443b48b7c9958a2eed068) includes the original workflow paths and development README.

[Release records](history/releases.json) preserve the release descriptions, dates, asset names, sizes and available digests. They exclude the binaries. Historical download links in archived documents may no longer work. [1.3.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/1.3.0) retains its original tag and packages.
