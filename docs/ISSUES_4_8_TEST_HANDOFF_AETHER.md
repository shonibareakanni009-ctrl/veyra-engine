# Veyra Issues 4–8 — Test Handoff for Aether

**Audience:** Aether (project manager / test coordinator)  
**Engineering target:** `main` only  
**Implementation status (2026-12-25):** Issues #4, #6, #7 and #8 are **CLOSED — owner accepted**. Issue #5 remains **OPEN — owner reported FAIL; common dock fix is on `main` and awaits owner GUI retest**. Automated CI and owner acceptance are tracked separately.  
**Purpose:** Record implementation scope, required regression tests, manual test instructions, evidence links, and release/acceptance gates for GitHub Issues #4–#8.

> **Current handoff state:** #4 and #6–#8 are owner-accepted and closed. #5 is the remaining open issue. Akanni reported the Inspector restore/hide/docking problem and requested that the same behaviour be audited across every dock. Commit `e61ac4769b574eac90c789fb200b9a0ca8772d2e` standardises the five current panels and adds dock regression tests. Windows Editor Build #96 passed on that exact SHA; owner GUI retest remains required. Historical CI entries below remain tied to their original commits.

## ## Current issue disposition — 2026-12-25

| Issue | Feature | Status | Verification / remaining action |
|---|---|---|---|
| [#4](https://github.com/shonibareakanni009-ctrl/veyra-engine/issues/4) | Viewport resize correctness | **CLOSED — owner PASS (2026-12-24)** | Windows Editor Build #87 plus owner visual acceptance. |
| [#5](https://github.com/shonibareakanni009-ctrl/veyra-engine/issues/5) | Dock layout and View > Panels | **OPEN — owner FAIL (2026-12-25)** | Shared fix `e61ac4769b574eac90c789fb200b9a0ca8772d2e`; Windows Editor Build #96 passed, owner must retest all five panels. Installer Build #150 was still running at last check. |
| [#6](https://github.com/shonibareakanni009-ctrl/veyra-engine/issues/6) | Recent Uploads and safe asset deletion | **CLOSED — owner PASS (2026-12-25)** | Akanni reported the issue passing on the packaged test build. |
| [#7](https://github.com/shonibareakanni009-ctrl/veyra-engine/issues/7) | Per-object colors and scene persistence | **CLOSED — owner PASS (2026-12-25)** | Akanni reported the issue passing on the packaged test build. |
| [#8](https://github.com/shonibareakanni009-ctrl/veyra-engine/issues/8) | Native runtime sprite textures | **CLOSED — owner PASS (2026-12-25)** | Akanni reported the issue passing on the packaged test build. |

## CI evidence and current build caveat

- Windows Editor Build #87 at `5f2036dc5365d3200e8247f6100ab444a0eb9793` passed compilation, direct viewport interaction tests, CTest and editor packaging. This verifies that exact editor revision only.
- Windows Runtime Build #69 at `cbfe14ebbe1b0e1c20d5afd583cd7097fa660756` failed during test executable linking. The runtime executable and shader compiler were built, but the sprite asset test had unresolved bimg-core symbols. The missing `bimg` target was added to `VeyraRuntimeCore` link dependencies after that run. Re-run the runtime workflow before treating #7 runtime parity or #8 sprite rendering as automated-test verified.
- The Runtime Build #69 failure above is historical and was not used as the closure evidence for #8. Akanni later reported owner PASS for #6–#8 on the packaged test round on 2026-12-25; those three issues are closed. Issue #5 remains open for GUI retest after the shared dock fix.
- Windows Editor Build #96 at `e61ac4769b574eac90c789fb200b9a0ca8772d2e` passed, including the CTest step with the new `VeyraDockPanelTests` target registered. This is automated evidence only; it does not replace the required owner GUI test for #5.

## Test procedure — Issue #4: viewport resize

### Automated
- Run `VeyraSceneDocumentTests` and `VeyraSceneViewportInteractionTests` in the Windows Editor Build workflow.
- Verify all 8 handles for rectangle, circle, triangle and sprite shapes.
- Exercise translated, rotated and non-uniformly-scaled objects.
- Exercise expansion and contraction in both screen directions.
- Assert width/height changes only on the axes controlled by the handle.
- Assert the opposite edge/corner remains at the same transformed screen coordinate.
- Send one final pointer event and several intermediate pointer events ending at the same coordinate; the final geometry must match.
- Drag through the minimum-size clamp and verify the opposite anchor remains fixed.
- Assert Inspector-refresh callback is invoked and the document becomes dirty.

### Manual acceptance
1. Open the Windows editor and create a 100×100 rectangle at X=0, Y=0.
2. Select it and drag each corner and side handle in both directions.
3. Watch Inspector X/Y/Width/Height during the gesture; there must be no coordinate explosion or cumulative drift.
4. Repeat with a rotated object and an object whose X/Y scale values differ.
5. Repeat for circle, triangle and imported sprite.
6. Save, close and reopen the scene; verify the final geometry persists.

**Pass condition:** no large position jump, correct dimensions, stable opposite anchor, minimum dimension 10 world units, Inspector stays synchronized.

## Test procedure — Issue #5: docks, Inspector and View > Panels

### Automated
- Find each dock by its stable objectName; assert every requested dock is present.
- Find `View > Panels`; assert it contains a checkable toggle action for Inspector, Scene Hierarchy, Asset Browser, Output and Recent Uploads.
- Trigger each action and assert the intended dock visibility changes and the action's checked state follows it.
- Hide all docks, then prove each can be restored from the same menu.
- Assert the Inspector's allowed areas include top, bottom, left and right and its movable/floatable flags remain enabled.
- With isolated test settings, save a non-default dock arrangement, construct a second window and assert restored visibility/geometry/state.
- Trigger Reset Layout and assert the default arrangement returns without changing scene data.

### Manual acceptance
1. Move Inspector to right, left and bottom; restore it to top.
2. Toggle each of the five panels independently from View > Panels.
3. Hide all panels and restore each using the menu.
4. Arrange Inspector beside Scene Hierarchy and confirm controls remain legible without excessive unused blank space.
5. Close and reopen the editor; confirm the chosen arrangement/visibility returns.
6. Reset layout and confirm the baseline arrangement returns.

**Pass condition:** all panels are independently discoverable/restorable; docks remain movable/floatable; saved layout survives restart; Reset Layout works.

## Regression reference — Issue #6: Recent Uploads and safe asset cleanup (owner accepted 2026-12-25)

The procedures below are retained for future regression testing. They are not outstanding acceptance gates for the closed issue unless a regression is found.

### Automated
- Import multiple supported image files; assert each appears with thumbnail, filename, format and scene-relative path.
- Reopen the same scene and assert the list is reconstructed from that scene's `Assets/` directory.
- Switch to a new scene and assert the old scene's list is not shown.
- Delete an unshared sprite object and exercise Delete Asset, Keep Asset and Cancel outcomes.
- Create two sprite objects referencing one asset; delete one and assert the asset remains.
- Attempt to remove an asset that is still referenced; assert removal is blocked and the user receives a clear explanation.
- Attempt a traversal path, absolute path, symlink/junction escape and a file outside the current scene's `Assets/`; assert no outside file is deleted.
- Delete an unreferenced asset through the Recent Uploads panel after confirmation; assert the file is removed and the list refreshes.
- Assert empty-state text is shown when the scene has no imported files.

### Manual acceptance
1. Import at least PNG, JPG and BMP (plus any other formats the editor explicitly supports).
2. Confirm thumbnails and paths are correct.
3. Delete an unshared sprite and test each confirmation choice.
4. Duplicate a sprite object to share one file, delete one instance, and confirm the file remains.
5. Attempt to remove the still-referenced file from Recent Uploads and confirm the warning.
6. Reopen the scene and verify the panel reconstructs its contents.

**Pass condition:** only files physically contained in the current scene's Assets directory can be removed; referenced assets are never silently deleted; cancel/keep outcomes preserve files.

## Regression reference — Issue #7: per-object colors (owner accepted 2026-12-25)

The procedures below are retained for future regression testing. They are not outstanding acceptance gates for the closed issue unless a regression is found.

### Automated
- Create at least three primitive objects and assign distinct colors.
- Save and reload the scene; assert each object's color survives independently.
- Load existing version-1 fixtures with the color key absent; assert the documented default color is supplied and load succeeds.
- Reject malformed color values, unsupported string forms and non-string JSON values without damaging the open document.
- Assert color edits mark the scene modified and do not overwrite other objects' values.
- Verify the viewport renderer uses object fill color while selection outline/handles remain separately visible.
- Verify runtime scene parsing and geometry preserve the same RGBA value/channel order.

### Manual acceptance
1. Give rectangle, circle and triangle different colors.
2. Select each object in turn and confirm its swatch/value is independent.
3. Save, close and reopen; verify colors remain unchanged.
4. Open an older version-1 scene with no color property; confirm it loads with the documented default.
5. Run the saved scene and compare runtime primitive colors with the editor.

**Pass condition:** colors are independent, persist, older scenes load, runtime and editor agree, selection affordances remain legible.

## Regression reference — Issue #8: native runtime sprite textures (owner accepted 2026-12-25)

The procedures below are retained for future regression testing. They are not outstanding acceptance gates for the closed issue unless a regression is found.

### Automated image/path/resource tests
- Decode a known small PNG and assert dimensions and RGBA channel values.
- Decode representative JPG, BMP and WebP fixtures if the pinned decoder is configured for those formats; do not advertise a format merely because a filename extension is accepted by the editor.
- Reject empty, truncated, corrupt, oversized and unsupported image data safely.
- Enforce dimension/pixel-count/decoded-byte limits before GPU allocation.
- Reject absolute paths, parent traversal, drive/URI prefixes, paths outside the scene root, and symlink/junction escapes.
- Verify repeated references to the same asset do not create duplicate GPU textures in one scene.
- Verify texture handles are destroyed on renderer shutdown and scene/resource replacement.
- Verify missing/invalid assets produce a useful warning and do not terminate the runtime.
- Verify visible sprite draw calls preserve document order and transforms; invisible sprites produce no draw call.
- Verify primitive rendering remains unchanged.

### Renderer / shader checks
- Confirm a sprite-sampling fragment shader is compiled for the same backend/profile as the existing DXBC shaders.
- Confirm texture sampler uniform and UV vertex layout match the shader binary.
- Confirm texture upload uses the expected RGBA8 pixel order and valid dimensions.
- Confirm sprite batches are rendered in scene order with correct projection, position, rotation, scale, size and alpha.
- Confirm renderer releases textures before `bgfx::shutdown()`.

### Manual acceptance
1. Create a scene with rectangle, circle, triangle, PNG and JPG sprites.
2. Run it through the packaged native runtime.
3. Verify sprite aspect/position/scale/rotation/visibility and layer order relative to primitives.
4. Resize the runtime window; verify the sprite and primitives remain correctly positioned.
5. Rename/remove an image asset to test missing-file warnings, then restore it.
6. Close the runtime normally and via Escape; repeat with duplicate references and confirm no crash or resource leak symptoms.

**Pass condition:** static supported images render with the scene transform and order; invalid or missing assets are warnings, not crashes; resource cleanup is deterministic. Animated GIF playback and sprite-sheet animation are outside this issue's current acceptance scope.

## Implementation commits now present on main

| Issue | Mainline changes |
|---|---|
| #4 | `90b9ca2`, `65e2630`, `e94a673`, `bcecd81` — resize math, interaction matrix, CI diagnostics |
| #5 | `e4b005b` plus `e61ac476` — initial dock toggles/layout persistence; shared dock controls and panel regression tests |
| #6 | `e4b005b` — Recent Uploads and guarded deletion; owner accepted |
| #7 | `c36a5f0` through `1d2bcc1` — editor/runtime fill color, serialization and tests |
| #8 | `4a03f9e` through current runtime integration — ordered draw batches, bounded bimg image decode, shader compile and cached GPU texture rendering |

## Evidence log — Aether to maintain

For every run, record the exact commit SHA and link. Never copy a result from a previous commit and present it as evidence for a newer commit.

| Date (UTC) | Issue | Commit SHA | Workflow / test | Result | Evidence URL | Notes / follow-up |
|---|---|---|---|---|---|---|
| 2026-12-20 | #4 | `5f2036dc5365d3200e8247f6100ab444a0eb9793` | Windows Editor Build #87 | Passed — direct viewport test and CTest passed; editor package uploaded | [Run #87](https://github.com/shonibareakanni009-ctrl/veyra-engine/actions/runs/50646558037) | 32 handle/shape data cases plus event-count invariance and minimum-size anchor test. Manual owner visual test remains open |
| 2026-12-20 | #5–#6 | `5f2036dc5365d3200e8247f6100ab444a0eb9793` | Windows Editor Build #87 | Editor compiled and artifact uploaded | [Run #87](https://github.com/shonibareakanni009-ctrl/veyra-engine/actions/runs/50646558037) | Dock toggle, persistence, Recent Uploads and safe-delete behavior still require manual UI checks; there are not yet dedicated automated main-window tests |
| 2026-12-20 | #7 | `5f2036dc5365d3200e8247f6100ab444a0eb9793` | Windows Editor Build #87 | Editor scene tests and CTest passed | [Run #87](https://github.com/shonibareakanni009-ctrl/veyra-engine/actions/runs/50646558037) | Runtime color tests are part of the runtime job and remain pending |
| 2026-12-20 | #8 | `cbfe14ebbe1b0e1c20d5afd583cd7097fa660756` | Windows Runtime Build #69 | Failed at sprite asset test linking; missing bimg core dependency | [Run #69](https://github.com/shonibareakanni009-ctrl/veyra-engine/actions/runs/50646731765) | Historical failure; do not use as current acceptance state. Later owner acceptance is recorded below. |
| 2026-12-25 | #5 | `e61ac4769b574eac90c789fb200b9a0ca8772d2e` | Windows Editor Build #96 | Passed — editor and registered tests built/run successfully | [Run #96](https://github.com/shonibareakanni009-ctrl/veyra-engine/actions/runs/51689921975) | Includes `VeyraDockPanelTests`; owner GUI retest of Inspector and every dock panel is still outstanding. |
| 2026-12-25 | #6–#8 | `6eccaea3f3937f30f8117753c3f7593c6613e4df` | Windows Installer Build #149 + owner test | Owner reported **PASS** for all three issues; closed as completed | [Run #149](https://github.com/shonibareakanni009-ctrl/veyra-engine/actions/runs/50659785662) | Owner acceptance recorded in each GitHub issue. This closes these specific milestones, not the wider 2D/3D roadmap. |

## Closure checklist

An issue may be recommended for closure only when:
- [ ] The code change is committed to `main` and the tested SHA is recorded.
- [ ] Focused automated regression tests pass.
- [ ] The relevant Windows workflow passes from that exact SHA.
- [ ] Any relevant runtime/editor/install artifact is uploaded and its contents inspected.
- [ ] Manual owner acceptance is recorded where the issue asks for visible behavior.
- [ ] Known limitations and unsupported formats are documented.
- [ ] No test was skipped or silently downgraded to make CI green.

**Aether:** update this file after each test round with date, exact SHA, run URL, job/test outcome, and any manual acceptance notes. Keep unresolved boxes unchecked.


## Project scope — 2D and 3D

Veyra is a **2D/3D engine project**, as stated in the root README and the architecture goals. The currently delivered native editor/runtime milestone is the early 2D slice: scene authoring, primitive geometry, sprite assets, and their initial runtime rendering path. The 3D renderer and 3D editor workflows remain later roadmap work. Closing Issues #6–#8 confirms specific asset, color and sprite-runtime milestones; it does not mean Veyra is a 2D-only project or that 3D is already implemented.
