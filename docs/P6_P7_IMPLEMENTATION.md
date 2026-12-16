# P6 / P7 — native installation, updates and Windows thumbnails

## 0.0.5.2 Stable — 2026-12-16

[Release](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.5.2) · [Clean source](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/c691da04f1f27e3a930d0a6c0b276fb14d7b81538f58ba40fc52f07963bc348b) · [Full checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49763252515) · [Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49778339114)

P7 is complete. The release tag and main point to the same verified set of
303 production files. Setup requires administrator approval, installs for all
users and offers a folder choice followed by one scrollable list of 15 file
extensions. Windows Settings handles each user's final choice. Explorer
thumbnails are optional. The standalone viewer remains one executable.
**No updates available.** appears under **Check for updates**.

Next is 0.0.5.3, covering Windows scaling and high-resolution artwork.

[Final candidate](https://github.com/matedwq/Classic-Photo-Viewer-UI/tree/74823928d88dafeaef105e4a52518e78fdafe951df1184cba2b5002e12c16fec) includes the separate
hash-checked temporary copy of Setup for administrator approval. The original
user's private download remains private. [Machine installation](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49763252540)
checked its permissions, removal, migration and photo reopening. The earlier
run 49762789745 was superseded after that change.

FULL passed 139 Linux and 142 Windows tests, 54 instrumented AV1/AVIF tests,
five Linux thumbnail tests repeated with sanitizers, and six Windows
thumbnail tests. All four protected cache requests matched native pixels both
cold and cached. The installer report recorded 14 graceful closes and zero
forced closes. Linux lacked the optional JPEG system libjpeg development
library and Pillow at the JPEG gate. Windows passed 12/12 WIC JPEG tests,
including 1×19, plus all progressive, multiscan, extended and large-image
WIC sets. The historical Pillow difference below remains documented.
The Windows host was Windows Server 2022. Manual client Settings and
cross-account UAC interaction on Windows 10/11 were not exercised.

## P7 release candidate history


[Focused run 49760944494](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49760944494)
passed on Linux and Windows for
`9717d8991fa32e4be0c62973baa09bee8b0319eddd651bf000006047326421c0`.
The installer passed 34 isolated scenarios and 2,882 checks in addition
to the machine installation and P6 migration test. The Update probe passed
4,368 checks. The thumbnail tests passed 73 COM checks, 55 accepted and
31 rejected inputs, six source-protection probes and the four-way Shell
cache test. [Repeated cache measurements](../tests/thumbnail_contract.md#parallel-shell-cache-regression)
cover three independent hosted VMs. The final Setup handoff refinement is recorded above.

## P6 published, P7 integration started — 2026-12-16

[0.0.5.1 Stable](https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/tag/0.0.5.1)
uses clean commit `dc1ba107621070ae324f69cc9293665c637c8d78420596e7b22c50ff3f07cfcc`.
[Full qualification](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49730236395)
passed 139 Linux and 142 Windows tests plus 54 instrumented tests.
[Publication](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49741903200)
verified all 290 source files, Setup, portable EXE, source ZIP and checksums.
The P7 branch uses [both release binaries](../tests/p6_release_baseline.json)
as the upgrade baseline and carries forward P6 deferred update cleanup.

JPEG note. The Linux runner lacked optional Pillow and libjpeg development
files. Windows WIC passed 12/12. Local Pillow 13.0.0 with libjpeg-turbo 3.2.0
passed 11/12 in verify_jpeg_pillow.py. The 1x19 4:2:0 sample exceeded the
mean threshold (1.7544 vs 1.4, maximum 4). The five JPEG implementation
files match 0.0.5. Pillow repeated chroma across row pairs at this width.
Reconstructing centered chroma from the independently decoded YCbCr samples
gave maximum 1 and mean 0.1053. Keep this differential visible and the
original thresholds unchanged.

## P7 focused evidence and Update correction — 2026-12-16

[Windows and Linux checks](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49744969471)
verified both wizard pages, one-column selection, Back and Cancel. All 34
isolated installer scenarios (2,880 assertions) passed with the published
0.0.5.1 binaries. Direct Windows thumbnail probes passed 86 input cases and
six read-only/ACL+ADS tests. The overall run failed in the Shell cache test.
In session 0 the per-user registration was present under HKCU but absent
from the merged Classes view. All four requests failed at extraction
(0x8004B200), handler lookup returned 0x80070483, and the isolated provider
was never observed. Keep this gate open through the all-users transition.

On a successful check with no newer stable version, display
**No updates available.** directly below **Check for updates**. Consume
the worker result before rendering. A fresh check clears the line. Do not
display a modal notification for completion. Test both equal and older
release tags across repeated timer ticks, with no download or viewer close.

## Owner decision — 2026-12-16

The owner approved the revised Update design and the sequence below, then
instructed implementation of 0.0.5.1 followed by 0.0.5.2. No further design
confirmation is required for that approved behavior. Version 0.0.5.3 is a
separate later milestone for Windows 10/11 scaling, 4K/8K/16K graphics quality
and assessment of vector artwork/application icons. Existing artwork and
viewer scaling remain the baseline during P6/P7.

Original P6 baseline: 0.0.5, commit
fb94059ace41efa36de1468ed0bbb5b877b7d623d4b1c65ef6bf4f1b45f47ee3.
Development starts from
ce72e6afd6c223befcee3c2236ca4bebeda349033c1e2959b891adcbe25aaa29
on `P6_P7_native_integration`. Previous stable releases, tags and artifacts
remain intact. Implementations and tests below are work in progress until
their actual qualification evidence is recorded.

## 0.0.5.1 — P6

### Approved Update dialog

Menu order: **File / View / Update / About**. Update is a direct action, like
About. Native Win32 modal dialog, Segoe UI 9 pt, width 285 DLU matching About,
height 205 DLU (About is 183 DLU). Preserve the existing application icon.
The header shows the actual program version and architecture.

The repository address is exactly
`https://github.com/matedwq/Classic-Photo-Viewer-UI`. Render it in bold dark
blue, directly on the system dialog background, with no white edit field,
border or underline. It remains selectable/read-only; clicking it never
opens a browser. Copy on its right copies the complete address. No initial
text selection. Check for updates performs an explicit network request.

| State | Indicator between new version and action | Action |
| --- | --- | --- |
| Update available | Empty reserved position | Download&Install, enabled |
| Downloading | Animated circular spinner | Download&Install, disabled gray text |
| Verified download ready | Static green circled check | Reload, enabled |

Keep every element and the dialog size stationary across states. The header
continues showing the running version until restart. A ready check means
the downloaded package is ready, not that it has already been installed.
Reload starts the updater, waits for its readiness acknowledgment, then
closes the viewer. The updater applies the package and reopens the same
photograph; if no photograph was open, it opens the empty viewer. Closing
the Update dialog or a network error must not start installation.

### Native package and registration

- Preserve independent `ClassicPhotoViewer.exe`. Distribute the separate
  native C++23/static-CRT `ClassicPhotoViewerSetup.exe` containing the exact
  viewer payload, generated by a native build tool.
- Initial scope is per-user installation under LocalAppData. Register
  capabilities, application ProgIDs, Open With and uninstall metadata using
  one maintained `format_registry.hpp`. Keep protected UserChoice values
  intact and provide Windows' supported default-app selection UI.
- Handle repair, upgrade, uninstall and rollback using explicit ownership.
  Preserve unrelated files, registry values, default choices, source images,
  their permissions and streams. Portable updates must not install or
  register the viewer implicitly.
- The updater uses public releases of this repository only, explicit checks,
  bounded native JSON/network handling, HTTPS, architecture/version checks
  and the release asset SHA-256. No tokens, telemetry, external script host,
  persistent service, external codec or background polling.
- Pin the parent process identity, target and downloaded package before
  acknowledging readiness. Apply only after its exit; retain rollback when
  replacement or relaunch fails. Quote file arguments correctly and reopen
  image paths as data, never as commands.

### P6 qualification

Focused intermediate checks cover version parsing, malformed release data,
URL/redirect policy, bounded transfers, cancellation and state transitions;
native Windows dialog geometry/colors/copy behavior; package/PE/hash binding;
installation, ownership, rollback, locked targets, repair, uninstall and
the restart/empty-viewer paths. Capture real dialog states for review.
Run complete existing codec/graphics/GUI/read-only qualification only at
the P6 integration/RC boundary. Publish the exact tested clean-source viewer
and setup together, with their source and checksums.

## 0.0.5.2 — P7

### Two-page setup for all users

Owner decision, 2026-12-16. Planned for 0.0.5.2 alongside Windows thumbnails.
The per-user setup described under P6 applies only to 0.0.5.1. The following
requirements apply to the next installer. The standalone portable EXE remains
independent of installation.

#### 1. Installation folder

- Install for **all users only**. Show the scope as fixed text. Setup must
  obtain administrator privileges before installation. Prompt via UAC when
  needed. Refuse installation without elevation, including in quiet mode.
  Never fall back to a per-user installation. Keep the viewer unelevated.
- Pre-fill an editable destination with `C:\Program Files\ClassicPhotoViewer`
  on a standard system. Resolve the native Program Files known folder on
  systems with a different location. Support typing a path and selecting a
  folder with **Browse…**.
- **Next** validates the destination and opens File associations. **Cancel**
  closes Setup. Browsing, validation and navigation do not install anything.

#### 2. File associations

- Show **one vertical column**, one checkbox per extension, in the order of
  [registered_formats](../src/format_registry.hpp). Show the extension and
  format name on the same row. Keep `.jpg` and `.jpeg` independently
  selectable. Check every extension on first entry during a fresh install.
  If necessary, scroll the list vertically. Never wrap it into more columns.
  Keep the bulk actions and bottom navigation visible outside the list.
- **Select all** and **Clear all** change the entire extension list, including
  off-screen rows. Both allow further individual changes. An empty selection
  is valid and installs the viewer without registering any file types.
- Keep the bottom buttons in this order, from left to right —
  **Back**, **Install**, **Cancel**. Back preserves the destination and
  selections across subsequent visits. Cancel leaves the machine unchanged.
  Install applies the chosen destination and only the selected associations.
- Keep optional Explorer thumbnail consent independent of these checkboxes.
  The two bulk actions only affect file associations.

#### Windows defaults and maintenance

Register only the selected types in machine-wide application capabilities
and Open With entries. Explain on page 2 that Windows controls the final
choice of default app. Elevation is required for the machine installation
and does not grant authority over individual user defaults.

After interactive installation, help the initiating user finish in Windows.

1. Check the effective default for each selected extension in the original
   user's context with `QueryCurrentDefault` and `AL_EFFECTIVE`. Distinguish
   a failed query from a confirmed match. Skip Settings for an empty selection
   or when all selected extensions already open with the viewer.
2. For outstanding choices, launch the viewer's Default apps page via
   `ms-settings:defaultapps?registeredAppMachine=` plus the URI-escaped
   registered application name on supported Windows 11 systems. Use
   `ms-settings:defaultapps` on Windows 10 or when deep linking is unavailable.
   Keep Settings in the initiating user's session even when UAC uses a
   different administrator account. If the original user cannot be identified,
   provide instructions instead of changing or inspecting the wrong account.
3. On return, recheck the effective choices and report the outstanding
   extensions. Closing Settings leaves the viewer installed. Never report
   unverified defaults as applied, write UserChoice, or repeatedly reopen
   Settings. Silent installs do not open Settings.

**Optional managed deployment proposal.** A separate export could generate
association XML from the selected extensions and the actual registered
ProgIDs for an administrator to review and integrate into GPO or MDM.
Keep this outside the normal installer flow. Installation must never replace
existing policy or import system defaults implicitly. See Microsoft's
[ApplicationDefaults policy](https://learn.microsoft.com/windows/client-management/mdm/policy-csp-applicationdefaults).

Keep the chosen folder and extension set across updates and repairs. Use the
same machine scope for quiet installation, repair, updates and removal.
Validate the destination again before elevated writes. Avoid installing
privileged binaries in a location writable by standard users. On transition
from 0.0.5.1, preserve the previous installation until the new installation
succeeds. Keep unrelated files, other users' settings and third-party
registrations intact. Portable updates stay portable.

#### Acceptance checks for 0.0.5.2

| Scenario | Expected result |
| --- | --- |
| Fresh setup on Windows 10 and 11 | Fixed all-users scope, default path, editable field and working folder picker |
| Custom path with spaces and Unicode, Back then Next | Path and individual checkbox states survive navigation |
| First visit, Clear all, Select all, subset | Single column at all scales, one row per registered extension, all checked initially, exact selection applied, thumbnail consent unaffected |
| Short window or high DPI | Last extension reachable by vertical scrolling and keyboard, both action groups remain visible |
| All selected defaults already match, partial match, Settings dismissed, query failure | Skip redundant launch, report only verified matches, preserve outstanding choices and do not prompt in a loop |
| Empty selection | Install succeeds with no extension registrations and no default-app prompt |
| Cancel on either page, decline UAC or run quiet setup without elevation | No installation, registration or per-user fallback |
| Two accounts, including elevation with different credentials | Both accounts can launch the viewer. Settings opens for the initiating user when needed. Existing defaults remain intact until that user changes them |
| Upgrade from P6, repair, update, rollback, removal | Check destination, ownership, selections, preserved files and recovery after failure |

Capture both pages on Windows and verify the actual registrations separately
from user-confirmed defaults. See Microsoft's [app defaults platform](https://learn.microsoft.com/windows/apps/develop/windows-integration/default-apps-platform)
and [Default Apps settings](https://learn.microsoft.com/windows/apps/develop/launch/launch-default-apps-settings).

### Windows thumbnails

Implement and qualify the separate first-party native
`ClassicPhotoThumbnail.dll`, sharing the maintained native codec sources.
The portable viewer continues to work alone. The setup embeds the matching
DLL only when that component is implemented and qualified.

Use IInitializeWithStream, IThumbnailProvider, IUnknown and IClassFactory;
export DllGetClassObject and DllCanUnloadNow. Preserve documented isolated
Shell hosting and the Windows thumbnail cache. No in-process Explorer opt-in,
project background service, external codec or WIC decoding fallback.

Validate bounded streams and geometry, aspect ratio, orientation, alpha and
HBITMAP ownership. Bound memory, input, work and concurrent decoding. Prefer
validated embedded/reduced paths when available; document the exact fallback
and limits rather than implying unimplemented fast paths. Register only
independently qualified formats, with explicit thumbnail-component consent.
Preserve other handlers and restore owned changes on uninstall/rollback.

P7 qualification includes native raster/reference tests, corrupt/oversized
inputs, COM ABI and lifetime, concurrent requests, actual Windows isolated
hosting/cache, registration coexistence, installer upgrade/uninstall and
portable-viewer regression. Freeze numeric budgets from measured evidence.
Finish with a separate full P7 RC boundary and release identities.

## Test cadence and completion

Intermediate commits use focused installer/updater/thumbnail checks. The
existing whole-program workflow runs on this branch only at explicit
`[full qualification]` commits or a manual request. A full gate is required
before each stable release; skipped checks are not PASS. Any failure retains
its actual history. A release closes only after its exact source, binaries,
published assets and Main/tag identity have been verified.

P6 is published. P7 is in progress. The extension selector uses a single
scrolling list. The installer persists the subset through owned registry
records and checks the full expected registration on load. Tests cover
back navigation, cancel, separate JPG/JPEG choices and changes to the subset
without changing thumbnail consent. The all-users destination, UAC handoff
and effective default-app checks are implemented. Setup leaves the initiating
process in charge of the per-user migration and Settings checks. A separate
elevated transaction handles installation. On an installed update the worker
prepares the change before viewer shutdown and waits for the coordinator's
confirmation after relaunch. Portable updates keep the portable location.
Silent installs require existing administrator privileges.

The Windows machine tests use disposable GitHub-hosted Windows Server 2022
VMs. They install the published per-user P6 package, run a real staged
Reload of a photo, verify the all-users files and HKLM registration, exercise
custom Unicode paths, optional components and exact subsets, and verify repair
and uninstall. Shell testing uses a temporary extension and a separate fresh
COM registration to avoid stealing an existing handler. Interactive approval
with different credentials and client Settings UI on Windows 10/11 remain
distinct desktop checks. The owner authorized Stable publication on successful
full qualification on 2026-12-16. Version 0.0.5.3 is planned.

## P6 focused qualification ledger

- First integration candidate: `b0ca9ea455c9a4cf4b948ccab0c1810bdf70a12a4bb6206118b1e8392e736fc3`.
- Focused run [49715265489](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49715265489): Linux focused tests PASS; Windows PowerShell syntax and configure PASS. Windows compilation FAILED on installer `canonical`/filesystem argument-dependent lookup and `uint32_t*` versus WinAPI `DWORD*`. Runtime tests did not execute. The failed run is retained.
- The follow-up fixes those compiler errors and covers verified staging cleanup, parent/process lifetime, Reload caption during readiness, and successful window creation independently of photo decode duration. These changes still require the next Windows focused run.
- Local follow-up portable checks: installer protocol/PE/journal 185 checks, update core 91, transfer 51, shared 15-extension registry; four CTest targets PASS. This is not a Windows or stable-release claim.
- Second focused candidate: `3c592c8048a8d5ba1ff41ed587cb37bf9cdefa9852561bfec26f6bd533504a2f`, run [49716469218](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49716469218). Linux PASS; Windows configure and compilation PASS. Four of six Windows CTest targets passed. Installer runtime rejected equivalent short/long directory spellings; the UI probe produced four completely black captures and then failed its animation comparison, with the original assertion hidden by the outer dialog assertion. Remaining Windows workflow gates were skipped, not passed.
- The next focused candidate normalizes equivalent Windows path spellings while retaining handle-based directory/reparse checks, flushes native GDI rendering before reading capture pixels, rejects blank captures explicitly, and preserves the first UI assertion. Actual Windows validation remains required. The explicit HTTPS smoke check also verifies the unchanged published 0.0.5 portable asset through the production CDN transport without executing it.
- Third focused candidate: `a690b3faca53528c63ec12761351044115c2a21bb401a22f71761480ff39a707`, run [49717706710](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49717706710). Linux, Windows syntax and compilation PASS. Fifteen installer runtime scenarios passed, including installation/repair/uninstall, rollback, crash recovery, existing-option preservation and parent/readiness binding. The portable update then failed to observe the relaunched viewer window and entered its rollback path; its fallback reopen was also not observed. The UI probe explicitly rejected a black PrintWindow capture even after GDI synchronization. Its recorded client geometry, Segoe UI font and bold URL font matched the native dialog contract. Both failed tests remain failed; later workflow gates were skipped.
- Subsequent focused runs collect independent PE, HTTPS, embedded-payload and existing-viewer diagnostics whenever the build succeeded, even if another focused test fails. Every test still must pass before qualification or publication.
- Fourth focused candidate: `0bb3b43fd19fae1a343e9252a3a6efe9fa6ef42cdf83ffa9ce0c13b5d058d20f`, run [49719151215](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49719151215). Linux, Windows build, exact viewer/Setup PE identity, embedded payload, real GitHub metadata/CDN download and existing viewer GUI checks PASS. Native installer still could not discover the initial parent's visible window; its stricter WM_CLOSE check now failed explicitly before the update could be counted as successful. Update captures now contained the native gray client background, but no children, and the spinner test failed. All four captures were byte-identical. The next diagnostic distinguishes a window's own visibility style from inherited desktop visibility and compares original/renamed/version-fixture viewer launches without an update transaction.
- Fifth focused candidate: `9c643cd211fa7fc26ccb45fd53e6b81e4f20bd6a099c143ade9b5c93471ba745`, run [49720939070](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49720939070). Original, byte-identical and numeric-version viewer launches all created the expected unowned native window on their exact primary thread, with their own `WS_VISIBLE` set. The runner was positively identified as session 0 on `Service-0x0-3e4$`, with `WSF_VISIBLE` absent and the desktop's own visibility bit cleared. Inherited `IsWindowVisible` therefore rejected every otherwise ready window. This evidence motivates a narrowly scoped noninteractive-station readiness policy; interactive station visibility and intentionally hidden-window rejection remain required. The Update probe's real native control rendering now passed its spinner and green-check pixel checks and produced all six state captures. It subsequently failed the staging-cleanup assertion; that failure is retained and must be resolved before the stage boundary. Linux, Windows compilation, PE, embedded payload, HTTPS/CDN and existing viewer diagnostics passed again.
- Sixth focused candidate: `107288e54ad52dd66599b2c169dd4cfca3432853198c15160ed43769d441110d`, run [49722462488](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49722462488). The explicit hidden-window rejection, normal window identity/close, parent binding, readiness cancellation, portable same-photo update, actual launch-failure rollback/reopen, and installed blank-viewer update all PASS. The production staged Setup also applied the exact update and reopened its photo, then failed the strict staging-removal assertion. Its current-directory lock is being corrected; self-uninstall remains unexecuted in this failed run. The Update probe now distinguishes each cleanup boundary: happy Reload, metadata retry and metadata cancellation restored the original staging set; download cancellation left one new directory containing a zero-byte Setup file. Worker-idle publication now follows release of the worker's job ownership, but that alone did not resolve this remaining cleanup failure. Both failed tests remain failed. Independent Linux, build, PE, payload, HTTPS and existing viewer gates passed.
- Seventh focused candidate: `3cd7ecce799bb862caec5690c29141f191f4dbbff6fb4052a97d758eb70b5003`, run [49724024902](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49724024902). The same 21 installer scenarios passed. Cleanup successfully reached the native self-unlink operation after leaving the verified temporary working directory, but Windows returned error 5 (`ERROR_ACCESS_DENIED`) for `FileDispositionInfoEx` with DELETE and POSIX semantics on the running Setup image. The current-directory correction is necessary but insufficient on this host. A separate isolated native probe will measure documented pre-armed deletion semantics before choosing a deferred-cleanup policy. The cancellation trace proved that its output handle closed, but the partial staging object's destructor never ran before worker idle: no file-deletion call was made. The follow-up places that object under explicit Job ownership before I/O and releases a failed/cancelled download before completion; it does not claim a compiler defect. These are still failed qualification tests, not a stable-release PASS.

- Eighth focused candidate: `5d4ce95fcf016d79c42e3f4c221a21b8048fe7c7b274d451e011d0e9b55fc540`, run [49726575361](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49726575361). Linux and all independent Windows gates passed. Native Update passed all lifecycle, visual-state and strict staging-set checks; cancelled and rejected downloads now destroy their exact staging owner before worker idle, with no remaining owner. The only failed CTest is still the production installer staging-removal assertion. The isolated native cleanup experiment completed all six controlled cases and cleaned its sandbox by verified parent deletion. Ordinary delete-on-close, delete/POSIX/on-close and both directory pre-arm variants launched normally but left the mapped EXE and directory present after child exit; on-close without delete-on-close was rejected with error 50. No automatic mechanism succeeded on this host. Updates will therefore hand bounded, identity-checked cleanup to the newly opened viewer after the exact Setup process exits. Uninstall must remove installed owned files and registration; any OS-retained temporary worker must be recorded honestly, not counted as erased. This run remains failed overall and is not the P6 stage boundary.

- Ninth focused candidate: `f956a0477a6e4fefbcef282a9c00a64e8dd745138b834e4f4f006ee8218a6b1e`, run [49729063928](https://github.com/matedwq/Classic-Photo-Viewer-UI/actions/runs/49729063928): complete focused PASS on Linux and Windows. All 24 native installer cases / 427 stdout checks and 4,115 Update dialog checks passed. The actual staged Setup applies the exact new binary, reopens the same photo, commits the private handoff, exits, and the new viewer removes the exact Setup, marker and empty staging directory. The unbound-parent negative preserves both files. All 12 viewer closes were graceful; forced cleanup closes were zero. Self-uninstall removed installed owned files and registration, exited, and honestly reported the exact retained temporary fixture before the qualification parent cleaned it. Native PE identities, embedded payload, real HTTPS/CDN transfer and existing viewer UI gates also passed. The JSON check counters precede their final report-write assertion, hence 426/4,114 in reports and 427/4,115 in stdout. This closes focused P6 and starts one FULL stage-boundary qualification on unchanged production source; stable publication still requires that FULL result.
