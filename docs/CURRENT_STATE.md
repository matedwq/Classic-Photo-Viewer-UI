# Classic Photo Viewer UI — CURRENT STATE

Updated 2026-12-13. Active development branch: P3.3_native_avif. Stable release: 0.0.4. Target: 0.0.5 after P3.3 qualification. Main and existing releases must not be changed by development.

## Verified baseline
- Stable release [0.0.4](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.4), published run 49009096882, exact EXE 1400320 bytes, SHA256 54c2ee58bf5ac0e610b4d207f9be2401635c1e8e4a693de8bc8ba0e2e3fcb3e2.
- Self-contained development regression [49010120928](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49010120928) SUCCESS on 1900b5dfe5a7ca7e8ba05944051aeabbe662d6982ea9d4e693a3da705e7cbd5e. Linux 81/81, Windows 82/82; frozen graphics blob identity 2/2, standalone 119/119, WIC 119/119 (554972 pixels), toolbar frames 64/64, composed states 56/56, icon byte-exact, PE32+ AMD64 with six OS imports, inspection GUI PASS. EXE size unchanged; HEIF large same-run A/B PASS on both platforms.
- Branch based on latest development head 97a78e98729cead64935c2582be655e4dda9b7c7bcefbbe9f3b45f4231cee059, including subsequent documentation updates. No Main modification; observed Main at start of this task fc69837f45ff6301ea5ab800d1b1d4b1d10661719cc105aa777eccf76b38cd86 (different from original release root; existing change predates this task). Stable release and tag unchanged.
- Previous development history retained by new branch ancestry. Redundant old branch references may be removed only after exact ref checks; archive old clean candidate under a separate archival ref if needed. Do not delete or alter Main or release tags.

## P3.3a1 — TESTING
Added native bounded AV1 low-overhead OBU framing (src/av1_obu.hpp/.cpp, tests/av1_obu_tests.cpp) and registered CTest. Strict size-bearing OBU mode, header/extension bits, bounded LEB128 with uint32 range, borrowed input offsets, payload bounds, 256 MiB and 65536 OBU limits. Unknown type values are indexed without payload interpretation. The parser accepts an empty list; context-specific required headers/frames will be enforced later. Strict malformed header rejection is an implementation policy. No production AVIF dispatch, sequence parsing or raster decode yet. Test status pending; expected previous tests plus one new CTest. No UI, codec behavior, graphics, version or external dependencies changed. Next P3.3a2 after PASS: AVIF container/item config and real reference corpus. See PROJECT_PLAN.md.

## Existing constraints
Native C++ only, no external production codec/asset dependency; exact approved compressed graphics arrays retained with recorded provenance. Read-only viewer, checksums on request, preserve all supported formats. No legacy OS or physical multi-monitor qualification claim. Historical records remain in Git and docs/HISTORY.md. Development and test artifacts stay outside clean release tree.

## Branch maintenance
One-time guarded maintenance workflow retires P1_native_ui_bmp (history reachable from P3.3_native_avif) and both duplicate old candidate/backup branch refs after preserving their exact commit under archive/0.0.4-before-self-contained. It checks open PRs, exact SHA values, new branch ancestry and preserves Main and 0.0.4 release tag. Execution pending at commit creation. New P3.3a1 CI: [49013897040](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49013897040).
