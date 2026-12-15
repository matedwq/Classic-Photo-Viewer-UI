# Native Windows installer (P6 / 0.0.5.1) and thumbnails (P7 / 0.0.5.2)

## Утверждённая последовательность разработки (решение владельца 2026-12-15)

**После 0.0.5 Stable (AVIF) — 0.0.5.1 (P6, нативный установщик), затем 0.0.5.2 (P7, нативные миниатюры Windows), далее 0.0.6 JPEG XL, 0.0.7 DNG/RAW, 0.0.8 Camera RAW, 0.0.9 профессиональные форматы, 0.1.0 глобальная оптимизация.**

Это решение заменяет порядок от 2026-12-10 и переносит прежние 0.1.1/0.1.2 вперёд без дублирования версий. До 0.0.5 Stable текущая разработка AVIF не меняется. Portable остаётся самостоятельным EXE; установленная версия и опциональный изолированный COM Thumbnail Provider используют общее нативное ядро и реестр квалифицированных форматов. Не заменяем/патчим/удаляем штатные DLL, не используем WIC/GDI+ для декодирования и сторонние runtime-кодеки. Все старые записи о порядке разработки являются историческими. Подробности: [PROJECT_PLAN.md](PROJECT_PLAN.md).


2026-12-10: owner requests installed distribution, default image associations, fast Explorer thumbnails, and elimination of third-party image codec dependencies. Owner asks whether replacing six Win32 DLLs with C++ is worthwhile. Architecture decision/recommendation: retain supported OS APIs; do not reimplement, replace, distribute, remove, patch, or bypass system DLLs. Minimize imports and keep platform-neutral image core. System libraries are not external image codecs. No WIC/GDI+ decode, no third-party runtime codec. Maintain compatibility through documented APIs, native x64, static CRT, import audits, scalar/SIMD fallback.

## Products and boundaries

- Portable ClassicPhotoViewer.exe remains single self-contained executable, no required extra files, registry writes or installation.
- Installed suite (proposed path C:\Program Files\Classic-Photo-Viewer-UI): ClassicPhotoViewer.exe, own ClassicPhotoThumbnail.dll (x64 COM server), uninstall component, LICENSE. One repository, version and native image core compiled statically into both binaries; no required shared decoder DLL or launching viewer per thumbnail.
- Split codec/image core from GUI/artwork/Win32 stream adapters; common supported-format registry and versioned internal API. No UI or original artwork in thumbnail handler.
- Shell extension implements IThumbnailProvider + IInitializeWithStream, returns requested-size 32-bit HBITMAP and correct WTS_ALPHATYPE; retain default COM process isolation (no DisableProcessIsolation). Bounded streams, independent per-request state, thread safety, no network, no source writes or arbitrary external executable launch. No installation/registration from portable viewer.
- Explorer owns thumbnail cache; do not modify cache DB directly. No private sidecars or writes beside photos. Windows cache writes and installer-managed program/registry writes are separate from strict source-read-only invariant. Optional own in-process bounded cache only if benchmark justifies it.
- User-selectable per-extension registration, only qualified formats. Register unique ProgIDs, OpenWithProgids, Capabilities/FileAssociations and RegisteredApplications, use quoted absolute open command, official default-app UI on Win10/11; do not bypass UserChoice or promise silent default assignment. Optional documented enterprise default associations XML/GPO for managed systems; not mandatory. Separate thumbnail registration, independent of default viewer. Save/restore previous thumbnail handler only when still owned by CPV; don't overwrite later third-party changes. Install/uninstall transactional and upgrade-safe, avoid replacing loaded DLL in place; notify shell; no forced Explorer termination or reboot by default.
- Do not remove Windows inbox codecs, system DLLs, WIC, HEIF/AV1 components or modify System32. User can uninstall optional third-party codec packs after functional comparison; CPV can replace viewer/Explorer thumbnail workloads for qualified formats, not automatically codecs needed by other applications. Universal WIC codec interoperability is separate optional future research, not required for CPV thumbnail pipeline.

## Performance work (required P7 foundations now; global P5 later)

P5.T1 common size-aware decode API and bounded stream/random access; requested dimensions/limits/cancellation; avoid full-size BGRA where possible. P5.T2 codec-specific fast paths: embedded EXIF/RAW/HEIF preview when valid and suitable, orientation/quality checked; JPEG scaled IDCT (1/2,1/4,1/8) and streaming/downsampling; TIFF reduced IFD/tiles when safe; PNG/WebP and others codec-specific subsampling/streaming where practical. No promise all formats support partial decode. P5.T3 SIMD downscale (scalar reference, SSE2/AVX2 runtime dispatch), alpha and orientation/color consistency; bounded memory/work/decompression limits, no huge preview allocation. Embedded previews are explicitly previews, not full-format qualification.

| Stage | Deliverable |
|---|---|
| P6.1 | Shared qualified format registry, native installer structure, versioned embedded viewer payload |
| P6.2 | Install, associations, Open With, documented default-app UI, upgrade/repair/uninstall and rollback |
| P6.3 | Clean install and upgrade tests, portable isolation, exact binaries/PE/About, RC and 0.0.5.1 Stable |
| P7.1 | Shared thumbnail core and bounded stream adapter |
| P7.2 | Native isolated COM DLL, class factory, bitmap/alpha, lifetime and ABI |
| P7.3 | Format-specific fast paths and latency/memory benchmarks |
| P7.4 | Optional DLL installer payload, per-extension Explorer registration, cache, upgrade from 0.0.5.1, rollback |
| P7.5 | Security, real Explorer integration, performance and RC; 0.0.5.2 Stable |

Proposed substage labels may be refined at implementation; PROJECT_PLAN.md is authoritative. P6 installs only the viewer initially. P7 adds the optional first-party DLL, not a viewer runtime dependency. Qualify thumbnails only for already supported formats. Subsequent JPEG XL/RAW/professional releases extend the shared core and registry, rebuild all three binaries from one revision and replay the installer/shell gates. No source writes, no automatic checksums, no unsupported associations. Required performance foundations move into P7; whole-project P5 stays at 0.1.0. Establish reproducible thresholds from baseline (100/1k/10k files, 96/256/512/1024 thumbnail sizes, 12/24/48MP and malformed inputs, cold/warm cache, p50/p95, throughput, working set, concurrency and Explorer responsiveness). No unsupported speed promises.

Microsoft official references:
- https://learn.microsoft.com/en-us/windows/win32/shell/building-thumbnail-providers
- https://learn.microsoft.com/en-us/windows/win32/api/thumbcache/nn-thumbcache-ithumbnailprovider
- https://learn.microsoft.com/en-us/windows/win32/api/thumbcache/nf-thumbcache-ithumbnailprovider-getthumbnail
- https://learn.microsoft.com/en-us/windows/win32/shell/thumbnail-providers
- https://learn.microsoft.com/en-us/windows/apps/develop/windows-integration/default-apps-platform
- https://learn.microsoft.com/en-us/windows/win32/shell/default-programs


# P3.1a — Native RIFF/WebP container

P3.1a implementation pending CI: native C++23 structural parser, offsets into immutable bytes, simple VP8/VP8L, VP8X, ICC/EXIF/XMP ranges, ALPH, ANIM/ANMF geometry, durations, loop count, blend/dispose. 256MiB input/canvas, 4096 frames, 65536 chunks. Checked sizes, little-endian arithmetic, zero padding, known reconstruction ordering, no duplicate images, dimensions/canvas checks. Conservative strict policy rejects trailing bytes and nonzero reserved fields; VP8L alpha hint advisory. No entropy/pixel validation, no WebP dispatch/UI extensions yet. Test-only libwebp encoder 24 static files, native synthetic structural/truncation/limit tests; 30 CTest expected and prior regression mandatory. Reference libraries not linked in production. Independent animation writer qualification later. Specs: https://developers.google.com/speed/webp/docs/riff_container and https://developers.google.com/speed/webp/docs/webp_lossless_bitstream_specification . Next P3.1b VP8L native lossless decode, then VP8 lossy, alpha, animation, GUI/read-only and final. Main stable0.0.2.1 untouched.

Historical owner agreement 2026-12-10 (superseded by 2026-12-15 roadmap): ALL planned codecs in portable EXE first, then thumbnail module and installed suite. No system DLL reimplementation, no early COM/installer work. P5 performance foundations may support portable codecs; P7 integration only after codec scope complete.


## P3.1b.1 — Native VP8L single-group entropy core (CI pending)

P3.1a PASS run48477655376, source 71ad00c6f164b07d58a8003469c81d3640392c0b1ce01a54a8b99f48b073ad61, Windows/Linux30/30; native6 valid structures and312 rejected, independent libwebp24/24 containers, TIFF3412/3412 and237 malformed, PE AMD64 0.0.2.1 819200 bytes. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48477655376/artifacts/16369218050) · [container oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48477655376/artifacts/16369516975). Optional Pillow JPEG SKIP.

New src/webp_lossless.cpp/.hpp: own bounded LSB field reader and canonical prefix codes (simple/normal, repeat16/17/18, optional code-length token limit, full tree/single leaf checks), single prefix group, BGRA literals, LZ77 length/distance, standard 120-neighbor map, overlapping copies, zero-initialized color cache bits1..11, version/dimensions/256MiB raster/input bounds. No transforms or spatial multiple-group decode yet; no dispatch/GUI claim. Native 32 constant fixtures and truncation/unsupported tests, independent handcrafted24 fixtures decoded by libwebp and analytical BGRA, full regression31 CTest expected. Spec https://developers.google.com/speed/webp/docs/webp_lossless_bitstream_specification (sections 3,5,6; own implementation, standard numeric format tables). Reference libwebp test-only. Next P3.1b.2 spatial entropy groups and inverse transforms with actual independent encoder corpus; separate substeps as needed. Main0.0.2.1 untouched.
