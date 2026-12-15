# Direct AVIF SDR decoding scope — P3.3g.2b

The `decode_avif_direct_primary` core API produces an owned, opaque, straight
BGRA raster from a supported direct `av01` still primary. It is not connected
to the viewer's production format dispatch yet. Stable version remains 0.0.4.

## Processing order

1. Parse the bounded AVIF container and assemble the primary item's extents.
2. Reject deferred item dependencies and presentation properties.
3. Reconcile av1C, sequence, pixi and ispe with the visible frame dimensions.
4. Resolve and validate the display color policy below.
5. Decode using the original AV1 sequence: entropy, reconstruction, Deblock,
   CDEF, super-resolution, restoration and active film grain.
6. Apply the resolved display color fields to the completed raster context.
7. Convert its nonlinear SDR sample values to 8-bit BGRA, with alpha 255.

Container metadata must not alter AV1 film-grain processing. In particular,
identity-matrix grain behavior is determined by the bitstream sequence before
the display matrix is selected.

## Color policy

This is a deliberately conservative decoder subset and compatibility policy,
not a claim to implement every MIAF or AV1-ISOBMFF conformance rule.

| Declaration | Behavior |
| --- | --- |
| No colr | Use the AV1 sequence primaries, transfer, matrix and range |
| Matching nclx and sequence | Accept |
| Sequence CICP value 2 | Complete it from the corresponding nclx field |
| nclx CICP value 2 | Preserve the corresponding specified sequence field |
| Both sides specified and different | Explicit unsupported result |
| nclx range differs from sequence range | Explicit unsupported result |
| More than one nclx | Malformed declaration |
| Any ICC colr, alone or together with nclx | Unsupported until color management is implemented |
| Unknown colr type, even nonessential | Unsupported; no guessed color interpretation |
| CICP value greater than 255 | Unsupported; never truncate to eight bits |

Absence of colr uses a sequence-based compatibility fallback. It does not
assert the MIAF default-color interpretation. If matrix remains unspecified
(2), conversion uses the g.1 BT.601 policy. Unspecified chroma position is
centered; explicitly signaled positions use the existing bilinear policy.

Supported conversion matrices are 0, 1, 2, 4, 5, 6, 7 and 9. Identity matrix
requires no chroma subsampling for a three-plane image. Supported transfer
identifiers are 1, 2, 4, 5, 6, 7, 13, 14 and 15. PQ/HLG and other unsupported
transfers are deferred. The converter does not transform transfer functions,
primaries or gamut and does not apply ICC or HDR tone mapping. Its output is
nonlinear code values, not guaranteed color-managed sRGB.

## Presentation and dependency admission

The existing structural inspection parser remains usable for a wider set of
files. The new pixel entry point applies additional checks before decoding:

- A direct av01 primary only; still-frame/header constraints remain those of
  the qualified native AV1 path. Configuration delay is deferred.
- References involving the primary are deferred, including auxl, prem, dimg,
  thmb and unknown types. Incoming cdsc from an Exif or MIME metadata item is
  allowed. References wholly unrelated to the selected primary are ignored.
- Primary auxC, clli, mdcv, cclv, amve, reve and ndwt are deferred even when
  marked nonessential. Presentation groups (grpl) are also deferred.
- All clap, irot and imir properties are deferred, including identity values.
  A nonzero square pasp is allowed; other pixel aspect ratios are deferred.
- Configuration OBUs may contain the already checked optional sequence
  header and padding only. Item OBUs may contain sequence, empty temporal
  delimiter, frame header, frame, tile groups and padding. Metadata and other
  unhandled OBU semantics are deferred. Native frame/tile validation still
  enforces order, counts and complete tile coverage.
- Unknown essential properties are rejected by the existing parser. Other
  unknown nonessential properties remain ignored; unknown color types are
  the explicitly narrower exception described above.

Alpha, grids, derived images, layer selection, full ICC/HDR handling, geometric
transforms and production GUI integration remain later-stage work. No image
is fabricated on a failure.

## Errors, bounds and validation

New direct admission throws AvifUnsupported for deferred features, and uses
runtime_error for malformed input. The shared HEIF parser retains its existing
exceptions, including runtime_error for some unsupported structural features
such as protected/external items or construction method 2. Therefore probe
exit 2 means invalid input or a structural/I/O error, not a universal formal
conformance verdict; exit 3 identifies the new explicit unsupported scope.

Existing checked input, item, OBU and raster budgets apply. The wrapper does
not remove inherited reconstruction memory limits or copies; whole-pipeline
peak memory/performance qualification remains P3.3i. The probe reads immutable
input, refuses input/output aliases, and creates output after successful decode.

Mandatory qualification combines focused C++ admission tests, original real
AVIF containers, independently authored containers around real AV1 payloads,
exact Fraction-based BGRA references derived from independently qualified
decoded planes, and explicit malformed/unsupported files. Windows replays the
same generated containers and checks the recorded exact raster SHA256 values.
The fixed matrix contains 96 positive containers (58 originals, 13 grain,
25 other authored), 51 classified negatives (7 malformed, 44 unsupported),
3374221 BGRA pixels and 34 required coverage features. All 72 distinct source
and rewritten payload headers require independent CICP/range/chroma/profile
proof: 31 existing independent records and 41 new external header traces.
Windows verifies the transferred raw trace hashes as well as the proof set.
A full-range 4:4:4 active-grain control must produce a different BGRA result
if identity clipping is incorrectly applied before grain; a zero-difference
control fails qualification. Both external decoders must preserve its samples.
The existing AV1 color hash and all earlier AV1/AVIF gates remain mandatory.

## Specification and implementation references

- [AVIF v1.2](https://aomediacodec.github.io/av1-avif/v1.2.0.html): item
  configuration, visible dimensions, metadata properties and square pixels.
- [AV1-ISOBMFF v1.3, section 2.3.4](https://aomediacodec.github.io/av1-isobmff/v1.3.0.html#av1codecconfigurationbox-semantics):
  sample-entry CICP/range consistency and completion of unspecified fields.
- [Pinned libavif reader](https://aomedia.googlesource.com/libavif/+/af93d6670e923ac8acac739b23ac1ec179418701/src/read.c):
  interoperability context for sequence fallback and container color selection.
  No libavif implementation is included or linked in production.
