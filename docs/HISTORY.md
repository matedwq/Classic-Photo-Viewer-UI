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
