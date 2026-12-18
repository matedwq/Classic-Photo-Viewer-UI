# P7 native thumbnail implementation and qualification contract

The optional native thumbnail component shares the viewer's production
decoders. The P7 installer owns its machine-wide registration. The portable
viewer remains independent of it. This contract records resource limits and
the required Windows tests for 0.0.5.2.

## Production architecture

`ClassicPhotoThumbnail.dll` is a native C++23 COM server. It exports
`DllGetClassObject` and `DllCanUnloadNow`, and implements `IUnknown`,
`IInitializeWithStream`, `IThumbnailProvider` and `IClassFactory` without ATL or
an external production codec. It statically links the maintained `cpv_codec`
through `cpv_thumbnail_core`; it does not maintain copied decoder sources.

The project-owned CLSID is `{FD222548-4EDF-4680-8A28-354F72EFD8AD}`. The installer
owns registration under the standard thumbnail-handler slot
`{E357FCCD-A995-4576-B01F-234630154E96}` with `ThreadingModel=Apartment`. There are
no self-registration exports and no `DisableProcessIsolation` value. The
ordinary Windows thumbnail cache and default surrogate hosting are retained.
There is no project service, persistent worker, custom cache or file-path
fallback in the provider.

The supplied `IStream` is retained once, read from offset zero, and released
with the COM object. Only `Stat`, `Seek` and `Read` are used. The provider never
calls stream writes, file opens, ACL APIs, ADS writes, or file checksum APIs.
Ordinary format-integrity checks inside the existing codecs (for example PNG
CRC) remain part of native decoding. All exceptions are caught at the COM ABI.
Failure leaves `HBITMAP=nullptr` and `WTSAT_UNKNOWN`.

The portable core consumes native straight BGRA and emits a separate type for
top-down premultiplied BGRA. Exact rational area integration includes alpha
before the one final channel rounding. Hidden colors under zero alpha cannot
bleed into the thumbnail. EXIF orientations 1–8 operate without allocating a
second full source raster. Native TIFF/HEIF/AVIF transforms are not applied
twice. Dimensions preserve aspect with nearest integral short-axis rounding;
the image is never enlarged or padded. The caller owns the returned 32-bit DIB
section and releases it with `DeleteObject`.

## Admission and memory

| Control | Limit / behavior |
| --- | --- |
| Encoded stream | 64 MiB read budget. Known 64–256 MiB inputs over budget get a 16-byte signature check and only TIFF-family RAW files (CR2, NEF, NRW, ARW, PEF) can continue through a bounded JPEG prefix after checking the TIFF directory. Larger inputs rejected before reading. Unknown lengths bounded while reading |
| Decoded selected image/canvas | 16 Mi pixels; source axis at most 65,536 |
| Coded JPEG or unselected master metadata | 64 Mi pixels; useful only when reduction/preview avoids a large selected raster |
| JPEG reduction | Shared native entropy/color path; IDCT denominators 1, 2, 4 or 8 |
| Encoded decode work | 256 Mi pixel work units; progressive scans and selected graph dependencies are charged |
| Resize work | At most 64 Mi source/output interval intersections |
| Output | Requested edge clamped to 1–1,024; at most 4 MiB BGRA |
| Metadata | At most 4,096 entries; TIFF at most 16 followed image directories |
| Animation | Default 64 frames where the container is inspected; APNG retained frame/poster BGRA sum at most 16 Mi pixels |
| Per-host concurrency | Two active requests, eight FIFO waiters, five-second admission wait |
| Cancellation/deadline | Cooperative checks at stream, metadata, decode boundaries and resize rows; 15 seconds from COM call entry |

The active limit counts executing threads. During synchronous IStream I/O,
COM can dispatch a nested request on the same apartment thread. That request
borrows the suspended caller's permit only on that thread. It cannot run in
parallel with the caller. A chain allows four frames total, rejects a duplicate
provider instance, and caps each nested input at 4 MiB (12 MiB additional
logical input per active thread). Ordinary callers retain the 64 MiB limit.
The COM probe covers nested extraction, rejection at the depth limit, and
six independent callers sharing two slots.

The 15-second check is **not a hard interruption inside a codec**. A bounded
native decode that crosses the deadline is rejected at the next check. The
Shell also owns its extraction timeout and surrogate lifecycle. Queue overflow,
queue timeout, cancellation, unsupported input and malformed input are explicit
failures; waiting requests do not read or allocate the input image.

These controls are **not a total process RSS ceiling**. The existing JPEG
decoder enforces a 256 MiB combined budget for its coefficient arrays, planes
and output. Progressive coefficients are retained at coded resolution: an
aligned 48 MP 4:2:0 image needs about 288 MB for coefficients alone and cannot
use that path under the shared budget; a usable embedded preview avoids it.
An aligned 24 MP 4:2:0 image needs about 144 MB of coefficients plus about
2.06 MB of reduced planes/output at `/8`. A 48 MP sequential 4:2:0 `/8` decode
uses about 4.13 MB of logical planes/output, excluding encoded input and
allocator/runtime overhead.

APNG currently uses the maintained full animation parser with a preflight cap
of 64 MiB **total retained BGRA**, then selects the default image. Temporary
RGBA16 PNG inflate data can reach approximately 128 MiB; source, synthetic PNG
and compressed copies can bring a logical peak to approximately 320 MiB per
request before allocator/runtime overhead. Two concurrent requests can use
several hundred MiB. The native HEIF/AVIF reconstruction limits also remain in
force. Actual Windows client and surrogate memory must be reported from the
Windows gates, without presenting these admission controls as a measured or
enforced RSS cap.

## Format paths and registration eligibility

The maintained format registry remains the sole production source of extension
associations. Its thumbnail flags must remain false until the corresponding
format and Windows/installer gates have passed. The existing 15 extensions are
covered by these implementation paths; this list does not add new formats.

| Extensions | Extraction path | Current focused fixture coverage |
| --- | --- | --- |
| `.bmp` | Bounded native opaque BMP | Aspect, exact authored pixels, hostile dimensions |
| `.jpg`, `.jpeg` | Validated Exif IFD1 preview or shared reduced IDCT. Standalone JPEGs can show complete MCU rows or a complete progressive DC pass. Embedded JPEG streams remain strict. | 48 MP sequential image, embedded preview, progressive/baseline pairs, all eight orientations, malformed scans |
| `.png` | Bounded native PNG | Exact alpha/premultiplication, all eight EXIF orientations, CRC/truncation |
| `.apng` | Bounded maintained APNG parser; default image | First/default pixels, preserved alpha; no partial-decode performance claim |
| `.gif` | Validated bounded container; decode first display frame and native canvas | Static and animated first frame, transparency, truncation |
| `.webp` | Parse native container, decode first still/frame, use native canvas | Lossless still/animation and alpha; native lossy codec remains shared |
| `.tif`, `.tiff`, `.btf`, `.tf8`, `.bigtiff` | First native image or smallest suitable reduced IFD with compatible declared alpha | Classic/BigTIFF, alpha/orientation, associated/unassociated preview equivalence, mismatch/malformed fallback, complete 24 MP RGBA and 48 MP gray deflate masters with reduced IFDs |
| `.heic`, `.heif` | Smallest suitable direct `hvc1` `thmb` linked to real primary, then bounded native primary fallback | Real encoded 24/48 MP grid masters, smaller preview choice, rotation/mirror, selected dependency/color/geometry rejection |
| `.avif` | Smallest suitable direct `av01` `thmb` through maintained selected-item graph API, then bounded native primary fallback | Real 8/10/12-bit AV1, independent decoder agreement, 24/48 MP grids, alpha, transforms and fallback/rejection cases |

Preview selection uses each preview's own color, alpha and ordered transforms;
it does not inherit unspecified orientation or rewrite `pitm`. A preview must
be large enough for the requested edge, preserve displayed aspect (allowing
only integral one-pixel aspect rounding), fit the resource limits and preserve
the primary's alpha presence. Unknown selected dependencies are rejected.
HEIF thumbnail scope is direct `hvc1`; AVIF thumbnail scope is direct `av01`.
Primary flat grids and alpha remain the maintained native decoder's scope.
Absent or unsuitable previews leave a bounded primary path; originals above
the 16 Mi-pixel raster cap can therefore fail when no admitted preview exists.
ICC/HDR mapping, new codecs and image sequences have not been added.

## Portable evidence and commands

`tools/thumbnail_targets.cmake` is an integration fragment. Include it after
`cpv_codec` and `cpv_jpeg_scalar_test` are defined. It adds five portable CTests,
the standalone decode probe, the Windows DLL, the COM ABI CTest and two Windows
probes. It also renames the new `decode_jpeg_reduced` symbol in the existing
scalar-only test archive so the ordinary native/scalar parity target continues
to link. Root adds DLL VERSIONINFO and final PE policy.

```text
ctest --test-dir BUILD --output-on-failure -R ^native_thumbnail_
python tests/thumbnail_qualification.py --probe BUILD/thumbnail_decode_probe --out FIXTURES/base
python tests/thumbnail_heif_qualification.py --probe BUILD/thumbnail_decode_probe --ffmpeg FFMPEG --out FIXTURES/heif
python tests/thumbnail_avif_qualification.py --probe BUILD/thumbnail_decode_probe --ffmpeg FFMPEG --out FIXTURES/avif
```

The functional fixture inventory is exact: base **32 positive / 9 negative**,
HEIF **6 / 8**, AVIF **17 / 14**. The producer persists immutable encoded inputs,
independent premultiplied BGRA references, native output hashes, source/trace
proofs and a same-run manifest containing actual revision/run/attempt. Upload
each complete family directory recursively. Independent tools are test-only:
Pillow encodes authored matrices; Fraction computes the raster oracle; FFmpeg
encodes HEVC/AV1 and decodes independent native planes. AVIF also requires
libdav1d/libaom plane equality. Local Pillow is 13.0.0; producers record actual
tool versions. Required FFmpeg capabilities are libx265/libaom encoders,
libdav1d/libaom decoders, HEVC/AVIF/rawvideo support and `trace_headers`.

The large generated cases are functional admission/path tests. They are not a
representative photographic latency benchmark. No speed ratio, cold-disk
latency or SIMD claim is inferred from them.

## Windows evidence and installer boundary

`thumbnail_com_tests` takes the absolute DLL path. It checks COM identity,
aggregation rejection, once-only initialization, read-only stream behavior,
explicit failures, DIB ownership after provider destruction, server/object
lifetime and unload, six concurrent requests with at most two active reads,
stream release and GDI-handle balance. The PowerShell replay pins its complete
73-check inventory. Authored top-down and bottom-up 3-by-2 DIB controls verify
explicit top-down `GetDIBits` readback, including partial and zero alpha; the
bottom-up control is rejected when provider memory must itself be top-down.
The test does not infer row order from the height returned by `GetObject`.

`tests/thumbnail_windows.ps1` takes `-Dll`, `-Probe` (thumbnail_com_probe),
`-ComTests`, `-Fixtures`, `-Family` and `-ReportPath`. It requires Windows
PowerShell 5.1, exact family case order/counts, same-run fixture/SHA binding,
exact independent HBITMAP hashes and rejection with no output. Each family
also runs read-only and deny-write ACL cases with ADS sentinels. Only private
test copies receive protection setup; original fixtures and source bytes are
never modified by the provider.

`tests/thumbnail_shell_windows.ps1` takes the installed/qualified DLL and hash,
`-ShellProbe`, `-DirectProbe`, `-Fixtures`, `-CaseId`, and `-ReportPath`.
Use a standard 256-pixel case such as `heif-48mp-thumbnail`. It creates four
distinct protected copies by default, requests them concurrently through the
actual `IThumbnailCache`, then requires `WTS_INCACHEONLY` to succeed. A process
monitor must observe the exact DLL path inside `dllhost.exe`; the client must
not load the provider. The report retains that PID, actual surrogate peak
working set/commit and separate client working set.

The Shell harness never registers a handler. Normally it consumes the optional
installer's owned, qualified machine-wide association. For an isolated test scope,
the registration owner may prepare a fresh, conflict-checked mapping and pass
`-TemporaryTestExtension .cpv<hex-run-id>a<attempt>`. That mode is labeled
separately and cannot authorize production format eligibility. It still uses
the production CLSID and exact DLL path. The registration owner must restore
its temporary keys and must not overwrite a foreign handler or existing class.

Windows owns the persistent cache encoding. Direct COM output must match the
independent pixel oracle exactly. The Shell gate checks cache geometry/alpha
and reports exact cold/cached equality, retaining both raw bitmaps; it does not
invent a Microsoft guarantee that a cached bitmap is stored losslessly.

Installer integration must separately cover optional consent, format flags,
existing-handler coexistence, owned-value journaling, upgrade/repair/uninstall
and rollback. Include a provider already mapped in `dllhost`: replacement or
removal must succeed safely or preserve the old installation/report a deferred
operation. Never terminate Explorer or a shared surrogate to replace the DLL.

### Parallel Shell cache regression

[Windows integration](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49759093507)
verified source protection and the independent direct pixel oracle with four
concurrent HEIF cache requests. A previous provider could wait for its own
suspended STA caller during stream access. The nested-stream regression holds
the outer call open, verifies bounded progress, and rejects excessive recursion.

[Repeated Windows checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49760944330)
used the same DLL with SHA-256
`b4fd4085112ef7d4efabd1d232ff17a817b4c2cc3606e080eeb41aa322b970a2`
on three disposable Windows Server 2022 hosts. Each ran six batches of four
distinct copies of the HEIF 48 MP preview fixture at edge 256. All 72 forced
extractions and 72 cache-only reads succeeded and their pixel hashes matched
in pairs. Forced extraction median / p95 was 32.63 / 57.78 ms. Cache-only
median / p95 was 0.49 / 1.38 ms. Maximum observed surrogate peak working set
was 15,765,504 bytes. These are measurements for this preview path and host
class. The full gate separately checks the exact release DLL.

## Microsoft primary references

- https://learn.microsoft.com/en-us/windows/win32/api/thumbcache/nf-thumbcache-ithumbnailprovider-getthumbnail
- https://learn.microsoft.com/en-us/windows/win32/api/propsys/nf-propsys-iinitializewithstream-initialize
- https://learn.microsoft.com/en-us/windows/win32/shell/thumbnail-providers
- https://learn.microsoft.com/en-us/windows/win32/shell/thumbnail-provider-guidelines
- https://learn.microsoft.com/en-us/windows/win32/api/thumbcache/nf-thumbcache-ithumbnailcache-getthumbnail
- https://learn.microsoft.com/en-us/windows/win32/api/thumbcache/ne-thumbcache-wts_flags
- https://learn.microsoft.com/en-us/windows/win32/api/objidl/nf-objidl-isequentialstream-read
- https://learn.microsoft.com/en-us/windows/win32/api/combaseapi/nf-combaseapi-cotestcancel

HEIF relationship direction is also independently documented by the format
implementation's reader API:
https://github.com/nokiatech/heif/wiki/III.-HEIF-Reader-API-and-Usage-Examples
