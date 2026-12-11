# P1.1 — Native UI and BMP baseline (0.0.1.0 development)

Implemented: Win32 window, file dialog, command-line and drag/drop opening, BMP folder navigation, fit/zoom, in-memory rotation, GDI pixel display, own 24/32-bit BI_RGB BMP decoder, CMake, decoder tests and CI.
Not yet implemented: exact classic toolbar artwork/layout, slideshow, panning, asynchronous load, DIB containers, other BMP variants, JPEG/PNG/etc., install/uninstall and associations, version resource, HDR, legacy OS qualification.
Initial safety budget: 256 MiB input and 256 MiB decoded pixels, not a final size limit.
Rotation is display-only; source files are never modified.
Build/test status: P1.1e baseline passed Windows and Linux (1/1 each); Windows EXE published. No OS compatibility or release claim.
Next: inspect CI, qualify P1.1 and start native PNG/DEFLATE and JPEG core after UI baseline.

## Requirements revision
P1.2: classic UI without save, export or delete controls. P1.3: strict read-only access, transient in-memory transformations, SHA-256/size/last-write/metadata/folder-content invariance tests and write-denied sources. OS-managed last-access timestamps are outside the viewer's control.
P7.1–P7.6: supported legacy retirement investigation, native installer, all implemented file associations, Explorer integration, GPO/RDS, and post-Windows-update qualification. Physical removal of the original component remains unverified and must not rely on protected-file replacement. Current BMP rotation is already memory-only; full invariant qualification is pending.

## P1.1a — SHA-256 checkout qualification
Run 48255166034 reached both dedicated self-hosted runners but failed before compilation: `fatal: mismatched algorithms: client sha1; server sha256`. Replace checkout action with explicit SHA-256 initialization and authenticated exact-commit fetch, verify HEAD equals triggering SHA, use isolated run directory. 

## P1.1b — Native Windows checkout
Run 48268124891: Ubuntu Git 2.43.0 verified exact SHA-256 HEAD, CMake/build passed, native_bmp passed 1/1. Windows failed before Git execution because bash was unavailable. Use Windows PowerShell for checkout, explicit native command exit-code checks and transient masked authorization; retain successful Linux path unchanged. Windows compilation and executable artifact remain unverified. P1.2 gated on Windows build and tests.

## P1.1c — Windows CI process execution policy
Run 48268639528: Linux passed exact checkout, GCC 13.3.0 build and native_bmp 1/1. Windows PowerShell launched but refused the runner-generated local .ps1 before Git execution (PSSecurityException, scripts disabled). Use explicit Windows PowerShell custom shell with process-scoped RemoteSigned, no profiles and noninteractive mode; no machine/user policy changes. Preserve higher-priority GPO restrictions. Explicitly propagate native CMake/CTest exit codes in custom shell. Windows build still pending. P1.2 remains gated on Windows success.

## P1.1d — Runner script extension correction
Run 48268962953: Linux exact checkout/build/native_bmp 1/1 passed. Windows failed before script execution because the custom shell token `powershell.exe` generated an extensionless temporary file rejected by `-File`. Verified upstream actions/runner ScriptHandlerHelpers.cs: the extension mapping recognizes `powershell` and `pwsh`, not `powershell.exe`. Use `powershell` with the same process-scoped RemoteSigned policy and quote the script path. No system policy or application source changes. Windows compilation and artifact remain pending.

## P1.1e — Windows build-tool discovery
Run 48269337730: both platforms passed exact SHA-256 checkout. Windows Git 2.56.1, PowerShell RemoteSigned process policy confirmed; CMake not resolved in service PATH. Linux build/native_bmp 1/1 passed. Discover installed CMake >= 3.24 and paired CTest via PATH, VS 2022 vswhere and common system/tool paths; invoke explicit executable paths and retain VS 2022 x64 generator. No automatic installs or system PATH changes. Windows compilation still pending. Other project workflow was unavailable for comparison.

## P1.1e acceptance
Run 48269636605 succeeded on Windows and Linux. MSVC 19.44.35230, CMake 3.31.6-msvc6 from C:\BuildTools2022; GCC 13.3.0. Exact SHA checkout, build and native_bmp 1/1 on both. Windows artifact 16266391884. GUI runtime and legacy OS not yet qualified.

## P1.2a — Classic interface baseline
Own GDI-drawn icon buttons, centered bottom toolbar, DPI-scaled dimensions, View menu, actual size, fullscreen (F11/Esc), timed slideshow (F5, 3 seconds, wraps, stops on unavailable image), bounded drag panning. No save/delete or source mutation. Existing BMP scope unchanged. CI pending; interactive visual/keyboard/slideshow testing and exact visual parity are not yet qualified. Remaining P1.2 work includes hover/tooltips, visual polish and runtime smoke tests. P1.3 strict read-only acceptance follows.

## P1.2a.1 — Win32 command identifier fix
Run 48270312945: exact checkout and toolchain configuration passed on both platforms. Linux native_bmp passed 1/1. Windows MSVC compilation failed in main.cpp: C2872 ambiguous `Escape` (Win32 GDI function vs command ID) and follow-on C2070 in ACCEL array sizing. Rename the command ID to CmdExitFullscreen at its declaration, WM_COMMAND case and accelerator entry. No change in numeric ID, key binding, rendering, image access or decoder. Requalification pending; no new EXE or interactive GUI result from failed run.

## P1.2a.1 acceptance
Run 48271046711 passed Windows and Linux (native_bmp 1/1 each); Windows artifact 16266693119. Interactive GUI behavior is not yet qualified.

## Scope revision (2026-12-09)
Visual reference is Windows 10 classic Windows Photo Viewer, not Windows 7. Legacy OS compatibility targets remain unchanged. Current milestone is a portable single EXE only; default associations are deferred. No installer, registry changes or removal of the original viewer in current scope.

## P1.2b.1 — Windows 10 graphics capture and icon embedding
Native C++ build-only extractor maps local PhotoViewer.dll as data, enumerates icon groups and PNG/bitmap resources, produces original byte arrays and inventory with source OS/version/SHA256. Candidate group 0 is embedded as RT_GROUP_ICON/RT_ICON via generated RC and checked frame-by-frame against source bytes. Source artwork not committed; generated arrays remain in runner build directory. Candidate identity needs visual/ID qualification; toolbar assets are not yet integrated, and lossless compression optimization is pending. No runtime DLL dependency, no registry changes. CI pending.

## P1.2b.1 acceptance
Run 48272356730 passed both platforms, BMP 1/1 each; Windows 10 IoT Enterprise LTSC build 19044. Three icon groups (named 0, numeric 3005 and 3009), 16 frames per group, 119 PNG/bitmap payloads. Embedded candidate group 0 frame metadata and bytes verified exactly; artifact 16266943234. Visual identification and compression still pending.

## P1.2b.2 — Original graphics identification
Native capture tool adds strict PNG chunk bounds and IHDR inventory (dimensions, bit depth, color type, interlace, IDAT bytes), byte-exact icon group comparisons and duplicate byte accounting. Generate self-contained diagnostic HTML atlas from unchanged PNG payloads and TSV catalog with source IDs; uploaded only as private CI diagnostics, no new app dependencies. No semantic button mapping guessed from numeric IDs. Application sources unchanged; actual visual mapping and compression await atlas review and CI. No system integration or source photo modification.

## P1.2b.2 acceptance
Run 48272857431 passed both platforms. 119 PNG assets, 114 unique, 761262 raw bytes, 637023 after exact deduplication (124239 saved). Three icon groups byte-identical, embedded icon frames 16/16 exact. All PNG 8-bit RGB/RGBA, noninterlaced. Atlas generated (artifact 16267388161); semantic visual mapping not yet reviewed.

## P1.2b.3a — Native lossless packing benchmark
Implement native raw/RLE/LZSS encoders and bounded decoders in portable C++23, no external codecs. Test roundtrip, random data, distance/length boundaries and malformed input on both platforms. Windows benchmarks per-asset and solid deduplicated streams at LZSS search depths 16/128/512, verifies all original byte payloads and references, generates packed_graphics.hpp locally and reports size including reference table. Icon PE resource stays unchanged. This is a benchmark, not a claim of maximum compression or integrated runtime artwork; Huffman/DEFLATE comparison, decoder overhead and semantic mapping remain pending. CI pending.

## P1.2b.3a acceptance
Run 48273454811 passed Windows/Linux 2/2 each and all original assets 119/119 byte-exact. Raw 761262, dedup 637023, individual RLE 641204, individual LZSS 715436, solid RLE 641091, solid LZSS depths 16/128/512: 380738/380691/380691 bytes. Selected LZSS with reference table 381643 bytes. Icon 16/16 unchanged. Actual app does not yet link packed artwork.

## P1.2b.3b.1 — Native Huffman and hybrid qualification
Implement deterministic native Huffman tree encoding and bounded decoding, and LZSS+Huffman with explicit intermediate length. Compare standalone and hybrid streams against prior candidates, count all headers, verify every reconstructed byte, retain best solid method. Add malformed tree, duplicate symbol, padding, truncation, and intermediate-size checks. Both platforms test native roundtrips. Standard DEFLATE and decoder/EXE overhead comparison are next, not implemented in this iteration. Visual mapping remains pending. CI pending.

## P1.2b.3b.1 acceptance
Run 48273957293 passed Windows/Linux 2/2; 119/119 original payloads and 16/16 icon frames exact. Solid Huffman 635610 bytes, LZSS+Huffman depths 16/128/512 363218/363166/363166 bytes; selected 364118 bytes including refs, 17525 bytes smaller than LZSS alone. No application integration yet.

## P1.2b.3b.2a — Native DEFLATE foundation
Implement RFC1950 zlib wrapper and native RFC1951 stored/fixed/dynamic decoder, Adler32 verification, exact bounded output, fixed-Huffman encoder with stored fallback. Compare depths 16/128/512 on original corpus. Independent zlib-generated fixed/dynamic/stored vectors, roundtrip, malformed headers, truncation, checksums, lengths. No third-party runtime dependency. Dynamic-Huffman encoder, independent encoder interoperability and real PNG IDAT qualification remain next; current encoder cannot claim maximum DEFLATE compression. CI pending.

## P1.2b.3b.2a result and P1.2b.3b.2a.1 — Windows test-name fix / real PNG IDAT qualification
Run 48274614573: Linux passed 3/3 (including native_deflate); Windows failed compiling tests/deflate_tests.cpp on ambiguous round({}) and round({1}) versus standard math round. No Windows benchmark or new artifact. Rename helper to checkRoundtrip; no DEFLATE algorithm change. GCC13 warned in std::vector spaceship comparison inside benchmark map; replace with explicit size-first byte comparator, maintaining exact deduplication. Extend benchmark to validate all captured PNG streams: chunk CRC32, bounded IHDR (8-bit noninterlaced RGB/RGBA), contiguous IDAT, exact inflated scanline size, Adler32, filter byte range, and native re-encode/roundtrip of filtered data. This does not yet implement PNG unfiltering/pixel rendering. Pending Windows/Linux requalification and fixed/stored benchmark; dynamic encoder remains next. No application UI or system integration changes.

## P1.2b.3b.2a.1 acceptance
Run 48275106701 Windows/Linux 3/3. Original PNG IDAT 119/119; CRC32/Adler32/scanline/filter values pass. 447923 compressed -> 2173531 filtered bytes. Filter counts 917/647/1426/72/1421. Solid fixed/stored DEFLATE 16/128/512: 360016/359975/359975 bytes, selected 360927 with refs; all resource bytes 119/119 and icons 16/16 exact. PNG pixel reconstruction not yet implemented.

## P1.2b.3b.2b — Dynamic DEFLATE encoder
Refactor LZ tokenization for fixed/dynamic sharing; build deterministic frequency-weighted bounded canonical trees, encode length repeats and dynamic headers, select smallest stored/fixed/dynamic stream. Explicit forced modes for benchmarks and test coverage, all depth 16/128/512 comparisons, independent Python stdlib zlib decode oracle in Linux CI only. No external runtime library. Maximum compression is not proven; length limiting is weight rescaling, not optimal package-merge. Current app does not yet embed packed assets. CI pending; next choose algorithm with actual linked EXE size and integrate artwork.

## P1.2b.3b.2b result / P1.2b.3b.2b.1 — Cross-platform test header fix
Run 48275751301: Linux 3/3, independent zlib 4/4 on a 100000-byte synthetic pattern (stored 100016, fixed 4000, dynamic/adaptive 3536). Windows failed compiling the test fixture writer because std::to_string lacked explicit <string>; no Windows benchmark or new artifact. Add required standard headers; preserve encoder and decoder unchanged. Expand independent Linux oracle to six deterministic fixtures (pattern, empty, repeated, random, full alphabet, dynamic sample), four modes each, exact outputs and forced block types. CI pending. Actual resource compression and linked EXE comparison still pending; no UI integration yet.

## P1.2b.3b.2b.1 acceptance
Run 48276222231: Windows/Linux 3/3; independent zlib 24/24; real PNG 119/119, resources 119/119 exact, icon 16/16. Dynamic DEFLATE depths 16/128/512: 342007/341952/341952 bytes; best 342904 with refs. Fixed 359975, hybrid 363166, LZSS 380691. No linked payload in previous app.

## P1.2b.3c — Linked EXE compression selection
Generate five byte-exact C++ asset packs (dedup raw, LZSS128, hybrid128, fixed DEFLATE128, dynamic DEFLATE128). Build diagnostic variants from same main.cpp/icon, static CRT and comparable compiler/linker options; use direct per-method decoding entry points, including split LZSS entry point. Each GUI EXE's diagnostic command reads original runner assets for verification only and compares embedded decoded bytes 119/119; verify icon 16/16 independently. Record actual uncompressed PE sizes versus baseline. Diagnostic EXEs stay on runner, only baseline and reports uploaded; UI still draws provisional buttons. This measures linked payload+decoder+common diagnostic overhead, not final polished production size. Prefer DEFLATE if smallest or near-smallest because PNG will share decoder. No registry changes. CI pending.

## P1.2b.3c acceptance
Run 48276897865 Windows/Linux 3/3; zlib 24/24. Linked EXE bytes baseline 370176, raw 1015296, LZSS 761344, hybrid 747008, fixed 751104, dynamic 732672. All five embedded packs 119/119 exact, all six icon groups 16/16 exact. Select native dynamic DEFLATE depth 128 and close compression research. Retain other methods as tools/tests.

## P1.2b.4a — Embedded graphics and native PNG pixel reconstruction
Production viewer optionally links selected generated C++ pack, directly invokes native DEFLATE only. Decode original noninterlaced 8-bit RGB/RGBA PNG with CRC, Adler, all five inverse filters, straight BGRA, RGB tRNS and bounds. APNG, indexed/grayscale, 16-bit, Adam7, ICC/gamma and general user PNG opening remain outside this step. Portable synthetic PNG tests; separate Windows WIC oracle compares source bytes and every BGRA sample against embedded native decoder, never linked into viewer. Standalone copied EXE self-checks 119 assets without source files. Diagnostic --graphics-preview displays internal assets with alpha composited for preview, left/right navigation. Actual toolbar mapping is not guessed; original controls remain provisional pending atlas/mapping. CI pending. Generated artwork stays on runner, not committed. No registry changes.

## P1.2b.4a acceptance
Run 48278019733 Windows/Linux 4/4; independent zlib 24/24; standalone EXE 119/119; WIC straight BGRA comparison 119/119, 554972 pixels, 2219888 channel bytes, all equal. PE icon 16/16. EXE 737280 bytes, artifact 16270514177. Native PNG is currently limited to embedded graphics.

## P1.2b.4b — Original toolbar sprites
Visual atlas from artifact 16271095538 inspected: four horizontal states (disabled, normal, hover, pressed) per control. Standard 96-DPI color sheets: Zoom 4019, actual/fit 4124/4179, previous 4006, slideshow 4000, next 4003, rotate left/right 4009/4012. 120-DPI sheets: 4239, 4245/4248, 4227, 4221, 4224, 4230/4233. Map exact resource IDs and dimensions in CI, crop lossless BGRA frames, alpha composite into render buffer without modifying originals; 64-frame synthetic tests and standalone actual-asset check. Seven owner-draw controls with hover/pressed/disabled states, zoom menu and fit toggle; deletion excluded. 100% and 125% original sizes, other DPIs scaled provisionally. Native Win32 comctl32 used for subclass only, not codecs. Original toolbar background, high contrast variants, exact fit icon semantics, zoom slider, tooltips and interactive visual checks still pending. No registry changes. CI pending.

## P1.2b.4b acceptance
Run 48278896477: Windows/Linux 5/5, zlib 24/24; toolbar IDs 16/16 and frames 64/64; original PNG 119/119 and WIC 2219888 channel bytes exact; icon 16/16. EXE 744448 bytes, artifact 16270753112. Interactive visuals not yet qualified.

## P1.2b.4c — Original toolbar background
Visual inspection of original PNGs from atlas: rounded caps 4146/4147, repeat strip 4148, separator 4149, raised central piece 4178; 125% counterparts 4260/4263/4266/4269/4272. Native C++ panel geometry, repeat strip tiling without re-encoding, straight-alpha software composition onto system button face, shared panel coordinates for parent and child owner-draw controls, native source dimensions at 96/120 DPI, provisional scaling elsewhere. Seven read-only commands, no delete. CI validates all 26 resource IDs/dimensions, synthetic panel geometry and alpha, actual panel construction and 56 button-state composites. This is proposed layout from verified artwork, not a pixel-exact original window screenshot; spacing, system color, high-contrast variants, zoom slider, DPI beyond 125%, focus and hover interaction still need visual qualification. No runtime external assets or registry modifications. CI pending.

## P1.2b.4c acceptance
Run 48279683073 Windows/Linux 5/5, zlib 24/24, source ID mapping 26/26, toolbar 64/64, background 2/2, composites 56/56, PNG/WIC 119/119, icon 16/16. EXE 749568 bytes, artifact 16271910770. Interactive parity not yet established.

## P1.2b.5a — Visual reference capture and rendered client qualification
Refactor production WM_PAINT to reusable paintClient; diagnostic-only cpv_visual_probe uses same HWND layout and native drawing functions, offscreen DIB and synthetic BMP, 96/120 logical DPI, four distinct normal/disabled/hover/pressed states each, actual child bounds and fixture presence checks. Captures written only by separate test executable, not production viewer. Attempts original Windows 10 reference via explicitly launched rundll32 PhotoViewer.dll with synthetic fixture; restrict to matching PID/title, bounded discovery and WM_PRINT, validate fixture colors; if session or printing cannot provide reference, log SKIP (not PASS). No desktop or unrelated window capture. Eight client BMPs and geometry report uploaded privately; original capture optional. This is controlled rendering, not live input or exact original pixel parity. Compare screenshots and adjust UI in next iteration; no registry or source photo writes. CI pending.

## P1.2b.5a acceptance
Run 48280455184: Windows/Linux 5/5, zlib 24/24, 8/8 rendered client captures at logical 96/120 DPI, all bounds valid, PNG 119/119 and icon 16/16. Original reference SKIP: Session 0 matching window unavailable. EXE 750080 bytes. Artifact 16272001756 contains captures; normal 96 DPI reviewed, original-style toolbar visible with seven controls, no delete. No exact original window comparison or live input qualification.

## P1.2b.5b / P1.2c initial — UI contract and English tooltips
User corrected top menu requirement: File and View, as currently implemented; Open under File. Exclude Print, E-mail, Burn and Delete; all tooltips English only. Keep existing File/View command sets and seven bottom buttons. Native comctl32 tooltip registration (TTF_IDISHWND/TTF_SUBCLASS), English literal strings, dynamic Actual size/Fit to window, disable tooltips in full screen, no source writes. Diagnostic HWND checks exact top-level menu labels and five allowed submenu commands, seven toolbar controls, seven tooltip registrations and eight distinct tooltip texts (including both fit states). Actual hover timing/appearance and original screenshot parity remain unqualified; no attempt to force interactive session or change registry. CI pending.

## P1.2b.5b result / P1.2b.5b.1 — Win32 Tooltip Compatibility
Run 48281520394: Linux 5/5 and zlib 24/24. Windows compilation, standalone graphics 119/119, frames 64/64, backgrounds 2/2, composites 56/56 and WIC pixel comparison 119/119 passed. Visual probe exited 2 at CreateWindowW; all later Windows tests and artifact publishing skipped. Root cause not proven: tooltip initialization inside WM_CREATE could return -1, and current TOOLINFO size might not be accepted by legacy common controls. Move tooltip initialization after successful main window creation. Try V2, V1, full TOOLINFOW sizes on independently created tooltip windows; use the accepted size consistently for retrieval and updates. Record stage, errors, registration counts and selected size in diagnostic-only report, including main window creation failures. Main viewer remains usable if tooltip initialization fails, but CI requires all seven tool registrations and eight English texts. No change to File/View menu or seven read-only controls. No production log writes. Zoom/navigation deferred until successful requalification. CI pending.

## P1.2b.5b.1 acceptance
Run 48282775115: Windows/Linux 5/5, zlib 24/24. WM_CREATE PASS; V2 TOOLINFO 64 bytes accepted first attempt, 7/7 registrations; File/View 2/2, allowed commands 5/5, toolbar 7/7, English tooltip texts 8/8, 8/8 render captures, PNG 119/119, icons 16/16. Original reference still SKIP in Session 0. EXE 752640 bytes, artifact 16271942931. No isolated proof of former failure cause. Real hover appearance remains manual qualification.

## P1.2d.1 — Native zoom slider and folder navigation
Replace temporary Zoom popup menu with owned Win32 vertical trackbar window; logarithmic fit-to-16x range, native thumb, keyboard/mouse handling, Escape/deactivation/resize/fullscreen close; wheel high-resolution delta accumulation, fit and actual modes, pan clamps, reset on load/rotation, synchronization with tooltip/icon states. Keep top File/View and seven bottom controls. Navigation skips corrupt BMPs with bounded scan, deterministic case-insensitive lexical sort, stops at edges for manual navigation, wraps for slideshow; source files read only, absolute current path. Portable zoom-model tests and Windows visual-probe real HWND trackbar messages, wheel/commands, navigation with corrupt fixture, wrap, rotation reset and unchanged fixture bytes. No external library, no new file writes in viewer. Exact original slider skin/geometry and live mouse interaction not yet qualified; broader image formats and strict hash/metadata/ACL read-only tests later. CI pending.

## P1.2d.1 acceptance
Run 48283471211 Windows/Linux 6/6, zlib 24/24, native zoom-model 505 inverse mappings, actual trackbar and navigation fixture tests PASS, UI contract and 8/8 captures PASS, original PNG 119/119 and icon exact. Original reference SKIP in Session 0. EXE 781824 bytes artifact 16272604407. Live input and exact original slider appearance pending.

## P1.2e.1 — Native fullscreen/slideshow qualification
Retain 3-second interval and wrap for slideshow. Check Win32 style/menu/placement/monitor transitions, close zoom popup and cancel pan capture, restore window on exit and best-effort rollback on failure. Separate timer generations reject stale WM_TIMER messages, F5 toggle/F11/Escape stop appropriately, single/no-next image stops and leaves fullscreen; avoid main accelerators stealing native slider arrow keys. Windows diagnostic exercises actual HWND commands and synthetic timer messages, monitor geometry, hidden chrome, restored placement and black canvas screenshot, cyclic/corrupt navigation and stale timer IDs. Actual elapsed-time timer delivery and visible desktop interaction not verified by injected messages. CI pending. See docs/DECODER_REUSE_AUDIT.md for pinned JPEGSnoop review and revised P2.1 approach; no source imported yet.

## P1.2e.1 result / P1.2e.2 — Fullscreen lifecycle diagnosis
Run 48284639733 Linux 6/6, zlib 24/24; Windows compilation, 119/119 original PNG, 64/64 frames, 2/2 backgrounds, 56/56 composites, WIC and UI/zoom contract passed. Visual probe exit 40 at fullscreen/slideshow; exact failed assertion unknown. Later Windows ctest, icon and EXE upload skipped. Hidden diagnostic window may be shown by SetWindowPlacement; preserve hidden state and actual initial bounds, restore without activation. Record each Win32 transition stage/error and each independent assertion, including rectangles/style, save fullscreen render even on pixel mismatch. Add bounded 6s diagnostic wait for real 3s WM_TIMER delivery; retain synthetic state-transition checks. No relaxation of visible window geometry checks. CI pending. JPEGSnoop review is technical research only; independent source implementation, no copying of licensed code or removal of notices.

## P1.2e.2 acceptance
Run 48285314653: Windows/Linux 6/6, zlib 24/24, UI/zoom checks, real WM_TIMER elapsed 3000 ms, all fullscreen lifecycle checks PASS. Monitor 1024x768; hidden window restored to (66,66)-(966,716) and original style. PNG 119/119, icon exact, eight render captures. Original reference SKIP in Session 0. EXE 783360 bytes, artifact 16272548879. Visible-window/manual interaction not qualified.

## P1.2f.1 — Final automatic UI qualification
Add minimum normal window client tracking size 360x240 logical pixels, prevent Actual command changing empty-image zoom, share real accelerator table with diagnostic. Verify initial empty/disabled state and harmless commands, actual WM_DROPFILES handler with generated Unicode BMP filename, missing-file preservation, exact rotation mapping and four-turn/inverse pixel identity, actual TranslateAcceleratorW dispatch for zoom/fit/full/Escape, logical DPI 96/120/144/192 x two sizes, panel/client bounds, minimum track dimensions, repeated render GDI lifetime after warmup, existing UI/zoom/fullscreen/real-timer checks. Capture eight additional DPI/resize BMPs and empty/fullscreen images. Diagnostic only writes generated fixtures, not user files. Native system-DPI awareness unchanged; synthetic DPI values are not per-monitor DPI qualification. Exact original visual parity, visible desktop interaction and old OS qualification remain manual/pending. CI pending. Next P1.3 strict read-only architecture verification, then independent JPEG decoder implementation (no imported JPEGSnoop source).

## P1.2f.1 result / P1.2f.1a — Diagnostic SDK header correction
Run 48286075037: Linux 6/6 and independent zlib 24/24. Windows initial build and benchmark passed, original resource bytes 119/119 exact. The second build failed in cpv_visual_probe only: MSVC C2065/C2061 for DROPFILES, whose declaration requires shlobj.h. Include this SDK header exclusively under CPV_VISUAL_PROBE. No change to production drag/drop implementation, no test relaxation. Full Windows final UI checks and artifact publication were not reached. Retry complete qualification before P1.3. CI pending.


## P1.2f.1a acceptance — 2026-12-09
Run 48286440692, source c146d8bce32faa2ab0896a313888c9b812c0a145fdb572926b4877c3bfc97aad: both Windows and Linux SUCCESS 6/6, independent zlib 24/24. Final UI empty state, Unicode drop, failed open preservation, pixel-exact rotation, accelerator handling, DPI/resize 8/8 and GDI lifetime 13 -> 13 PASS. UI File/View 2/2, allowed submenu 5/5, bottom toolbar 7/7, English tooltips 8/8. Zoom/navigation PASS, fullscreen/slideshow PASS, actual WM_TIMER 3031 ms. Original artwork 119/119, 554972 pixels and 2219888 BGRA values exact, toolbar resources 26/26, frames 64/64, backgrounds 2/2, compositions 56/56, icon 16/16 byte-exact. EXE 783872 bytes; ZIP 596822 bytes, artifact 16274388258. Visual artifact 16274527958, inventory artifact 16274483033. Original reference capture remains SKIP (Session 0). P1.2 automatic UI qualification closed; P1.3 remains unimplemented. Documentation reorganized: STATUS.md is the current snapshot, HISTORY.md retains all previous chronological entries (including superseded proposals and historical "CI pending" statements).


## P1.2 docs-only regression / P1.3a+b — 2026-12-09
Run 48288125096 (94f7e8f): Windows/Linux 6/6, zlib 24/24, all existing graphics/UI checks passed, GDI 13->13, timer 3031 ms, original reference still SKIP. EXE 783872 bytes artifact 16276060882. Start P1.3a+b: centralized Windows read-only input with CreateFileW GENERIC_READ / OPEN_EXISTING / FILE_SHARE_READ, bounded ReadFile, disk file/size checks and RAII close; title/path prepared before committing decoded image. File dialog OFN_DONTADDTORECENT. Audit production I/O: load is sole photo byte read, navigation enumerates files, transformations only memory, saveBitmap/log/process-launch restricted to CPV_VISUAL_PROBE. Separate test-only PowerShell creates isolated fixture directory from generated BMP, corrupt/empty/sentinel files and subdirectory, ReadOnly attribute; snapshots names, SHA256, size, BMP header SHA256, attributes, creation and last-write before/after viewer operation probe exits. Operations: rejected missing/directory/empty/budget, open, rotation, zoom/pan, actual/fit, failure preservation, navigation, reopen, fullscreen, slideshow advance/wrap/exit. LastAccessTime excluded. ACL deny-write/delete, streams and final read-only gate remain P1.3c/d. CI pending. No modifications to actual user photos.

## P1.3a+b acceptance / P1.3c+d — 2026-12-09
Run 48289112342 Windows/Linux 6/6, zlib24/24, read-only operations 19/19, external snapshot 7/7 exact; PNG 119/119, GDI 13->13, real timer 3000ms. EXE 701440 bytes artifact 16275097582, report 16274607992. Size down 82432 bytes from previous baseline after read-only Win32 input change; component-level attribution not measured. P1.3c+d: repeat unrestricted/read-only attribute test, separate generated NTFS fixture with three named file streams, positive control (write/delete/attributes and directory add file/add directory/delete-child handle requests without mutations), explicit deny ACL for runner principal on seven generated entries, negative control expecting ERROR_ACCESS_DENIED on same requests, same viewer operations, snapshots include SDDL and named stream SHA256/size/names, finally restore original ACLs. No production code behavior changes; no writes/deletes attempted on protected fixtures during probe. All CI pending. If PASS close P1.3 in qualified scope and start P2.1a. Session 0 and legacy OS limitations unchanged.

## P1.3c+d acceptance / P2.1a.1 — 2026-12-09
Run 48290102171 Windows/Linux 6/6, zlib24/24; two read-only scenarios each 19/19 operations and 7/7 snapshots, positive ACL 6/6, negative 6/6 error5, 3/3 named ADS exact, SDDL unchanged, ACL restoration completed without error. EXE 701440 bytes artifact 16277780084; ACL report 16277105659. P1 automatic qualification closed, manual reference/legacy OS still pending. P2.1a.1 implements independent baseline JPEG core: bounds-checked marker parsing, 8-bit DQT, canonical DHT, SOF0, one complete SOS, DC/AC coefficient decode, zigzag, dequant, byte stuffing, restart, separable scalar floating IDCT, grayscale/YCbCr/recognized RGB to opaque BGRA, MCU edge clipping, temporary nearest-neighbor chroma, 256MiB budgets. Synthetic fixtures and truncation/malformed cases via seventh CTest. No GUI dispatch yet, no imported JPEGSnoop source, no claim of real-image parity until independent oracle. CI pending.

## P2.1a.1 acceptance / P2.1b.1 — 2026-12-09
Run 48291868241 SUCCESS Windows/Linux 7/7; native_jpeg_baseline passed, all existing UI/read-only/ACL and zlib24/24 passed, EXE 701440 bytes artifact 16278815797 (JPEG not linked into viewer yet). P2.1b.1 replaces MCU-local nearest chroma with full component sample planes and centered bilinear reconstruction across MCU boundaries, clamps actual component dimensions (odd sizes), combined planes+BGRA 256MiB budget. Mandatory independent WIC encoder/decoder 12 generated grayscale/444/422/420 cases, varying quality, smooth chroma for subsampled WIC; checks actual SOF sampling, dimensions, alpha, max and mean channel errors. Optional Linux Pillow/libjpeg oracle 12 generated cases including noise in subsampled images; explicit SKIP if Pillow missing, no package installation. Separate test-only decode tool, reports/artifacts. Thresholds fixed before CI (WIC max4/mean1 for grayscale/444, max18/mean4 subsampled; Pillow max3/mean0.8 grayscale/444, max6/mean1.4 subsampled). No real camera corpus yet, no GUI dispatch. CI pending.

## P2.1b.1 acceptance / P2.1b.2 — 2026-12-09
Run 48292809241 SUCCESS Windows/Linux 7/7, WIC 12/12 (max error grayscale1, 444=3, 422=2, 420=4; max mean 1.77193 for 1x19), Pillow SKIP (not installed), zlib24/24, all UI/BMP read-only regressions passed. EXE 701440 bytes artifact 16279497173. P2.1b.2 links native JPEG decoder into production via signature dispatch (BM / FFD8), extends dialog filters and mixed-format case-insensitive directory navigation including currently opened nonstandard extension, preserves image on failed decode. Adds portable dispatch test and separate JPEG/BMP read-only and ACL scenarios using WIC fixtures 3.jpg and 8.jpg, corrupt JPEG and BMP; verify navigation, rotation/reset, slideshow wrap and full SHA256/metadata/ADS/SDDL inventory. Existing BMP gates unchanged. No new external runtime dependency. Pillow remains optional, real camera corpus not yet tested, SOF2/multiscan pending. CI pending.

## P2.1b.2 acceptance / 0.0.1.0 release checkpoint
Run 48293809085 SUCCESS both 8/8, WIC 12/12, zlib24/24, JPEG mixed read-only snapshots 8/8 each, ACL 12/12 and ADS 3/3, BMP regression PASS. EXE 721408 bytes artifact 16279552472, SHA256 4d20f8b7c26069ae2465f958ee2e5ceb90d86e2d44dc397c0fc713bb198e47c9. User approved clean main and release. Main snapshot e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87; working branch retained. Separate release workflow publishes exact qualified executable privately after verifying run/artifact/hash/main. No new build asserted. Release pending actual publication. Next P2.1c.1.

## P2.1c.1 — Progressive JPEG SOF2 and explicit x64
0.0.1.0 private release published, run 48297251962 SUCCESS; docs regression 48297251841 SUCCESS. Implement progressive coefficient accumulation with DC/AC first/refinement scans, EOB runs, scan ordering and restart, final native IDCT and same color renderer. Add independent libjpeg-generated baseline/progressive paired fixtures (Pillow local, seeded 31, quality 78, optimize), malformed prefixes and scan parameter test; no runtime dependencies. x64 compile/configure guard plus PE verification. CI pending; main untouched. Progressive memory budget includes coefficients, planes and BGRA, 512 scan cap. Additional progressive restart and real photo qualification pending.

## P2.1c.1a — fixture integrity correction
48298444447 both 8/9 FAIL, JPEG expected marker. Confirmed malformed embedded color fixtures, not yet a proven codec defect. Regenerated 420/444 and added 422 restart interval1 pair via actual local Pillow, all four pairs independently decoded equal in Pillow. Validated 8 fixture lengths and FNV-1a before transfer; test checks both. Generator and pair-level diagnostics added. No changes to codec or prior test gates. CI pending; native output remains unverified.

## P2.1c.1a acceptance / P2.1c.1b
Run 48299528024 SUCCESS Windows/Linux 9/9, four paired progressive fixtures exact (including restart1), baseline WIC12/12, zlib24/24, UI and both BMP/JPEG readonly/ACL/ADS regression PASS, AMD64 PE32+ PASS. EXE 731136 bytes artifact 16282641321; Pillow SKIP. P2.1c.1b adds mandatory WIC progressive pair oracle (absolute gate gray/444/smooth422; noisy420 diagnostic absolute, exact cross-mode equality mandatory), SOF2 GUI/read-only and ACL/ADS scenarios, optional system libjpeg 6 larger pairs including 1025x769 and restart intervals, explicit skip if unavailable. No codec changes or runtime dependencies, no runner package installation. CI pending. Main/release unchanged.

## P2.1c.1b acceptance / P2.1c.2a
Run 48300578446 SUCCESS 9/9 both; progressive WIC 4/4, max error3 and max mean0.200206, native cross-mode exact 4/4, 2573 malformed/truncated rejected, both SOF2 read-only snapshots 8/8, ACL12/12 and ADS3/3, AMD64 verified. Larger optional libjpeg and Pillow skipped. EXE 731136 bytes artifact 16282393724. P2.1c.2a implements SOF0 sequential multi-SOS with per-scan component selectors, predictor/restart resets, interleaved/noninterleaved geometry, sample plane storage, EOI completeness and duplicate rejection. Three actual local libjpeg pairs independently decoded equal by Pillow, fixture FNV/length verified. Native exact and malformed tests plus mandatory WIC independent comparison with fixed smooth chroma gates. CI pending; no SOF1/16-bit quantization yet. Main/release unchanged.

## P2.1c.2a acceptance / P2.1c.2b
Run 48301777438 SUCCESS Windows/Linux 10/10, native multiscan3/3 exact, WIC3/3 max3 mean <=0.276525, 1324 invalid rejected, prior gates PASS, EXE731648 bytes artifact16283916398. P2.1c.2b adds SOF1 8-bit sample precision with 8/16-bit big-endian DQT; selected wide tables still rejected for SOF0/SOF2. Clamp floating sample before rounding. Twelve equivalent SOF1 transformations of previously qualified independently encoded JPEG files; six analytical cases including genuine q512 DC +/- and AC (local Pillow 12.3.0/libjpeg confirmed first four values), two extreme q65535 saturation safety tests not reference parity. WIC extended mode three pairs, mixed SOF0 multiscan/SOF1 read-only and ACL/ADS. 11 mandatory CTest. CI pending; 12-bit sample precision and progressive wide DQT not implemented. Main/release unchanged.

## P2.1c.2b acceptance / P2.1c.3a
Run 48303223082 SUCCESS 11/11 both, SOF1 12/12 parity, 6/6 analytical, 206 rejects, WIC3/3 and mixed GUI ACL/ADS PASS. EXE732160 bytes artifact16284722082. P2.1c.3a four-component native core, Adobe inverted CMYK/YCCK, explicit named non-Adobe CMYK, 40 analytical tests across coding modes, prefix/transform rejection, fixture export. Independent color oracle and GUI ACL pending. No ICC color management. CI pending; main/release unchanged.

P2.1c.3a acceptance / P2.1c.3b: run 48305093327 SUCCESS 12/12 both, 40/40 analytical, 459 rejects, EXE734208 bytes artifact16285461383. Locally generated two independent libjpeg JPEG fixtures with Pillow 12.3.0 RGB reference; 13x9 CMYK SOF0 and 19x15 YCCK progressive subsampled with restart2. Embedded reference and integrity gates, independent CTest, mixed GUI ACL/ADS. Fixed tolerances 4/1 and 8/2. CI pending; decoder unchanged, no runtime dependencies. Main/release unchanged.

P2.1c.3b PASS 48306616029 (13/13 both, independent CMYK/YCCK2/2 max0/2, GUI ACL PASS, EXE734208). P2.1d.1a native double-precision AVX2 IDCT isolated TU, runtime CPUID/XGETBV gate and scalar fallback, no FMA, exact 8585-block auto parity and direct AC parity, diagnostic benchmark. CI pending; no speedup claimed yet.

P2.1d.1a PASS 48307844881, 14/14 both, IDCT 8585/8585 exact, Windows 6.82792x/Linux 5.92611x kernel speedup, EXE736256 bytes. P2.1d.2a isolated AVX2 YCbCr-to-BGRA, scalar fallback/tail, unchanged interpolation in bounded chunks, exhaustive 16,777,216 triples and 258 tail/guard tests, diagnostic benchmark; 15th CTest. CI pending. Main unchanged.

P2.1d.2a PASS 48315355415, 15/15 both, all 16777216 YCbCr triples exact, 258 tails/guards, color Windows10.8961x/Linux7.90535x, EXE738816. P2.1d.3a adds separately compiled scalar-only codec test lib, large generated baseline/progressive pairs with restarts, exact full-image parity, WIC large oracle and existing exported corpus comparison, diagnostic timing. CI pending; main unchanged.

P2.1d.3a PASS run 48317575233, 16/16 both; 8/8 synthetic full-decode parity and 4/4 baseline/progressive pairs, Windows43/43 corpus parity, WIC large4/4 max3. Main unchanged. P2.1 closed within qualified scope. P2.2a.1 PNG all 15 noninterlaced color/depth combinations, 26 native cases and independent Python zlib26, original graphics regression. CI pending; 64MiB per-buffer budget, Adam7/APNG/GUI pending.

P2.2a.1 PASS run 48330094155: 17/17 both, PNG26/26 and independent zlib26/26 exact, 5723 rejects, original graphics119/119, EXE740352. P2.2a.2 Adam7 seven passes, exact bounded size, reset filters, native156 interlace comparisons and malformed checks, independent zlib52 and mandatory WIC52. CI pending; main unchanged.

P2.2a.2 PASS run 48332000308: 17/17 both, Adam7 156/156, 11569 rejects, WIC/zlib52/52 each, original119/119, EXE741376. P2.2b.1 PNG GUI signature dispatch, open/navigation, generalized alpha compositing on existing backgrounds, 52 dispatch tests, separate mixed PNG/BMP/JPEG read-only/ACL/ADS and actual-size GDI alpha paint. CI pending; main unchanged.

P2.2b.1 PASS 48333650034, 17/17 both, PNG dispatch52/52, actual-size alpha light/black, mixed navigation/slideshow, snapshots9/9 both, ACL12/12 ADS3/3. P2.2c.1 APNG strict chunk/sequence/frame rectangle decode, poster/default frame distinction, palette/Adam7 reuse, bounded buffers and frame count, eight analytical cases plus malformed/prefix gates. CI pending; composition/playback and independent oracle not yet implemented.

P2.2c.1 PASS 48335380933, 18/18 both, APNG8/8 exact, 2789 rejected, EXE741376. P2.2c.2 stateful BGRA8 canvas SOURCE/OVER and all disposal modes, previous rectangle backup, transparent reset, 19th CTest and independent Python rational/zlib encoder oracle 12 files/216 full canvases. CI pending, no GUI playback yet.

P2.2c.2 PASS 48336588018, 19/19 both, independent 216/216 canvases exact. P2.2c.3a adds native About (version 0.0.1.0 development, matedwq, MIT full text, icon), APNG playback controller and GUI timer, finite/infinite, rotation retention, cancellation, .apng extension and GUI/read-only/ACL tests. CI pending; main unchanged.

P2.2c.3a PASS 48338843057, 20/20 both, About and APNG GUI/ACL qualified, EXE769536. P2.2d.1 final large PNG and stored independent Pillow APNG SHA256 oracle, seven invalid tests, three actual timed loops and .APNG extension, normal/ACL snapshot; no codec changes. CI pending; main unchanged.

P2.2d.1 PASS run 48340429836, 20/20 both, large PNG3/3, Pillow APNG16/16, invalid7/7, actual six timers nominal792ms elapsed844/797ms. P2.2 closed qualified scope. P2.3a.1 native GIF87a/89a LZW/frame core, palettes, interlace, GCE and raw loop count, bounded output, 21st CTest and pinned independent Pillow static2/2 oracle. CI pending; GUI/composition pending.

P2.3a.1 PASS 48342046300, 21/21 both, LZW9/9, rectangles2/2, 116 rejected, Pillow2/2. P2.3a.2 canvas and cyclic playback (absent once, zero infinite, N extra repeats), transparency/background/previous, static no timer, short-delay policy, 22nd CTest, locally generated Pillow3/24 oracle. CI pending; GUI pending.

P2.3a.2 run48346967930 FAIL independent finite canvas; CTest22/22 both. Failed BGRA artifact downloaded, 9 fourth-frame alpha mismatches per cycle. Local Pillow12.3.0 isolated rectangle decode/independent composition reproduced old failure and derived corrected global-background hashes for finite/once, infinite unchanged. P2.3a.2b corrects opaque-screen delta disposal; preserves original fixture hashes and explicit Pillow deltas. CI pending.


---

# Текущее состояние проекта

**2026-12-09 — P2.3a.2b GIF Background Disposal Correction, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.3a.1, run 48342046300](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48342046300) SUCCESS, source 0fdf0e98857af71661c4a8547eccf7993610974092892c17949269678aa6fe83. Windows/Linux 21/21; LZW9/9, rectangles2/2, 116 malformed/truncated rejected; independent Pillow static GIF2/2 exact. All earlier JPEG/PNG/APNG, About, ACL, graphics and AMD64 gates PASS. EXE769536 bytes (751.5 KiB), [artifact](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48342046300/artifacts/16303828284), [oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48342046300/artifacts/16302588649).

## Release

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) published successfully via run 48297251962. Main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87, production-only source; published EXE 721408 bytes, baseline JPEG/BMP only. Do not automatically merge development or modify release. Private artwork distribution only pending rights check.

## Current work

P2.3a.2 run [48346967930](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48346967930) FAILED independent animated GIF oracle; both CTest22/22 PASS, Windows job PASS, Linux static GIF oracle2/2 PASS. Last fully qualified checkpoint remains P2.3a.1. Downloaded failed artifact 16305519053 and compared locally with Pillow12.3.0: finite first three canvases exact, fourth 9 pixels transparent vs Pillow opaque black (18 differences over two cycles). Locally decoded each raw rectangle independently with Pillow12.3.0, composed via logical-screen background and binary alpha; old policy reproduced complete failed BGRA byte-for-byte. GIF89a section18 background index refers to GLOBAL color table; section23 disposal2 restores background, transparent source pixels do not modify destination. https://giflib.sourceforge.net/gifstandard/GIF89a.html . For finite/once opaque screen global background RGB20,190,80; Pillow whole-GIF black differs from specified screen background in exactly nine coordinates in frame4, repeated twice. Independent spec-policy hashes computed locally for all 3 original unchanged GIFs; infinite transparent case exact original Pillow hash. P2.3a.2b corrects clear color to initial screen policy (later transparent delta must not clear opaque screen), explicit analytical regression, mandatory exact independently derived 24 canvas hash checks and original Pillow hashes with precisely documented 18-pixel delta in each opaque fixture; no tolerance. Optional reproduction tool uses Pillow12.3.0 only, not native output. New CI pending, no GUI integration until PASS. GIF loop absent once, zero infinite, N extra repeats, single frame static, delay 0/1cs=100ms, user-input ignored. Transparent initial screen policy retained. Limits unchanged. Next P2.3b GUI/read-only. Main/release unchanged.

## Persistent constraints

C++23 native x64 AMD64, single EXE, static CRT, Win32/GDI display, no runtime external codec/WIC/GDI+/MFC. File/View/About and seven controls, English tooltips, strict read-only. Independent codec implementations, no JPEGSnoop source copying. Generated Microsoft artwork not committed; no public release before rights review. CLI commands one line. User static PNG GUI/read-only qualified. Static PNG and APNG final qualification PASS. GIF LZW/rectangle core qualified; composition/playback model in CI, no GUI dispatch yet. P1 qualified automatically; actual old OS launch, visible desktop parity and per-monitor DPI pending.


# Текущее состояние проекта

**2026-12-09 — P2.3b.1 GIF GUI Playback / Strict Read-Only, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.3a.2b run 48348979686](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48348979686) SUCCESS, source d51e92c20fa319b1960cbef073f5a2b522b46f0297a66ec7cd4e4e0b86326a38. Windows/Linux CTest22/22 each, GIF LZW9/9, rectangles2/2, 116 rejects, independent static2/2, animated3/3 files and 24/24 exact canvases. Original Pillow delta checks PASS: 18 pixels per opaque fixture across two cycles, zero in infinite transparent fixture, precise spec-policy global background. All mandatory previous gates including APNG GUI/ACL, WIC and AMD64 PASS; optional Pillow JPEG SKIP. EXE769536 bytes, [artifact](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48348979686/artifacts/16306777443), [GIF canvas oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48348979686/artifacts/16306617466).

## Current work

P2.3b.1 integrates native GIF87a/89a into signature-based GUI load, File/Open, folder navigation and existing timer lifecycle via a variant of APNG/GIF playback. Single frame has no timer; infinite/finite/once follow qualified GIF model. No new decoder, runtime dependencies or UI layout changes. Portable dispatch regression and Windows real WM_TIMER, rotation, corrupt-load preservation, mixed GIF/BMP/APNG navigation, stale timer, slideshow, read-only and ACL/ADS snapshots are mandatory. Reuse immutable independent GIF fixtures with SHA256 checks. CI pending; no claim of GUI PASS until logs. Next P2.3c final GIF qualification after PASS, then P2.4 TIFF according to plan.

## Release and constraints

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) remains unchanged; main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87. C++23 native x64 AMD64 single EXE, static CRT, Win32/GDI display only, no WIC/GDI+/external codec in production. File/View/About, seven controls, English tooltips, strict read-only. No GPL source copied; no public artwork distribution before rights review. Actual desktop parity, legacy OS launch and per-monitor DPI remain open.


P2.3b.1 run 48350885534 rejected before jobs (duplicate artifact YAML key); P2.3b.1a fixes workflow only, no codec or UI change. Qualification pending.


---

# Текущее состояние проекта

**2026-12-09 — P2.3b.1 GIF GUI Playback / Strict Read-Only, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.3a.2b run 48348979686](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48348979686) SUCCESS, source d51e92c20fa319b1960cbef073f5a2b522b46f0297a66ec7cd4e4e0b86326a38. Windows/Linux CTest22/22 each, GIF LZW9/9, rectangles2/2, 116 rejects, independent static2/2, animated3/3 files and 24/24 exact canvases. Original Pillow delta checks PASS: 18 pixels per opaque fixture across two cycles, zero in infinite transparent fixture, precise spec-policy global background. All mandatory previous gates including APNG GUI/ACL, WIC and AMD64 PASS; optional Pillow JPEG SKIP. EXE769536 bytes, [artifact](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48348979686/artifacts/16306777443), [GIF canvas oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48348979686/artifacts/16306617466).

## Current work

P2.3b.1 integrates native GIF87a/89a into signature-based GUI load, File/Open, folder navigation and existing timer lifecycle via a variant of APNG/GIF playback. Single frame has no timer; infinite/finite/once follow qualified GIF model. No new decoder, runtime dependencies or UI layout changes. Portable dispatch regression and Windows real WM_TIMER, rotation, corrupt-load preservation, mixed GIF/BMP/APNG navigation, stale timer, slideshow, read-only and ACL/ADS snapshots are mandatory. Reuse immutable independent GIF fixtures with SHA256 checks. CI pending; no claim of GUI PASS until logs. Next P2.3c final GIF qualification after PASS, then P2.4 TIFF according to plan.

## Release and constraints

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) remains unchanged; main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87. C++23 native x64 AMD64 single EXE, static CRT, Win32/GDI display only, no WIC/GDI+/external codec in production. File/View/About, seven controls, English tooltips, strict read-only. No GPL source copied; no public artwork distribution before rights review. Actual desktop parity, legacy OS launch and per-monitor DPI remain open.


P2.3b.1 run 48350885534 rejected before jobs (duplicate artifact YAML key); P2.3b.1a fixes workflow only, no codec or UI change. Qualification pending.


# Текущее состояние проекта

**2026-12-09 — P2.3c.1 Final GIF Qualification, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.3b.1a run 48351040071](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48351040071) SUCCESS, source 5f9683b78ab203ba781f70282f881c332da1f3368367935e6e79ad629d18af4b. Windows/Linux 22/22, static GIF2/2, animated24/24 exact. Windows GIF GUI infinite, finite, once, static, rotation, fullscreen, failed load, stale timer, slideshow and mixed GIF/BMP/APNG PASS. Real finite timers 12/12 events both; nominal720ms, actual797/828ms. Read-only11/11 entries each, ACL6+6 requests and ADS3/3 unchanged. Optional Pillow JPEG SKIP; prior mandatory gates PASS. EXE783360 bytes (765 KiB), [artifact](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48351040071/artifacts/16307522447), [GIF read-only](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48351040071/artifacts/16307113202), [GIF ACL](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48351040071/artifacts/16308723446).

## Current work

P2.3c.1 adds 23rd CTest for 5000 infinite cycles/20000 analytically exact canvases. Mandatory Linux independent literal GIF encoder 16 palette/interlace cases plus 2048x1536 case, 14 malformed/limit cases, 4096-frame positive boundary, stress process peak RSS gate <128 MiB. Windows GUI real 40 timer events for 10 infinite cycles, binary alpha render exact against normal/fullscreen backgrounds, existing snapshot and ACL gates. No production codec or timer policy change. Long timer drift diagnostic, not a precision guarantee; peak RSS is not GUI memory or proof of no leaks. Existing pinned independent Pillow oracles remain mandatory. CI pending; after PASS close qualified GIF scope then P2.4 TIFF. Unsupported plain text, pixel aspect ratio not applied, 64MiB input/canvas, 128MiB retained rectangles, 4096 frames; no claim of universal GIF compatibility.

## Release and constraints

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) remains unchanged; main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87. C++23 native x64 AMD64 single EXE, static CRT, Win32/GDI display only, no WIC/GDI+/external codec in production. File/View/About, seven controls, English tooltips, strict read-only. No GPL source copied; no public artwork distribution before rights review. Actual desktop parity, legacy OS launch and per-monitor DPI remain open.


---

# Текущее состояние проекта

**2026-12-09 — P2.3c.1 Final GIF Qualification, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.3b.1a run 48351040071](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48351040071) SUCCESS, source 5f9683b78ab203ba781f70282f881c332da1f3368367935e6e79ad629d18af4b. Windows/Linux 22/22, static GIF2/2, animated24/24 exact. Windows GIF GUI infinite, finite, once, static, rotation, fullscreen, failed load, stale timer, slideshow and mixed GIF/BMP/APNG PASS. Real finite timers 12/12 events both; nominal720ms, actual797/828ms. Read-only11/11 entries each, ACL6+6 requests and ADS3/3 unchanged. Optional Pillow JPEG SKIP; prior mandatory gates PASS. EXE783360 bytes (765 KiB), [artifact](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48351040071/artifacts/16307522447), [GIF read-only](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48351040071/artifacts/16307113202), [GIF ACL](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48351040071/artifacts/16308723446).

## Current work

P2.3c.1 adds 23rd CTest for 5000 infinite cycles/20000 analytically exact canvases. Mandatory Linux independent literal GIF encoder 16 palette/interlace cases plus 2048x1536 case, 14 malformed/limit cases, 4096-frame positive boundary, stress process peak RSS gate <128 MiB. Windows GUI real 40 timer events for 10 infinite cycles, binary alpha render exact against normal/fullscreen backgrounds, existing snapshot and ACL gates. No production codec or timer policy change. Long timer drift diagnostic, not a precision guarantee; peak RSS is not GUI memory or proof of no leaks. Existing pinned independent Pillow oracles remain mandatory. CI pending; after PASS close qualified GIF scope then P2.4 TIFF. Unsupported plain text, pixel aspect ratio not applied, 64MiB input/canvas, 128MiB retained rectangles, 4096 frames; no claim of universal GIF compatibility.

## Release and constraints

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) remains unchanged; main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87. C++23 native x64 AMD64 single EXE, static CRT, Win32/GDI display only, no WIC/GDI+/external codec in production. File/View/About, seven controls, English tooltips, strict read-only. No GPL source copied; no public artwork distribution before rights review. Actual desktop parity, legacy OS launch and per-monitor DPI remain open.


# Текущее состояние проекта

**2026-12-09 — P2.4a.1 Native Classic TIFF Baseline, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.3c.1 run 48352718226](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48352718226) SUCCESS, source dba9de78a06e95041a0c915490b4deff1ee4396740547e58f3d8297ec1c76d7c. Windows/Linux 23/23; GIF17/17 independent static, 24/24 animated, 14 invalid, 4096 frame limit; 5000 cycles/20000 exact canvases, Linux stress RSS17152KiB, elapsed84–85ms. Windows 40/40 real timer events twice, nominal2400ms actual2797/2796ms (+16.5%); finite12/12 twice, 828/797ms. Alpha normal/fullscreen, read-only11/11, ACL6+6, ADS3/3 PASS. Prior mandatory gates PASS, optional Pillow JPEG SKIP. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48352718226/artifacts/16308970944), [GIF final report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48352718226/artifacts/16306759852). GIF qualified within scope; relative timer drift deferred to P6; plain text and pixel aspect ratio unsupported, not universal GIF support.

## Current work

P2.4a.1 independent classic TIFF II/MM, bounded first IFD, SHORT/LONG inline and external arrays, uncompressed chunky strips, 8-bit grayscale WhiteIsZero/BlackIsZero and RGB to opaque top-down BGRA. First IFD only, orientation1, 256MiB input/output limits, 4096 IFD entries, 1048576 strips. No GUI dispatch yet. 24th CTest with analytical gray cases/truncations; mandatory Linux independent struct-based TIFF generator 37 exact including 1024x768 and 18 malformed/unsupported cases. This is an analytical oracle, not external decoder parity. CI pending. Next P2.4a.2 independent WIC/libtiff and baseline extensions (palette, packed samples, 16-bit, alpha/planar as appropriate); then PackBits/LZW/DEFLATE, tiles, BigTIFF, JPEG compression, GUI/read-only, multipage model per plan. Scope will be subdivided by actual tests; no unsupported format claims.

## Release and constraints

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) remains unchanged; main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87. C++23 native x64 AMD64 single EXE, static CRT, Win32/GDI display only, no WIC/GDI+/external codec in production. File/View/About, seven controls, English tooltips, strict read-only. No GPL source copied; no public artwork distribution before rights review. Actual desktop parity, legacy OS launch and per-monitor DPI remain open.


---

# Текущее состояние проекта

**2026-12-09 — P2.4a.1 Native Classic TIFF Baseline, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.3c.1 run 48352718226](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48352718226) SUCCESS, source dba9de78a06e95041a0c915490b4deff1ee4396740547e58f3d8297ec1c76d7c. Windows/Linux 23/23; GIF17/17 independent static, 24/24 animated, 14 invalid, 4096 frame limit; 5000 cycles/20000 exact canvases, Linux stress RSS17152KiB, elapsed84–85ms. Windows 40/40 real timer events twice, nominal2400ms actual2797/2796ms (+16.5%); finite12/12 twice, 828/797ms. Alpha normal/fullscreen, read-only11/11, ACL6+6, ADS3/3 PASS. Prior mandatory gates PASS, optional Pillow JPEG SKIP. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48352718226/artifacts/16308970944), [GIF final report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48352718226/artifacts/16306759852). GIF qualified within scope; relative timer drift deferred to P6; plain text and pixel aspect ratio unsupported, not universal GIF support.

## Current work

P2.4a.1 independent classic TIFF II/MM, bounded first IFD, SHORT/LONG inline and external arrays, uncompressed chunky strips, 8-bit grayscale WhiteIsZero/BlackIsZero and RGB to opaque top-down BGRA. First IFD only, orientation1, 256MiB input/output limits, 4096 IFD entries, 1048576 strips. No GUI dispatch yet. 24th CTest with analytical gray cases/truncations; mandatory Linux independent struct-based TIFF generator 37 exact including 1024x768 and 18 malformed/unsupported cases. This is an analytical oracle, not external decoder parity. CI pending. Next P2.4a.2 independent WIC/libtiff and baseline extensions (palette, packed samples, 16-bit, alpha/planar as appropriate); then PackBits/LZW/DEFLATE, tiles, BigTIFF, JPEG compression, GUI/read-only, multipage model per plan. Scope will be subdivided by actual tests; no unsupported format claims.

## Release and constraints

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) remains unchanged; main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87. C++23 native x64 AMD64 single EXE, static CRT, Win32/GDI display only, no WIC/GDI+/external codec in production. File/View/About, seven controls, English tooltips, strict read-only. No GPL source copied; no public artwork distribution before rights review. Actual desktop parity, legacy OS launch and per-monitor DPI remain open.


# Текущее состояние проекта

**2026-12-09 — P2.4a.2a Extended TIFF Color / Independent Baseline WIC, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.4a.1 run 48354632617](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48354632617) SUCCESS, source fa60d256b2c5189629a9126f882cd892dafb492e83151ba5bdb522e9d5dd6e88. Windows/Linux 24/24; grayscale4/4, 496 truncated rejected; analytical TIFF37/37, invalid18/18; all prior mandatory gates PASS, optional Pillow JPEG SKIP. EXE783360 bytes, [artifact](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48354632617/artifacts/16309191997), [TIFF oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48354632617/artifacts/16309982543). GIF remains qualified with timing precision deferred P6.

## Current work

P2.4a.2a extends classic TIFF chunky strips: unsigned grayscale 1/2/4/8/16-bit, RGB 8/16 per sample, palette 1/2/4/8-bit with 16-bit ColorMap, row-aligned packed samples, FillOrder1/2 for packed depths, default BitsPerSample1, rounded BGRA8. 16-bit precision retained only during decode, not HDR presentation. Original baseline oracle remains mandatory. New independent analytical encoder 52 exact and 7 invalid; mandatory Windows WIC6/6 exact on baseline 8-bit grayscale/RGB II/MM (not external parity for all extended color yet). CI pending. Next P2.4a.2b alpha and planar strips plus broader external oracle; then PackBits/LZW/DEFLATE, tiles, BigTIFF, JPEG compression, GUI/read-only. First IFD, orientation1, input/output256MiB, strip and metadata limits unchanged. No TIFF GUI yet.

## Release and constraints

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) remains unchanged; main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87. C++23 native x64 AMD64 single EXE, static CRT, Win32/GDI display only, no WIC/GDI+/external codec in production. File/View/About, seven controls, English tooltips, strict read-only. No GPL source copied; no public artwork distribution before rights review. Actual desktop parity, legacy OS launch and per-monitor DPI remain open.


---

# Текущее состояние проекта

**2026-12-09 — P2.4a.2a Extended TIFF Color / Independent Baseline WIC, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.4a.1 run 48354632617](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48354632617) SUCCESS, source fa60d256b2c5189629a9126f882cd892dafb492e83151ba5bdb522e9d5dd6e88. Windows/Linux 24/24; grayscale4/4, 496 truncated rejected; analytical TIFF37/37, invalid18/18; all prior mandatory gates PASS, optional Pillow JPEG SKIP. EXE783360 bytes, [artifact](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48354632617/artifacts/16309191997), [TIFF oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48354632617/artifacts/16309982543). GIF remains qualified with timing precision deferred P6.

## Current work

P2.4a.2a extends classic TIFF chunky strips: unsigned grayscale 1/2/4/8/16-bit, RGB 8/16 per sample, palette 1/2/4/8-bit with 16-bit ColorMap, row-aligned packed samples, FillOrder1/2 for packed depths, default BitsPerSample1, rounded BGRA8. 16-bit precision retained only during decode, not HDR presentation. Original baseline oracle remains mandatory. New independent analytical encoder 52 exact and 7 invalid; mandatory Windows WIC6/6 exact on baseline 8-bit grayscale/RGB II/MM (not external parity for all extended color yet). CI pending. Next P2.4a.2b alpha and planar strips plus broader external oracle; then PackBits/LZW/DEFLATE, tiles, BigTIFF, JPEG compression, GUI/read-only. First IFD, orientation1, input/output256MiB, strip and metadata limits unchanged. No TIFF GUI yet.

## Release and constraints

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) remains unchanged; main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87. C++23 native x64 AMD64 single EXE, static CRT, Win32/GDI display only, no WIC/GDI+/external codec in production. File/View/About, seven controls, English tooltips, strict read-only. No GPL source copied; no public artwork distribution before rights review. Actual desktop parity, legacy OS launch and per-monitor DPI remain open.


# Текущее состояние проекта

**2026-12-09 — P2.4a.2b TIFF Alpha & Planar Configuration, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.4a.2a run 48356621901](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48356621901) SUCCESS, source 6a6a7f4837d8c2fcc7ad7722b1a85ee21af861f092f30db0ecef635146e79c30. Windows/Linux 24/24; baseline TIFF37/37, extended52/52, WIC6/6 exact, 25 malformed and 496 truncated rejected. All mandatory prior gates PASS, optional Pillow JPEG SKIP. EXE783360 bytes, [artifact](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48356621901/artifacts/16310597176), [color oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48356621901/artifacts/16310332058), [WIC oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48356621901/artifacts/16309578093).

## Current work

P2.4a.2b adds chunky/planar strip indexing, grayscale and RGB unsigned 8/16-bit associated/unassociated alpha, unpremultiplication in source precision then rounded BGRA8, zero-alpha associated black, preserves hidden straight color, rejects premultiplied samples above alpha. Associated WhiteIsZero, palette alpha, unspecified extras and packed alpha deferred; straight WhiteIsZero supported. All plane bounds/counts validated before output allocation; total strip limit retained. New mandatory Linux analytical oracle128 exact, libtiff128 scanline comparisons at original precision and 8 opaque RGB8 raster comparisons, 10 malformed rejects. libtiff is test-only, must be installed on runner; no silent skip. Existing WIC6 and analytical89 remain mandatory; no full external straight-alpha raster parity claim. CI pending; after PASS P2.4b.1 PackBits, then LZW/DEFLATE, tiles, BigTIFF, JPEG compression, GUI/read-only. CMYK and further color layouts remain open. First IFD, orientation1, input/output256MiB unchanged. No TIFF GUI yet.

## Release and constraints

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) remains unchanged; main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87. C++23 native x64 AMD64 single EXE, static CRT, Win32/GDI display only, no WIC/GDI+/external codec in production. File/View/About, seven controls, English tooltips, strict read-only. No GPL source copied; no public artwork distribution before rights review. Actual desktop parity, legacy OS launch and per-monitor DPI remain open.


---

# Текущее состояние проекта

**2026-12-09 — P2.4b.1 Native TIFF PackBits, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.4a.2b run 48357994913](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48357994913) SUCCESS, source 8a21cbeb4cd86f6ec63fb85c17df7d7962259c389959fe07c0c54efc49bb6ffb. Windows/Linux 24/24; TIFF217 analytical exact (37+52+128), libtiff4.5.1 scanlines128/128, opaque RGB8 raster8/8, WIC6/6, 35 malformed and 496 truncated rejected. All mandatory previous gates PASS; optional Pillow JPEG SKIP. EXE783360 bytes, [artifact](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48357994913/artifacts/16312201254), [alpha/planar oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48357994913/artifacts/16308904498).

## Current work

P2.4b.1 adds native PackBits Compression=32773, per-row packet boundaries, literal/repeat runs1–128 (repeat2–128), 0x80 no-op, exact output and input consumption except trailing no-ops; compressed strip ranges checked before output allocation, expanded strip-group cap256MiB. Existing color/alpha/planar decode pipeline reused; Predictor1 only. New 25th CTest: all 255 non-noop control values + mixed rows, 24 malformed cases. Linux additional 52 color +128 alpha/planar PackBits analytical cases, libtiff128 native scanlines and8 opaque raster, 17 invalid reused under compression, plus 8 TIFFs generated by libtiff's independent PackBits encoder. Existing uncompressed gates remain mandatory. No production library dependency. CI pending; next P2.4b.2 native TIFF LZW, then DEFLATE/Predictor, tiles, BigTIFF, JPEG compression, GUI/read-only. CMYK, associated WhiteIsZero, palette/packed alpha, full external straight-alpha raster parity and additional layouts remain open. First IFD, orientation1, input/output256MiB unchanged. No TIFF GUI yet.

## Release and constraints

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) remains unchanged; main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87. C++23 native x64 AMD64 single EXE, static CRT, Win32/GDI display only, no WIC/GDI+/external codec in production. File/View/About, seven controls, English tooltips, strict read-only. No GPL source copied; no public artwork distribution before rights review. Actual desktop parity, legacy OS launch and per-monitor DPI remain open.


---

# Текущее состояние проекта

**2026-12-09 — P2.4b.2 Native TIFF LZW, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.4b.1 run 48359265819](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48359265819) SUCCESS, source d0f08054c1aba7c5caa9949e6c64651ef6b98f7f42263ae3ca98e1e2b43ba4cd. Windows/Linux 25/25, PackBits256/256 exact and24 malformed; compressed TIFF188/188 (52+128+8), libtiff128 scanlines/8 raster, 17 invalid; previous uncompressed217/217, WIC6/6, all mandatory prior gates PASS. Optional Pillow JPEG SKIP. EXE783360 bytes, [artifact](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48359265819/artifacts/16312172711), [PackBits oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48359265819/artifacts/16310758721). Documentation-only 1df2fcb records approved stable release checkpoint after P2.4.

## Current work

P2.4b.2 native TIFF LZW Compression5, MSB-first 9–12-bit early-change, Clear/EOI, KwKwK, bounded dictionary and output, exact strip size, reject missing EOI and trailing whole bytes. Legacy reversed LZW and FillOrder2 with LZW explicitly deferred; Predictor1 only. 26th CTest: 14 exact streams with width boundaries, full dictionary and reset, malformed/truncated tests. Linux LZW34 color +128 alpha/planar analytical, libtiff128 scanlines/8 opaque raster, 17 malformed, 8 independently libtiff-encoded 4097x7 random/repeated RGB/gray images to exercise width changes and resets. Previous None/PackBits gates remain mandatory. No production dependencies. CI pending; next P2.4b.3 DEFLATE/Predictor (including LZW Predictor2), then tiles, BigTIFF, JPEG compression, GUI/read-only, final qualification. CMYK and other outstanding layouts unchanged. No TIFF GUI yet.

## Release and constraints

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) remains unchanged; main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87. C++23 native x64 AMD64 single EXE, static CRT, Win32/GDI display only, no external production codec. Strict read-only. No GPL source copied; no public artwork distribution before rights review. Actual desktop parity, legacy OS launch and per-monitor DPI remain open.

## Stable release checkpoint after P2.4 (user decision, 2026-12-09)

After the complete P2.4 TIFF/BigTIFF implementation and final mandatory qualification, promote the qualified production sources to main and publish a new stable GitHub release with architecture explicitly identified as Windows x64 (AMD64). Proposed version: 0.0.2.0; suggested asset: ClassicPhotoViewer-0.0.2.0-windows-x64.exe, plus source archive. Update source/build version, About, PE metadata if present, README and release notes consistently. Keep production main clean: no test fixtures, diagnostic executables, reports or working artifacts in the release package; preserve development/test history on its working branch. Verify the final release build and mandatory regression/read-only gates, PE32+/AMD64 and imports; describe only qualified formats and OS support, preserve existing licensing/artwork distribution gate (do not publish unlicensed artwork). Existing stable 0.0.1.0 remains unchanged until this checkpoint. This decision does not authorize promotion or release before P2.4 final PASS.


---

# Текущее состояние проекта

**2026-12-09 — P2.4b.3 Native TIFF DEFLATE & Predictor2, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.4b.2 run 48360662362](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48360662362) SUCCESS, source 5b579c281c20cfe1599e869d301681bd6e21991355f34278eb47e46c226b8a3f. Windows/Linux 26/26, LZW14/14 streams and2363 malformed/truncated; LZW170/170 TIFF (34+128+8), libtiff128 scanlines/8 raster,17 invalid, previous405/405, WIC6/6. All mandatory prior gates PASS, optional Pillow JPEG SKIP. EXE783360 bytes, [artifact](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48360662362/artifacts/16311279535), [LZW oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48360662362/artifacts/16312303768).

## Current work

P2.4b.3 reuses native RFC1950 zlib/DEFLATE decoder for TIFF compression8/32946; exact strip output/checksum, 64MiB expanded single DEFLATE strip (existing pack::limit), 256MiB input/output and strip-group caps unchanged. Predictor2 horizontal differencing reversed per row and per sample at unsigned 8/16-bit source precision, II/MM, chunky/planar, LZW/DEFLATE. Predictor3, packed Predictor2, compressed FillOrder2 for LZW/DEFLATE, raw DEFLATE and legacy bit-reversed LZW deferred. New 27th CTest predictor16/16 and8 malformed; mandatory Linux 68 color +640 alpha/planar (5 modes) analytical with zlib/libtiff,640 libtiff scanlines and40 opaque raster; 40 libtiff-encoded TIFF; malformed zlib envelope/size/predictor/truncations and 64MiB cap; previous575 gates preserved. CI pending. Next P2.4c tiles, then BigTIFF/JPEG compression/GUI/final qualification. No production external codec and no TIFF GUI yet. CMYK/other outstanding layouts unchanged.

## Release and constraints

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) remains unchanged; main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87. C++23 native x64 AMD64 single EXE, static CRT, Win32/GDI display only, no external production codec. Strict read-only. No GPL source copied; no public artwork distribution before rights review. Actual desktop parity, legacy OS launch and per-monitor DPI remain open.

## Stable release checkpoint after P2.4 (user decision, 2026-12-09)

After the complete P2.4 TIFF/BigTIFF implementation and final mandatory qualification, promote the qualified production sources to main and publish a new stable GitHub release with architecture explicitly identified as Windows x64 (AMD64). Proposed version: 0.0.2.0; suggested asset: ClassicPhotoViewer-0.0.2.0-windows-x64.exe, plus source archive. Update source/build version, About, PE metadata if present, README and release notes consistently. Keep production main clean: no test fixtures, diagnostic executables, reports or working artifacts in the release package; preserve development/test history on its working branch. Verify the final release build and mandatory regression/read-only gates, PE32+/AMD64 and imports; describe only qualified formats and OS support, preserve existing licensing/artwork distribution gate (do not publish unlicensed artwork). Existing stable 0.0.1.0 remains unchanged until this checkpoint. This decision does not authorize promotion or release before P2.4 final PASS.


---

# Текущее состояние проекта

**2026-12-09 — P2.4c.1 Native Classic TIFF Tiles, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.4b.3 run 48362028698](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48362028698) SUCCESS, source 832f8dc1f5a26fac17142accf2c7dd7476030c2828e267c4897a7bef17e1c8f6. Windows/Linux 27/27; Predictor16/16 +8 invalid; 748 new TIFF exact (68+640+40), libtiff640 scanlines/40 raster,25 malformed DEFLATE, previous575/575, WIC6/6. Total1323 TIFF. Prior mandatory gates PASS, optional Pillow JPEG SKIP. EXE783360 bytes, [artifact](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48362028698/artifacts/16314370359), [DEFLATE oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48362028698/artifacts/16313436104).

## Current work

P2.4c.1 classic TIFF TileWidth/Length/Offsets/ByteCounts, independent tiles, row-major plane-major indexing, full padded edge decoding then visible crop, shared strips/tiles color/compression/Predictor2 pipeline. Tile dimensions multiples of16; reject mixed strips/tiles, missing/invalid arrays and ranges. Per expanded block-group cap256MiB, DEFLATE64MiB per block, aggregate padded decode work512MiB (also applied to strips), max1048576 block entries. First IFD only. Mandatory Linux tile oracle284 analytical exact and independent libtiff decoded tile bytes,32 libtiff-encoded TIFFs,14 malformed. Includes two geometries, II/MM, all existing compression IDs, Predictor2, packed grayscale/palette/RGB/alpha/planar. Existing27 CTest and all1323 strip corpus gates remain mandatory. CI pending; next P2.4d BigTIFF, then JPEG compression/GUI/final qualification. No TIFF GUI yet; CMYK, orientation other than1, legacy LZW, Predictor3, compressed FillOrder2 and other previously deferred layouts remain open. No production external codec.

## Release and constraints

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) remains unchanged; main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87. C++23 native x64 AMD64 single EXE, static CRT, Win32/GDI display only, no external production codec. Strict read-only. No GPL source copied; no public artwork distribution before rights review. Actual desktop parity, legacy OS launch and per-monitor DPI remain open.

## Stable release checkpoint after P2.4 (user decision, 2026-12-09)

After the complete P2.4 TIFF/BigTIFF implementation and final mandatory qualification, promote the qualified production sources to main and publish a new stable GitHub release with architecture explicitly identified as Windows x64 (AMD64). Proposed version: 0.0.2.0; suggested asset: ClassicPhotoViewer-0.0.2.0-windows-x64.exe, plus source archive. Update source/build version, About, PE metadata if present, README and release notes consistently. Keep production main clean: no test fixtures, diagnostic executables, reports or working artifacts in the release package; preserve development/test history on its working branch. Verify the final release build and mandatory regression/read-only gates, PE32+/AMD64 and imports; describe only qualified formats and OS support, preserve existing licensing/artwork distribution gate (do not publish unlicensed artwork). Existing stable 0.0.1.0 remains unchanged until this checkpoint. This decision does not authorize promotion or release before P2.4 final PASS.


---

# Текущее состояние проекта

**2026-12-10 — P2.4d.1 Native BigTIFF (64-bit IFD & Offsets), CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.4c.1 run 48363268538](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48363268538) SUCCESS, source a6b47058e6fc823cb393e61e38549d09864c4834da83e25c8c78e383f6d7ff36. Windows/Linux 27/27; tiles284 analytical and libtiff tile bytes exact,32 independent libtiff writer exact,14 malformed; previous1323 strips PASS, total1639 TIFF. WIC6/6; all mandatory gates PASS, optional Pillow JPEG SKIP. EXE783360 bytes, [artifact](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48363268538/artifacts/16314711138), [tiles oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48363268538/artifacts/16314226143).

## Current work

P2.4d.1 BigTIFF magic43, 8-byte offset size and zero reserved field, uint64 directory count/offsets, 20-byte entries, 8-byte inline value fields, SHORT/LONG/LONG8 arrays, checked 64-bit ranges before span conversion, explicit scalar narrowing checks; classic magic42 path retained. First IFD only, even IFD alignment accepted for interoperability, input/canvas256MiB, block-group256MiB, DEFLATE64MiB/block, expanded work512MiB, <=1048576 block entries and4096 IFD entries. BigTIFF container syntax supported within existing budgets, NOT >4GiB file reading; future random-access/large-image work P5. New 28th CTest2 exact +436 truncated, Linux449 converted classic analytical hashes exact and64 independent libtiff BigTIFF writer fixtures across endian/strips/tiles/compression/predictor/planar,32 malformed including high-32-bit offsets/counts and invalid header. Previous1639 corpus mandatory. CI pending. Next P2.4e JPEG compression; then GUI/read-only and final qualification. CMYK, orientation other than1, legacy LZW, Predictor3, compressed FillOrder2 and previously deferred layouts remain open. No TIFF GUI yet; no external production codec.

## Release and constraints

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) remains unchanged; main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87. C++23 native x64 AMD64 single EXE, static CRT, Win32/GDI display only, no external production codec. Strict read-only. No GPL source copied; no public artwork distribution before rights review. Actual desktop parity, legacy OS launch and per-monitor DPI remain open.

## Stable release checkpoint after P2.4 (user decision, 2026-12-09)

After the complete P2.4 TIFF/BigTIFF implementation and final mandatory qualification, promote the qualified production sources to main and publish a new stable GitHub release with architecture explicitly identified as Windows x64 (AMD64). Proposed version: 0.0.2.0; suggested asset: ClassicPhotoViewer-0.0.2.0-windows-x64.exe, plus source archive. Update source/build version, About, PE metadata if present, README and release notes consistently. Keep production main clean: no test fixtures, diagnostic executables, reports or working artifacts in the release package; preserve development/test history on its working branch. Verify the final release build and mandatory regression/read-only gates, PE32+/AMD64 and imports; describe only qualified formats and OS support, preserve existing licensing/artwork distribution gate (do not publish unlicensed artwork). Existing stable 0.0.1.0 remains unchanged until this checkpoint. This decision does not authorize promotion or release before P2.4 final PASS.


## P2.4d.1a — BigTIFF empty-input probe correction

Run [48449186950](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48449186950), source cb5620c95b198783a692ef598ef689841183017647f9963b6b8e00247261621f, overall FAILURE (Windows SUCCESS, Linux FAILURE at BigTIFF oracle). Windows/Linux CTest28/28, native BigTIFF2/2 and436 truncated, previous1639 classic TIFF exact, WIC6/6; 449 converted +64 libtiff-written BigTIFF completed without assertion, first16 malformed cases reached rejection before header-prefix-0 failed. Root cause: tiff_decode_probe rejected empty input with "input size" before decode_tiff; oracle requires decoder's "invalid or unsupported TIFF". The direct C++ test already confirms empty input rejection by the core. Correction: allow zero-byte input through the diagnostic probe, avoid a zero-length stream read, keep negative/oversize and I/O checks, and retain strict error/output assertions for all32 malformed cases. Add separate positive-group log summaries and richer failure diagnostics. No decoder core changes or reduced test criteria. Full regression rerun mandatory, no formal BigTIFF PASS until successful. Previous qualified checkpoint remains P2.4c.1. Next JPEG compression only after PASS. Stable Windows x64 release checkpoint unchanged.


---

# Текущее состояние проекта

**2026-12-10 — P2.4e.1 Native TIFF JPEG Compression7, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.4d.1a run 48452059996](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48452059996) SUCCESS, source c3edc92fff326522b601cb3fb434d8082bbfd1e3b879aa01653d63373a50c30d. Windows/Linux28/28, BigTIFF449 converted+64 independent writer exact, native2/2 and436 truncated,32 malformed, previous1639 classic exact; total2152 main corpus; WIC6/6. All mandatory gates PASS, optional Pillow JPEG SKIP. EXE783360 bytes, [artifact](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48452059996/artifacts/16355974992), [BigTIFF oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48452059996/artifacts/16358020622).

## Current work

P2.4e.1 native JPEG Compression7 reuses native JPEG entropy/IDCT/color pipeline, TIFF-controlled photometric/sampling, strict expected segment geometry, independent table state for each segment and optional UNDEFINED JPEGTables, reject local redefinition of global tables, ignore APP/COM, baseline 8-bit Huffman only. Classic/BigTIFF strips/tiles, chunky gray BlackIsZero/WhiteIsZero, RGB and YCbCr 1x1/2x1/2x2 with centered positioning and full-range default coefficients, explicit ReferenceBlackWhite. JPEG planar/alpha/CMYK, old Compression6, nonbaseline JPEG, nonstandard color ranges and chroma positioning deferred. Prior 256MiB input/canvas, block and512MiB work caps retained; JPEG SOF dimensions <=65535. Technical reference TIFF Tech Note2 https://libtiff.gitlab.io/libtiff/specification/technote2.html (no external code copied). Mandatory Linux160 independent libtiff JPEG fixtures across 4 table modes, endian, container, strips/tiles and5 color/sampling modes, max channel error5 and mean<=1 against libtiff RGBA (lossy JPEG, not exact); 11 invalid. Existing28 CTest and2152 corpus gates retained. CI pending. Next P2.4f GUI/read-only after qualification and scope review; then final. Other previously deferred layouts remain open. BigTIFF >4GiB not supported; no TIFF GUI yet. No production external codec.

## Release and constraints

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) remains unchanged; main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87. C++23 native x64 AMD64 single EXE, static CRT, Win32/GDI display only, no external production codec. Strict read-only. No GPL source copied; no public artwork distribution before rights review. Actual desktop parity, legacy OS launch and per-monitor DPI remain open.

## Stable release checkpoint after P2.4 (user decision, 2026-12-09)

After the complete P2.4 TIFF/BigTIFF implementation and final mandatory qualification, promote the qualified production sources to main and publish a new stable GitHub release with architecture explicitly identified as Windows x64 (AMD64). Proposed version: 0.0.2.0; suggested asset: ClassicPhotoViewer-0.0.2.0-windows-x64.exe, plus source archive. Update source/build version, About, PE metadata if present, README and release notes consistently. Keep production main clean: no test fixtures, diagnostic executables, reports or working artifacts in the release package; preserve development/test history on its working branch. Verify the final release build and mandatory regression/read-only gates, PE32+/AMD64 and imports; describe only qualified formats and OS support, preserve existing licensing/artwork distribution gate (do not publish unlicensed artwork). Existing stable 0.0.1.0 remains unchanged until this checkpoint. This decision does not authorize promotion or release before P2.4 final PASS.

---

# Текущее состояние проекта

**2026-12-10 — P2.4e.2 TIFF Orientation & Conventional CMYK, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.4e.1 run 48454010603](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48454010603) SUCCESS, source e35ddeb84e865b41ed5eda7693e198b56581e7d64ceeba05ca5325114d2bbe12. Windows/Linux28/28; JPEG TIFF160/160 within max5/mean1, observed max1 and worst mean0.0098; 11 invalid rejected. Previous2152 TIFF exact, total2312 corpus; WIC6/6, mandatory gates PASS, optional Pillow JPEG SKIP. EXE784384 bytes, [artifact](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48454010603/artifacts/16358552001), [JPEG oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48454010603/artifacts/16356839587).

## Current work

P2.4e.2 scope review found TIFF orientation2–8 and conventional CMYK as practical pre-GUI gaps. Implement orientation1–8 direct coordinate mapping for all supported codecs, no additional full raster; swap dimensions for5–8. Add Separated photometric5 four-ink CMYK unsigned8/16-bit, chunky/planar, existing lossless compressions and Predictor2, classic/BigTIFF strips/tiles; rounded unprofiled subtractive conversion at source precision; explicit InkSet1/NumberOfInks4, reject spot names and alpha. Mandatory Linux64 RGB orientation exact,256 CMYK analytical/native libtiff samples exact (8-bit orientation1 additionally independent RGBA tolerance2),32 JPEG orientation metamorphic exact,6 malformed. Baseline orientation-invalid fixture now9 rather than newly supported6. Existing28 CTest and2312 corpus gates retained. CI pending.

## Scope review before GUI/release

P2.4e.2 is an added compatibility substage; do not call TIFF universally supported. Remaining gaps for explicit evaluation before final qualification: legacy OJPEG6, JPEG CMYK and planar, non-JPEG YCbCr and non-default JPEG color ranges/positioning, compressed FillOrder2, old reversed LZW, associated WhiteIsZero/palette/packed alpha, bilevel fax CCITT, signed/float samples and Predictor3. These are not silently declared PASS; prioritize practical compatibility and record unsupported variants in final release notes. ICC/HDR, multipage presentation remain P6; large random-access >256MiB P5. No TIFF GUI yet; next scope closure/GUI P2.4f after CI PASS, then final qualification. No production external codec.

## Release and constraints

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) remains unchanged; main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87. C++23 native x64 AMD64 single EXE, static CRT, Win32/GDI display only, no external production codec. Strict read-only. No GPL source copied; no public artwork distribution before rights review. Actual desktop parity, legacy OS launch and per-monitor DPI remain open.

## Stable release checkpoint after P2.4 (user decision, 2026-12-09)

After the complete P2.4 TIFF/BigTIFF implementation and final mandatory qualification, promote the qualified production sources to main and publish a new stable GitHub release with architecture explicitly identified as Windows x64 (AMD64). Proposed version: 0.0.2.0; suggested asset: ClassicPhotoViewer-0.0.2.0-windows-x64.exe, plus source archive. Update source/build version, About, PE metadata if present, README and release notes consistently. Keep production main clean: no test fixtures, diagnostic executables, reports or working artifacts in the release package; preserve development/test history on its working branch. Verify the final release build and mandatory regression/read-only gates, PE32+/AMD64 and imports; describe only qualified formats and OS support, preserve existing licensing/artwork distribution gate (do not publish unlicensed artwork). Existing stable 0.0.1.0 remains unchanged until this checkpoint. This decision does not authorize promotion or release before P2.4 final PASS.

---

# Текущее состояние проекта

**2026-12-10 — P2.4e.3 Native CCITT Fax (MH/T.4/T.6), CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.4e.2 run 48455405925](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48455405925) SUCCESS, source 860e43e2b5d3cb7929f01067c3b585be059b3c8909752ade8ae52f3bf45f6567. Windows/Linux28/28, RGB orientations64, JPEG orientations32, CMYK256 exact,6 malformed. Previous2312 TIFF, total2664, WIC6/6. Mandatory gates PASS; optional Pillow JPEG SKIP. EXE784384 bytes, [artifact](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48455405925/artifacts/16358751762), [oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48455405925/artifacts/16358193523).

## Current work

P2.4e.3 native CCITT Compression2 Modified Huffman, Compression3 Group3 1D/mixed2D with optional EOL alignment, Compression4 Group4 2D, both compressed FillOrder values; canonical packed MSB-first output, photometric0/1, strips/tiles and classic/BigTIFF. Standard terminating/makeup tables from TIFF Rev4 https://cool.culturalheritage.org/bytopic/imaging/std/tiff4.html ; fresh reference per block, pass/horizontal/vertical modes, bounded exact rows, optional end markers with zero byte padding, reject extension/uncompressed fax mode and invalid options. Width<=262144, aggregate padded fax pixels<=128Mi, existing256MiB input/canvas and512MiB expanded-work limits retained. No copied decoder implementation. New 29th CTest12 hand-built exact,10 malformed; Linux204 independent libtiff encoded files and sample oracle,6 malformed; 2664 prior corpus mandatory. CI pending.

## Scope review before GUI/release

Orientation1–8 and conventional unprofiled CMYK8/16 lossless now PASS. Remaining after CCITT: old JPEG6, JPEG CMYK/planar, non-JPEG YCbCr and non-default JPEG color ranges/positioning, compressed FillOrder2 for other codecs, legacy reversed LZW, associated WhiteIsZero/palette/packed alpha, signed/float and Predictor3. Explicitly assess remaining practical compatibility before GUI; unsupported variants must be documented. ICC/HDR and multipage P6, >256MiB random access P5. No TIFF GUI yet, no external production codec.

## Release and constraints

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) remains unchanged; main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87. C++23 native x64 AMD64 single EXE, static CRT, Win32/GDI display only, no external production codec. Strict read-only. No GPL source copied; no public artwork distribution before rights review. Actual desktop parity, legacy OS launch and per-monitor DPI remain open.

## Stable release checkpoint after P2.4 (user decision, 2026-12-09)

After the complete P2.4 TIFF/BigTIFF implementation and final mandatory qualification, promote the qualified production sources to main and publish a new stable GitHub release with architecture explicitly identified as Windows x64 (AMD64). Proposed version: 0.0.2.0; suggested asset: ClassicPhotoViewer-0.0.2.0-windows-x64.exe, plus source archive. Update source/build version, About, PE metadata if present, README and release notes consistently. Keep production main clean: no test fixtures, diagnostic executables, reports or working artifacts in the release package; preserve development/test history on its working branch. Verify the final release build and mandatory regression/read-only gates, PE32+/AMD64 and imports; describe only qualified formats and OS support, preserve existing licensing/artwork distribution gate (do not publish unlicensed artwork). Existing stable 0.0.1.0 remains unchanged until this checkpoint. This decision does not authorize promotion or release before P2.4 final PASS.

---

# Текущее состояние проекта

**2026-12-10 — P2.4e.4a TIFF JPEG CMYK & Planar RGB/CMYK, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.4e.3 run 48456606840](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48456606840) SUCCESS, source 0fd72f35b151e94dff4f79db9fedd3519dd2e6c9c746570c057c1e543a3a85b7. Windows/Linux29/29, native fax12/12 and10 malformed, independent libtiff writer/sample204/204 exact,6 malformed; previous2664 TIFF gates PASS, total2868 main corpus. WIC6/6; mandatory gates PASS, optional Pillow JPEG SKIP. EXE784384 bytes, [artifact](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48456606840/artifacts/16360405042). No separately surfaced fax report artifact in queried listing.

## Current work

P2.4e.4a adds JPEG7 8-bit baseline conventional four-ink CMYK chunky and planar RGB/CMYK (also single-component grayscale separate layout). TIFF controls normal ink polarity, not standalone Adobe APP14 convention. Planar segments decode individually with fresh tables/state, then combine by TIFF plane order into oriented BGRA; existing block-group cap includes four-byte grayscale intermediate per plane. All existing JPEG tags/geometry/budgets retained. Independent Linux96 libtiff-generated files across II/MM, classic/BigTIFF, strips/tiles, RGB planar + CMYK chunky/planar, four JPEGTables modes; libtiff decoded samples used for expected BGRA, max channel5 and mean<=1,6 malformed. Existing29 CTest and2868 corpus retained. CI pending. JPEG YCbCr planar deferred for distinct subsampled-plane geometry and upsampling; old JPEG6, arbitrary ink sets, JPEG alpha, progressive/extended JPEG-in-TIFF not supported. Previous malformed CMYK test renamed to non-JPEG payload; invalid bytes unchanged.

## Scope review before GUI/release

CCITT MH/Group3/Group4 now PASS (no uncompressed extension). Remaining: old JPEG6, planar YCbCr and non-JPEG YCbCr/non-default JPEG color ranges, compressed FillOrder2 for other codecs (audit PackBits synthetic fixtures against independent writer), legacy reversed LZW, associated WhiteIsZero/palette/packed alpha, signed/float/Predictor3. Next P2.4e.4b FillOrder interoperability and scope closure; assess remaining YCbCr/OJPEG/other variants explicitly, document unsupported in release rather than claim universal support. ICC/HDR and multipage P6, >256MiB random access P5. No TIFF GUI yet, no external production codec.

## Release and constraints

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) remains unchanged; main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87. C++23 native x64 AMD64 single EXE, static CRT, Win32/GDI display only, no external production codec. Strict read-only. No GPL source copied; no public artwork distribution before rights review. Actual desktop parity, legacy OS launch and per-monitor DPI remain open.

## Stable release checkpoint after P2.4 (user decision, 2026-12-09)

After the complete P2.4 TIFF/BigTIFF implementation and final mandatory qualification, promote the qualified production sources to main and publish a new stable GitHub release with architecture explicitly identified as Windows x64 (AMD64). Proposed version: 0.0.2.0; suggested asset: ClassicPhotoViewer-0.0.2.0-windows-x64.exe, plus source archive. Update source/build version, About, PE metadata if present, README and release notes consistently. Keep production main clean: no test fixtures, diagnostic executables, reports or working artifacts in the release package; preserve development/test history on its working branch. Verify the final release build and mandatory regression/read-only gates, PE32+/AMD64 and imports; describe only qualified formats and OS support, preserve existing licensing/artwork distribution gate (do not publish unlicensed artwork). Existing stable 0.0.1.0 remains unchanged until this checkpoint. This decision does not authorize promotion or release before P2.4 final PASS.

---

# Текущее состояние проекта

**2026-12-10 — P2.4e.4b TIFF FillOrder Interoperability, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md).

## Последний успешный checkpoint

[P2.4e.4a run 48457621434](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48457621434) SUCCESS, source 96f5a0f00335a0cb8922d6b1a44a342ac847e97e9aa9d885e236644b56a26d30. Windows/Linux29/29, JPEG RGB planar/CMYK chunky/planar96/96, max1 worst mean0.0102,6 malformed; previous2868 corpus PASS, total2964. Optional Pillow JPEG SKIP; all mandatory gates PASS. [Windows x64 artifact](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48457621434/artifacts/16359629009), [JPEG separated oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48457621434/artifacts/16359244988).

## Current work

P2.4e.4b fixes FillOrder2 at storage-block boundary. Local independent libtiff experiment: 11 matched pairs at 8/16 bits (uncompressed, PackBits, LZW, both DEFLATE IDs; JPEG8): raw storage reversed bytewise for first10, JPEG unchanged. Reference https://libtiff.gitlab.io/libtiff/api/group__libtiff__private__image__transfers.html . Independently implemented bit reversal before decompression, canonical MSB output for all sample depths, fax consumes FillOrder itself, JPEG markers unchanged. Correct 18 prior synthetic PackBits FillOrder2 fixtures (reverse compressed bytes rather than pre-compression samples), keep counts and expected pixels, replace obsolete invalid16-bit FillOrder2 assertion with reserved0. Previous corpus2964 retained with corrected encoding. New Linux440 lossless libtiff-generated FillOrder2 fixtures, full native sample/analytical BGRA oracle,8 JPEG fixtures max5 mean1,4 malformed. CI pending. No external production codec. Existing29 CTest retained. Existing bounds retained; normalization uses one bounded raw-block scratch.

## Scope review before GUI/release

CCITT and JPEG CMYK/planar RGB/CMYK PASS. Remaining: old JPEG6, planar YCbCr and non-JPEG YCbCr/non-default JPEG color ranges, legacy reversed LZW, associated WhiteIsZero/palette/packed alpha, signed/float/Predictor3. Next P2.4e.4c remaining compatibility review; explicit release scope, not universal TIFF support. ICC/HDR and multipage P6, >256MiB random access P5. No TIFF GUI yet; P2.4f then final qualification.

## Release and constraints

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) remains unchanged; main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87. C++23 native x64 AMD64 single EXE, static CRT, Win32/GDI display only, no external production codec. Strict read-only. No GPL source copied; no public artwork distribution before rights review. Actual desktop parity, legacy OS launch and per-monitor DPI remain open.

## Stable release checkpoint after P2.4 (user decision, 2026-12-09)

After the complete P2.4 TIFF/BigTIFF implementation and final mandatory qualification, promote the qualified production sources to main and publish a new stable GitHub release with architecture explicitly identified as Windows x64 (AMD64). Proposed version: 0.0.2.0; suggested asset: ClassicPhotoViewer-0.0.2.0-windows-x64.exe, plus source archive. Update source/build version, About, PE metadata if present, README and release notes consistently. Keep production main clean: no test fixtures, diagnostic executables, reports or working artifacts in the release package; preserve development/test history on its working branch. Verify the final release build and mandatory regression/read-only gates, PE32+/AMD64 and imports; describe only qualified formats and OS support, preserve existing licensing/artwork distribution gate (do not publish unlicensed artwork). Existing stable 0.0.1.0 remains unchanged until this checkpoint. This decision does not authorize promotion or release before P2.4 final PASS.

---

# Текущее состояние проекта

**2026-12-10 — P2.4f.1 TIFF/BigTIFF GUI & Strict Read-Only, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md) · [TIFF scope](TIFF_SCOPE.md).

## Последний успешный checkpoint

[P2.4e.4b run 48458489598](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48458489598) SUCCESS, source d2b773945b2e13059b1db923c2958e2c50d55a43712ed6610921aa9243a5df15. Windows/Linux29/29, FillOrder2 lossless440 exact + JPEG8 within max5/mean1,4 malformed. JPEG separated96 max1/worst mean0.0102; previous2964 corpus PASS, total3412. WIC6/6, all mandatory gates PASS, optional Pillow JPEG SKIP. EXE784384 bytes, [artifact](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48458489598/artifacts/16360116875), [FillOrder oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48458489598/artifacts/16358864663).

## Current work

P2.4e.4c review records qualified core and explicit unsupported profiles in TIFF_SCOPE.md; practical profile boundary for 0.0.2.0, not universal support. P2.4f.1 connects Classic/BigTIFF II/MM magic42/43 to native decode_image; open dialog filters and case-insensitive folder navigation for tif/tiff/btf/tf8/bigtiff; static images use common transactional load, alpha compositor and read-only input; no new save/write/registration behavior. Existing native TIFF and BigTIFF positive tests exercise dispatch, four malformed signature cases added. Windows generated fixtures classic RGBA9x5 and oriented BigTIFF5x9->9x5, corrupt TIFF, BMP and JPEG: verify exact first pixels, no animation timer, alpha normal/fullscreen, rotate/zoom/pan, failed open preserves image, skip corrupt, mixed navigation/slideshow/wrap, reopen exact. Reuse full snapshot and NTFS deny-write/delete/attribute/directory ACL + ADS qualification. Prior29 CTest and3412 core corpus gates retained; CI pending. Next P2.4g final qualification incl real production dispatch, release packaging and all regression checks. No production external codec. No main/release until final PASS.

## Release and constraints

[0.0.1.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.1.0) remains unchanged; main e8922a368d3a076131f7b6dbf511fbdc16b7f7b317fca5531c4031cb938abc87. C++23 native x64 AMD64 single EXE, static CRT, Win32/GDI display only. Strict read-only. No GPL source copied; no public artwork distribution before rights review. Actual desktop parity, legacy OS launch and per-monitor DPI remain open. See TIFF_SCOPE.md for unsupported TIFF profiles and memory limits.

## Stable release checkpoint after P2.4 (user decision, 2026-12-09)

After the complete P2.4 TIFF/BigTIFF implementation and final mandatory qualification, promote the qualified production sources to main and publish a new stable GitHub release with architecture explicitly identified as Windows x64 (AMD64). Proposed version: 0.0.2.0; suggested asset: ClassicPhotoViewer-0.0.2.0-windows-x64.exe, plus source archive. Update source/build version, About, PE metadata if present, README and release notes consistently. Keep production main clean: no test fixtures, diagnostic executables, reports or working artifacts in the release package; preserve development/test history on its working branch. Verify the final release build and mandatory regression/read-only gates, PE32+/AMD64 and imports; describe only qualified formats and OS support, preserve existing licensing/artwork distribution gate (do not publish unlicensed artwork). Existing stable 0.0.1.0 remains unchanged until this checkpoint. This decision does not authorize promotion or release before P2.4 final PASS.

---

# Текущее состояние проекта

**2026-12-10 — P2.4g.1 Final TIFF Qualification / 0.0.2.0 candidate, CI pending.**

Репозиторий matedwq/Classic-Photo-Viewer-UI; рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md) · [TIFF scope](TIFF_SCOPE.md).

## Последний успешный checkpoint

[P2.4f.1 run 48459633511](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48459633511) SUCCESS, source dd1996ea53ce9dfd23a9dcc08bda53c83207b8a6a704e751c7d0ca59b769f6bc. Mandatory Windows/Linux gates PASS, prior3412 core corpus, native dispatch and WIC6/6, GUI TIFF/BigTIFF exact pixel and alpha/rotation/zoom/pan/navigation/slideshow PASS, snapshot9/9 normal and9/9 ACL,6/6 allowed+6/6 denied,3/3 ADS. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48459633511/artifacts/16360268486), [read-only](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48459633511/artifacts/16360218726), [ACL](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48459633511/artifacts/16360413517). Optional Pillow JPEG SKIP.

## Current work

P2.4g.1 bumps development candidate version to0.0.2.0, synchronizes About via generated version.hpp, replaces stale build-stage label with Windows x64 (AMD64), adds PE VERSIONINFO resource (matedwq, MIT, product/file version). Linux final corpus replay: require all3412 prior TIFF valid fixtures through actual decode_image and direct TIFF core, exact parity and source SHA256 unchanged; all generated .invalid files rejected by production dispatcher, no output. Independent reference gates retained; no weakening of error checks. Windows adds four real production EXE command-line launches (classic and BigTIFF, normal and denied ACL), title checks and graceful exit within existing snapshots; PE gate checks AMD64/PE32+ GUI, file/product version, author, native import allowlist, no delay imports, file SHA256. Full regression and29 CTest retained. No TIFF decoder changes. CI pending, not a stable release.

## Release gate

After P2.4g PASS prepare clean production main/release candidate, verify reproducible build and licensing. Existing workflow captures original Windows artwork for private qualification; public distribution of that payload is NOT authorized by this milestone. Public artifact requires rights clearance or independently licensed/recreated graphics with appropriate qualification. Main and0.0.1.0 remain unchanged. Actual desktop parity, legacy OS launch and per-monitor DPI remain open. Scope/limits in TIFF_SCOPE.md. No automatic associations, no writes, no external production codec.

## Stable release checkpoint after P2.4 (user decision, 2026-12-09)

After the complete P2.4 TIFF/BigTIFF implementation and final mandatory qualification, promote the qualified production sources to main and publish a new stable GitHub release with architecture explicitly identified as Windows x64 (AMD64). Proposed version: 0.0.2.0; suggested asset: ClassicPhotoViewer-0.0.2.0-windows-x64.exe, plus source archive. Update source/build version, About, PE metadata if present, README and release notes consistently. Keep production main clean: no test fixtures, diagnostic executables, reports or working artifacts in the release package; preserve development/test history on its working branch. Verify the final release build and mandatory regression/read-only gates, PE32+/AMD64 and imports; describe only qualified formats and OS support, preserve existing licensing/artwork distribution gate (do not publish unlicensed artwork). Existing stable 0.0.1.0 remains unchanged until this checkpoint. This decision does not authorize promotion or release before P2.4 final PASS.

## P2.4g.1a — Final qualification harness correction

Run [48468766945](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48468766945), source 99756ffd24459caa1689db6f2a57c945bf69616b6d9359e4f7648d8fa40ad4f5, Windows/Linux FAILURE, CTest29/29 both and all previous TIFF reference gates PASS. Linux final dispatch processed3404/3404 valid and237/237 malformed without pixel/source-hash failure; expected3412 assertion failed because final replay omitted existing tiff-zip-libtiff-5-2 (8 independent LZW Predictor2 fixtures). Correct list, require exact3412 and237, write JSON before count assertions. Windows visual probe passed TIFF operations, but real EXE launch could not obtain exact expected title via Process.MainWindowHandle/MainWindowTitle within15s. Root cause of timeout not yet proven. Replace discovery with test-only Win32 EnumWindows filtered by PID, class CPVNativeWindow and exact title, request normal launch, log class/title/visibility/handle/session transitions, graceful PID-checked WM_CLOSE and exit0 mandatory. Normal and denied ACL launches retained; no skip or weaker decode/exit criteria. No production source change, no new command-line switch. PE/import gate not reached previously; candidate817152 bytes (798KiB). Full regression mandatory before release; main untouched. Artwork rights remain a distinct release blocker.


# Текущее состояние проекта

**2026-12-10 — P2.4 COMPLETE; 0.0.2.0 private stable release preparation.**

Рабочая ветка P1_native_ui_bmp. [План](PROJECT_PLAN.md) · [Этапы](DEVELOPMENT_STAGES.md) · [Архитектура](ARCHITECTURE.md) · [Тесты](TESTING.md) · [История](HISTORY.md) · [Handoff](HANDOFF.md) · [TIFF scope](TIFF_SCOPE.md).

## Последний успешный checkpoint

[P2.4g.1a run 48470178512](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48470178512) SUCCESS, source 48b7bf121eea3786fcb49057a7c65dc0dd3ca05f2f1dff7edbe92ef1ce6fb107. Windows/Linux29/29; TIFF3412/3412 direct/dispatcher exact,237 malformed rejected, source hashes unchanged; production EXE launches4/4 and graceful close, read-only snapshots9/9 normal/ACL, ACL6+6 and ADS3/3. Runner Session0 windows invisible, explains prior .NET lookup failure. PE version0.0.2.0 AMD64 PE32+ GUI,817152 bytes, imports COMCTL32,USER32,GDI32,SHELL32,COMDLG32,KERNEL32 only. All mandatory gates PASS, optional Pillow JPEG SKIP. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48470178512/artifacts/16365771262) · [final TIFF](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48470178512/artifacts/16364938684) · [PE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48470178512/artifacts/16366540033).

## Release checkpoint

User decision: stable0.0.2.0 after P2.4. Main promoted to clean production commit 6a5dcf11c22fb1dc8e994b77b4cdd652cfbb71e12a8feda9598d9778b5482328, 56 files, no tests/tools/workflows/diagnostics/artwork; inactive visual/pack probe branches removed, production-only CMake and README. All codec sources retained from qualified revision. Repository private verified. Release workflow release-0.0.2.0.yml gates publication on clean-main fallback build, actual qualified run/artifact SHA256 archives, matching PE report and final TIFF report, private repo and exact main ref; publishes the original fully tested artwork-bearing EXE, NOT rebuilt fallback. Draft upload checked before publish; no overwrite of existing tag/release. GitHub source archive points to clean main. Pending workflow results, not yet published. Original artwork public distribution unresolved; no public publishing. Physical desktop parity, legacy OS launch and DPI open. TIFF limits in TIFF_SCOPE.md.

## Next

After confirmed publication, P3.1 Native WebP. Retain working branch history and full regression gates; no production external codec. 0.0.1.0 preserved.


# Текущее состояние проекта

**2026-12-10 — UI.1 About focus and flicker hotfix / 0.0.2.1 candidate, CI pending.**

P2.4 complete (run48470178512, Windows/Linux29/29; TIFF3412/3412,237 malformed). Clean main 6a5dcf11c22fb1dc8e994b77b4cdd652cfbb71e12a8feda9598d9778b5482328 and private stable0.0.2.0 publication run [48471541833](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48471541833) SUCCESS. User reports About license text initially selected and visible flicker during zoom and mouse drag of enlarged image. WebP paused pending UI fixes.

## Current work

UI.1: explicit initial About OK focus and EM_SETSEL(0,0), return FALSE from WM_INITDIALOG; manual license selection/copy and read-only retained. Main paint uses persistent client-sized 32-bit top-down DIB memory DC, render dirty rectangle offscreen then one BitBlt, no separate WM_ERASEBKGND/class brush, all main invalidations no erase, wheel/trackbar/drag/animation view-only invalidation; unchanged drag skips invalidation. Toolbar state refreshed only on fit-state transition for continuous zoom. Alpha compositing cache reused across zoom/pan, invalidated on every source/frame/rotation replacement and recomputed for fullscreen background. Source pixels unchanged. Buffer bounded256MiB, released on destruction; direct paint fallback on allocation/GDI failure. No codec change. Automated About focus/selection and 30 buffered frame comparisons including wheel, drag, background erase, DIB reuse and view-only presentation preserving toolbar; full previous regression mandatory. Session0 cannot prove physical desktop flicker or smoothness; manual interactive verification required before promotion. Version0.0.2.1 candidate proposed to preserve published0.0.2.0. Main and existing releases unchanged; no WebP until user verifies. Original artwork private-only, licensing gate retained.

[Last fully qualified EXE 0.0.2.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48470178512/artifacts/16365771262) (contains user-reported UI defects). [Private release 0.0.2.0](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.2.0). [TIFF scope](TIFF_SCOPE.md).


## UI.1 automated qualification PASS — manual desktop acceptance pending

[Run 48473012214](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48473012214), qualified source be78c160c9df04f7373a2b250465db32e56e39c02848d1743af3cf77c9d97670, Windows/Linux29/29, About initial OK focus and empty license selection PASS; buffered interaction30/30 exact frame comparisons, WM_ERASEBKGND no-op, DIB reuse, viewport-only blit preserves toolbar, source pixels unchanged; visual captures8/8. TIFF3412/3412 direct/dispatcher exact,237 malformed rejected; real EXE launches4/4, read-only snapshots9/9 normal/ACL; all mandatory regressions PASS, optional Pillow JPEG SKIP. PE version0.0.2.1 AMD64 PE32+ GUI,819200 bytes, same six direct OS imports (COMCTL32,USER32,GDI32,SHELL32,COMDLG32,KERNEL32); DLLs are OS dependencies referenced by PE import table, not embedded or distributed, no external codec or dynamic CRT. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48473012214/artifacts/16366519355) · [visual report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48473012214/artifacts/16365883717) · [PE report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48473012214/artifacts/16366806859). Next gate: user interactive About, wheel/trackbar zoom, enlarged image mouse drag and fullscreen check on physical desktop. Session0 automated pixel parity is not proof of visible flicker-free presentation or frame timing. No further decoder changes until acceptance; main and published0.0.2.0 unchanged. After manual PASS promote clean0.0.2.1 and private release, then P3.1 WebP.


# Текущее состояние проекта

**2026-12-10 — UI.1 accepted by owner; 0.0.2.1 promoted to main, release CI pending.**

[Qualified run 48473012214](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48473012214), source be78c160c9df04f7373a2b250465db32e56e39c02848d1743af3cf77c9d97670; Windows/Linux29/29, About focus/empty selection PASS,30/30 buffered frames exact, TIFF3412/3412 and237 malformed, strict read-only, PE AMD64 version0.0.2.1,819200 bytes, six direct OS DLL imports. Owner confirms both UI defects resolved on actual desktop. Main 36559a24d57ed481b7f2aa92d7a0ec2491e306debb33c4c47377e6aa670da865, production-only56 files; only main.cpp/about_dialog.hpp, CMake version and README changed relative to0.0.2.0. Private release workflow verifies clean source build and exact qualified EXE/PE/TIFF artifact hashes before publishing. No new codecs in hotfix; existing releases preserved. [Qualified EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48473012214/artifacts/16366519355). Publication not yet confirmed.

## Next development

P3.1 Native WebP after release confirmation. Owner requests installed suite, default associations, fast Explorer thumbnails and removal of third-party image codec dependency. Recommended architecture documented in [WINDOWS_INTEGRATION.md](WINDOWS_INTEGRATION.md), [PROJECT_PLAN.md](PROJECT_PLAN.md), and stage plan: keep native system APIs, no reimplementation/replacement of Windows DLLs; single portable EXE + optional own isolated x64 COM Thumbnail Provider DLL sharing static C++23 decoder core; size-aware decode and benchmark optimization P5, installer/associations/Explorer qualification P7. No WIC/GDI+ decoding or external codecs; no silent UserChoice bypass; source strict read-only remains. Windows inbox components not removed; other apps may require their own codecs. Proposed installer choice and measurable performance thresholds after baseline. Public original-artwork redistribution rights unresolved, private releases only. Old OS/per-monitor DPI/other physical desktop matrix remain unqualified.

[Handoff](HANDOFF.md) · [Stages](DEVELOPMENT_STAGES.md) · [Architecture](ARCHITECTURE.md) · [Testing](TESTING.md) · [History](HISTORY.md).


# P3.1a — Native RIFF/WebP container

P3.1a implementation pending CI: native C++23 structural parser, offsets into immutable bytes, simple VP8/VP8L, VP8X, ICC/EXIF/XMP ranges, ALPH, ANIM/ANMF geometry, durations, loop count, blend/dispose. 256MiB input/canvas, 4096 frames, 65536 chunks. Checked sizes, little-endian arithmetic, zero padding, known reconstruction ordering, no duplicate images, dimensions/canvas checks. Conservative strict policy rejects trailing bytes and nonzero reserved fields; VP8L alpha hint advisory. No entropy/pixel validation, no WebP dispatch/UI extensions yet. Test-only libwebp encoder 24 static files, native synthetic structural/truncation/limit tests; 30 CTest expected and prior regression mandatory. Reference libraries not linked in production. Independent animation writer qualification later. Specs: https://developers.google.com/speed/webp/docs/riff_container and https://developers.google.com/speed/webp/docs/webp_lossless_bitstream_specification . Next P3.1b VP8L native lossless decode, then VP8 lossy, alpha, animation, GUI/read-only and final. Main stable0.0.2.1 untouched.

Owner explicit agreement 2026-12-10: ALL planned codecs in portable EXE first, then thumbnail module and installed suite. No system DLL reimplementation, no early COM/installer work. P5 performance foundations may support portable codecs; P7 integration only after codec scope complete.


## Утверждённая последовательность разработки (решение владельца 2026-12-10)

**Сначала все запланированные кодеки реализуются и квалифицируются в Portable. Затем оптимизированный модуль эскизов Проводника и установочная версия. Системные DLL не заменяем, используем штатные Windows API.**

Это обязательный порядок, а не рекомендация. До завершения форматов Portable не реализуем COM Thumbnail Provider, регистрацию ассоциаций или установщик. Общие архитектурные решения и оптимизации ядра допускаются в ходе разработки Portable, но не переносят P7 вперёд. Portable остаётся самостоятельным EXE без регистрации/установки; установленная версия использует тот же нативный код и собственный изолированный x64 обработчик эскизов. Не заменяем/патчим/удаляем штатные DLL, не используем WIC/GDI+ для декодирования и сторонние runtime-кодеки. Подробности: [WINDOWS_INTEGRATION.md](WINDOWS_INTEGRATION.md).

## P3.1b.1 — Native VP8L single-group entropy core (CI pending)

P3.1a PASS run48477655376, source 71ad00c6f164b07d58a8003469c81d3640392c0b1ce01a54a8b99f48b073ad61, Windows/Linux30/30; native6 valid structures and312 rejected, independent libwebp24/24 containers, TIFF3412/3412 and237 malformed, PE AMD64 0.0.2.1 819200 bytes. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48477655376/artifacts/16369218050) · [container oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48477655376/artifacts/16369516975). Optional Pillow JPEG SKIP.

New src/webp_lossless.cpp/.hpp: own bounded LSB field reader and canonical prefix codes (simple/normal, repeat16/17/18, optional code-length token limit, full tree/single leaf checks), single prefix group, BGRA literals, LZ77 length/distance, standard 120-neighbor map, overlapping copies, zero-initialized color cache bits1..11, version/dimensions/256MiB raster/input bounds. No transforms or spatial multiple-group decode yet; no dispatch/GUI claim. Native 32 constant fixtures and truncation/unsupported tests, independent handcrafted24 fixtures decoded by libwebp and analytical BGRA, full regression31 CTest expected. Spec https://developers.google.com/speed/webp/docs/webp_lossless_bitstream_specification (sections 3,5,6; own implementation, standard numeric format tables). Reference libwebp test-only. Next P3.1b.2 spatial entropy groups and inverse transforms with actual independent encoder corpus; separate substeps as needed. Main0.0.2.1 untouched.


## P3.1b.2 — VP8L Spatial Entropy Groups (CI pending)

P3.1b.1 PASS [48478758520](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48478758520), source b27a184668c7ecfe76b3b4402f609dd9206c46b8cb01c31c846ceb940c4d247f. Windows/Linux31/31; native32 exact constant fixtures and372 malformed/truncated/unsupported rejected; independent libwebp24/24 exact BGRA (handwritten entropy fixtures, no transforms), container24/24, TIFF3412/3412 and237 malformed, About/buffered UI PASS, PE AMD64 version0.0.2.1 819200 bytes. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48478758520/artifacts/16369538121) · [entropy oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48478758520/artifacts/16369234853). Optional Pillow JPEG SKIP.

P3.1b.2 adds entropy-image decoding (one nonrecursive auxiliary image), group ID from red/green, 4..512-pixel blocks, index order for sparse IDs, select group at each literal/cache/LZ token start; overlapping copies can cross group boundaries and share global cache. Conservative 4096 declared-group limit (format allows65536) plus16Mi alphabet-entry work cap, separate from256MiB raster/input limit; document unsupported over-budget streams. Native45/45 spatial pixels + truncation/budget tests. New independent libwebp oracle11 handwritten spatial streams (all8 block sizes, sparse ID256, cross-group LZ and cache), previous24 mandatory. No inverse transforms, actual encoder corpus or GUI integration yet. All prior regression retained. Next P3.1b.3 inverse transforms, then full independent encoder corpus P3.1b.4. Stable main0.0.2.1 unchanged.


## P3.1b.3 — Native VP8L Inverse Transforms (CI pending)

P3.1b.2 PASS [48479611819](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48479611819), source db9fa81bb8c4fbc61d22341e79cae064ece46beca653b19682fe97a714ba4440, Windows/Linux31/31; native32 constants,45/45 spatial pixels,396 rejected; independent24 entropy +11 spatial =35 distinct exact BGRA streams; eight block sizes4..512, sparse group256, cross-group LZ/cache PASS; TIFF3412/3412 and237 malformed, PE AMD64 version0.0.2.1 819200 bytes, buffered interaction30/30. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48479611819/artifacts/16370246825) · [spatial oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48479611819/artifacts/16370091222). Optional Pillow JPEG SKIP.

P3.1b.3 implements all four inverse transforms from WebP Lossless specification section4: predictor0..13 (per-channel floor averages, Select tie top, clamp modes, special edges/rightmost TR), signed fixed-point cross-color, modulo subtract-green, cumulative palette with 1/2/4/8-bit indices, absent indices transparent black. Transform order reversed and width tracked after palette packing; reject duplicate transform and predictor>13. Auxiliary entropy images decoded with no main header/meta marker. Input/canvas256MiB, group cap4096 retained. Test native subtract-green and malformed transform checks plus independent libwebp and analytical oracle66 handcrafted streams, 35 previous distinct entropy/spatial streams, full regression. No claim of real encoder compatibility yet; next P3.1b.4 actual encoder corpus, expanded malformed/edge tests and full lossless qualification. GUI/dispatch still deferred. Main0.0.2.1 unchanged.


## P3.1b.4 — VP8L Full Encoder Qualification (CI pending)

P3.1b.3 PASS [48480637483](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48480637483), source 5e6dceb06376e251cd82f9137ab7b3e3b9fc46565301c4964f884a59a8342e41, Windows/Linux31/31, native398 malformed/truncated/unsupported rejected; independent24 entropy +11 spatial +66 transform =101 distinct exact BGRA streams, all14 predictors, signed color, subtract green, palette, reverse order PASS. TIFF3412/3412 and237 malformed, UI buffered30/30, PE AMD64 0.0.2.1 819200 bytes. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48480637483/artifacts/16370602575) · [transform report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48480637483/artifacts/16369751992). Optional Pillow JPEG SKIP.

New P3.1b.4 actual encoder gate: test-only C++ helper linked to system libwebp on Linux (requires development headers/library), lossless presets0/4/9 and large0/6, exact=1 preserves hidden RGB, single-thread reference. Deterministic228 encoder cases: 216 combinations of 6 dimensions, 6 synthetic patterns (constant/gradient/palette/noise/repeated/photo-like), opaque/alpha and3 presets;12 larger1025x513. Native output compared byte-for-byte to independently decoded libwebp and exact original BGRA; source hashes checked. Report includes first-transform census, size, subprocess elapsed time (not a decoder throughput benchmark), per-case errors and output hashes, preserved valid fixtures. 60 deliberate invalid RIFF/VP8L mutations/truncations from6 real encoded seeds must exit1 with no output, source unchanged. 101 prior distinct oracle cases and all existing mandatory regression retained. No production source changes in this qualification step. CI must pass before claiming qualified VP8L within limits (256MiB,4096 prefix groups); real photo corpus, broad fuzzing and performance remain future work. Next fix any failures, otherwise P3.1c native VP8 lossy. No GUI WebP dispatch yet; stable main0.0.2.1 unchanged. Owner-approved portable-first ordering remains binding.


## P3.1b.4a — Test-only libwebp SDK acquisition (CI pending)

P3.1b.4 run [48481862371](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48481862371), source 101e07bddd1206722a6eb6552a86202a330ce2de9d19988ca49a85af3696b5e5: Windows success31/31; Linux CTest31/31, previous101 independent VP8L exact BGRA, TIFF3412/3412 and237 malformed PASS; Linux final encoder step failed at compilation: webp/encode.h missing. Actual228 encoded fixture and60 malformed tests NOT RUN, not a decoder failure or full VP8L qualification PASS. Installed libwebp runtime already works in previous ctypes oracles. PE AMD64 0.0.2.1 819200 bytes PASS.

P3.1b.4a adds tests/build_webp_lossless_encoder.sh: query installed libwebp7:amd64 version; reuse installed matching development headers or apt-get download exactly matching libwebp-dev:amd64 into build/webp-test-sdk and verify package/version/architecture, log SHA256, extract locally with dpkg-deb -x. Link installed SONAME libwebp.so.7 directly, audit ldd. No sudo, apt install, host package/runner configuration change or production dependency. Official configured APT repositories/indexes must provide matching package; if unavailable mandatory gate fails explicitly, no header ABI guessing or reduced coverage. Full228/60 exact hidden-RGB tests unchanged,101 existing oracle cases and all regressions retained. No production code changed. Next: verify actual encoder corpus; repair decoder if required, only then P3.1c VP8 lossy. Stable main0.0.2.1 unchanged; approved portable-first order retained. Last fully successful [P3.1b.3 EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48480637483/artifacts/16370602575).


## P3.1c.1 — VP8 native boolean decoder and control prefix (CI pending)

P3.1b.4a PASS [48482918814](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48482918814), qualified source 8da165671490d56ca555b493f5f23e8316529c054b098ff5cb1ccebd1d910a7d. Windows/Linux31/31; SDK locally acquired matching libwebp1.3.2-0.4build3, encoder228/228 exact source+oracle BGRA,60 malformed rejected, prior101 exact =329 distinct valid streams. First transform census none35,predictor33,color0,green65,palette95 (color independently covered in handcrafted tests). TIFF3412/3412 and237 malformed, buffered30/30, PE AMD64 0.0.2.1 819200 bytes. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48482918814/artifacts/16371596846) · [full oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48482918814/artifacts/16371770550). Optional Pillow JPEG SKIP. Close P3.1b qualified scope within memory/group budgets; no GUI WebP yet, real photo corpus/performance/fuzzing deferred.

P3.1c.1: new webp_vp8.cpp/.hpp, own bounded boolean arithmetic reader (RFC6386 sections7,9,19), visible keyframe tag/dimensions, control prefix through refresh entropy flag, segmentation and signed quant/filter deltas, loop-filter type/level/sharpness, 1/2/4/8 coefficient partitions with checked offset/length. No token probability updates or macroblock decode yet. Test-only probe, native CTest32 expected; arbitrary-precision interval writer32 analytical header cases,48 actual libwebp lossy encoder structural cases,22 malformed partition cases. No pixel claim for VP8. Spec https://datatracker.ietf.org/doc/html/rfc6386 . Proposed substeps: c.2 token probability tables/updates and keyframe modes; c.3 coefficient entropy/dequantization; c.4 intra prediction and inverse DCT/WHT; c.5 loop filter and YUV->BGRA; c.6 independent pixel qualification. Adjust breakdown to actual test findings. Existing full VP8L gate and all regressions mandatory. Main0.0.2.1 unchanged. Approved portable-first ordering remains binding.


## P3.1c.2 — VP8 coefficient probabilities and keyframe modes (CI pending)

P3.1c.1 PASS [48483851754](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48483851754), source b1c296727d854a157d6c07e90b13d936f20653f48b4154d0c92bab0f00f612b6, Windows/Linux32/32;32 analytical headers,48 actual libwebp encoder structures,22 malformed partitions and33 native invalid headers rejected; VP8L329/329,TIFF3412/3412, UI30/30, PE AMD64 0.0.2.1 819200 bytes. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48483851754/artifacts/16372190287) · [VP8 header report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48483851754/artifacts/16371895793). Optional Pillow JPEG SKIP.

P3.1c.2: continue same bounded boolean reader after control prefix; 1056 coefficient default/update probabilities, optional skip probability, segmentation ID and skip bit, keyframe 5 luma/4 UV modes, all10 intra4 subblock modes with above/left context and whole-macroblock propagation, bounded raster macroblock records. RFC6386 sections9.10–11,13.4–13.5. Numerical format tables only transcribed from libwebp v1.3.2 tree_dec.c with RFC context remapping, BSD notice preserved in src/webp_vp8_tables.hpp; no decoder implementation copied and no runtime dependency. Future release must include upstream notice in distributed materials (and preferably About), before code is linked into production; main unchanged. New independent integer-interval writer checks16 analytical streams (table values shared with normative data file, paths/context independently authored),48 actual libwebp files for structural consumption,4 truncated controls; previous32 CTest and all regressions retained. No coefficient token/pixel decoding yet, real macroblock modes not independently compared to reference decoder internals. Next c.3 coefficient entropy/dequantization after PASS. Approved portable-first order unchanged.


## P3.1c.3 — VP8 coefficient entropy and dequantization (CI pending)

P3.1c.2 PASS [48484958342](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48484958342), source 6e8aefa7ec58dd9838ba2522dfbe23559a25145ab5b6d7fda81d4ad612b12bb3; Windows/Linux32/32,16 analytical mode streams,48 encoder structures,4 truncated rejected. Real luma census [716,9,4,1,702] =1432 MB; subblock census [5860,1749,440,361,512,562,468,515,462,303] =11232. VP8L329/329, TIFF3412/3412, buffered30/30, PE AMD64 version0.0.2.1 819200 bytes. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48484958342/artifacts/16371058992) · [modes oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48484958342/artifacts/16372581239). Optional Pillow JPEG SKIP.

P3.1c.3: native coefficient decoding of Y2/Y/U/V, EOB and zero-run branch omission, six category extra-bit tables, signed values, coefficient band/zigzag, independent above/left nonzero contexts incl Y2 persistence across B_PRED, skip flags, row modulo coefficient partitions, 4 segment quant matrices (absolute/delta, signed deltas, clamping, Y2/UV rules), wide int32 dequantization on demand. 256MiB temporary coefficient storage cap; later row-based reconstruction can reduce memory. Quant numeric tables from RFC6386 section14.1 via libwebp v1.3.2 quant_dec.c, existing BSD notice retained; no decoder code/library linked. Test-only 16 analytical frames across 1/2/4/8 partitions (432 MB; exact quantized and dequantized coefficients), 48 actual encoder structural decode,4 missing partitions, native quant endpoints/clamps and wide arithmetic; 33 CTest expected. Analytical writer shares fixed format tables, independent paths and context grids. Real coefficients not directly compared to reference internals; pixel oracle required c.6. Next c.4 inverse WHT/DCT and intra prediction after PASS. No GUI or pixel support yet. Main0.0.2.1 unchanged; portable-first ordering binding.


## P3.1c.4 — VP8 intra prediction and inverse DCT/WHT (CI pending)

P3.1c.3 PASS [48486403038](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48486403038), source 9212c9ecae93cfd8b565d8a5ebf28f866c2c693656debd389470701be9d4aa4f; Windows/Linux33/33,16 analytical coefficient/dequant frames432 MB exact,48 actual libwebp structural decode,4 missing partitions rejected, quant endpoint/clamp/wide PASS. VP8L329/329,TIFF3412/3412, UI30/30, PE AMD64 0.0.2.1 819200 bytes. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48486403038/artifacts/16373097669) · [residual oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48486403038/artifacts/16371219729). Optional Pillow JPEG SKIP.

P3.1c.4 adds native inverse WHT/DCT (64-bit intermediate, explicit floor shift), 4 whole prediction modes and10 subblock modes, edge/top-right references, reconstructed padded YUV420 planes and clipping. RFC6386 sections12,14,20; scalar implementation, no production reference codec. Test-only native DC/prediction/padding plus96 actual libwebp encoder fixtures compared byte-exact to independent libwebp MODE_YUV with bypass_filtering=1; per-plane difference count/max/mean and first mismatch saved even on failure. 34 CTest expected, previous all gates retained. Test SDK acquired by prior mandatory VP8L encoder gate. Pixel exactness not yet confirmed; loop filter and RGB conversion deferred c.5, full final qualification c.6. Temporary full-frame coefficient budget retained, future row pipeline optimization. No WebP UI dispatch yet. Main0.0.2.1 unchanged; approved portable-first ordering binding.


## P3.1c.4a — VP8 Y2 inverse WHT ordering fix (CI pending)

P3.1c.4 [48487539765](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48487539765), source 7bd7cc204dede409d5536f09510244fd32cdb6bf4c86051e950eea860b48b5a4: Windows/Linux CTest34/34, Windows job success; Linux mandatory unfiltered YUV oracle FAILED76/96 exact. All96 U and V planes exact,20 Y mismatches, max144; no native rejection. VP8L329/329, TIFF3412/3412 +237 invalid, prior VP8 coefficient/mode gates PASS, PE AMD64 version0.0.2.1 819200 bytes. [YUV failure report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48487539765/artifacts/16372947543). Last full PASS [P3.1c.3 EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48486403038/artifacts/16373097669).

Static audit found definite WHT butterfly ordering defect: output indices2/3 swapped (d-c,a-b rather than a-b,d-c), affecting both passes and Y2 only, consistent with first mismatches at the third 4x4 block and exact chroma. Corrected one-dimensional output ordering per RFC6386 section14.3; no changes to DCT, predictors, coefficient decoder, tolerance or corpus. Existing DC-only WHT test could not detect permutation. Added independent 4x4 matrix multiplication oracle160 cases (16 basis locations x8 signed magnitudes +32 dense blocks), explicit signed rounding, first mismatch plane/x/y/macroblock diagnostics in actual96 YUV gate. Root cause confirmed by source inspection; impact on all20 mismatches remains pending CI. Keep exact96/96 mandatory, full regression retained. Next if PASS c.5 loop filtering and YUV->BGRA, otherwise investigate remaining differences. Main0.0.2.1 unchanged. Portable-first ordering binding.


## P3.1c.5a — Native VP8 loop filter (CI pending)

P3.1c.4a PASS [48488645054](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48488645054), source ffe0b2aeeca0d5a2417594a3ecdfeff186cc4d7bc15e4e4988cb0bd7ce79f374; WHT160/160 exact, unfiltered YUV96/96 exact all planes (prior76/96, all20 mismatches resolved), Windows/Linux34/34, VP8L329/329, TIFF3412/3412 +237 invalid, buffered30/30, PE AMD64 0.0.2.1 819200 bytes. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48488645054/artifacts/16373781196) · [YUV oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48488645054/artifacts/16374571115). Optional Pillow JPEG SKIP.

Split c.5 into c.5a loop filtering and c.5b chroma upsampling + YUV->BGRA to isolate failures. New src/webp_vp8_filter.cpp implements RFC6386 section15 simple luma-only and normal luma/chroma filter, outer/inner edges, signed clipping/rounding, HEV and edge thresholds, segment strength absolute/delta, sharpness, reference/mode deltas and zero-level bypass. Unfiltered prediction completed first; raster macroblock filtering, vertical then horizontal, inner edges enabled for intra4 or nonzero residuals. Native targeted filter/strength/zero bypass tests,35 CTest expected; same96 actual encoder patterns compared to libwebp MODE_YUV with filtering enabled, separate mandatory previous96 bypass oracle. Independent actual encoder corpus may not exercise every simple-filter parameter; native tests cover simple and normal boundary behavior, broader qualification pending. No BGRA conversion/GUI yet. Main0.0.2.1 unchanged, portable-first order binding. Next c.5b after exact filtered96/96.


## P3.1c.5b — Native VP8 chroma upsampling and BGRA (CI pending)

P3.1c.5a PASS [48489702037](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48489702037), qualified source 83d3dc4624db81e49e582c57030f4e60b2e6e2ab13d255e7fd1c2d59086f3ac5; Windows/Linux35/35, unfiltered and filtered YUV each96/96 exact, TIFF3412/3412 +237 malformed, buffered30/30, PE AMD64 0.0.2.1 819200 bytes; optional Pillow JPEG SKIP. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48489702037/artifacts/16374448174) · [filtered YUV report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48489702037/artifacts/16373974250).

P3.1c.5b adds own centered 4:2:0 chroma interpolation with single rounded 9/3/3/1 weighted sum and visible-edge replication, fixed-point studio-range BT.601 conversion, opaque BGRA, geometry and 256MiB output budget, decode_vp8 payload entry. Local mathematical prototype compared to libwebp on nine random encoded dimensions (including 1x1, 1x33, 33x1, odd dimensions): exact; this is not a compiled repository test. Native analytical color and chroma tests, mandatory default libwebp BGRA comparison on same96 encoder cases, per-case hashes/errors/first mismatch, all prior YUV and regression gates retained; expected36 CTest. Reference only in tests; no runtime codec dependency. No GUI/dispatch yet, alpha/animation separate. Next c.6 broader independent lossy pixel and malformed qualification after exact96/96. Stable main0.0.2.1 untouched; portable-first ordering binding. Full-frame coefficient storage and combined peak memory optimization remain deferred.


## P3.1c.6 — Final native VP8 Lossy qualification (CI pending)

P3.1c.5b PASS [48490844642](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48490844642), source 0396c17ce87ab763a26568a996e46605d0083b07c960476901bdd4f1bd7390d4; Windows/Linux36/36, 7 analytical colors and9 chroma samples, unfiltered/filtered YUV each96/96 exact, BGRA96/96 exact, VP8L329/329 plus60 malformed, TIFF3412/3412 plus237 malformed, buffered30/30, PE AMD64 0.0.2.1 819200 bytes and native imports PASS. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48490844642/artifacts/16373884178) · [BGRA oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48490844642/artifacts/16374811788). Optional Pillow JPEG SKIP.

Final lossy gate adds independent test-only libwebp advanced encoder with 4 profiles (quality15/37/73/94, methods0/3/4/6, requested segment counts1/4/4/2, filter types simple/normal, strengths0/55/45/90, sharpness0/2/5/7, requested partition logs0/1/2/3), 8 dimensions from2x2 to1025x513, 3 textures =96 extra encoded cases. Actual header census and distinct SHA256 counts recorded, not assumed from encoder config; some requested options may be ignored by libwebp. Exact default libwebp BGRA comparison mandatory for all96 additional cases; original96 BGRA and both YUV gates retained. 72 definite malformed cases from six independent seeds (RIFF, keyframe flags/version, dimensions, impossible control sizes, one-byte control) must return1 with no output and unchanged inputs. Report and fixtures uploaded even if gate fails. No production codec changes; test-only dependency uses existing local matching SDK. 36 CTest expected unchanged. Not a fuzzing or real-photo benchmark; full-frame coefficient budget, rare bitstream configurations, legacy OS and real-photo corpus remain explicit limitations. If PASS, close VP8 lossy scope and proceed to P3.1d ALPH (raw/compressed and inverse filters); otherwise repair actual failures first. No GUI yet. Stable main0.0.2.1 untouched. Portable-first order remains binding.


## P3.1d.1 — Native WebP ALPH raw/compressed and inverse filters (CI pending)

P3.1c.6 PASS [48492409292](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48492409292), source 46b753374fa0ae4611f491f901c8588150095145fba73651a05d3436b6fcd819, Windows/Linux36/36, original96 + extended96 exact BGRA, 72 malformed rejected, VP8L329/329 +60 malformed, TIFF3412/3412 +237 malformed, buffered30/30, PE AMD64 0.0.2.1 819200 bytes. Actual extended census simple/normal48/48, segmented51, unsegmented45, nonzero filter72, sharpness0/2/5/7 each24; all96 encoded streams had one coefficient partition despite requested 1/2/4/8. Multi-partition analytical coefficient coverage retained, broader multi-partition pixel corpus not yet qualified. Optional Pillow JPEG SKIP. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48492409292/artifacts/16375192001) · [final VP8 report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48492409292/artifacts/16375602708). Close P3.1c qualified scope only.

P3.1d.1 implements RFC9649 section2.7.1.2: ALPH raw and headerless VP8L stream with implicit geometry, green-channel extraction, all four inverse filters and boundary predictors, modulo256, optional level-reduction hint without dithering, straight BGRA merge. Reuse same lossless decoder core via headerless entry, avoid copying bitstream or second codec. Existing strict container reserved-bit policy and 256MiB input/output bounds retained. New decode_webp_frame entry for parsed frames, no GUI or canvas composition. Native targeted 37th CTest, independent 48 handcrafted raw/compressed ALPH cases (all filters and degenerate dimensions) +36 actual libwebp encoder cases, exact BGRA and original alpha, 36 definite malformed cases. All previous gates retained including 329 VP8L and 192 VP8. Preprocessing quality reduction encoder corpus, animation/composition and integrated GUI read-only qualification not yet complete. Reference test-only. Next P3.1d.2 broader alpha encoder profile/level-reduction qualification and final alpha gate, then P3.1e animated WebP. Main0.0.2.1 unchanged; portable-first ordering binding. Spec https://www.rfc-editor.org/rfc/rfc9649.html#section-2.7.1.2 .


## P3.1d.2 — WebP Alpha final encoder qualification (CI pending)

P3.1d.1 PASS [48493605422](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48493605422), source cc4e46d03e26aa89c8c40b01bccf661480040efce520054ab9ea976f9b006f33; Windows/Linux37/37, 48 independent handcrafted ALPH +36 actual encoder cases =84/84 exact BGRA and36/36 malformed rejected; native8 filter +6 degenerate edge cases exact,8 invalid rejected. VP8L329/329 +60 malformed, VP8 lossy192/192 +72 malformed, TIFF3412/3412 +237 malformed, buffered30/30, PE AMD64 0.0.2.1 819200 bytes, native imports PASS. Optional Pillow JPEG SKIP. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48493605422/artifacts/16376231156) · [ALPH oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48493605422/artifacts/16376970040).

P3.1d.2 adds test-only actual libwebp alpha encoder: 2 alpha compression methods (raw/lossless), 3 filter selection settings (none/fast/best), 2 alpha qualities100/35, 5 dimensions3x2..513x257 and3 alpha patterns =180 extra cases. Default libwebp BGRA exact mandatory, alpha100 independently compared to original, alpha35 compared to decoded reference (not source). Mandatory actual method and preprocessing census covers0/1 and at least one reference alpha reduction; actual filter census reported, not inferred from requested settings. 12 extra VP8L unified frame entry checks with exact hidden RGB using previously qualified test encoder, exact source and libwebp BGRA. Source and fixture hashes checked, failure coordinates and all encoded fixtures preserved. Previous84 alpha and36 invalid, all prior gates mandatory; 37 CTest expected unchanged. No production code changes. Reference optional alpha dithering not implemented, no GUI/animation yet, rare multi-partition VP8 pixel corpus and real-photo/fuzz/performance qualifications remain open. After PASS close P3.1d in tested scope and implement P3.1e animated WebP canvas/composition. Main0.0.2.1 unchanged; portable-first order binding.


## Owner-approved release checkpoint — 0.0.3 (2026-12-10)

Owner decision: immediately after completion of the full native WebP scope (P3.1a through P3.1g), publish version **0.0.3** to main and as a stable GitHub release. Do not start the next codec before this release checkpoint. Release prerequisites: qualified VP8L/VP8/ALPH, animated WebP including composition, blend/disposal, timing and loop playback, production GUI dispatch and strict read-only/ACL, final WebP and previous codec regressions, release PE/native-import verification and applicable license/artwork notices. Resolve release-blocking failures before publication; document remaining non-blocking limits. Build/version metadata and About must agree on 0.0.3 and AMD64. Keep main as clean production source (no development test corpus, diagnostic tooling or working docs); retain working history, tests and docs on the development branch. Publish the qualified portable Windows x64 single EXE and matching source with stable (not prerelease) release metadata; no mandatory external codecs. No installer or Explorer thumbnail module at this checkpoint: owner-approved all-codecs-first portable sequence remains binding. Until WebP is completed and release gates pass, main and existing stable 0.0.2.1 remain unchanged. Current P3.1d.2 code run [48494521716](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48494521716) is not invalidated by this docs-only decision.


## P3.1e.1 — Native Animated WebP frame rectangles (CI pending)

P3.1d.2 PASS [48494521716](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48494521716), qualified code 9a23bcd0edf03d6fb30b7388881c047812f158527ba14ee136e848e35a1aaa34; subsequent docs-only owner checkpoint 0353056f95f8b33ecac22392a9e9af5837ca4a698624c8ec8fdefab87e58f9f5. Windows/Linux37/37, final alpha180/180 + previous84/84 =264/264 exact; alpha method raw120/compressed60, preprocessing0/1 each90, filters0/1/2 169/9/2, gradient covered earlier handcrafted tests; 48 actual reduced alpha cases, unified VP8L12/12 exact; VP8L329/329, VP8 lossy192/192, TIFF3412/3412 +237 invalid, buffered30/30, PE AMD64 0.0.2.1 819200 bytes. Optional Pillow JPEG SKIP. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48494521716/artifacts/16376197768) · [final alpha report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48494521716/artifacts/16376846675). Close P3.1d qualified scope.

P3.1e.1 adds native WebpAnimation and WebpAnimationFrame rectangles using parse_webp and decode_webp_frame. Preserve original offsets, millisecond duration (including zero/24-bit max), raw loop total plays (zero infinite), BGRA background and blend/dispose flags, mixed VP8/VP8L/ALPH. Preflight aggregate retained rectangle budget128MiB before decode; inherited canvas/input256MiB,4096 frames; no partial result on failure. New native38th CTest (4 exact rectangles and malformed/budget checks), independent Python RIFF writer with 12 animations/60 actual encoder rectangles compared bytewise to independent libwebp still BGRA and exact metadata; 36 definite malformed sequences, including invalid late frames, no output/unchanged inputs. No canvas composition or playback claim yet. P3.1e.2 canvas blend/disposal/background semantics with independent animation oracle; P3.1e.3 timing, playback and final animation qualification; then P3.1f production GUI/read-only and P3.1g final WebP. Spec https://developers.google.com/speed/webp/docs/riff_container . Reference test-only, no runtime dependency. Main0.0.2.1 unchanged. Owner-approved stable0.0.3 immediately after full WebP and release gates, before next codec; portable-first order binding.


## P3.1e.2 — Native WebP canvas / blend / dispose (CI pending)

P3.1e.1 PASS [48495649911](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48495649911), qualified d2d905ba2af5fdbb522db29b584e780f8e8364df8907ce7670dc765c2e9fd063; Windows/Linux38/38, 12/12 animations and60/60 exact rectangles/metadata,36/36 malformed rejected, native4 exact/3 invalid-budget, VP8L329/329 +12 unified, VP8 lossy192/192, ALPH264/264, TIFF3412/3412 +237 invalid, buffered30/30, PE AMD64 0.0.2.1 819200 bytes, native imports PASS. Optional Pillow JPEG SKIP. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48495649911/artifacts/16377231040) · [rectangles](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48495649911/artifacts/16377177966).

P3.1e.2 adds one retained straight-BGRA WebpCanvas with source replacement, fixed-point source-over matching WebPAnimDecoder rounding, deferred disposal, reset, bounds validation before mutation and 256MiB canvas budget. Preserve bitstream alpha hint for full-canvas independence; preserve hidden RGB on directly copied rectangles. Compatibility policy: transparent black initial canvas and disposal, ANIM BGRA retained as metadata (not baked into canvas), matching libwebp demux decoder rather than optional background hint rendering. Reference arithmetic/independent-frame semantics: https://chromium.googlesource.com/webm/libwebp/+/b569988d3f631a01546c35a80d549f362792b605/src/demux/anim_decode.c ; BSD libwebp attribution/notice must be included in release as already required for VP8 tables. RFC9649 https://www.rfc-editor.org/rfc/rfc9649.html . No runtime library; test-only libwebpdemux.so.2 and libwebp.so.7 using matching SDK from earlier gate. New39th CTest analytical blend/disposal/reset/invalid nonmutation, exact independent full canvas and cumulative raw timestamp gate on12 sequences/60 canvases, previous rectangle gates retained. New code not locally compiled; CI pending. No playback scheduler or GUI yet. P3.1e.3 playback timing/loop and final animation qualification after PASS; then P3.1f GUI/read-only and P3.1g final. Owner-approved 0.0.3 stable after full WebP before next codec; main0.0.2.1 untouched.


## P3.1e.2-R1 — Restore mandatory independent canvas oracle (CI pending)

P3.1e.2 run [48497388448](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48497388448), source 3a669197977b0d2a03f2adf6394da4658b321c245ea73e84baf7c957232eaca1: Windows success, Linux failure only at independent animation full canvas qualification; both native CTest39/39, all preceding codec gates passed including VP8L, VP8 BGRA192/192, ALPH264/264 +12 unified, animated rectangles60/60 +36 malformed, TIFF3412/3412. Linux ld error cannot find -l:libwebpdemux.so.2. No independent canvas pixel result was produced; do not mark P3.1e.2 PASS. Host libwebp7:amd64 and downloaded development SDK version1.3.2-0.4build3 confirmed in logs. The missing demux reference runtime is a test environment dependency, not a demonstrated CPV pixel defect.

R1 changes only test infrastructure: tests/build_webp_canvas_oracle.sh downloads libwebpdemux2:amd64 exactly matching installed libwebp7 version using existing trusted apt indexes; checks package name/version/architecture and records SHA256, extracts to per-run build workspace, links reference executable with local SONAME and relative RUNPATH, verifies ldd resolves local demux and libwebp7 without missing libraries. No sudo, no host package installation, no system configuration changes. Existing matching SDK header policy retained; missing package/version fails the gate rather than silently substituting/skipping. No changes to native canvas, production source or pixel tolerances. Mandatory 12/12 animations and60/60 full canvases + raw timestamps exact still required; all previous gates retained, expected39 CTest each. Report and dependency provenance uploaded even on failure. New CI not yet qualified. P3.1e.3 playback only after canvas gate PASS; owner-approved 0.0.3 stable after P3.1g and release gates before next codec. Main0.0.2.1 unchanged.


## P3.1e.3 — Native WebP playback qualification (CI pending)

P3.1e.2-R1 PASS [48498327824](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48498327824), qualified d909fed896c0e0ee05249300238bb2953a2046a630a3cb66d21aa1bcdaab0b3c; Windows/Linux39/39, exact matching workspace-local libwebpdemux2 runtime1.3.2-0.4build3 resolved, independent12/12 animations and60/60 full BGRA canvases + cumulative raw timestamps exact,60/60 rectangle oracle +36 malformed, VP8L329/329 +12 unified, VP8 lossy192/192, ALPH264/264, TIFF3412/3412 +237 invalid, buffered30/30, PE AMD64 0.0.2.1 819200 bytes, native imports PASS. Optional Pillow JPEG SKIP. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48498327824/artifacts/16378941564) · [canvas oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48498327824/artifacts/16379071640). Close P3.1e.2 qualified scope.

P3.1e.3 adds WebpPlayback owning decoded rectangles and one existing WebpCanvas, same public timing/advance model as GIF/APNG. Raw ANMF milliseconds retained; presentation delay floor10ms consistent with APNG, otherwise exact up to24-bit max. Nonzero ANIM loop_count means total plays, zero infinite; finite stop holds last visible canvas including pending disposal; reset to transparent before next play, single frame static (no needless timer). Saturating 64-bit completed count. New40th CTest tests finite1/2, infinite, full65535 plays, delay0/1/9/10/11/max, one-frame static, invalid empty, stable canvas allocation and pixel reset. Independent mandatory 12 animations,135 displayed canvases and delay/index/loop/finished state compared to libwebpdemux single-pass oracle repeated up to3 cycles; original source immutable. Previous gates retained. No production GUI dispatch/timer yet; next P3.1f integration and strict read-only after PASS, P3.1g final. Existing 128MiB rectangle and256MiB canvas limits remain; wall-clock GUI scheduling and broader performance tests deferred. Owner-approved 0.0.3 stable after full WebP and release gates before next codec; main0.0.2.1 unchanged. New code not locally compiled, CI pending.


## P3.1f.1 — WebP production dispatch / GUI / strict read-only (CI pending)

P3.1e.3 PASS [48499561813](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48499561813), qualified bba2d3a5025dd98b8401d9d5d870b737663e8a03be4db68915656fd4e0b86acf; Windows/Linux40/40,12/12 animations and135/135 repeated displayed canvases/delays/loop state exact,65535 total plays unit test PASS,60/60 canvas and60/60 rectangles,36 malformed animations rejected, VP8L329 +12 unified, VP8 lossy192, ALPH264 exact, TIFF3412/3412, buffered30/30, AMD64 PE0.0.2.1 819200 bytes native imports PASS. Optional Pillow JPEG SKIP. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48499561813/artifacts/16380602089) · [playback oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48499561813/artifacts/16380702257). Close P3.1e qualified scope.

P3.1f.1 integrates WebP into production decode_image signature dispatch (static frame or full validated animated first canvas); main ViewerPlayback variant now includes WebpPlayback, shared timer, rotation, fullscreen, slideshow lifecycle, failed-load atomicity, static single-frame optimization, case-insensitive .webp navigation and open dialog. Existing read_image_bytes stays read-only. Animation container parsed twice for classification and validated decode; no bitstream copy. Native runtime no new DLLs. Windows new fixed independently qualified VP8L fixtures, 2-frame infinite/finite ANMF, 1-frame ANMF, corrupt WebP, BMP and GIF. Shared visual probe checks actual WM_TIMER, stale events, rotation, repeated cycles, finite2 plays (140ms nominal,4 real events), fullscreen, failed load preservation, navigation, static alpha exact, slideshow and cleanup. Existing PS snapshot/ACL/ADS machinery extended to WebP (6 positive/6 denied handles,3 named streams, exact source snapshots excluding access time); real production EXE launch/close for first/last fixtures. Linux independent production dispatch gate276 static,12 animated first canvases,72 malformed through decode_image, source bytes unchanged, 360 total. All previous gates retained,40 CTest expected. New code not locally compiled; CI pending. Further GUI alpha paint/extended corpus and performance review in P3.1g; no claim of complete qualification yet. Retained limits 128MiB rectangles,256MiB canvas and optional ANIM background policy. Owner-approved 0.0.3 stable after P3.1g and release gates, before next codec; main0.0.2.1 unchanged.


## P3.1g.1 — Final WebP qualification / performance baseline (CI pending)

P3.1f.1 PASS [48510180993](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48510180993), qualified 27a36be9bc8e27f4f61a95e868dfadb6c466e78246fc93772cb3d3507877879c; Windows/Linux40/40, production signature276 static +12 animated exact and72 malformed rejected, GUI real 4 timer events in157/156ms (nominal140), read-only normal/ACL snapshots11/11 each, production EXE open/close first/last PASS, native imports only, AMD64 PE0.0.2.1 890880 bytes (870KiB, +70KiB vs previous 800KiB). All previous codec gates pass, optional Pillow JPEG SKIP. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48510180993/artifacts/16384469978) · [dispatch](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48510180993/artifacts/16385139874) · [ACL](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48510180993/artifacts/16386321474). Close P3.1f in qualified scope.

P3.1g.1 adds mandatory actual libwebp low_memory encoder corpus, requiring real 2/4/8 coefficient partitions (previous default token buffering forced one: https://github.com/webmproject/libwebp/blob/v1.3.2/src/enc/webp_enc.c). 18 combinations across 257x257 and1025x513, 3 textures and3 partition counts plus1920x1080 8-partition =19 independent exact production BGRA and immutable-source checks. No relaxing requested/actual counts or pixel tolerances. Linux benchmark uses three in-process timed production decodes excluding input I/O and checksum, median and process-wide peak RSS (KiB, not incremental allocation); 5 cases including VP8 at1080p, VP8L and ALPH, repeat determinism and independently checked FNV64 pixel hash. Reference median is contextual only, includes ctypes copying and is not a strict speed-comparison gate. No arbitrary performance threshold or claim of no regression without comparable prior baseline. Windows visual probe adds exact partial-alpha paint in normal/fullscreen for static and animated WebP; original pixels unchanged; both read-only/ACL modes. Existing40 CTest and all previous mandatory gates retained. No production decoder modifications, new code/CI pending. Remaining broader real-photo corpus, fuzz/performance profiling, ICC/EXIF, memory limits128MiB rectangles/256MiB canvas and optional dithering documented; release acceptance requires artwork distribution rights review and BSD libwebp notice, correct version0.0.3 build/PE/About and clean main. Next after PASS prepare release candidate and qualify clean release build; do not start next codec before stable0.0.3. Main0.0.2.1 unchanged.


## 0.0.3-RC1 — Release candidate qualification (CI pending)

P3.1g.1 PASS [48511823712](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48511823712), qualified fdf5f94312af3a7f2719f26049dfb49673f4cbb71f33728883d716dd0a9c5142. Windows/Linux40/40; 19/19 actual VP8 2/4/8 token-partition streams exact BGRA,5/5 performance/determinism checks, static and animated partial alpha paint exact in normal/fullscreen and normal/ACL; 4 real timer events156ms both (140 nominal). VP8L329, VP8 lossy192+19, ALPH264, unified VP8L12, animated rectangles60/canvas60/playback135, production dispatch288 exact;1359 total comparisons (not unique fixtures); prior malformed/read-only and TIFF3412/3412 +237 invalid, buffered30/30, AMD64 PE890880 bytes and six native imports PASS. Optional Pillow JPEG SKIP. Linux native/reference median ms: 257x257 VP8 3.68929/1.09392;1025x513 VP8 56.4493/23.82465;1920x1080 VP8 126.709/60.99975;257x129 VP8L0.656684/0.049334;513x257 ALPH9.66659/2.66829. Native process peak RSS56180KiB all5 (not isolated allocations; reference ctypes methodology differs). No strict relative speed claim. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48511823712/artifacts/16385702078) · [report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48511823712/artifacts/16386696587) · [ACL](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48511823712/artifacts/16385714291). Close P3.1g and full planned WebP scope.

RC1 sets CMake project version 0.0.3 (three components), PE fixed file/product version 0,0,3,0 and strings 0.0.3, About generated version AMD64 unchanged style/OK focus/no selection. Preserve MIT, append full BSD notice extracted from existing libwebp table header in About and THIRD_PARTY_NOTICES.txt; About probe checks notice beginning/end and prior MIT checks. No production codec or artwork changes. Full CI replay40/40 expected, exact previous oracles, read-only/ACL, version strings and fixed PE numbers, AMD64/native imports. New candidate not qualified until run passes. After PASS prepare clean main source from qualified revision, retain development branch, verify clean build and exact qualified asset SHA/PE/report provenance, include BSD notices in release distribution, private-only publication as previous checkpoints; public original artwork redistribution rights still unresolved (private visibility does not establish rights), do not publish publicly or change repository visibility. Original artwork public release requires rights or replacement; legacy OS, per-monitor DPI, larger real-photo/fuzz coverage, memory limits, ICC/EXIF and SIMD optimization remain documented. Main0.0.2.1 unchanged until candidate PASS; owner approved stable0.0.3 before next codec. No installer or thumbnail module yet.


## 0.0.3 Stable — release publication (CI pending)

RC1 PASS [48513150691](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48513150691), qualified 957f2c3881bb301880e9e8f7cbe735fbda2ee17256ced6b3aba9b2495a248bcd. Windows/Linux40/40, all mandatory gates PASS including WebP1359 exact comparisons,19/19 actual VP8 partitions2/4/8, 288/288 dispatch +72 malformed,135 playback, TIFF3412/3412 +237 malformed, buffered30/30, exact partial alpha normal/fullscreen, strict read-only/ACL/ADS, About MIT/BSD no selection. PE AMD64 version0.0.3 fixed0.0.3.0,894464 bytes (873.5KiB), native six system DLLs. Native median performance ms3.65585/54.8653/126.302/0.614951/9.55762 vs previous3.68929/56.4493/126.709/0.656684/9.66659, process RSS56180KiB unchanged; optional Pillow JPEG SKIP. [Qualified EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48513150691/artifacts/16387187652). Repo visibility private verified. Clean main promoted 6be34b856d3c4c1b508a40219fef53bbff5122bfdd28ac6171ecaf85b0b3edab, 26 changed paths:19 new WebP source files, four production source updates, CMake, README, BSD notice; existing56+20=76 clean files expected. Removed inactive visual/pack probes from main.cpp using same transform verified exact on prior clean source. No tests/tools/docs/workflows or locally captured artwork on main. Working branch retained. Release workflow verifies clean main fallback build and exact RC1 artifact archive digests, PE hash/version/size, final TIFF/WebP reports and private repo/main guards, uploads exact qualified EXE and BSD notice to draft and verifies before stable publish. No overwrite existing release/tag. Publication pending until workflow success. Original artwork public rights unresolved; private checkpoint only, no change to repo visibility or public publishing. Source archive does not include captured artwork, fallback build not identical to original qualified EXE. No installer or thumbnails, no next codec until publication confirmed.


## P3.2a.1 — Shared ISO BMFF foundation (CI pending)

Stable0.0.3 published [48514708281](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48514708281), clean main 6be34b856d3c4c1b508a40219fef53bbff5122bfdd28ac6171ecaf85b0b3edab (76 files, AMD64 fallback build PASS), [release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.3), exact qualified EXE SHA256 cf70595af63f5662863dff3420b24ecdac8a10bd3a4897bf3c0d77b124acb867, 894464 bytes. Owner manually tested and accepted 2026-12-10. Private release only; public original-artwork rights unresolved. Close WebP and release checkpoint.

Start P3.2 Native HEIF/HEIC, detailed [HEIF_PLAN.md](HEIF_PLAN.md). P3.2a.1 implements independent immutable BMFF index: checked ordinary/extended/EOF box sizes, UUID header, ftyp major/minor/compatible brands, HEVC/AV1/generic/sequence hints, version0 flags0 top-level meta child ranges. No codec inference from brand alone; no HEIF decode or GUI activation. 256MiB input,65536 indexed boxes,4096 brands, size-zero top-level only; strict one ftyp/meta policy, unknown boxes bounded; no generic recursive scanning. New native41st CTest and Python independently written synthetic structural fixtures48 exact indexes/brands +64 malformed; not full valid HEIF images, actual corpus later. All previous WebP/TIFF/GUI/read-only/PE gates retained. New code not locally compiled; CI pending. Next P3.2a.2 item identities and extent resolution after PASS. No installer or Explorer thumbnails until portable codecs complete. HEVC patent/licensing and profile coverage review separate, no runtime libraries. Main stable0.0.3 unchanged.


## P3.2a.2 — HEIF item identity / location (CI pending)

P3.2a.1 PASS [48517892481](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48517892481), qualified e24c36ee7a55860874aa8252ce52f607f4f149476cf83e56d095d48c0a7b863c; Windows/Linux41/41, BMFF48/48 exact index/brands and64/64 malformed rejected, native8 invalid/budget, TIFF3412/3412 +237 invalid, WebP previous gates including19/19 multi-partition,5/5 performance,288 dispatch +72 malformed, GUI read-only and buffered30/30, PE AMD64 0.0.3 894464 bytes six system imports PASS. Optional Pillow JPEG SKIP. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48517892481/artifacts/16391413224) · [BMFF report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48517892481/artifacts/16390918538).

P3.2a.2 adds heif_items.hpp/.cpp, still item metadata subset: pitm v0/1, iinf v0/1, infe v2/3 (16/32-bit IDs, hidden flag, type/name and MIME/URI strings), iloc v0/1/2, 0/4/8-byte offset/base/index fields and explicit4/8-byte lengths, method0 local file and method1 local idat payload, multiple ordered extents with checked sums and ranges; 4096 items/65536 extents/4096 bytes per string/256MiB aggregate referenced data; duplicate IDs/boxes/locations, missing or hidden primary rejected. No bitstream copies. Legacy infe, protected items, external references, construction method2, implicit/zero extent lengths and other widths explicitly unsupported in this subset (not necessarily malformed per standard). No decoding or GUI changes. Independent synthetic structural fixture writer40 exact IDs and ranges +64 malformed/unsupported rejects, native42nd CTest, all prior gates retained. Not a real HEIC image corpus; real files P3.2a.4. New CI pending, no local compilation yet. Spec syntax reference ISO/IEC14496-12 and https://docs.ogc.org/per/26-011.html. Next P3.2a.3 properties/references after PASS. Main stable0.0.3 unchanged.


## P3.2a.3.1 — HEIF property index / association / reference graph (CI pending)

P3.2a.2 PASS [48520184024](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48520184024), qualified f7e9315bd1c0dc9f17210b551256f278ccafd848d1021ebe14e8aa9969c68f82; Windows/Linux42/42, HEIF40/40 exact IDs/ordered extents and64/64 malformed or unsupported rejected, native5 invalid cases, BMFF48/48 +64 malformed, TIFF3412/3412 +237 invalid, WebP prior gates including288 dispatch +72 malformed,19/19 multi-partition,5/5 performance, GUI read-only and buffered30/30, PE AMD64 0.0.3 894464 bytes six system imports PASS. Optional Pillow JPEG SKIP. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48520184024/artifacts/16390819446) · [items report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48520184024/artifacts/16391144601). 216 cumulative structural fixture comparisons/rejections, not HEVC pixel checks.

Split P3.2a.3 into .3.1 graph indexing and .3.2 typed property semantics. New heif_properties.cpp/.hpp index iprp/ipco/ipma (v0/v1, 7/15-bit indexes, essential, zero nonessential placeholder, 32/64-bit child box size and UUID), iref v0/v1 ordered typed references and 16/32-bit IDs. Preserve unknown properties and essential flags verbatim; no claim of understanding them, later decoder must reject unsupported essential properties for selected dependencies. No graph traversal, cycle resolution or transformation execution yet. Check known IDs, counts/order, duplicate containers and ipma version/flags pairs, truncation and bounds; cap32767 properties,65536 associations/reference targets/nested boxes. Strict subset: entity groups not supported; require sorted nonzero item IDs within each ipma; size-zero nested boxes rejected. New43rd CTest and synthetic independent writer32 valid exact raw indexes/associations/references +80 malformed/subset rejects, prior gates retained. Structural fixture data not actual coded images. No GUI or production dispatch changes. Next P3.2a.3.2 typed ispe/pixi/hvcC/orientation/color/aux properties, then P3.2a.4 real container corpus. Spec reference https://docs.ogc.org/per/26-011.html and ISO/IEC14496-12 /23008-12. Main0.0.3 unchanged. New code not locally compiled; CI pending.


## P3.2a.3.2 — HEIF typed properties and HEVC configuration record (CI pending)

P3.2a.3.1 PASS [48522348770](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48522348770), qualified 74b7eee7dacc8cfb91580dcde0fe2cd37d2eda59af383505b1f83271f371224e; Windows/Linux43/43, property graph32/32 exact and80/80 invalid, BMFF48+64, items40+64,328 cumulative synthetic structural checks; TIFF3412/3412 +237 invalid, WebP288 dispatch +72 malformed,19/19 partitions,5/5 performance, GUI strict read-only, buffered30/30, AMD64 PE0.0.3 894464 bytes six system imports PASS. Optional Pillow JPEG SKIP. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48522348770/artifacts/16392372421) · [graph report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48522348770/artifacts/16393077043).

P3.2a.3.2 adds typed variant records ispe/pixi/irot/imir/clap/pasp/colr/auxC/hvcC, preserving order and raw unknown property slot. NCLX values and ICC ranges retained; crop rational signed offsets; raw orientation; auxiliary type and subtype range. hvcC version1, profile/tier/compatibility/constraints/level, segmentation/parallelism/chroma/depth/timing/layer hints, length widths1/2/4, NAL array types/completeness, header sanity and immutable ranges; aggregate65536 NALs, aux string4096 bytes. Reserved bits, missing/trailing fields, zero dimensions/denominators, truncated NALs and duplicate arrays rejected. Not SPS/PPS or RBSP validation, no transform execution, ICC validation, essential-support policy or HEVC pixels; strict subset may reject other valid profiles, review real files next. No GUI integration. New44th CTest and independent synthetic24 exact records +72 malformed, previous gates retained. References ISO/IEC14496-12, 14496-15 and23008-12; https://nokiatech.github.io/heif/technical.html ; https://chromium.googlesource.com/chromium/src/media/+/master/formats/mp4/hevc.cc (syntax cross-check, no copied implementation). New code not locally compiled; CI pending. After PASS P3.2a.4 real encoded HEIF/HEIC container qualification, then P3.2b HEVC NAL/RBSP. Main stable0.0.3 unchanged.


## P3.2a.4.1 — Actual encoded HEIC container qualification (CI pending)

P3.2a.3.2 PASS [48523986856](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48523986856), qualified 57af9ad15b6fe3195bbd4c81df98b56c79d17e6f3be43a1fbaec60857acc22e5; Windows/Linux44/44; typed24/24 exact records and72/72 invalid; BMFF48+64, items40+64, graph32+80,424 cumulative synthetic structural comparisons/rejections; TIFF3412/3412 +237 invalid, WebP288 dispatch +72 malformed,19/19 partitions,5/5 performance, GUI strict read-only, buffered30/30, PE AMD64 0.0.3 894464 bytes six system imports PASS. Optional Pillow JPEG SKIP. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48523986856/artifacts/16393057894) · [typed report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48523986856/artifacts/16393812990).

P3.2a.4.1 mandatory actual HEIC corpus: libheif public API test-only encoder/decoder with x265 and libde265 plugins, 24 files across 3 even sizes64x64/96x80/192x128, 8/10-bit planar420, alpha on/off,2 deterministic patterns. Independent reference reopens and decodes each, checks input display geometry/depth/alpha; native structural probe checks direct hvc1 primary ispe/depth/alpha relation, VPS/SPS/PPS array presence and all coded hvc1 sample NAL framing across ordered extents without copying; no native RBSP or pixel decoding. Strict exact six metadata fields against reference and immutable original bytes, coded item count, mandatory no skips. Test-only Ubuntu24.04 packages fetched via apt indexes, matching libheif1/dev/plugins version; local extraction, local LD_LIBRARY_PATH/LIBHEIF_PLUGIN_PATH and ldd, SHA256 manifest; no sudo, system installs or production runtime deps. SDK availability and actual libheif-generated structures not yet verified on runner; fail rather than weaken gate. New probe only, expected44 CTest each, previous synthetic/regression gates retained. Test fixtures independently generated, not camera photos; direct hvc1 scope, broader grid, transformations and real-camera profiles remain open. Next fix actual incompatibilities if found, or P3.2a.4.2 broaden corpus/negative qualification before closing container and P3.2b HEVC NAL/RBSP. Main stable0.0.3 unchanged. No local compile/CI result yet.


## P3.2a.4.2 — Extended encoded HEIC and negative qualification (CI pending)

P3.2a.4.1 PASS [48525857678](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48525857678), qualified ebdef735e21423e877b3dcb1fcc892fe3d88906cb92e344a08edae11834abf98. Windows/Linux44/44, libheif1.17.6-1ubuntu4.10 workspace SDK and x265/libde265 plugins succeeded, actual HEIC24/24 exact primary ID/ispe/depth/alpha metadata and sample NAL framing,36 coded items (24 primary+12 auxiliary alpha), source bytes immutable. Synthetic BMFF/HEIF424/424, TIFF3412/3412 +237 invalid, WebP288 dispatch +72 malformed,19 partitions,5 performance, GUI strict read-only, buffered30/30, AMD64 PE0.0.3 894464 bytes six native imports PASS. Optional Pillow JPEG SKIP. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48525857678/artifacts/16393729803) · [real HEIC corpus](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48525857678/artifacts/16397585084).

P3.2a.4.2 preserves the mandatory initial24 encoded HEIC and adds24 independently encoded cases at66x70/130x98/320x240 with same 8/10bit 420 alpha on/off and2 patterns. Nonaligned sizes exercise coded/display geometry differences without equating ispe to displayed dimensions. Independent reference opens and decodes each. Python separate byte locator derives primary item/property/sample offsets and injects8 deterministic structural/sample-framing corruptions into each of original24 =192 negative copies; require exit1/no stdout, source and mutant immutability, specific native NAL length/header diagnostics for last2 classes. Replay all48 positives against prior independent oracle manifest; record source and mutated SHA256. No production code changes, no system install, no skipped required tests; existing44 CTest and all prior gates retained. New test scripts not executed locally, CI pending. If PASS close P3.2a qualified direct hvc1 container scope and start P3.2b.1 native HEVC NAL/RBSP; grid/derived, odd sizes, camera photos, unsupported construction methods and wider profiles remain explicitly deferred. This corpus is encoded synthetic pixels, not real camera photographs. No HEVC native pixel decode yet. Main stable0.0.3 unchanged.


## P3.2b.1 — Native HEVC NAL / RBSP foundation (CI pending)

P3.2a.4.2 PASS [48527140342](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48527140342), qualified ba9f81a6233c1d8f98b1c06ee1c35dd1ad5075600c78524620e1e9de7e53cd8c; Windows/Linux44/44, libheif1.17.6-1ubuntu4.10 actual HEIC24+24, replay48/48,192/192 targeted real-file mutations rejected, source immutable, synthetic424/424,664 distinct structural checks (excluding replay). TIFF3412/3412 +237 invalid, WebP288 dispatch+72 invalid,19 partitions,5 performance, buffered30/30, GUI read-only/ACL, AMD64 PE0.0.3 894464 bytes six native imports PASS. Optional Pillow JPEG SKIP. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48527140342/artifacts/16398081381) · [corpus](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48527140342/artifacts/16398021693). Close P3.2a qualified direct hvc1 container scope; grid/derived and wider camera profiles deferred, not claimed supported.

P3.2b.1 adds hevc_nal.hpp/.cpp: native two-byte NAL header fields type/layer/temporal ID, strict prevention-byte removal with original EBSP payload positions, invalid unescaped patterns and terminal-zero checks, VCL terminal EPB accepted for future CABAC zero-word handling. Length-prefixed1/2/4-byte sample reader across arbitrary ordered extents without compressed sample copy; validates all extents upfront, emits one RBSP per callback (caller must handle later error atomically). 256MiB input/aggregate,64MiB single NAL,65536 NALs per sample,4Mi prevention offsets. MSB bitreader bounded read0..32, UE uint32, SE int32 bounded mapping, exact parameter-set trailing bits. Header syntax only (not all semantic layer/type constraints); Annex B not included, no VPS/SPS/PPS syntax or pixel decoding, no GUI. References RFC7798 and ITU-T H.265 NAL/RBSP syntax; no third-party implementation copied. Native45th CTest, synthetic writer68 exact byte sequences incl terminal prevention,80 invalid, all48 encoded HEIC compared against independent Python RBSP/header/EPB offsets and NAL lengths using previously qualified metadata probes for range location; explicit distinction from independent container locator or reference pixel decode. Prior gates retained. New code not locally compiled, CI pending. Next P3.2b.2 profile_tier_level / VPS/SPS syntax after PASS; PPS/slice syntax later. Main0.0.3 unchanged.


## P3.2b.2.1 — HEVC PTL / VPS / SPS prefix (CI pending)

P3.2b.1 PASS [48529344934](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48529344934), qualified 3589c12c6e927ecc8e9b6be6c33d209228fb6f4e4c5c630dbf2bd9320dfff3c1; Windows/Linux45/45, synthetic NAL68/68 +80 invalid, encoded HEIC48/48,288 actual NALs and486 prevention bytes exact, prior container664 checks (excluding replay), TIFF3412/3412 +237 invalid, WebP288 dispatch+72 invalid,19 partitions,5 performance, buffered30/30, GUI/read-only and PE AMD64 0.0.3 894464 bytes six system imports PASS. Optional Pillow JPEG SKIP. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48529344934/artifacts/16396084049) · [NAL oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48529344934/artifacts/16398865274).

P3.2b.2 split into .2.1 bounded prefix and subsequent extended syntax. Native hevc_parameters.hpp/.cpp: PTL general and optional sublayer profile/level, raw 48 constraint bits (semantics deferred), VPS ID/base/layer/ordering prefix, SPS ID/chroma/separate plane, coded geometry/conformance window, luma/chroma bit depth, POC, inferred sublayer ordering, CTB and transform hierarchy. Explicit consumed bit position, no claim of full VPS/SPS RBSP or trailing validation. Single layer zero and temporal zero parameter NAL only, 65535 dimensions and 64M luma samples, bounded DPB/transform fields; strict subset, not full profile conformance. New46th CTest; independent Python bitstring syntax reader checks48 synthetic prefixes,76 malformed and all48 encoded HEIC, at least144 VPS/SPS records; reference primary depth agreement and VPS/SPS ID linkage, source immutable. NAL probe supplies qualified RBSP extraction; no independent reference decoder of all fields or pixel comparison. Spec syntax ITU-T H.265 sections7.3.2.1/7.3.2.2/7.3.3. No runtime libraries, no production GUI change. CI pending; no local compile. Next P3.2b.2.2 VPS/SPS remaining syntax including RPS/scaling lists/VUI; subdivide as needed. Main stable0.0.3 unchanged.


## P3.2b.2.2 — HEVC VPS base and SPS core (CI pending)

P3.2b.2.1 PASS [48531156408](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48531156408), qualified 513f3cfd5f1ba61b1a51ac03b106e7faa778e27a4695567109fb158c13210e86; Windows/Linux46/46, prefix48 synthetic +76 invalid +144 actual VPS/SPS records across48 HEIC; 268/268 new,1128 cumulative structural comparisons/rejections incl repeated corpus at different layers. Previous NAL196, HEIF664, TIFF3412/3412 +237 invalid, WebP288 dispatch +72 malformed,19 partitions,5 performance, GUI/read-only/ACL, buffered30/30, AMD64 PE0.0.3 894464 bytes six native imports PASS. Optional Pillow JPEG SKIP. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48531156408/artifacts/16397204989) · [prefix report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48531156408/artifacts/16400545038).

P3.2b.2.2 native hevc_parameter_core.hpp/.cpp: single-layer VPS base tail including optional timing (nonzero clocks), exact RBSP trailing bits; explicitly reject HRD, multilayer and VPS extensions. SPS through VUI presence flag: scaling-list syntax (prediction index, signed DC and delta coefficients, no matrix expansion yet), AMP/SAO, PCM depth/block constraints, bounded short-term explicit and predicted reference delta POC derivation (ordered negative/positive, zero excluded), long-term entries, temporal MVP and strong smoothing. 64 short-term sets,16 references per set,32 long-term entries, bounded POC deltas; no VUI/HRD or SPS extension/trailing validation yet, no pixel decode. References ITU-T H.265 07/2024 sections7.3.2.1/7.3.2.2/7.3.4/7.3.7 and7.4 semantics, independently written. New47th native CTest, Python bitstring oracle with qualified prefix offsets,48 synthetic positive+56 invalid+144 actual parameter records across48 HEIC. All prior gates retained. New tests not executed locally, CI pending. Next P3.2b.2.3 VUI and supported SPS extensions/trailing syntax, HRD scope review, before PPS. Main stable0.0.3 unchanged.


## P3.2b.2.3 — HEVC SPS VUI / range extension / trailing syntax (CI pending)

P3.2b.2.2 PASS [48532783838](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48532783838), qualified 2cf106dfb74ed71fad13a5e8d21d27bbbfe472b0708e0afc571ac62c91bf74ee; Windows/Linux47/47, core48 synthetic +56 invalid +144 actual records across48 HEIC,248/248 new,1376 cumulative structural comparisons/rejections (not unique files). Prior HEIF664/NAL196/prefix268, TIFF3412/3412 +237 malformed, WebP288 dispatch +72 invalid,19 partitions,5 performance, GUI strict read-only/ACL, buffered30/30, AMD64 PE0.0.3 894464 bytes six system imports PASS. Optional Pillow JPEG SKIP. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48532783838/artifacts/16399264383) · [core report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48532783838/artifacts/16399102645).

P3.2b.2.3 adds hevc_sps.hpp/.cpp full RBSP tail for supported base SPS and range-extension syntax. VUI aspect ratio incl extended SAR, overscan, video format/full range, CICP metadata/defaults, chroma locations, field flags, display window, timing and bitstream restrictions. Preserve nine range-extension flags in syntax order, do not execute tools. Reject HRD, multilayer/3D/SCC/other extensions; strict display bounds and timing/restriction ranges, exact trailing stop/alignment/no trailing bytes. No color conversion, crop execution, scaling matrix expansion or pixels. Independent bitstring tail oracle using qualified core offset and reused synthetic prefix writer,36 synthetic records +36 malformed/unsupported +72 SPS across48 actual HEIC, all prior gates retained; native48th CTest. Main0.0.3 unchanged, no new runtime dependency. References H.265 (07/2024) 7.3.2.2 and Annex E, syntax cross-check https://www.ffmpeg.org/doxygen/trunk/cbs__h265__syntax__template_8c_source.html ; independently written. CI pending, not locally compiled. After PASS close VPS/SPS supported syntax subset, next P3.2b.3 PPS. HRD and other extensions remain explicit gaps; broader profile and tool execution coverage deferred.


## P3.2b.3 — HEVC Picture Parameter Set (CI pending)

P3.2b.2.3 PASS [48534206399](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48534206399), qualified cb1c4a5db462f6e0a4c18ce5cebc861dbb1abeace4316ab29419dfb7d1de4ca0; Windows/Linux48/48; SPS VUI36 synthetic +36 invalid +72 actual SPS across48 HEIC,144/144,1520 cumulative structural checks (not unique images); HEIF664/NAL196/prefix268/core248; TIFF3412/3412 +237 malformed, WebP288 dispatch +72 invalid,19 partitions,5 performance, GUI/read-only, buffered30/30, AMD64 PE0.0.3 894464 bytes six system imports PASS. Optional Pillow JPEG SKIP. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48534206399/artifacts/16400861416) · [SPS report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48534206399/artifacts/16399918279).

P3.2b.3 native hevc_pps.hpp/.cpp: PPS ID/SPS linkage, slice and CABAC flags, reference defaults, QP offsets and depth bounds from linked SPS, transform skip/bypass, tiles with uniform/nonuniform derived CTB widths/heights, WPP, loop filter/deblock offsets, shared SPS/PPS scaling list syntax reader, list modification, merge geometry, base/range-extension syntax with chroma QP list and SAO scale, exact RBSP trailing bits. Explicit reject other extensions; tile count capped at20x22, no execution of tiles/WPP, scaling matrices, or range tools yet. H.265 07/2024 sections7.3.2.3/7.4.3.3, independent implementation. New49th CTest; independent Python writer/reader36 synthetic +68 malformed/unsupported +72 actual PPS from48 HEIC; qualified SPS prefix probe supplies geometry, NAL probe supplies bytes. Test-only no pixel oracle. Previous gates retained. New code not locally compiled, CI pending. Next P3.2b.4 slice header (initial IDR intra scope) after PASS. Main stable0.0.3 unchanged.


## P3.2b.4.1 — HEVC independent IDR intra slice header (CI pending)

P3.2b.3 PASS [48536647750](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48536647750), qualified 9f4522d919597ed5a358ed76f3b3f66fa46b8f5fbab664ddc0e38a6950a79a28; Windows/Linux49/49, PPS36 synthetic+68 invalid+72 actual,176/176,1696 cumulative structural checks, HEIF664/NAL196/prefix268/core248/VUI144. TIFF3412/3412+237 malformed, WebP288 dispatch+72 invalid,19 partitions,5 performance, GUI/read-only, buffered30/30, AMD64 PE0.0.3 894464 bytes six system imports PASS. Optional Pillow JPEG SKIP. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48536647750/artifacts/16402755080) · [PPS report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48536647750/artifacts/16401144945).

P3.2b.4.1 native hevc_slice.cpp/.hpp: IDR19/20 independent I slice headers, linked SPS/PPS IDs, first/nonfirst CTB address, output/SAO/QP/chroma/deblock flags, inferred defaults, Tile/WPP raw EBSP entry sizes, bounded extension bytes, exact byte alignment and RBSP/EBSP CABAC start, reject absent payload and out-of-range entries. Dependent segments, CRA/non-IDR, inter slices and multilayer explicitly unsupported; no CABAC decoding or pixel output. H.265 7.3.6.1/7.4.7.1; independent implementation, FFmpeg syntax cross-check only. New50th CTest; 36 synthetic positive,60 invalid/unsupported,72 actual slices expected across48 HEIC using qualified parameter and NAL probes plus independent bitstring reader and EBSP reconstruction. Prior gates retained. No local compile, CI pending. After PASS P3.2b.4.2 sample/picture linkage and header coverage, then P3.2b.5 and CABAC. Main remains 0.0.3.

### Owner-approved 0.0.4 Stable release gate (2026-12-10)
Only after FULL P3.2 HEIF/HEIC completion including native pixel decoding, integration, read-only, performance and final regression qualification, publish 0.0.4 Stable AMD64 Portable before P3.3 AVIF. Prepare and qualify 0.0.4 RC, promote production-only C++ source/resources/build metadata/license/README to clean main (no development tests/tools/docs/diagnostics/workflows/artifacts), retain development branch and logs. Build and verify main; publish exact qualified EXE with verified hashes, MIT and applicable third-party notices; do not claim unsupported profiles. Keep current private visibility; captured artwork public rights unresolved, HEVC patent/licensing review required for distribution, no public rights clearance inferred from private status. No installer or thumbnail handler before all portable codecs. Main/0.0.3 unchanged until final P3.2 gate.


## P3.2b.4.2 — HEVC picture / slice linkage (CI pending)

P3.2b.4.1 PASS [48538641472](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48538641472), qualified c72f3fb03e113af9fa3d56d75acab6e525fc8c99264041ed2cd7df4765a6c5b8. Windows/Linux50/50, slice36 synthetic +60 invalid +72 actual slices across48 HEIC;168/168,1864 cumulative structural checks. Prior HEIF664/NAL196/prefix268/core248/VUI144/PPS176. TIFF3412/3412+237 malformed, WebP288 dispatch+72 invalid,19 partitions,5 performance, GUI strict read-only/ACL, buffered30/30, PE AMD64 0.0.3 894464 bytes six system imports PASS. Optional Pillow JPEG SKIP. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48538641472/artifacts/16403167762) · [slice report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48538641472/artifacts/16402497429).

P3.2b.4.2 hevc_picture.cpp/.hpp: direct hvc1 sample, hvcC config NALs indexed by VPS/SPS/PPS IDs, reject duplicate/missing IDs and incompatible sublayers, resolve config order independently, retain linked active records and owned slice RBSP/header buffers. One independent IDR picture only; enforce first slice, consistent NAL type/PPS/output flags, monotonic CTB tile-scan order (not raster order when tiles enabled), expected start/end intervals, suffix ordering, reject in-band replacements, separate planes, inter/dependent and unknown NALs. Bounded configuration16MiB,256 retained parameter NALs,4096 slices,128MiB aggregate RBSP. Expected intervals do not establish decoded CTB coverage; actual CABAC entry substream conversion, CABAC and pixel decoding deferred. New51st CTest, synthetic24 positive fixtures with reordered config, split extents and multi-slice tiles,48 invalid; actual48 HEIC/72 coded pictures compared to prior independently qualified slice/prefix data. All previous gates retained. No local compile, CI pending. Next P3.2b.5 bitstream qualification/entry point mapping and supported profile gate after PASS, then P3.2c CABAC. [Current state](CURRENT_STATE.md). Owner release gate0.0.4 remains full P3.2 only, clean main and stable release before AVIF.


## P3.2b.5 — HEVC bitstream qualification / substream mapping (CI pending)

P3.2b.4.2 PASS [48540785925](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48540785925), qualified fc90e740d41f83c8ae841b3f190ae0d359f3e0ee402609f473aa1347ee00ee61. Windows/Linux51/51, picture linkage24 synthetic+48 invalid+48 actual HEIC/72 coded pictures,120/120,1984 cumulative structural checks (not unique images). All earlier HEIF/NAL/VPS/SPS/PPS/slice gates, TIFF3412 exact+237 malformed, WebP288 dispatch+72 malformed,19 partitions,5 performance, GUI buffered30/30 and strict read-only/ACL, AMD64 PE0.0.3 894464 bytes six native imports PASS. Optional Pillow JPEG SKIP. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48540785925/artifacts/16402903984) · [picture report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48540785925/artifacts/16402524503).

P3.2b.5 adds hevc_substreams.hpp/.cpp, maps EBSP entry byte counts (including EPB) into nonempty RBSP intervals without copies, verifies EPB order/range, header offsets, entry sums and final remainder. Reference H.265 01/2026 7.4.7.1 https://www.itu.int/rec/T-REC-H.265-202601-I/en . Scope inventory for 420 8/10-bit, monochrome 8/10-bit and outside; conservative initial candidate classifier with 12 flags for profile signaling, sublayers, PCM, scaling, transform skip, bypass, range tools, tiles, WPP, multislice, fields and unsupported sample format. Not a conformance validator or actual decode support; alpha target may use RExt signaling. Native52nd CTest, Python byte-label oracle32 positive synthetic subset mappings,32 invalid,48 actual HEIC replay/72 pictures with qualified NAL/slice/prefix data and scope inventory. Synthetic subsets are not CABAC-coded; real corpus does not independently qualify actual multi-substream Tiles/WPP bitstreams. All previous gates retained. No local compile; CI pending. If PASS close P3.2b for initial IDR bitstream scope and start P3.2c.1 CABAC arithmetic engine (regular/bypass/terminate bins, context initialization and independent bit vectors). Keep unsupported profiles and tool gaps explicit; no pixels or GUI yet. 0.0.4 release only after FULL P3.2, clean main, verified stable EXE before AVIF.


## P3.2c.1 — Native HEVC CABAC arithmetic engine (CI pending)

P3.2b.5 PASS [48542887846](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48542887846), qualified a88fbd81e8a6d206ecdae1a6225638dd57caf1cd6262cb49ae8d906e168252cc. Windows/Linux52/52; substreams32 positive+32 invalid+48 HEIC/72 pictures, 112/112; 2096 cumulative structural comparisons/rejections (not unique images). Scope YUV420 8/10-bit24 each, mono8/10-bit12 each,48 initial candidates. TIFF3412 exact+237 malformed, GUI buffered30/30, strict read-only/ACL and PE AMD64 0.0.3 894464 bytes six imports PASS. Optional Pillow JPEG/system libjpeg and original window comparison skipped. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48542887846/artifacts/16403572317) · [substreams oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48542887846/artifacts/16404331980).

P3.2c.1 introduces native bitwise CABAC arithmetic engine (9-bit offset, regular/MPS/LPS, bypass, termination, state transitions, bounded reads and generic initValue/QP mapping). Independent Python integer interval encoder shares normative probability tables but not decoder logic; expected 19456 context initializations, 384 synthetic streams/37632 bins with per-bin state/range/bit position/termination, 8 malformed fixtures. New 53rd CTest on both runners; preserve every prior mandatory gate. No actual HEVC syntax-context tables, CTU, coefficient, trailing-bit conformance or pixels yet. Next P3.2c.2 syntax-element context initialization and first CTU syntax, after CI PASS. No local full compile or Windows qualification; CI pending. Reference ITU-T H.265 clause 9.3.

0.0.4 Stable remains gated on FULL P3.2, production-only main, verified stable EXE before AVIF. No change to main or production HEIF dispatch.


## P3.2c.2 — I-slice syntax contexts / first CTU prefix (CI pending)

P3.2c.1 PASS [48544853065](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48544853065), qualified 62aeef94bb3dfad7838c23b3279e8692d3d19bae1f5b30a1ae40a526e9ef040e. Windows/Linux53/53, CABAC19456 init values/QPs,384 streams/37632 bins,8 rejected. All mandatory earlier gates PASS; TIFF3412 exact+237 malformed, buffered GUI30/30, AMD64 PE0.0.3 894464 bytes six system imports. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48544853065/artifacts/16405358009) · [CABAC oracle](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48544853065/artifacts/16404338775).

P3.2c.2 adds initial I-slice syntax context families (not all HEVC contexts), first picture CTU prefix SAO off/band/edge, truncated unary magnitudes, sign, band/edge position, Cr inheritance, root split context0 or boundary inference. Connect owned slice RBSP through scope/substream checks. Test-only multi-context interval encoder with 288 synthetic exact prefix/bit-count vectors,12 invalid; actual 48 HEIC/72 items expected 48 prefix smoke/24 deferred, NOT independent real syntax trace. 54th CTest Windows/Linux. No full CTU, CU traversal, reconstruction, trailing bits or pixel output; no GUI dispatch. Next P3.2c.3 CU quadtree traversal and intra leaf syntax, after all mandatory gates PASS. Reference H.265 01/2026 clauses 7.3.8, 9.3; no external code linked. No local full build; CI pending.

0.0.4 Stable remains gated on FULL P3.2; production-only main and stable release before AVIF.


## P3.2c.3 — CU quadtree / intra leaf syntax (CI pending)

P3.2c.2 PASS [48546482133](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48546482133), qualified 6b93cd0b0f09e373fa6eb30ed19ce80575a4b7a49e97a050b5c7e5f33a3606d4. Windows/Linux54/54; 288 exact synthetic first CTU prefixes,12 rejected,48 HEIC/48 first CTU prefix smoke/24 deferred. CABAC19456 init/384 streams/37632 bins/8 rejected; TIFF3412 exact+237 malformed, GUI buffered30/30, PE AMD64 0.0.3 894464 bytes six imports. All mandatory prior gates PASS. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48546482133/artifacts/16405449609) · [CTU report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48546482133/artifacts/16405609933).

P3.2c.3 adds first CTU coding quadtree, Z traversal, boundary-inferred split and three split contexts from decoded neighbour depth, I-slice 2Nx2N/NxN, MPM flag/index, remaining luma mode, 420 chroma derived/explicit mode and monochrome, min-PU local grid. Leaf consumer must read transform/residual before continuing; synthetic fixtures intentionally omit it, real HEIC stop before first CU transform syntax. 55th CTest,39200 complement checks,192 independently generated synthetic trees,8 negatives,48 HEIC expected48 first CU smoke/24 deferred. No independent actual CU trace, full actual CTU, pixels or GUI. Initial context values inherited from P3.2c.2; remaining syntax context families pending. Reference H.265 7.3.8.4/5,8.4.2/3,9.3; cross-check FFmpeg behavior, no source copied or runtime linked. Next P3.2c.4 transform quadtree/CBF/QP syntax; coefficient entropy follows. No local full build; CI pending.

0.0.4 Stable only after full P3.2; main and 0.0.3 unchanged.


## P3.2c.4 — Transform tree / CBF / QP delta (CI pending)

P3.2c.3 PASS [48548525030](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48548525030), qualified 5e22715c3c093daf97e76794c299a9f4ff24b95fb6f798813b808f8bb09297b1. Windows/Linux55/55;39200 complement checks,192 synthetic CU trees/1542 leaves exact,8 rejected;48 HEIC/48 first CU smoke/24 deferred. Earlier mandatory gates PASS, TIFF3412 exact+237 malformed, GUI buffered30/30, PE AMD64 0.0.3 894464 bytes six imports. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48548525030/artifacts/16408241546) · [CU report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48548525030/artifacts/16408112206).

P3.2c.4 adds I-slice transform tree forced/coded split, luma and shared chroma CBF contexts, inherited chroma flags and 4x4 luma grouping, signed cu_qp_delta with bounded EG0 suffix and 8/10-bit range. Quantization-group state supplied by caller; no group reset scheduling, QP prediction, chroma QP mapping, coefficients, inverse quantization or pixels. Consumer must read coefficient syntax before continuing; synthetic streams omit coefficients; real HEIC stops before first TU coefficients, not an independent trace. 56th CTest,256 synthetic trees,13 malformed cases,48 HEIC/expected48 first TU smoke/24 deferred. Reference H.265 7.3.8.8/9 and 9.3; checked FFmpeg CABAC context indices and initialization tables (normative values). No local full build; CI pending. Next P3.2c.5 last significant coefficient positions and scan order, then significance/levels/signs.

0.0.4 Stable after full P3.2; main unchanged.


## P3.2c.5 — Last significant coefficient / scan order (CI pending)

P3.2c.4 PASS [48551709545](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48551709545), qualified d62f0e04037204ccf513c1b8359148447224292989b61c7ba98757a6b3e27241. Windows/Linux56/56;256 synthetic TU trees/4765 leaves/114 QP deltas exact,13 rejected;48 HEIC/48 first TU smoke/24 deferred. All mandatory prior gates PASS, TIFF3412 exact+237 malformed, GUI buffered30/30, PE AMD64 0.0.3 894464 bytes six imports. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48551709545/artifacts/16407294739) · [TU report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48551709545/artifacts/16408716799).

P3.2c.5 adds I-slice last significant coefficient X/Y contexts, truncated unary prefix then bypass suffix, vertical coordinate swap, grouped diagonal/horizontal/vertical scan and rank (4x4 groups), intra-mode scan selection, luma 4..32 and 420 chroma 4..16. 57th CTest,1520 scan permutation entries, independent Python explicit coordinate codebook/context-index rows, 2512 coordinate vectors in 22 component/size/scan combinations,9 negative. Real 48 HEIC /48 candidate items classified first nonzero CBF component prefix smoke or zero CBF /24 deferred; no independent real coefficient trace. No significance map, coefficient magnitudes/signs, inverse quantization, pixels or GUI. Normative constants and context derivation cross-checked against https://ffmpeg.org/doxygen/trunk/hevc_2cabac_8c_source.html ; no runtime linkage. Next P3.2c.6 significant coefficient group/flag contexts then levels and signs. No local full build; CI pending.

0.0.4 Stable after full P3.2; main unchanged.


## P3.2c.6 — Significant groups / coefficient flags (CI pending)

P3.2c.5 PASS [48573950275](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48573950275), qualified 4ae4f4aefb07db33f4806bf704117d99b9103ffe86f2dab638d34e605409f5aa. Windows/Linux57/57;2512 coordinates/22 combinations/1520 permutation entries exact,9 rejected;48 HEIC/48 first coefficient prefix smoke/0 zero CBF/24 deferred. Mandatory prior gates PASS, TIFF3412 exact+237 malformed, GUI buffered30/30, PE AMD64 0.0.3 894464 bytes six imports. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48573950275/artifacts/16420105094) · [Last coefficient report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48573950275/artifacts/16420085061).

P3.2c.6 adds baseline I-slice significant_coeff_group_flag and significant_coeff_flag (4+42 contexts), reverse group traversal, right/below neighbour context selection, implicit last/origin groups, implicit last rank and middle group DC inference, explicit origin DC, empty group handling. Consumer must consume interleaved levels/signs before continuing; synthetic streams omit those by design; actual HEIC stops at first coded TU component's last group's significance. 58th CTest,352 synthetic maps (22 combinations x16),10 negatives,48 HEIC/48 candidate first group smoke or zero CBF/24 deferred. Context derivation and normative values checked against https://www.ffmpeg.org/doxygen/8.1/hevc_2cabac_8c_source.html ; no source copied as implementation or runtime linked. No coefficient levels/signs, transform skip/bypass, real independent syntax trace or pixels. Next P3.2c.7 greater1/greater2, Rice remainder, signs/sign hiding and integrated residual syntax. Full local build not performed; CI pending.

0.0.4 Stable after full P3.2; main unchanged.


## P3.2c.7 — Coefficient levels / signs (CI pending)

P3.2c.6 PASS [48576541197](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48576541197), qualified c438bf883a310e0da7a08304e64fd9471bcc2c4b548b2e2301ec8b49c2a3b9fb. Windows/Linux58/58;10048 bounded context checks,352 synthetic maps/1397 groups/3817 nonzero ranks/13 inferred DC exact,10 rejected;48 HEIC/48 first group smoke/0 zero CBF/24 deferred. Mandatory prior gates PASS, TIFF3412 exact+237 malformed, GUI buffered30/30, PE AMD64 0.0.3 894464 bytes six imports. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48576541197/artifacts/16420860823) · [Significance report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48576541197/artifacts/16418819260).

P3.2c.7 adds baseline I-slice greater1/greater2 (24+6 contexts), group context carry, Rice/escape remainder, bounded signed 16-bit levels and sign data hiding. Integrates last position, significance, levels and signs in correct interleaved group order into a complete quantized residual block, raster output. 59th CTest,352 synthetic full residual blocks,12 negatives including level bounds, all Rice parameters 0..4; real 48 HEIC/48 candidate first TU first coded component residual smoke or zero CBF/24 deferred. Real smoke NOT independent coefficient trace or pixel comparison; no full CTU/slice, inverse quantization, transform, reconstruction or GUI yet. Scope excludes transform skip/bypass, extended precision and persistent Rice. Normative syntax and context constants checked against FFmpeg HEVC CABAC documentation https://ffmpeg.org/doxygen/trunk/hevc_2cabac_8c_source.html ; no runtime linkage. Next P3.2c.8 integrated CU/TU residual traversal and QP groups, independent real residual trace qualification before pixel reconstruction. Full local build not performed; CI pending.

0.0.4 Stable after full P3.2; main unchanged.


## P3.2c.7-R1 — Residual oracle harness repair (CI pending)

P3.2c.7 initial run [#126 / 48578665455](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48578665455), 4ba7636521a2cda44ddfec2a39404e7bf02c23b1cf3ac00db4465e66b5cdf134: overall FAILURE; Windows success, Linux CTest59/59 but mandatory residual oracle step failed. Both CTest59/59; earlier mandatory regression gates PASS, TIFF3412 exact+237 malformed, GUI30/30, AMD64 PE0.0.3 894464 bytes six imports. Python reached real-corpus loop line140 after all 352 synthetic assertions, Rice0..4 coverage, hidden-sign coverage and 12 negative assertions; no final residual report and real HEIC not evaluated. Root cause: top-level `base` Path overwritten by integer coefficient base level, TypeError int / str. No C++ mismatch reported by synthetic phase; real HEIC correctness remains unqualified. Last fully qualified checkpoint remains P3.2c.6 [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48576541197/artifacts/16420860823). P3.2c.7 Windows-only build [artifact](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48578665455/artifacts/16422140157) is not a fully qualified release.

P3.2c.7-R1 fixes test variable collision with base_dir/extended_dir/corpora and base_level. Preflight both corpus manifests before synthetic phase, assert exact synthetic/negative counts, emit synthetic-only summary JSON and CI artifact before real gate. Existing final report is still written only after real 48 HEIC /48 candidate first residual or zero CBF /24 deferred assertions. No changes to C++/production codec, no reduced assertions or optionalized mandatory gate. Full Windows/Linux CI requested by push; local full build not performed. Do not advance P3.2c.8 until full residual oracle and all mandatory regression gates PASS. Real smoke remains not independent residual trace.

0.0.4 Stable remains gated on full P3.2; main unchanged.


## P3.2c.8a — Integrated first CTU / QP groups (CI pending)

P3.2c.7-R1 PASS [48580781852](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48580781852), qualified c3351b567e9cafd9bd8b97dfa47efced08d4e31b584a308632e41c208c90a039. Windows/Linux59/59;352 residual blocks/1469 groups/5535 signed coefficients/493 hidden signs exact,12 rejected,Rice0..4;48 HEIC/48 first residual smoke/0 zero CBF/24 deferred. All mandatory prior gates PASS, TIFF3412 exact+237 malformed, GUI buffered30/30, PE AMD64 0.0.3 894464 bytes six imports. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48580781852/artifacts/16420629285) · [Residual report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48580781852/artifacts/16422293742).

P3.2c.8a integrates all CU/TU and Y/Cb/Cr residual blocks within FIRST CTU only, persistent slice CABAC contexts, QG-origin reset and delta syntax state, per-TU coverage and expected end_of_slice_segment_flag based on picture CTB count. QP predictor/derived QP and pixel math not implemented. 60th CTest;192 synthetic complete CTUs (DC-only residuals to isolate integration),8 wrong termination expectation negatives; real 48 HEIC/48 initial candidates must pass complete first CTU structural+termination gate/24 deferred. Failure diagnostic JSON is retained; no lowering of mandatory gate. Real structural success not coefficient equality; independent real trace and multi-CTU neighbour/SAO/slice traversal remain P3.2c.8b onward. Existing initial scope only; production GUI unchanged. Full local build not performed; CI pending.

0.0.4 Stable after full P3.2; main unchanged.


## P3.2c.8a-R1 — Component-aware intra scan repair (CI pending)

P3.2c.8a initial run [#128 / 48584749716](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48584749716), 8407719dc2036a68f7c04ec7b6ae39c33d6667b502d5b3370fee716e56775907: overall FAIL. Windows/Linux CTest60/60; 313 QG checks;192 synthetic CTUs/1466 CUs/5855 TUs/429 QGs/303 QP reads/3876 residual blocks exact;8 wrong termination expectations rejected. Real gate 46/48 first CTU,2 failed (64x64-d8-a0-p0.heic and 64x64-d8-a1-p0.heic item1), both end_of_slice_segment_flag mismatch;24 deferred. Prior gates PASS including TIFF3412 exact+237 malformed, GUI30/30, PE AMD64 0.0.3 894464 bytes six imports. [Diagnostic report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48584749716/artifacts/16423904265). Last fully qualified P3.2c.7-R1 [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48580781852/artifacts/16420629285).

P3.2c.8a-R1 repairs confirmed normative scan-selection discrepancy: in Main/Main10 4:2:0, mode-dependent scan applies to luma 4x4/8x8 and chroma 4x4, not chroma 8x8. Checked H.265 7.4.9.11 and FFmpeg transform_unit scan selection (https://ffmpeg.org/doxygen/trunk/libavcodec_2hevc_2hevcdec_8c_source.html). Add component-aware hevc_intra_scan_420 at all real-picture residual entry points; retain generic explicit scan primitives for synthetic CABAC tests. Add 350 component/size/mode checks and 12 integrated angular chroma AC fixtures (Cb/Cr, 4/8/16 chroma sizes, modes10/26); keep existing 192 synthetic CTUs and 8 termination negatives. Enrich end-flag mismatch with expected/actual, bits and decoded counts. This is a confirmed defect and candidate explanation for two real failures, NOT yet a proven root cause. Real 48/48 mandatory gate unchanged; no deferred changes. Full local build not performed; CI pending. Do not advance P3.2c.8b until all gates pass.

0.0.4 Stable after full P3.2; main unchanged.


## P3.2c.8b — Multi-CTU / slice traversal (CI pending)

P3.2c.8a-R1 PASS [48586982297](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48586982297), qualified 1641ac5cb6e71a2c5c91f9af4a5946dd187abb84262487fcfa8cb6a3e4cb6b44. Windows/Linux60/60;350 component scan checks,12 angular AC vectors,192 CTUs/1466 CUs/5855 TUs/429 QGs/303 QP reads/3876 residuals exact;8 termination negatives,313 QG checks. Real48/48 complete first CTU/0 failed/24 deferred (both prior failures resolved). Mandatory prior gates PASS, TIFF3412 exact+237 malformed, GUI30/30, PE AMD64 0.0.3 894464 bytes six imports. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48586982297/artifacts/16425700964) · [CTU report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48586982297/artifacts/16426215925).

P3.2c.8b adds raster traversal of entire single independent I slice, persistent CABAC contexts, CTU-local geometry, left/above split depth boundary state, left MPM (above MPM DC at CTU top), SAO merge left/up with inherited parameters, per-CTU QG syntax reset and end_of_slice_segment_flag validation only true at final CTU. Streaming callback with absolute CTU origin and local CU/TU coordinates; row-sized border storage. Existing first-CTU wrappers preserved. FFmpeg HEVC decoder reference for boundary semantics https://ffmpeg.org/doxygen/trunk/libavcodec_2hevc_2hevcdec_8c_source.html. 60 existing CTests,96 synthetic multi-CTU slices with zero residuals and SAO merges,8 truncated negatives,48/48 real complete slice mandatory structural gate/24 deferred. Full slice syntax completion still not independent residual/pixel equality; no tiles/WPP/multiple slices, QP predictor, trailing-bit conformance validation, inverse quantization or reconstruction. 30k coded dimension cap. Next independent residual trace qualification before mathematical reconstruction. No full local build; CI pending.

0.0.4 Stable after full P3.2; main unchanged.


## P3.2c.8b-R1 — Build and diagnostic target isolation (CI pending)

P3.2c.8b initial CI [#130 / 48589319119](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48589319119), 16b0e4237ed5f0ea54828433520e1da051413213387a64e646398a447435c3ad: both configure steps failed at CMakeLists.txt:496 due to duplicate hevc_slice_probe executable target; no compilation, CTest, synthetic/real slice gates or regression results. Source audit also found new full-slice probe and Python test overwrote existing P3.2b.4.1 slice-header probe/test, and both CI steps shared report directory. Last fully qualified P3.2c.8a-R1 [#129](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48586982297), 60/60 on each OS,48/48 first CTU; [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48586982297/artifacts/16425700964).

P3.2c.8b-R1 restores original tools/hevc_slice_probe.cpp and tests/verify_hevc_slice.py byte-for-byte from qualified 1641ac5cb6e71a2c5c91f9af4a5946dd187abb84262487fcfa8cb6a3e4cb6b44; new full slice files are tools/hevc_full_slice_probe.cpp and tests/verify_hevc_full_slice.py, CMake target hevc_full_slice_probe, separate build/hevc-full-slice report directory. Static check all literal executable target names unique, both original header and new full slice CI commands retained. No decoder changes or reduced checks. 60 CTests each,96 synthetic multi-CTU slices,8 truncated negatives,48/48 real complete slices and 24 deferred remain mandatory. Full local build not performed; CI pending. Do not advance independent residual trace qualification until all gates pass.

0.0.4 Stable remains gated on full P3.2; main unchanged.


## P3.2c.8c — Independent quantized coefficient trace (CI pending)

P3.2c.8b-R1 PASS [#131 / 48591135285](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48591135285), qualified a82508aea7f501d89dfcaa2550773ceee55f1b8505d62bc2797c3e4cdb99aead. Both OS60/60;96 synthetic slices/1310 CTUs/167 left/181 up SAO merges;8 truncated rejected. Real48/48 complete slices/328 CTUs/0 failed/24 deferred. Restored header gate and all mandatory prior gates PASS, TIFF3412 exact+237 malformed, GUI30/30, AMD64 PE0.0.3 894464 bytes six imports. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48591135285/artifacts/16425449626) · [Full slice report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48591135285/artifacts/16426652144).

P3.2c.8c independent quantized coefficient trace qualification: test-only FFmpeg 7.1.1 source tarball pinned SHA256, minimal isolated static HEVC decoder build on Linux, instrument cabac.c after sign application and before inverse quantization (reference https://ffmpeg.org/doxygen/7.1/hevc_2cabac_8c_source.html). No reference code linked into CPV or shipped. Reference driver requires exactly one decoded non-corrupt frame. Compare native and reference sparse signed coefficient maps with component, absolute luma-grid block origin, log2 transform size, intra-block coordinate and signed value; all omitted positions implicitly zero, exact nonzero block keys/counts. Identical Annex B parameter sets/sample bytes independently extracted using qualified HEIF range probes; source hashes unchanged. Mandatory 48 exact items/328 CTUs/24 deferred; 5 comparator negative checks; no mismatch tolerated; reports first differing coefficient, reference archive and binary provenance. 60 existing CTests and all prior gates retained; 113 unique literal executable targets checked. No independent pixel or QP equality claim; no full local build or verified reference build yet; CI pending. Reference source fetch/build failure blocks gate (no skip). Next inverse quantization / QP prediction only after trace gate passes.

0.0.4 Stable remains gated on full P3.2; main unchanged.


## P3.2c.9a — QP prediction / inverse quantization (CI pending)

P3.2c.8c PASS [#132 / 48593084016](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48593084016), qualified 22a733d1cb4104e5e1812dabb982475c01cae75538b0a599e163ae3784decd2f. Both OS60/60; FFmpeg7.1.1 pinned archive verified,48/48 exact items/328 CTUs/25043 blocks/617520 signed nonzero coefficients,0 mismatches/24 deferred;5 comparator negatives. All mandatory prior gates PASS, TIFF3412 exact+237 malformed, GUI30/30, AMD64 PE0.0.3 894464 bytes six imports. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48593084016/artifacts/16428226370) · [Quantized trace](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48593084016/artifacts/16428581426).

P3.2c.9a Native QP prediction / inverse quantization: slice-QP initialization, previous QG carry across CTUs, within-CTU left/above QP, signed depth-aware wrap, 4:2:0 chroma mapping with PPS and slice offsets, flat scaling factor16, signed integer rounding and saturation, 8/10-bit and 4/8/16/32 transforms. Stream dequant blocks from existing CTU callback; no pixel output. Reference FFmpeg7.1.1 same build additionally traces after dequant/clipping, quantized trace gate retained; dequant map comparison exact for nonzero coefficients, implicit zeros, 48 items/328 CTUs/24 deferred. 61st CTest, 6800 QP wrap cases (52*52+64*64), explicit mapping/saturation checks. Direct per-block effective QP parity is not yet independently gated (reference logs QP but compares dequant outputs); add explicit QP trace and broader QG coverage before closing full P3.2c.9 if needed. Flat scaling and initial subset only, no scaling lists, bypass, transform skip, WPP/tiles or inverse transform. FFmpeg references https://ffmpeg.org/doxygen/7.1/hevc_2filter_8c_source.html and https://ffmpeg.org/doxygen/7.1/hevc_2cabac_8c_source.html. No full local build; CI pending. No production dispatch.

0.0.4 Stable remains gated on full P3.2; main unchanged.


## P3.2c.9b — Independent effective QP qualification (CI pending)

P3.2c.9a PASS [#133 / 48595108079](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48595108079), qualified 1652121c20c7285a29bb60f1fc6a46ac22d0e6e800de4e48ebd1a89395717273. Both OS61/61;6800 QP wrap cases; FFmpeg7.1.1 quantized AND inverse-quantized trace48/48 exact items/328 CTUs/25043 blocks/617520 signed nonzero coefficients each,0 mismatches/24 deferred. Mandatory regressions PASS, TIFF3412 exact+237 malformed, GUI30/30, AMD64 PE0.0.3 894464 bytes six imports. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48595108079/artifacts/16429238344) · [Inverse quant trace](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48595108079/artifacts/16427023963).

P3.2c.9b explicit effective QP qualification: existing dequant probe adds QP record per coded block, independent FFmpeg CPVD trace already emits effective QP for each coefficient; strict per-block map equality (including zero dequant positions), missing/extra blocks, duplicate/inconsistent reference records rejected. All 25043 QPs and 617520 dequant nonzeros exact mandatory, 48/48 items/328 CTUs/24 deferred. QP histograms by component and distinct luma values retained. Nine comparator negatives. Extend existing 61st CTest with 11368 chroma QP mapping checks (116 luma values*49 offsets*2 components) and 32 analytical QG/CTU blocks at 8/10-bit (delayed first delta, no delta group, left/above prediction, carry to next CTU). No production algorithm changes. Direct effective-QP comparison is new; unbiased luma QP only independently checked by analytic vectors, not FFmpeg per-CU trace. Existing flat-scaling subset only. No local full build; CI pending. Next P3.2c.10 native integer inverse DCT/DST, independent residual sample oracle.

0.0.4 Stable remains gated on full P3.2; main unchanged.


## P3.2c.10 — Native integer inverse DCT/DST (CI pending)

P3.2c.9b PASS [#134 / 48596942410](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48596942410), qualified 745c300850f601cae1398ef829a6fe5ab61db948d0cef96276e665c9018c9906. Both OS61/61;6800 QP wrap,11368 chroma QP,32 analytic QG/CTU blocks; FFmpeg 48/48 items/328 CTUs/25043 effective QPs and 617520 inverse-quantized nonzero coefficients exact,9 comparator negatives,24 deferred. Real corpus has only two distinct effective QP values and one unbiased luma QP; add multi-quality and varying-QP real corpus before final qualification, do not claim broad real QP coverage. Mandatory regressions PASS, TIFF3412 exact+237 malformed, GUI30/30, AMD64 PE0.0.3 894464 bytes six imports. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48596942410/artifacts/16430086370) · [QP report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48596942410/artifacts/16428548505).

P3.2c.10 native integer inverse DCT 4/8/16/32 and intra luma DST4, Main/Main10: compact normative cosine-phase constants and 4x4 sine basis, two separable integer passes (vertical first), shift7 then20-bitdepth, signed rounded and clipped intermediates/final, DCT DC-only shortcut, bounded block sizes. Scalar baseline, no SIMD yet. 62nd CTest, 19072 analytic samples (7 DC values*1360 positions*2 depths +32 DST),5 invalid configurations. Independent FFmpeg7.1.1 instrumentation before add_residual, full dense spatial residual comparison including zero samples, absolute coordinates, component and size; all prior quant/dequant/QP gates retained. Mandatory48 items/328 CTUs/25043 blocks/24 deferred; 5 comparator negatives, histogram per transform kind. No pixel reconstruction or intra prediction yet. Independent full range stress vectors and additional real QP/size coverage may be needed before final HEVC qualification. References https://ffmpeg.org/doxygen/7.1/hevc_2dsp_8c_source.html and https://ffmpeg.org/doxygen/7.1/hevc_2dsp__template_8c_source.html and https://ffmpeg.org/doxygen/7.1/hevc_2cabac_8c_source.html. No full local build; CI pending; 117 unique executable targets checked.

0.0.4 Stable remains gated on full P3.2; main unchanged.


## P3.2c.10b — Independent transform basis/stress qualification (CI pending)

P3.2c.10 PASS [#135 / 48599414264](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48599414264), qualified 50c039588293192dfa2b4e7fae5e83248f213fa591c23894d842312048522d62. Both OS62/62;19072 analytic samples,5 invalid rejected; FFmpeg7.1.1 48/48 exact items/328 CTUs/25043 blocks/1354016 spatial residual samples,0 mismatches/24 deferred. DCT32=120,DCT16=1177,DCT8=11456,DCT4=12290; no real DST4 blocks in current corpus. Quantized/dequantized 617520 coefficients and 25043 QPs remain exact. TIFF3412 exact+237 malformed,GUI30/30, AMD64 PE0.0.3 894464 bytes six imports. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48599414264/artifacts/16429418562) · [Transform report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48599414264/artifacts/16432245139).

P3.2c.10b independent basis/stress transform vectors: test-only driver invokes FFmpeg 7.1.1 internal HEVCDSPContext initialized for depth8/10, CPU flags forced to scalar, full column-limit IDCT and 4x4 luma DST. Reference API https://ffmpeg.org/doxygen/7.1/hevc_2dsp_8h_source.html; https://ffmpeg.org/doxygen/7.1/hevc_2dsp__template_8c_source.html. Compare 3392 vectors / 2413568 dense spatial samples /10 combinations; every coefficient location impulse (2752 vectors) plus 640 zero/DC, saturation, alternating, near-rounding, sparse and dense signed int16 stress vectors. Strict ordered record/length/range and exact samples; report first mismatch per vector and coverage. Keep all prior 62 CTests and real trace gates. No native decoder changes. Real DST coverage still absent until expanded corpus; real QP variation remains pending for final qualification. No local full build; CI pending. After PASS proceed P3.2c.11 intra prediction. Production HEIF dispatch disabled; main unchanged.

0.0.4 Stable remains gated on full P3.2.


## P3.2c.11a — Native prepared-reference intra prediction (CI pending)

P3.2c.10b PASS [#136 / 48603769161](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48603769161), qualified a2d7bc59a111d8cd5b8b8eb659ae8f3bb38efa3512399d6934975391543fda0b. Both OS62/62;3392/3392 independent transform vectors/2413568 exact spatial samples/10 depth-transform combinations,0 failed. Real DCT48/48 items/328 CTUs/25043 blocks/1354016 samples exact;24 deferred, no real DST block in existing corpus. All mandatory gates PASS, TIFF3412 exact+237 malformed, GUI30/30, AMD64 PE0.0.3 894464 bytes six imports. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48603769161/artifacts/16433605959) · [Stress report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48603769161/artifacts/16430994784).

P3.2c.11a native prepared-reference intra prediction kernels: planar, DC with luma boundary correction, 33 angular modes with signed fractional interpolation and inverse-angle extension, horizontal/vertical luma edge correction, 4/8/16/32 blocks, 8/10-bit, Y/Cb/Cr. Bounded input sample validation, fixed-size scratch buffer, integer arithmetic. Caller supplies already prepared top/left 2N and shared corner; no neighbour gathering, unavailable-sample substitution or reference smoothing yet. FFmpeg7.1.1 HEVCPredContext direct scalar oracle, 10080 vectors/3427200 samples/840 depth-size-component-mode combinations,12 patterns per combination. Chroma32 tested as generic kernel only, not supported 4:2:0 TU size claim. 63rd CTest: 862240 constant and axis analytic samples,9 invalid rejected. Keep all existing quant/dequant/transform and regression gates. Reference API https://ffmpeg.org/doxygen/7.1/pred_8h_source.html and normative prediction behavior https://ffmpeg.org/doxygen/7.1/pred__template_8c_source.html. No production dispatch or pixel reconstruction. No full local build; CI pending. Next P3.2c.11b reference substitution/smoothing then gather available reconstructed references and integrate residual addition. Expanded real QP and DST corpus remains required before final qualification.

0.0.4 Stable remains gated on full P3.2; main unchanged.


## P3.2c.11a-R1 — Build / reference stride repair (CI pending)

P3.2c.11a initial CI FAIL [#137 / 48691158381](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48691158381), 7619a9cce6207b88e685489b0039900571441dbd352331db10aa8f5afdea5c82. Windows build MSVC C1075 at src/hevc_intra_prediction.cpp:5; Linux GCC expected closing brace at EOF line72. Both failed before CTest and independent prediction gate; no new qualified EXE. Last qualified P3.2c.10b [#136 / 48603769161](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48603769161),62/62 each OS,3392/3392 DSP vectors/2413568 samples,48/48 real DCT/1354016 samples; [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48603769161/artifacts/16433605959).

P3.2c.11a-R1 fixes two defects: missing closing cpv namespace brace (confirmed both compilers; source brace balance checked) and test-only reference adapter incorrectly supplied stride in bytes instead of samples, which would cause 10-bit out-of-bounds writes. Verified FFmpeg 7.1 scalar prediction API and caller stride semantics in https://ffmpeg.org/doxygen/7.1/pred__template_8c_source.html (intra_pred stride divides linesize by sizeof(pixel), prediction kernels use pixel pointers), https://ffmpeg.org/doxygen/7.1/pred_8h_source.html. All three reference call sites now pass n samples; no mathematical native prediction changes, no test reduction. All 63 CTests each OS,862240 analytic samples,9 invalid configurations,10080 independent vectors/3427200 samples/840 combinations and all previous gates remain mandatory. No full local build or actual new test results; CI pending. Only after qualification proceed to reference substitution/smoothing. Production HEIF dispatch disabled, main unchanged.

0.0.4 Stable remains gated on full P3.2.


## P3.2c.11b — Native reference substitution / smoothing (CI pending)

P3.2c.11a-R1 PASS [#138 / 48692343265](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48692343265), qualified a09e8d8309378005a09bdbe3123a78f94a8a30ccdeb3dc6a4b7d5b813bf28a64. Both OS63/63;862240 analytic samples,9 invalid rejected; independent FFmpeg7.1.1 10080/10080 prepared-edge vectors/3427200 samples/840 combinations,0 failed. Both initial namespace and test stride defects resolved. All mandatory prior gates PASS, TIFF3412 exact+237 malformed,GUI30/30, AMD64 PE0.0.3 894464 bytes six imports. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48692343265/artifacts/16477242582) · [Intra report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48692343265/artifacts/16476932708).

P3.2c.11b native reference substitution and smoothing for mono/4:2:0 Main/Main10: unavailable sample sentinel -1, boundary order bottom-left to top-right, first available backfill and preceding available extension, midrange fallback, mode/size/component filter gating, weak three-tap filter and strong 32x32 luma bilinear smoothing with strict bit-depth curvature threshold, endpoints preserved. 64th CTest: single available sample at every position, all absent, weak/strong/none and9 invalid configurations. Independent Python positional oracle:21928 vectors (256 grouped masks,488 single positions,1024 sparse masks,20160 mode/flag/edge combinations), require all3 filter classes. FFmpeg7.1.1 pred_template.c instrumentation before/after filtering, compare native filtering on actual already substituted edges for all prediction blocks in48 initial-scope items;24 deferred, >=25043 real blocks, no mismatches. Actual neighbour availability/gathering and substitution from reconstructed image not independently verified yet; synthetic masks only for substitution. Keep previous gates, no pixel output or production dispatch. Reference https://ffmpeg.org/doxygen/7.1/pred__template_8c_source.html. No full local build; CI pending. Next P3.2c.12a integrate native picture planes, availability and residual addition with independent pre-loop-filter trace. Expanded real QP and DST corpus remains required before final qualification.

0.0.4 Stable remains gated on full P3.2; main unchanged.


## P3.2c.12a — Native pre-filter pixel reconstruction (CI pending)

P3.2c.11b PASS [#139 / 48695094695](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48695094695), qualified b20a6514aa18a5c4fdd1bcf4191186651edbe511b63a9a4584aa9a9b69b0db47. Both OS64/64;44976 analytic substitution samples,3 filter cases,9 invalid rejected;21928 synthetic vectors/1352328 samples (none20392,weak1280,strong256);48 real items/25205 blocks/681781 reference samples (none23614,weak1543,strong48),0 mismatches/24 deferred. All mandatory prior gates PASS, TIFF3412 exact+237 malformed,GUI30/30, AMD64 PE0.0.3 894464 bytes six imports. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48695094695/artifacts/16478701039) · [Reference report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48695094695/artifacts/16480070318).

P3.2c.12a initial native coded-picture reconstruction BEFORE loop filters. Allocate 16-bit sample planes with unavailable sentinel, independent availability from previously reconstructed samples in raster CTU/Z-order TU traversal, shared reference substitution and smoothing, intra prediction, qualified QP/dequant and inverse DCT/DST, saturating prediction+residual addition (including zero-CBF blocks), 4:2:0 chroma coordinates and full plane coverage/overlap checks. Single independent IDR initial mono/420 8/10-bit scope only. Explicit development memory limit 256 Mi samples (~512 MiB for plane storage), dimensions <=30000, not final large-image memory policy. 65th CTest 23040 clipping/zero-residual samples and8 invalid rejected. Pinned FFmpeg7.1.1 pred_template.c additionally traces actual predicted samples after dispatch, CPVF filtered edges and CPVT spatial residuals retained; independent Python clip-add derives expected pre-filter pixels. Native gets no reference-decoder inputs. Gate 48/48 items/328 CTUs/25205 prediction blocks/25043 coded and162 zero CBF, all samples exact; compare filtered edges/modes/prediction/reconstructed samples, first mismatch diagnostics, source hashes unchanged,24 deferred. Reference https://ffmpeg.org/doxygen/7.1/pred__template_8c_source.html. No crop/display conversion, deblocking/SAO, HEIF dispatch or final full-image equality yet. Test-only reference instrumentation and no new runtime dependency. No full local build; CI pending. Next qualify reconstruction and add Deblocking/SAO. Expanded real QP/DST corpus remains required before final qualification.

0.0.4 Stable remains gated on full P3.2; main unchanged.


## P3.2c.12b.1 — Native HEVC deblocking kernels (CI pending)

P3.2c.12a PASS [#140 / 48697965567](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48697965567), qualified 94f5f907857efb40d7babe82b9f72cce201794fdd7ffa1a2d896feba3d621a74. Both OS65/65;23040 clip/add analytic samples,8 invalid rejected; independent FFmpeg7.1.1 48/48 items/328 CTUs/25205 prediction blocks/25043 coded/162 zero-CBF/1356800 reconstructed Y/Cb/Cr samples exact,0 mismatches/24 deferred. This is independent pre-loop-filter reconstruction, not final output. All mandatory prior gates PASS, TIFF3412 exact+237 malformed,GUI30/30, AMD64 PE0.0.3 894464 bytes six imports. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48697965567/artifacts/16479323063) · [Reconstruction report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48697965567/artifacts/16480691720). Optional Pillow JPEG and original-window comparison skipped in runner environment.

P3.2c.12b.1 native scalar HEVC deblocking kernels: canonical 8x8 edge patch (two 4-line segments, p3..q3), 8/10-bit threshold scaling, luma curvature and strong/weak/no-filter decisions, symmetric strong weighted means, weak primary/secondary clipped changes, chroma filter, independent side protection, bounded thresholds and sample range. No picture boundary-strength calculation, QP beta/tc lookup or scheduling yet; next P3.2c.12b.2 after kernel parity. 66th CTest 1536 analytic samples and6 invalid rejected. Test-only FFmpeg7.1.1 scalar DSP functions use byte strides, reference horizontal/vertical transposition;6144 vectors/393216 samples/12 depth-component-orientation combinations, require changed patches in each and zero mismatches. All real reconstruction and prior regression gates preserved. Reference API https://ffmpeg.org/doxygen/7.1/hevc_2dsp_8h_source.html; mathematical behavior https://ffmpeg.org/doxygen/7.1/hevc_2dsp__template_8c_source.html and https://ffmpeg.org/doxygen/7.1/h2656__deblock__template_8c_source.html. No actual new CI results or full local build. No production dispatch, no new runtime dependencies, main unchanged. Large-image memory policy, expanded real QP/DST, deferred coding modes, filters and RGB/output integration remain pending.

0.0.4 Stable remains gated on full P3.2.


## P3.2c.12b.2a — Native deblocking boundary eligibility and QP thresholds (CI pending)

P3.2c.12b.1 PASS [#141 / 48699354426](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48699354426), qualified dfb0e201d0d81cb4a037de1830b7b54525d488d5c9bca0742c451f7df65a6218. Both OS66/66; FFmpeg7.1.1 6144/6144 vectors,393216 samples,4236 changed patches,12 combinations,0 failures; real pre-filter reconstruction48/48,1356800 samples exact,24 deferred. TIFF3412 exact+237 malformed, GUI30/30, PE AMD64 0.0.3 894464 bytes six imports. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48699354426/artifacts/16479244674) · [Deblock report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48699354426/artifacts/16481855248).

Split .12b.2 into threshold/boundary eligibility then real CU/TU metadata and picture scheduling. Native all-intra four-line luma segments, interior 8-grid candidate, caller-provided prediction/transform boundary, disabled gate; unbiased neighboring QPs, clipped beta/tc indices, PPS-only 4:2:0 chroma mapping. 67th CTest geometry, threshold anchors and 12 invalid inputs; 550212 independent threshold vectors against numerical tables extracted test-only from hash-pinned FFmpeg7.1.1 filter.c, independent Python equations. All previous gates retained. Reference https://ffmpeg.org/doxygen/7.1/hevc_2filter_8c_source.html. No real boundary/QP map derivation, filter scheduling or image application yet; next .12b.2b. No local full build; CI pending. Production HEIF disabled, main0.0.3 unchanged; stable0.0.4 after full P3.2.


## P3.2c.12b.2b — Native picture deblocking integration (CI pending)

P3.2c.12b.2a PASS [#142 / 48701064344](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48701064344), qualified 05df54f35488475ea9582f95bb609bafa0082945f867c9c2074fef952e1cdde3. Windows/Linux67/67;8160 geometry cases,8 threshold anchors,12 invalid rejected,550212/550212 independent thresholds exact. 6144/6144 DSP vectors,393216 samples; real pre-filter48/48,1356800 samples exact,24 deferred. TIFF3412 exact+237 malformed,GUI30/30,AMD64 PE0.0.3 894464 bytes six imports; optional Pillow JPEG and original-window comparison SKIP. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48701064344/artifacts/16481962843) · [Threshold report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48701064344/artifacts/16481493059).

P3.2c.12b.2b native initial-scope integration: optional reconstruction metadata for unbiased final CU QP on 8x8 cells (including zero-CBF CUs) and luma TU top/left edge bits on 4x4 grid with interior 8-grid eligibility. All vertical edges then horizontal, mono/420 8/10-bit, reuse existing thresholds and kernels, PPS chroma offsets and slice disable/beta/tc flags, bounded geometry multiple of8, plane/map validation and per-component counts. No separate syntax traversal or reference sample input. 68th CTest covers 8 synthetic 32x32 direction/depth/chroma combinations, disabled identity, changed samples and6 invalid inputs. Independent FFmpeg7.1.1 test-only opt-in SAO suppression after syntax parsing and uncropped frame sample dump, full coded planes48 items/1356800 exact samples/24 deferred mandatory,3 comparator negatives, source hashes unchanged. Existing trace/reference behavior unchanged unless opt-in env set; all prior gates retained. Real filter change counters and QP diversity need review after CI; current corpus may have very low QPs, not a substitute for expanded real filtered-picture coverage. No local full build or verified new results, no SAO/RGB/production HEIF dispatch. Next SAO after real parity and adequate coverage, otherwise repair or expand filter corpus. Reference https://ffmpeg.org/doxygen/7.1/hevc_2filter_8c_source.html. Main0.0.3 unchanged; stable0.0.4 after full P3.2.


## P3.2c.12b.2c — Active lossy picture deblock qualification (CI pending)

P3.2c.12b.2b CI PASS [#143 / 48705543499](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48705543499), qualified limited-scope revision 81f0d702db824e460b027edd685125dd12016a65334d45fb7ead3774c7ed9702. Windows/Linux68/68;10240 bounded analytic samples,6 invalid rejected,48/48 real items/1356800 exact samples,24 deferred. **Coverage gap: real deblock statistics Y/Cb/Cr all [0,0,0] (vertical,horizontal,changed writes), no disabled headers.** Synthetic filter active, real corpus comparison identity only; no claim of active real-picture qualification. 550212 thresholds and6144 DSP vectors exact,TIFF3412 exact+237 malformed,GUI30/30,PE AMD64 0.0.3 894464 bytes six imports. Optional Pillow JPEG and original-window comparison SKIP. [EXE](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48705543499/artifacts/16483795694) · [Deblock report](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/48705543499/artifacts/16483362725).

P3.2c.12b.2c — Active lossy HEVC Deblocking qualification (CI pending). Separate 24 independently encoded libheif/x265 HEIC (64x64 and128x96,8/10-bit,requested CQP22/32/42,two gentle discontinuity/texture patterns,no alpha), original48-file corpus preserved. Explicit test-only x265 parameter setup must succeed, no silent fallback. Independent FFmpeg7.1.1 SAO-suppressed output compared exactly against native full coded planes; actual QP from CPVD trace, reconstruct independent pre-filter planes from CPVP/CPVT and count samples changed by reference. Mandatory24/24,zero deferred/disabled/mismatches,at least6 actively changed items, all three components changed at both depths, both orientations used, distinct actual QP values and requested QP coverage; report actual DST4 blocks (not yet a mandatory real DST gate). All prior68 CTests and regressions retained. No production code or runtime dependencies changed. If encoder settings, coverage or decoder parity fail, diagnose actual logs and fix rather than weakening gates. No local full build or new measured result yet. After genuine active real-picture PASS proceed P3.2c.12c SAO; expanded varying-QP/DST corpus still required before final P3.2 if not already covered. Main0.0.3 unchanged; stable0.0.4 after full P3.2.
