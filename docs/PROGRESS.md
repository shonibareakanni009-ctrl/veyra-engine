# Veyra Engine — Progress Tracker

**Last updated:** 2026-12-02  
**Updated by:** Aether (manager)

This tracker separates implementation, automated verification, and owner-side manual acceptance. A green build is not treated as a visual or end-to-end GUI test.

## Overall status

| Area | Current state |
|---|---|
| Shared engine layout | **Verified** — editor and runtime are separate subprojects under `engine/` |
| Editor | Qt 6 editor; Windows Editor Build passes; prior manual editor smoke test passed |
| Scene authoring | Rectangle, circle, triangle, and imported sprite authoring verified |
| Direct manipulation | Resize transform snapshot corrected on feature branch; Windows build and owner visual retest pending |
| Scene persistence | Versioned `.vscene` v1 loader/save validation in place; optional per-object `fillColor` added compatibly on feature branch, tests pending CI |
| Runtime base | Qt-free SDL3 runtime; owner confirmed window open and Escape/window-close exit on 2026-11-09 |
| CPU scene geometry | Rectangle/circle/triangle meshes plus validated sprite quads and texture batches added on feature branch; Windows CI pending |
| bgfx renderer | Existing primitive renderer passed earlier CI; feature branch adds per-object color and bimg-decoded sprite texture batches; new Windows CI and visual acceptance pending |
| Editor Run/Stop | F5 / Shift+F5, QProcess launch, owned-process stop, output dock implemented; Windows Editor Build passed; **owner manual acceptance still pending** |
| Branding | Canonical Veyra icon (SVG → ICO) integrated into editor and installer workflows (2026-11-28) |
| Installer | Inno Setup per-user prototype; silent install/uninstall and external-data preservation CI passed; updater included; owner clean-machine GUI acceptance still pending |
| Updater | Local verifier/stager (manifest, Ed25519, SHA-256) implemented; Phase 1 apply-engine foundation started 2026-12-02 (libarchive ZIP pin + manifest schema v2 inventory validation); **extract/apply/rollback not implemented yet** |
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
- Animated sprite playback / sprite sheets (static first-frame image textures are being added on the feature branch; validation pending).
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


## 2026-12-02 owner issues implementation branch

Feature branch: `fix/editor-assets-colors-runtime-sprites` (not merged into `main` yet).

- Issue #4: `SceneViewport::mousePressEvent` now snapshots the selected object's starting screen transform into `m_resizeTransform` before calculating resize deltas. The original cause was confirmed from source: the drag path inverted an uninitialized/default transform. Windows build and owner retest remain pending.
- Issue #5: Inspector uses a compact adaptive layout, supports all dock areas, and changes its form direction when moved to a side. View → Panels now exposes independent toggle actions for Scene Hierarchy, Inspector, Asset Browser, Recent Uploads, and Output. Window geometry and dock state are stored with QSettings.
- Issue #6: added a Recent Uploads dock listing scene Assets images with previews and dimensions; refreshes after scene changes and imports. Sprite deletion now checks shared references and asks before removing an unused file. The panel's remove action is limited to canonical regular files inside the scene Assets directory.
- Issue #7: added optional `fillColor` to the existing v1 scene record, preserving older files with an empty/default color. Editor Inspector color picker updates the viewport; runtime parser validates and preserves the hex color; runtime mesh vertices carry the selected color.
- Issue #8: runtime geometry now creates UV-mapped sprite quads for canonical scene-local Assets files. Runtime renderer uses the pinned bimg decoder, a compiled texture-aware bgfx shader, per-image texture caching, and warning-only failure for unreadable images. Static image rendering is intended; animated GIF frame playback is not included.
- Automated editor/runtime color and geometry tests were added or expanded. A Qt GUI viewport interaction test now covers all eight resize handles, start-relative positioning across multiple mouse moves, and rotated/non-uniform scaling. No build or visual acceptance result is claimed until GitHub Actions and owner testing complete.
