# PR #9 — Windows CI Repair Plan

**Status:** Planning checkpoint — committed to `main` before production-code repair.
**Date:** 2026-12-20
**Target branch:** `main` (all further Veyra implementation work is to be committed directly to `main`, as instructed by the project owner).
**Historical candidate:** [PR #9 — Fix editor transforms, panels, assets, colors and runtime sprites](https://github.com/shonibareakanni009-ctrl/veyra-engine/pull/9), which is being retired and will not be merged.
**Historical candidate head audited:** `510b09a5127e6dbf5878f1afbb3afb4758143196`

This plan addresses the observed Windows CI blockers in the historical PR #9 candidate. The three failed workflow runs cited below are evidence from that candidate branch, not a claim that the current `main` commit has the same failures. Re-check the current `main` source and workflows before applying each repair. The plan governs direct-to-`main` work. It does not cover the PC Explore Button or the offline updater apply engine.

## 1. Evidence and current status

The following GitHub Actions runs were inspected from the historical PR #9 candidate head:

| Workflow | Run | Job | Result | Observed failure |
|---|---:|---:|---|---|
| Windows Editor Build | [#68](https://github.com/shonibareakanni009-ctrl/veyra-engine/actions/runs/46948350105) | [143702660070](https://github.com/shonibareakanni009-ctrl/veyra-engine/actions/runs/46948350105) | Failed | MSVC cannot find the `QColor` header while compiling `VeyraEditorTests`. |
| Windows Runtime Build | [#43](https://github.com/shonibareakanni009-ctrl/veyra-engine/actions/runs/46948351045) | [143702665739](https://github.com/shonibareakanni009-ctrl/veyra-engine/actions/runs/46948351045) | Failed | The call to `bimg::imageParse` in `runtime_renderer.cpp` uses an unsupported five-argument overload. |
| Windows Installer Build | [#71](https://github.com/shonibareakanni009-ctrl/veyra-engine/actions/runs/46948350123) | [143702663081](https://github.com/shonibareakanni009-ctrl/veyra-engine/actions/runs/46948350123) | Failed | The combined build encounters both the Qt `QColor` include failure and the bimg API failure. |

The editor and installer jobs successfully configured CMake. Their compile steps failed; later test, deployment, packaging and installer smoke-test steps were skipped. The runtime job also failed during compilation, before runtime tests and package staging.

These are the two observed root causes, not proof that later packaging or visual acceptance will pass once compilation succeeds. The PR description should be refreshed after the next CI run because its current validation paragraph predates these recorded workflow runs.

## 1A. Current main baseline check — 2026-12-20

The current `main` source was re-opened after the owner directed that all work continue directly on `main`. This changes how the candidate failures must be interpreted:

- `engine/editor/CMakeLists.txt` on main is blob `c560b097c02640b164e82abb51d31657b21da6a4`. The current `VeyraEditorTests` target links `Qt6::Test`.
- `engine/editor/src/scene_document.cpp` on main is blob `8497e48ac1016dcde55b9a3d2b4637a1bcef1ad1` and does not include or use `QColor`. Per-object color persistence is not part of the current main implementation.
- `engine/runtime/CMakeLists.txt` on main is blob `54cd7c922d80e7367ef9893a6137c0600d066272`. It does not link `bimg_decode` or configure bimg image parsers.
- `engine/runtime/src/runtime_renderer.cpp` on main is blob `534875626ae47bf34581229c74881d1ccea5186a` and has no bimg include, image decoder, or five-argument `imageParse` call. Runtime sprite rendering is not implemented on main.

**Conclusion:** the `QColor` and `bimg::imageParse` diagnostics belong to the unmerged PR #9 candidate only. They are not current compile defects on main and must not be applied to main as standalone fixes. The following Repair A and Repair B sections remain historical candidate diagnostics and are useful only if those features are deliberately reintroduced. They are not instructions to add unused Qt/bimg dependencies to main.

## 2. Mainline implementation sequence

Work is to proceed directly on `main`, one independently reviewable task at a time:

1. **Issue #4 — viewport resize correctness.** Reproduce the owner-reported coordinate-space defect, inspect the main-branch resize handlers, implement start-transform-based drag calculations, and add regression tests for all eight handles, repeated pointer moves, rotated objects and non-uniform scale.
2. **Issue #5 — editor panels and Inspector layout.** After #4 is validated, make the Inspector compact and adaptable to side docking; add independent panel visibility actions and persisted layout/reset behavior.
3. **Issue #6 — Recent Uploads and safe asset cleanup.** Build the scene-local asset view, reference-aware deletion and save-before-delete behavior. Prove referenced/shared assets and files outside the scene Assets directory cannot be removed.
4. **Issue #7 — per-object colors.** Add optional backward-compatible scene color data, editor controls, validation and persistence tests; verify old v1 scenes retain their existing appearance.
5. **Issue #8 — native runtime sprite textures.** Keep this separate from the editor fixes. First approve the renderer/asset scope, then design decoding, path constraints, GPU lifetime and format tests against the actual pinned dependencies on main. Do not copy the failed candidate's bimg API usage.

For each task: inspect main -> document task plan -> commit plan to main -> implement -> run focused tests -> run relevant Windows workflows -> record evidence in docs -> commit directly to main. Never copy the whole PR #9 branch or merge it.

## 2A. Historical candidate repair A — Qt GUI dependency for editor document tests

**File:** `engine/editor/CMakeLists.txt`

### Cause

`VeyraEditorTests` compiles `src/scene_document.cpp` directly. That source uses `QColor`, but the test target currently links only `Qt6::Test`. The editor executable links Widgets and Svg, so the application target has Qt GUI include paths; the separately compiled document-test target does not inherit them.

### Required change

1. Add `Gui` to the Qt 6 components requested by `find_package`.
2. Link `VeyraEditorTests` explicitly to `Qt6::Gui` as well as `Qt6::Test`.
3. Keep the dependency target-based. Do not add a hard-coded Qt include directory or copy Qt headers into the project.
4. Do not alter the viewport test target unless a new compiler diagnostic demonstrates another missing dependency; it already links `Qt6::Widgets`.

### Verification

- Configure and compile the Windows editor workflow.
- Confirm both `VeyraEditor` and `VeyraEditorTests` compile under MSVC x64.
- Run the complete editor CTest suite, including document serialization/color tests and viewport interaction tests.
- Confirm the viewport test still runs with `QT_QPA_PLATFORM=offscreen`.

## 3. Historical candidate repair B — migrate sprite decoding to the pinned bimg API

**File:** `engine/runtime/src/runtime_renderer.cpp`
**Relevant function:** `decodeImage(...)`, currently around line 110.

**Dependency configuration:** `engine/runtime/CMakeLists.txt` pins bgfx.cmake at `eb88f6be55ae223966698c802542c24b0d93fd25` and builds against the bimg source provided by that pin.

### Cause

The current call passes an allocator, encoded bytes, byte count, a requested texture format and an error object to `bimg::imageParse`. The pinned bimg API does not expose that overload. The compiler reports:

- `C2661: 'bimg::imageParse': no overloaded function takes 5 arguments`
- `C2440: cannot convert from 'bool' to 'bimg::ImageContainer *'`

The current code also treats the parser result as an allocated `ImageContainer*`, reads `m_data` as already-converted RGBA8 pixels, and frees the object with `imageFree`. That ownership and output assumption must be revisited together with the API migration.

### Required change

1. Read the public declarations from the exact bimg header fetched by the pinned bgfx.cmake revision in CI. Do not code against the moving upstream `master` branch or upgrade the dependency pin to make the compiler error disappear.
2. Replace the obsolete five-argument call with the pinned API's supported `ImageContainer` parsing interface. The current public interface is the bool-returning form that fills an `ImageContainer` from the encoded byte span and a `bx::Error`.
3. Obtain the first 2D image/mip data through the matching bimg raw-image API. Do not assume that parsing alone returns a newly allocated RGBA8 pixel buffer.
4. Convert the validated source format into the RGBA8 byte layout expected by the existing `bgfx::createTexture2D(..., bgfx::TextureFormat::RGBA8, ...)` call. Confirm channel ordering and row pitch rather than relying on a raw memcpy from a source format that may differ.
5. Keep the existing resource limits and hardening: the 64 MiB encoded-file limit, maximum image dimensions, pixel-count limit, single-layer/2D requirement, checked byte-count arithmetic, and warning-only handling for invalid/missing sprites.
6. Match allocation and cleanup to the actual API. Do not call `imageFree` on a stack-owned parse descriptor; free only buffers or bimg allocations that the pinned API says the caller owns. Ensure every early-return path releases temporary resources.
7. Keep the current decoder feature configuration for BMP, GIF, JPEG, PNG and WebP. Do not disable formats or remove decoder definitions to get the build green.

### Regression coverage

Add focused coverage for the image-decoding path. Prefer a small test seam or helper that can be exercised without creating a bgfx window. At minimum cover:

- A valid small PNG with known dimensions and pixel/channel values.
- Valid JPEG, BMP, GIF and WebP fixtures for the formats enabled by the current CMake configuration.
- Invalid/truncated bytes and unsupported content.
- Empty and over-limit files.
- Zero dimensions, excessive dimensions/pixel counts, and unsupported multi-layer or non-2D image data where the parser can produce such metadata.
- Correct RGBA8 output size and channel order.

Keep these tests in the runtime test suite; do not claim sprite rendering is visually accepted solely because parsing tests pass.

## 4. Historical candidate validation — re-run Windows CI only if that code is intentionally reintroduced

No workflow changes are expected to be required for these two compiler errors. The three Windows workflows already trigger on pushes to `main` when their relevant source paths change. Confirm the live workflow files on `main` before relying on this trigger.

Only if the corresponding candidate features are deliberately reintroduced later, and only after implementing them against current main:

1. Run **Windows Editor Build**. Require compile and all editor CTest tests to pass.
2. Run **Windows Runtime Build**. Require runtime and test targets to compile, all runtime CTest tests to pass, and the runtime package artifact to upload.
3. Run **Windows Installer Build**. Require the combined editor/runtime build, all engine tests, updater tests, staging, Inno Setup compilation, install/CLI smoke test, uninstall, and external user-data preservation check to pass.
4. Inspect the logs for warnings that affect image decoding, shader creation, texture upload, packaging or dependency deployment. A green top-level job is necessary but does not replace the manual visual checks in `docs/PHASE_2_OWNER_ACCEPTANCE.md`.
5. Update the PR description and `docs/PROGRESS.md` only with the exact outcomes that actually occurred. Record run URLs and distinguish compile success, automated test success, artifact packaging, and owner manual acceptance.

## 5. Scope boundaries and merge gate

- PR #9 is closed without merge. Do not merge it or cherry-pick the entire unreviewed branch. The remote feature branch still requires deletion; the connected GitHub actions available in this session expose ref creation/update but not ref deletion.
- Do not merge this PR merely because it compiles. The renderer, sprite textures, editor resize behavior, dock/panel state, color persistence, Recent Uploads and safe deletion still require the manual acceptance recorded in `docs/PHASE_2_OWNER_ACCEPTANCE.md`.
- Static imported image rendering is the current sprite scope. Animated GIF playback and sprite-sheet animation are not included.
- The offline updater apply engine remains governed by `docs/OFFLINE_UPDATER_APPLY_IMPLEMENTATION_PLAN.md`; this repair does not implement extraction, transactional apply or rollback.
- The PC Explore Button is deliberately excluded. Its intended behavior must be recovered from Akanni's original description before assigning it a phase or changing code.
- All new Veyra implementation commits for this work are to land directly on `main`, following the owner’s direction.

## 6. Completion record

| Gate | Status |
|---|---|
| Mainline plan committed to `main` before implementation | Complete |
| Candidate-only Qt GUI dependency failure | Not a main defect; candidate abandoned |
| Candidate-only bimg API failure | Not a main defect; candidate abandoned |
| Focused image-decoder tests added | Not started |
| Windows Editor Build and tests pass | Not verified |
| Windows Runtime Build and tests pass | Not verified |
| Windows Installer Build and packaging smoke test pass | Not verified |
| PR source review completed | Not verified |
| Owner GUI acceptance recorded | Not verified |
| PR #9 merged | No — retire/close it |

**Next permitted implementation step:** start with Issue #4 on the current `main` source. Do not apply the historical QColor/bimg repairs as standalone changes, do not merge PR #9, and do not start updater or PC Explore Button work within the editor fixes.
