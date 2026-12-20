# Issue #4 — Viewport Resize Correction Plan

**Status:** Planning checkpoint committed before implementation.
**Target:** `main` only.
**Developer:** ChatGPT implements and validates the code directly on `main`; the project owner provides product direction and manual acceptance.
**Issue:** [#4 — Fix resize-handle coordinate-space mismatch in the 2D viewport](https://github.com/shonibareakanni009-ctrl/veyra-engine/issues/4)
**Baseline:** current `main` source, checked 2026-12-20.

## 1. Confirmed main-branch defect

Files inspected:

- `engine/editor/src/scene_viewport.cpp`
- `engine/editor/src/scene_viewport.h`
- `engine/editor/CMakeLists.txt`
- `docs/EDITOR_DIRECT_MANIPULATION_PLAN.md`

The owner-reported reproduction is recorded in Issue #4: a 100×100 object at X=0, Y=0 jumps to an extreme X coordinate and collapses to its minimum width after a resize drag.

Two independent defects are visible in the current `main` implementation:

1. **Wrong transform during pointer updates.** `mousePressEvent` calculates `m_resizeStartLocal` with the inverse of `objectTransform(*object)`, but never assigns that transform to `m_resizeTransform`. `mouseMoveEvent` then maps each screen point through the inverse of the default `m_resizeTransform`, which is effectively the identity transform. The pointer delta is therefore calculated in the wrong coordinate space.
2. **Cumulative center drift.** `mouseMoveEvent` calculates `screenShift` from the total pointer displacement relative to the gesture start, but applies it using `object->x += screenShift.x()` and `object->y -= screenShift.y()`. Since the shift is already absolute-from-start, adding it to the object's position on every mouse-move event repeatedly applies earlier displacement. The result changes depending on how many intermediate pointer events the OS delivers.

Both defects must be fixed. Setting `m_resizeTransform` alone is not sufficient; a drag with multiple pointer-move events can still drift.

## 2. Required implementation

### A. Snapshot the complete starting state

In `SceneViewport::mousePressEvent`, when a resize handle is accepted:

- Capture `m_resizeTransform = objectTransform(*object)` exactly once.
- Calculate `m_resizeStartLocal` by applying the inverse of that captured transform to the initial screen pointer.
- Capture the initial authored `width`, `height`, `x`, and `y` in dedicated resize-start fields.
- Set the active handle and resize state only after the transform is confirmed invertible.

Add `m_resizeStartX` and `m_resizeStartY` to `scene_viewport.h`. Keep the existing start-width/start-height fields.

### B. Make every move absolute-from-start

In `SceneViewport::mouseMoveEvent`:

- Convert the current screen pointer using the inverse of the captured `m_resizeTransform`.
- Calculate local `dx` and `dy` relative to `m_resizeStartLocal`.
- Calculate new dimensions from `m_resizeStartWidth` and `m_resizeStartHeight`, applying the existing 10-world-unit minimum.
- Calculate the local center shift from the captured dimensions and the clamped new dimensions.
- Convert that center shift through the captured transform to a screen/world-axis delta.
- Assign position from the captured starting position (`m_resizeStartX` / `m_resizeStartY`) plus that delta. Do not increment the current object position on each event.
- Preserve the opposite edge or corner, including for rotated and non-uniformly scaled objects.
- Keep `markModified()`, viewport repaint and the existing object-changed callback behavior so Inspector values remain live.

On left-button release, clear the active resize/drag state and handle index. Do not allow a later pointer event to continue the previous gesture.

### C. Automated regression tests

There is currently no `engine/editor/tests/scene_viewport_tests.cpp` target on main. Add a focused Qt Widgets test executable to `engine/editor/CMakeLists.txt`:

- Sources: the new test file, `src/scene_viewport.cpp` and `src/scene_document.cpp`, with their headers.
- Link `Qt6::Test` and `Qt6::Widgets`.
- Register it with CTest and set `QT_QPA_PLATFORM=offscreen`.

Cover the following behaviors:

1. All eight resize handles.
2. Rectangle, circle, triangle and sprite scene objects (resize behavior is shape-independent and should operate on their authored bounds).
3. Positive and negative pointer movement for horizontal, vertical and corner handles.
4. Repeated pointer updates during one gesture. The final geometry must be identical whether the pointer reaches the final coordinate in one move or through several intermediate moves.
5. Rotated objects.
6. Non-uniformly scaled objects.
7. Opposite-edge/corner anchoring after each resize.
8. Minimum-size clamping without a large position jump or anchor movement.
9. The object-changed callback fires as dimensions/position update.

Tests should compute pointer coordinates in screen space from the viewport's actual object transform and compare the resulting geometry/anchor positions with a small floating-point tolerance. Avoid testing a copied version of the production resize math; drive the real QWidget with Qt mouse events.

## 3. Scope boundaries

- This task is only the viewport resize defect in Issue #4.
- Do not include Inspector layout/panel changes (#5), Recent Uploads/deletion (#6), color persistence (#7), runtime sprite texture rendering (#8), or updater work.
- Do not import the old PR #9 feature branch wholesale. Its resize implementation is only a reference for review; the direct-main implementation must be tested against the current main source.
- No scene format change is required.
- Keep all implementation and documentation commits on `main`.

## 4. Verification sequence

1. Build the editor and all editor tests with the Windows Editor Build workflow.
2. Run the complete editor CTest suite; both document and viewport interaction tests must pass.
3. Review the resize implementation for accidental use of the mutated object transform during an active gesture.
4. Record the workflow URL, test count and result in `docs/PROGRESS.md`.
5. Akanni manually repeats the owner reproduction in the packaged editor, then tests all eight handles with a rotated and a non-uniformly scaled object. Record visual acceptance separately from CI.
6. Close Issue #4 only after CI and owner visual acceptance are both recorded.

## 5. Completion record

| Gate | Status |
|---|---|
| Main-branch root causes confirmed | Complete — source inspection |
| Plan committed to main before implementation | Complete — commit 47cf6cd |
| Start transform and starting position snapshot implemented | Complete — mainline source updated |
| Viewport regression test target added | Complete — Qt Widgets / CTest target added |
| Eight-handle / multi-event / rotated / non-uniform tests pass | Pending Windows CI |
| Windows Editor Build passes | Pending Actions |
| Owner visual acceptance | Not verified |
| Issue #4 closed | Open |

**Implementation status:** Sections 2A–2C have been implemented directly on `main` in commit `90b9ca22cfae131333d76e06e8d1f67099561da3`. Windows CI and owner-side visual acceptance remain pending.


## 6. Implementation checkpoint — 2026-12-20

The Issue #4 implementation is now committed directly to `main`:

- `mousePressEvent` captures `m_resizeTransform` and the initial object X/Y position at the beginning of a resize gesture.
- `mouseMoveEvent` uses that same transform to convert each pointer position into the original local coordinate space.
- New X/Y values are assigned from the initial gesture position plus the total center displacement. Intermediate pointer events no longer accumulate the same displacement.
- Added `VeyraSceneViewportTests`, an offscreen Qt Widgets test executable registered with CTest.
- The automated matrix contains 32 shape/handle combinations (4 object shapes × 8 handles), plus repeated-event consistency and minimum-size-anchor tests.
- CI and packaged-editor owner acceptance are pending; no passing result is claimed until recorded.

