# Veyra Engine — Progress Tracker

**Last updated:** 2026-12-20  
**Updated by:** Veyra development

This tracker separates implementation, automated verification, and owner-side manual acceptance. A green build is not treated as a visual or end-to-end GUI test.

## Overall status

| Area | Current state |
|---|---|
| Shared engine layout | **Verified** — editor and runtime are separate subprojects under `engine/` |
| Editor | Qt 6 editor; Windows Editor Build passes; prior manual editor smoke test passed |
| Scene authoring | Rectangle, circle, triangle, and imported sprite authoring verified |
| Direct manipulation | Eight selection handles for move/resize implemented (2026-11-28); owner visual acceptance still required |
| Scene persistence | Versioned `.vscene` v1 loader/save validation in place |
| Runtime base | Qt-free SDL3 runtime; owner confirmed window open and Escape/window-close exit on 2026-11-09 |
| CPU scene geometry | Rectangle/circle/triangle mesh generation implemented; Windows Runtime Build #20 passed |
| bgfx renderer | Implemented and corrected (2026-11-20); Windows Runtime/Installer builds passed; **owner visual acceptance still pending** |
| Editor Run/Stop | F5 / Shift+F5, QProcess launch, owned-process stop, output dock implemented; Windows Editor Build passed; **owner manual acceptance still pending** |
| Branding | Canonical Veyra icon (SVG → ICO) integrated into editor and installer workflows (2026-11-28) |
| Installer | Inno Setup per-user prototype; silent install/uninstall and external-data preservation CI passed; updater included; owner clean-machine GUI acceptance still pending |
| Updater | Local manifest verifier (Ed25519, SHA-256), signed-inventory ZIP extraction to a fresh staging folder, and read-only installation-root inspection (`inspect-install`) implemented on main; current Windows Updater CI pending; **installation apply/transaction journal/rollback not implemented** |
| Release/update service | Not complete — no remote downloader, transactional apply helper, rollback, release endpoint, or production release key |
| Website About section | Implemented; website CI passed and Vercel previously reported READY; live click-through remains owner-side |

## Phase 2 work completed or implemented

- [x] Record Phase 2 execution plan and six checkpoints.
- [x] Move editor/runtime into shared `engine/` with independent CMake targets.
- [x] Owner manually launches packaged SDL runtime window (2026-11-09); blank was expected before renderer.
- [x] Add renderer-independent geometry module and tests.
- [x] Pass Windows Runtime Build #20: [run 42655582427](https://github.com/shonibareakanni009-ctrl/veyra-engine/actions/runs/42655582427) (geometry CMake/test checkpoint).
- [x] Add bgfx integration, shader inputs and SDL3 Win32 HWND renderer implementation; corrected API mismatches; Windows runtime and installer builds passed on 2026-11-20; owner visual acceptance pending.
- [x] Add Editor Run/Stop actions and output capture; Windows Editor Build passed: [run 42657773169](https://github.com/shonibareakanni009-ctrl/veyra-engine/actions/runs/42657773169).
- [x] Add Windows updater project, strict local manifest validation, Ed25519 verification, SHA-256 package verification, and local verified staging.
- [x] Updater security CI passed after the stack-buffer fix and debug-output cleanup: [run 42659055214](https://github.com/shonibareakanni009-ctrl/veyra-engine/actions/runs/42659055214). The separate updater package including third-party license notices passed: [run 42659501624](https://github.com/shonibareakanni009-ctrl/veyra-engine/actions/runs/42659501624).
- [x] Include updater in installer staging and add post-install file/CLI checks; latest installer run passed.
- [x] Add and push the Phase 2 Completion Sprint plan: [PHASE_2_COMPLETION_SPRINT.md](PHASE_2_COMPLETION_SPRINT.md).
- [x] Editor direct-manipulation handles and Inspector dock relocation (2026-11-28).
- [x] Veyra application icon integration for editor and installer (2026-11-28).
- [x] Offline updater apply-engine plan and Phase 1 foundation kickoff (2026-12-02).

## Phase 2 acceptance still open

| Checkpoint | Remaining evidence |
|---|---|
| Runtime renderer | Windows Runtime Build passed (run 44698749487); owner must run packaged sample and confirm all three shapes render, resize, Escape and close |
| Editor Run/Stop | Owner must manually save a scene, run it from editor, see runtime window, then stop it from editor |
| Editor direct manipulation | Owner must verify move, all eight resize handles, Inspector live values, and top Inspector placement |
| Installer | Windows Installer Build has passed silent install/uninstall smoke tests; owner still needs clean-machine GUI install, repair/upgrade and launch checks |
| Updater | Local verifier/stager exists; Phase 1 apply foundation started; ZIP extract, transactional install, and rollback are not implemented; remote download and production update endpoint are not implemented |
| Release trust | No private release signing key, trusted production public key provisioning, key rotation, or protected release signing process. Release signing was deferred by the project owner |
| End-to-end | Install → edit/save → Run/Stop → update/rollback → uninstall/reinstall sequence not yet passed |
| Website | Live About navigation click-through still pending |

## Verified historical results

- Shared engine refactor: [Windows Editor Build](https://github.com/shonibareakanni009-ctrl/veyra-engine/actions/runs/41685837063) and [Windows Runtime Build](https://github.com/shonibareakanni009-ctrl/veyra-engine/actions/runs/41685729965).
- Installer prototype baseline: [Windows Installer Build](https://github.com/shonibareakanni009-ctrl/veyra-engine/actions/runs/41686760636); silent install/uninstall and outside-user-data marker preservation passed.
- Website About section build: [run 41685592982](https://github.com/shonibareakanni009-ctrl/veyra-engine/actions/runs/41685592982). The production deployment was previously reported READY; no live click-through evidence is recorded here.
- Manual editor smoke test passed on 2026-11-03.
- Manual runtime launch passed on 2026-11-09: window opened (blank before renderer), and both Escape and the window close button exited cleanly.
- Geometry CI passed in Runtime Build #20.
- Editor Run/Stop Windows compile/tests passed in run 42657773169.
- Updater local security tests and packaging passed in runs 42659055214 and 42659501624.
- Renderer correction CI passed: [Windows Runtime Build](https://github.com/shonibareakanni009-ctrl/veyra-engine/actions/runs/44698749487) and [Windows Installer Build](https://github.com/shonibareakanni009-ctrl/veyra-engine/actions/runs/44698749510).

## Not implemented / outside current Phase 2 scope

- Offline updater ZIP extract, transactional apply, and rollback (Phase 1 apply engine in progress; not complete).
- Production updater HTTP download, release hosting, and key rotation.
- Sprite texture rendering in the native runtime.
- Project creation/opening/settings, export pipeline, physics, animation, audio, particles, scripting and Lua.
- Linux, Android and engine-produced Web targets.

**Phase 2 is not marked complete yet.** The remaining gates are explicitly listed above; code being present does not substitute for a required CI or manual acceptance result.

---

## 2026-11-20 renderer correction update

- Investigated failing renderer Windows builds and extracted the exact MSVC diagnostics. The errors were API mismatches against the pinned bgfx submodule: `PlatformData::nwh` and `Init::resolution` do not exist in this revision, `bgfx::reset` has a flags + optional `SwapChain*` signature, and the scene vertex member is `rgba`.
- Verified the exact upstream header from bgfx submodule commit `7346c3e731bd65f35c7e6a99819840e554f5b748` (bgfx.cmake remains pinned at `eb88f6be55ae223966698c802542c24b0d93fd25`).
- Corrected `engine/runtime/src/runtime_renderer.cpp` to initialize and resize through `bgfx::Init::swapChain` / `bgfx::reset(flags, &swapChain)` and to upload `GeometryVertex::rgba`.
- Code commit: `4d4c3ea47cca7825b2a468e4d2745755aa411e30`.
- Documentation plan and implementation record commits: `6422e638dd973a18c40f4f196ece37f6a6fea012`, `14ae0caf45a151eb52563a7980cc1ba4d76d65ce`.
- Corrected CI passed: [Windows Runtime Build](https://github.com/shonibareakanni009-ctrl/veyra-engine/actions/runs/44698749487) and [Windows Installer Build](https://github.com/shonibareakanni009-ctrl/veyra-engine/actions/runs/44698749510).
- Artifacts are available: runtime package `veyra-runtime-windows-x64` (2,449,011 bytes) and installer `veyra-engine-installer-windows-x64` (41,949,148 bytes).
- Editor Run/Stop implementation is present in `engine/editor/src/editor_main_window.cpp`; owner-side F5/Shift+F5 acceptance remains open.
- The local updater remains a verifier/stager prototype, not a production remote updater. Code signing was deferred by the project owner; no production release signing key or endpoint is configured.

## 2026-11-28 editor direct manipulation update

- Added eight screen-space selection handles around the selected object's transformed bounds in the editor viewport.
- Dragging inside an object continues to move it; dragging an edge/corner handle changes the authored width/height, clamps dimensions to at least 10 world units, and shifts the object center so the opposite edge remains anchored.
- Resize pointer deltas are evaluated against the initial object transform so rotated and non-uniformly scaled objects do not drift as the object is resized.
- Added resize/move cursor feedback and updated the viewport hint text.
- Moved the Inspector dock from the right side to the top dock area below the menu/toolbar region. Its transform controls now use a compact horizontal arrangement; the dock remains movable and floatable.
- Plan: [EDITOR_DIRECT_MANIPULATION_PLAN.md](EDITOR_DIRECT_MANIPULATION_PLAN.md).
- Implementation commits: `fef04fb77ff9789d970bf6e0ecb26a942b72ec18`, `bb373c456249275e2f14f376a197c83c17cf8fd6`, `c79692c659b21cc99881faf356093483838edc26`, `9ea690e9e461c41f39e60ce34289ab94de936d54`, `da6900f216b2a7019329e0b525688e83a916bde7`.
- Windows Editor Build: [run 46136904061](https://github.com/shonibareakanni009-ctrl/veyra-engine/actions/runs/46136904061) — recorded as queued/in progress at the time of the original entry.
- Windows Installer Build: [run 46136904172](https://github.com/shonibareakanni009-ctrl/veyra-engine/actions/runs/46136904172) — recorded as pending at the time of the original entry.
- Owner-side visual acceptance is still required. Verify move, all eight resize handles, Inspector live values, and the Inspector's top placement in the packaged editor.

## 2026-11-28 offline updater and application icon

- Added the offline updater and icon implementation plan: [OFFLINE_UPDATER_AND_ICON_PLAN.md](OFFLINE_UPDATER_AND_ICON_PLAN.md).
- Added the canonical Veyra vector icon: [veyra-icon.svg](../assets/branding/veyra-icon.svg). It uses a geometric V mark and orbital detail in indigo/blue/cyan.
- Added a Windows icon-generation script, Qt resource, Windows executable resource template, and Qt application/window icon setup.
- Updated the editor CMake target to embed the generated Windows icon resource and load the SVG icon at runtime.
- Updated Windows Editor and Installer workflows to generate the ICO and pass it to CMake; the installer stages the icon and uses it for the setup executable and editor shortcuts.
- CI runs for the icon integration: [Windows Editor Build](https://github.com/shonibareakanni009-ctrl/veyra-engine/actions/runs/46137493516) and [Windows Installer Build](https://github.com/shonibareakanni009-ctrl/veyra-engine/actions/runs/46137497067) — both were still running when the original progress entry was prepared.
- Offline update application is **not yet implemented**. The existing updater remains a signed-manifest verifier/stager. The next implementation must add the offline bundle format, safe extraction, transactional apply/rollback, and a user-facing updater workflow.
- Before production offline bundles can be accepted, a release signing key pair must be provisioned securely: the private key stays offline/outside GitHub, and only its public key is installed as the updater trust root. Executable Authenticode signing remains deferred; manifest/package authenticity is still required.

## 2026-12-02 offline updater apply-engine kickoff

- Confirmed the existing updater is still a verifier/stager only; it does not extract or apply updates.
- Added and pushed the transactional apply-engine plan before implementation: [OFFLINE_UPDATER_APPLY_IMPLEMENTATION_PLAN.md](OFFLINE_UPDATER_APPLY_IMPLEMENTATION_PLAN.md).
- Defined updater phases: Phase 0 verification foundation (existing), Phase 1 transactional apply engine (starting now), Phase 2 standalone updater experience, Phase 3 installer/editor integration, and Phase 4 release readiness.
- Selected ZIP as the only supported offline payload archive. The implementation will use libarchive 3.8.11 pinned to upstream commit 03036ffa409a2aa1c5bbad35be2202641a040fda; the upstream release tag is maintainer-signature verified. The reader will explicitly enable ZIP only and reject unsupported entry types and unsafe paths.
- Phase 1 acceptance requires a valid bundle to update a temporary Veyra installation, tampered or unsafe bundles to be rejected before modification, and injected apply failures to restore the original files without touching external user data.
- No production private release key will be stored in GitHub. Tests will use ephemeral test-only keys. Authenticode signing remains deferred.

## 2026-12-02 Phase 1 implementation checkpoint 1

- Added the pinned libarchive 3.8.11 dependency for the offline ZIP payload reader; the dependency is pinned to immutable upstream commit 03036ffa409a2aa1c5bbad35be2202641a040fda.
- Introduced manifest schema version 2 with a signed per-file inventory, including normalized destination paths, byte sizes and SHA-256 hashes.
- Added fail-closed inventory validation: payload paths are restricted to `editor/` and `runtime/`, Windows path traversal and alternate-stream syntax are rejected, reserved device names are rejected, duplicate case-insensitive destinations are rejected, and inventory size/count limits are enforced.
- Updated the verifier tests to create schema v2 signed manifests. Actual ZIP inspection/extraction and transactional installation are still outstanding.
- Windows Updater Build #15: [run 46922396195](https://github.com/shonibareakanni009-ctrl/veyra-engine/actions/runs/46922396195) — pending at the time of this entry.
- Windows Installer Build #60: [run 46922395789](https://github.com/shonibareakanni009-ctrl/veyra-engine/actions/runs/46922395789) — pending at the time of this entry.
- No claim of updater apply functionality is made at this checkpoint; this is the manifest/dependency foundation for Phase 1.

## 2026-12-02 documentation refresh

- **Aether** refreshed the overall status summary in this file and the Phase 2 snapshot in `docs/ROADMAP.md` so headers and tables matched verified implementation and open acceptance gates through 2026-12-02.
- No new acceptance results were claimed. Pending CI and owner visual checks remain marked pending.


## 2026-12-02 owner editor/runtime test feedback

- Owner confirmed the current runtime is working, but the detailed primitive-by-primitive renderer checklist has not yet been recorded; the Phase 2 visual acceptance table remains open until those checks are reported.
- Owner reported a viewport resize failure. The initial screenshot showed X=0, Y=0, width=100, height=100; after the resize attempt the Inspector showed X=6480, Y=21, width=10, height=201, with the object no longer visible. Source inspection found that `mousePressEvent` computes the starting local pointer position but does not assign the starting object transform to `m_resizeTransform`; `mouseMoveEvent` then converts the pointer with that default transform. This causes a screen/local coordinate-space mismatch. Fix is tracked in #4.
- Owner requested a more compact Inspector, side docking, and hide/show controls for all editor panels. The current Inspector is a horizontal top dock with unused space; dock visibility actions and a central panel menu need to be added. Tracked in #5.
- Imported sprite files are copied into the scene `Assets/` directory, but deleting a sprite object currently removes only the scene object record. A toggleable Recent Uploads panel and reference-safe asset deletion workflow are requested. Tracked in #6.
- Per-object color editing and scene persistence are not implemented in the current object model. Tracked in #7.
- Runtime sprite texture rendering is intentionally unsupported in the current geometry-only renderer; sprites are skipped and logged. This is a planned later asset-rendering milestone and is now explicitly tracked in #8.

### GitHub follow-up tasks

- #4 [Fix resize-handle coordinate-space mismatch in the 2D viewport](https://github.com/shonibareakanni009-ctrl/veyra-engine/issues/4)
- #5 [Improve editor dock layout and add a View > Panels visibility menu](https://github.com/shonibareakanni009-ctrl/veyra-engine/issues/5)
- #6 [Add a toggleable Recent Uploads panel and safe sprite asset deletion](https://github.com/shonibareakanni009-ctrl/veyra-engine/issues/6)
- #7 [Add per-object color editing and persist colors in scene files](https://github.com/shonibareakanni009-ctrl/veyra-engine/issues/7)
- #8 [Implement native runtime texture rendering for imported sprite objects](https://github.com/shonibareakanni009-ctrl/veyra-engine/issues/8)


## 2026-12-20 — Issue #4 viewport resize correction

- Implemented directly on `main` after committing `docs/ISSUE_4_VIEWPORT_RESIZE_CORRECTION_PLAN.md`.
- Resize gestures now capture the complete starting object transform and starting X/Y position.
- Pointer movement is converted using the captured transform for the entire gesture.
- Position is assigned from the original gesture position plus the total transformed center shift, avoiding cumulative drift when multiple mouse-move events arrive.
- Added a Qt Widgets interaction test target covering all eight handles on rectangles, circles, triangles and sprites, rotated/non-uniformly-scaled objects, opposite-edge anchoring, repeated pointer events, callback notification and minimum-size clamping.
- Windows Editor Build and automated test results: pending the Actions run triggered by this commit.
- Owner visual acceptance: still required in the packaged Windows editor; not claimed.

## 2026-12-20 — Issues #4–#8 implementation and Windows editor verification

- Continued direct-to-`main` implementation for Issues #4–#8, with a test handoff for Aether in [`ISSUES_4_8_TEST_HANDOFF_AETHER.md`](ISSUES_4_8_TEST_HANDOFF_AETHER.md).
- **Issue #4:** fixed the resize gesture to use its captured object transform and starting position. The corrected opposite-anchor assertion now accounts for the new local half-width/half-height after resizing. Windows Editor Build #87 passed both the direct interaction test and CTest.
- **Issue #5:** implemented View > Panels toggles for Inspector, Scene Hierarchy, Asset Browser, Output and Recent Uploads; Inspector can dock on each side; the inspector layout orientation changes for horizontal/vertical docking; window geometry and dock state persist; Reset Layout restores defaults.
- **Issue #6:** implemented a Recent Uploads dock scanning the current scene Assets folder, including thumbnails, file format, original image dimensions and relative path. Scene sprite removal asks whether to delete an unshared file, keeps referenced assets, and blocks unsafe/out-of-scene paths. Manual safety checks remain.
- **Issue #7:** implemented independent per-object `#RRGGBB` fill colors, picker, scene save/load compatibility (legacy v1 default `#5D6F89`), editor viewport colors and runtime geometry colors. Editor scene tests pass in Windows Editor Build #87; runtime tests await the runtime workflow.
- **Issue #8:** implemented bounded bimg decoding to RGBA8, canonical scene-Assets path checks, sprite quad geometry with UVs, per-asset GPU texture caching, a compiled D3D11 sprite shader pair, sequential drawing for correct object order, and renderer shutdown cleanup. Windows Runtime Build #69 is the verification run; its result must be recorded after completion.
- Windows Editor Build #87: [run 50646558037](https://github.com/shonibareakanni009-ctrl/veyra-engine/actions/runs/50646558037) — **success** at tested commit `5f2036dc5365d3200e8247f6100ab444a0eb9793`. Editor and test executables compiled; viewport direct test and CTest passed; editor package uploaded.
- Windows Runtime Build #69: [run 50646731765](https://github.com/shonibareakanni009-ctrl/veyra-engine/actions/runs/50646731765) — in progress when this entry was written at `cbfe14ebbe1b0e1c20d5afd583cd7097fa660756`. The prior runtime attempt was cancelled by a later source commit before compilation finished and is not evidence of success.
- **Still required:** inspect the completed runtime logs/artifact; run manual acceptance for Issues #4–#8 using the Aether handoff; add automated main-window tests for dock toggles and Recent Uploads/deletion before considering #5/#6 fully verified. No owner visual acceptance is claimed.


## 2026-12-20 — Issues #4–#8 handed over for owner testing

- All five GitHub issues remain open and are now explicitly marked in the Aether handoff as **WAITING FOR OWNER TESTING**. No issue is described as closed or fully accepted.
- Issue #4 automated evidence: Windows Editor Build #87 passed the direct viewport interaction test, CTest and packaging at its exact tested SHA. Owner visual testing is still outstanding.
- Issues #5 and #6: editor code compiles in the same successful Windows Editor Build. Dock behavior, persistent layout and safe asset deletion still require hands-on checks; dedicated main-window tests are not yet present.
- Issue #7: editor colour persistence tests passed in Editor Build #87. Runtime colour parity still needs runtime workflow and visual confirmation.
- Issue #8: Windows Runtime Build #69 built the runtime executable and shader compiler but failed linking the sprite-asset test because bimg core symbols were missing from the final link. Added `bimg` to `VeyraRuntimeCore` dependencies in the following commit; the corrected runtime workflow must pass before sprite rendering is offered for owner testing.
- Aether need not block the next engineering task on these manual checks. Continue with the active Phase 2 updater priority while keeping all five issues on the owner-test waiting list.


## 2026-12-20 — Offline updater Phase 1 ZIP staging implementation

- Continued the active updater priority documented in `MANAGER_NOTES.md` and `OFFLINE_UPDATER_APPLY_IMPLEMENTATION_PLAN.md`.
- Added `payload_archive.h/.cpp`: a two-pass ZIP-only reader. Pass one validates the entire archive against the signed per-file inventory before creating an extraction folder. Pass two extracts to a fresh version-specific staging directory using no-overwrite file creation.
- Rejects unsafe/absolute/traversal paths, links, encrypted or non-regular entries, duplicate case-insensitive paths, unlisted/missing files, inventory case mismatches, size mismatches and expanded payloads over 2 GiB.
- Directory entries are accepted only for folders implied by signed inventory paths. Payload file sizes and SHA-256 values are checked again after extraction; the source archive digest is rechecked afterwards.
- Added `stage-bundle` CLI while retaining the legacy `verify-local` command. Neither command modifies the active installation.
- Added `payload_archive_tests.cpp` covering a valid editor/runtime ZIP, traversal, unlisted paths, symlink, duplicate path, missing file, wrong extracted hash, non-ZIP input and existing-stage protection.
- Updated updater README, trust notes, implementation plan, owner acceptance checklist, and Windows workflow packaging text.
- **Verification status:** Windows Updater Build is required before calling ZIP staging tested. The current checkpoint is implementation-only until build and CTest pass. No updater installation apply, backup/journal, crash recovery or rollback is claimed.
- Next Phase 1 tasks: canonical installation-root and layout validation; transaction staging/backup and durable journal; controlled apply; post-apply inventory validation; rollback and interrupted-transaction recovery with fault-injection tests.
- Issues #4–#8 remain open and are documented as **WAITING FOR OWNER TESTING** in `docs/ISSUES_4_8_TEST_HANDOFF_AETHER.md`; the relevant Windows editor evidence is recorded separately from owner acceptance.


## 2026-12-20 — Updater Phase 1 installation inspection checkpoint

- Added `InstallationLayout` validation for a canonical Veyra installation root. It rejects filesystem roots, UNC paths, reparse-point components, missing/empty executables and unexpected directories.
- A target inside the current user's profile is accepted only at the existing per-user installer location `LocalAppData/Programs/Veyra Engine`; Documents/projects and arbitrary profile paths are rejected.
- Added the read-only `inspect-install --install-root <path>` CLI command. It prints the validated root and expected editor/runtime/updater executables; it never changes installation files.
- Added installation-layout tests for an external complete installation, the approved LocalAppData location, profile Documents rejection, missing executables, filesystem roots and a directory symlink where runner privileges permit.
- Added a Windows Updater workflow smoke test that constructs a fake application layout in runner temp, checks successful inspection, and confirms a Documents path is rejected.
- The Windows Updater Build on SHA `f65d96df7b6d82534473b6d0244d4f0827319e0e` failed during CMake configuration at the pinned libarchive `libgcc not found` check. This was traced to explicitly setting libarchive's optional `ENABLE_LIBGCC` probe OFF. It is now kept ON for the upstream optional probe; no MinGW libgcc link requirement is added to Veyra.
- Windows Updater Build [run 50650620978](https://github.com/shonibareakanni009-ctrl/veyra-engine/actions/runs/50650620978) at SHA `202951e686d8e1e7927b629ba982899cf3dfcdbc` completed with the same libarchive configure error. That SHA did not contain the intended `ENABLE_LIBGCC` CMake change; the failed run is not evidence against the corrected revision.
- The CMake file was corrected in commit `992a1d88c0d645461191eca7f729608d3b1eb9f2`; Windows Updater Build [run 50650850936](https://github.com/shonibareakanni009-ctrl/veyra-engine/actions/runs/50650850936) completed configuration but failed while linking the executable and payload-archive tests. The linker reported unresolved `__imp_archive_*` symbols; archive headers were declaring DLL imports even though the build linked the static `archive_static` target.
- Next implementation gate after tests pass: durable transaction workspace/journal and backup of only application-owned files; then a controlled apply step with fault-injection rollback/recovery tests. Keep external user projects/settings outside the installation transaction.


## 2026-12-20 — Windows static libarchive consumer fix and CI refresh

- Confirmed the updater configure step now succeeds. The remaining failure in Updater Build [run 50650850936](https://github.com/shonibareakanni009-ctrl/veyra-engine/actions/runs/50650850936) was a Windows static-link ABI mismatch, not missing libarchive implementations: the pinned `archive.h` requires consumers of the static library to define `LIBARCHIVE_STATIC`, while the upstream `archive_static` CMake target only applied that macro privately to its own compilation.
- Updated `updater/CMakeLists.txt` to export `LIBARCHIVE_STATIC` as an INTERFACE compile definition from `archive_static`. This corrects the declarations for `VeyraUpdaterCore` and the payload-archive test target without switching to a DLL or adding runtime DLL dependencies.
- The current runtime CMake target already links both `bimg_decode` and `bimg` into `VeyraRuntimeCore`, addressing the earlier missing bimg-symbol link failure from Runtime Build #69.
- Updated the runtime implementation record so the standalone Windows Runtime workflow is also triggered by this revision. The updater, installer and runtime workflows are therefore expected to validate the same `main` commit.
- **Verification status:** this is a source-level fix pending the three Windows Actions runs. Do not mark updater, installer or runtime green until their jobs, tests, packaging and expected artifact uploads finish successfully.
- The previous installer run [50650851010](https://github.com/shonibareakanni009-ctrl/veyra-engine/actions/runs/50650851010) was still building the editor/runtime stage when inspected; the new updater-source push will supersede it through the workflow's cancel-in-progress concurrency policy.


## 2026-12-20 — Windows CI throughput improvements

- Switched the Windows updater, runtime, editor and installer CMake builds to the Ninja Multi-Config generator and enabled the MSVC compiler launcher through sccache. This is intended to reuse C/C++ compilation results between CI runs while preserving the existing Release configuration and output layout.
- Added CMake FetchContent dependency-directory caches keyed by the dependency CMake definitions, so pinned dependency source/download state can be reused across runs.
- Split the Windows Installer Build into parallel engine-payload and updater-payload jobs. A final assembly job downloads both artifacts, validates their required files/licenses, builds the Inno Setup package, and retains the silent install/uninstall and external-user-data preservation tests.
- Moved updater packaging and CLI smoke checks into `scripts/ci/package-updater.ps1`. The CLI smoke checks now capture process exit codes directly, and the rejected profile-root check uses an existing directory so it exercises the intended USERPROFILE installation policy.
- **Verification status:** these workflow changes are implementation-only until the new Actions runs complete. No measured speedup is claimed yet; compare the first cached run with the following warm-cache run. All CTest, install/uninstall, artifact and license gates remain required.


## 2026-12-20 — Central dependency lockfile
- Added `engine/dependencies.lock.json` as the single source of truth for Qt 6.8.3, SDL3 3.4.18, nlohmann/json 3.12.0, and the pinned bgfx.cmake commit.
- Runtime FetchContent declarations now read their URLs, versions and SHA-256 hashes from the lockfile through the top-level CMake configuration.
- Editor and installer workflows read the Qt version from the lockfile; dependency cache keys include the lockfile so changes invalidate the relevant cached dependency state.
- Editor/runtime workflows now trigger when the lockfile changes.
- Validation is pending on the resulting GitHub Actions runs; this entry records implementation, not a claim that those runs have passed.

## 2026-12-20 — Transparent Veyra icon and startup splash

- Removed the solid rounded-square background from the source SVG so the Veyra mark renders with true transparency.
- Updated the Windows ICO generator to preserve transparent pixels instead of painting an opaque background behind the mark.
- Added a branded Qt splash screen before the editor window is constructed. It uses the transparent SVG mark over its own dark gradient background and closes automatically once the editor window is shown.
- The splash is limited to application startup; switching panels or opening editor tools does not trigger it.
- Validation: Windows Editor Build and Windows Installer Build were triggered for commit `ebdb9eb`; results are pending. Confirm the generated ICO transparency and startup/shutdown behavior in the packaged Windows build.


## 2026-12-20 — Installer setup options

- Added an installer task to choose whether Veyra Start Menu shortcuts are created (enabled by default).
- Kept desktop shortcut creation optional and grouped both shortcut choices under one clear installer section.
- Kept the existing post-install editor launch checkbox and added a separate, unchecked option to launch the bundled sample scene in the runtime.
- The install directory remains user-selectable and defaults to the existing per-user location. User projects/settings remain outside the application install directory; no file associations or automatic update actions were added because their formats and updater capabilities are not yet release-ready.
- Expanded the Windows installer smoke test to explicitly select both shortcut tasks, verify both shortcuts are created, and verify uninstall removes them while preserving external project data.
- **Verification status:** pending Windows Installer Build/CTest and install/uninstall smoke test. The new options are not considered validated until that workflow passes.
