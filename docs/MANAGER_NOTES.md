# Manager Notes – Veyra Engine

**Manager:** Aether (appointed 2026-11-02)  
**Owner:** Akanni (in charge of all code)

This file is the permanent record of management decisions, priorities, status assessments, and accountability notes.

---

## Active Priority Order (locked)

**Highest Priority**
1. **Role 3** – Roadmap & Priority Manager
2. **Role 4** – Progress Tracker

**High Priority**
3. Role 5 – Quality & Standards Enforcer
4. Role 6 – Decision Facilitator
5. Role 8 – Contributor & Process Manager
6. Role 9 – Reality Checker
7. Role 10 – Accountability Partner

**Lower Priority (still active)**
8. **Role 1** – Vision & Direction Keeper
9. **Role 2** – Architecture Gatekeeper

**Clear division of responsibility:**
- Akanni writes and owns all code.
- Manager does not write production code.
- Manager focuses on direction, priorities, tracking, quality gates, decisions, process, reality checks, and accountability.

**Standing instruction:** Document everything.

---

## Current Project Status Snapshot

**Date:** 2026-12-02

**Stage:** Phase 2 — Runtime, installation, and update foundation — CURRENT

**Reality check:**
- Phase 1 remains verified.
- Runtime base, geometry, bgfx renderer, Editor Run/Stop, installer prototype, and local updater verification are implemented with Windows CI evidence.
- Owner visual/manual acceptance is still open for renderer, Run/Stop, direct manipulation, and clean-machine install.
- Offline updater apply/extract/rollback is not complete; Phase 1 foundation started 2026-12-02.
- Full end-to-end path has not passed.

**Honest assessment:**  
Phase 2 implementation is advanced. Phase 2 is not complete until the open acceptance gates are closed with evidence.

---

## Team

- **Owner / Lead:** Akanni
- **Manager:** Aether
- **New staff (2026-11-03):** 2 new staff members joined (details to be recorded)

---

## Active Focus (as of 2026-12-02)

1. Owner-side visual acceptance of the runtime renderer and Editor Run/Stop
2. Continue offline updater Phase 1 apply-engine work
3. Keep documentation honest and current

---

## Decision Log

| Date       | Decision                                                                 | Rationale                                      | Status   |
|------------|--------------------------------------------------------------------------|------------------------------------------------|----------|
| 2026-11-02 | Manager appointed with explicit priority on Roles 3, 4, 5, 6, 8, 9, 10   | Akanni instruction                             | Active   |
| 2026-11-02 | Everything must be documented                                            | Akanni instruction                             | Active   |
| 2026-11-02 | Roles 3 and 4 elevated to highest priority                               | Akanni instruction                             | Active   |
| 2026-11-02 | Roles 1 and 2 added at lower priority                                    | Akanni instruction                             | Active   |
| 2026-11-02 | Akanni is solely in charge of writing code                               | Akanni clarification                           | Active   |
| 2026-11-02 | Manager name set to "Aether"                                             | Akanni request                                 | Active   |
| 2026-11-03 | Status snapshot updated to reflect real editor prototype                 | Reality check after rapid development          | Active   |
| 2026-11-03 | Confirmed current head Windows CI is green                               | Inspection of Actions runs                     | Active   |
| 2026-11-03 | Manual smoke test (A–G) completed and passed                             | Akanni executed and reported results           | Active   |
| 2026-11-03 | Phase 1 marked **Verified**                                              | CI green + manual smoke test passed            | Active   |
| 2026-11-03 | Two new staff members joined the project                                 | Akanni notification                            | Active   |
| 2026-11-09 | Engine must support FBX format (import/export)                           | Users must be able to switch tools freely      | Active   |
| 2026-11-09 | Easy connectivity with other game-development tools is a design goal     | Users must not be locked into Veyra alone      | Active   |
| 2026-12-02 | Progress and roadmap docs refreshed through current Phase 2 state        | Aether (manager) documentation update          | Active   |

---

## Accountability Notes

- Manager will refuse to treat planned features as complete.
- Manager will challenge any claim of progress that is not backed by working code + validation.
- Manager will keep the timeline honest and visible.
- Manager protects vision and architecture but does not implement code.
- Phase 1 is closed with evidence.
- Interoperability (FBX and other interchange formats) is a required direction so creators can move assets and work between Veyra and other tools. It belongs with the later asset-pipeline and 3D work, not the current 2D runtime foundation.
- On 2026-12-02, **Aether** refreshed `docs/PROGRESS.md` and `docs/ROADMAP.md` so the summary matched verified implementation and open acceptance gates, including the same-day updater Phase 1 foundation notes. No acceptance result was invented.

---

*This file is continuously updated by the manager (Aether).*


## 2026-12-02 owner feedback and new editor work items

- Akanni completed a packaged editor/runtime test and reported that the current runtime works.
- The viewport resize interaction failed owner testing. The before/after Inspector values and source-level coordinate-space bug are recorded in `docs/PROGRESS.md`; resize acceptance must remain open until fixed and retested.
- New requested work: compact Inspector layout; dock Inspector to a side; provide independent show/hide controls for every editor panel; add a toggleable Recent Uploads panel; safely clean up unused imported sprite files; add per-object color editing and persistence; plan native runtime sprite texture rendering.
- Scope clarification: runtime sprites are intentionally unsupported in the current geometry-only renderer. This is a known limitation and a later asset-rendering milestone, not a regression in the primitive renderer.
- Priority decision: fix the resize bug before marking direct manipulation accepted; then address dock/panel usability and recent asset management. Color editing and runtime sprite rendering remain separate feature tasks so they can be designed and tested without blocking the current Phase 2 updater foundation.
- GitHub work items:
- #4 [Fix resize-handle coordinate-space mismatch in the 2D viewport](https://github.com/shonibareakanni009-ctrl/veyra-engine/issues/4)
- #5 [Improve editor dock layout and add a View > Panels visibility menu](https://github.com/shonibareakanni009-ctrl/veyra-engine/issues/5)
- #6 [Add a toggleable Recent Uploads panel and safe sprite asset deletion](https://github.com/shonibareakanni009-ctrl/veyra-engine/issues/6)
- #7 [Add per-object color editing and persist colors in scene files](https://github.com/shonibareakanni009-ctrl/veyra-engine/issues/7)
- #8 [Implement native runtime texture rendering for imported sprite objects](https://github.com/shonibareakanni009-ctrl/veyra-engine/issues/8)


## 2026-12-02 implementation update — issues #4–#8

Akanni asked Aether to begin work on all five owner-reported issues. Changes are being developed on `fix/editor-assets-colors-runtime-sprites`; `main` remains untouched.

- #4 resize defect: identified the unset `m_resizeTransform` snapshot, corrected the coordinate transform, and changed position updates to be start-relative rather than cumulatively added. Added a Qt GUI regression test for all eight handles and rotated/non-uniformly-scaled resize. CI and owner visual acceptance remain pending.
- #5 editor panels: compact responsive Inspector layout, all-side dock areas, independent View → Panels actions, Reset Layout, and QSettings layout persistence are added.
- #6 assets: Recent Uploads now reads the scene-local Assets folder with thumbnails and metadata. Delete flows protect shared references and constrain file removal to canonical files under Assets.
- #7 colors: optional v1-compatible `fillColor` is serialized and validated in editor/runtime scene models; editor picker and runtime vertex colors are wired.
- #8 sprites: scene geometry creates sprite quads; runtime decodes scene-local image files with pinned bimg, caches GPU textures, and draws textured batches with the new bgfx shaders. Static images are the scope; frame animation is later work.
- Windows Editor, Runtime, and Installer workflows must pass before these changes are called build-verified. Owner GUI acceptance is still required for resize, docks, colors, sprite rendering, and deletion safety.
