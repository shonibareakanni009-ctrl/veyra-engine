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

**Date:** 2026-12-24

**Stage:** Phase 2 — Runtime, installation, and update foundation — CURRENT

**Reality check:**
- Phase 1 remains verified.
- Issue #4 (viewport resize) closed 2026-12-24: CI Build #87 + owner visual PASS.
- Owner visual/manual acceptance still open for renderer detail, Run/Stop, clean-machine install under SAC, and Issues #5–#8.
- Offline updater apply/extract/rollback is not complete.
- Full end-to-end path has not passed.
- Smart App Control on Windows 11 blocks part of the installed app when enabled (unsigned components). Installer succeeds; program launch required SAC off for testing.

**Honest assessment:**  
Phase 2 implementation is advanced. Phase 2 is not complete. #4 is closed; remaining acceptance and updater apply work still gate the phase.

---

## Team

- **Owner / Lead:** Akanni
- **Manager:** Aether
- **New staff (2026-11-03):** 2 new staff members joined (details to be recorded)

---

## Active Focus (as of 2026-12-24)

1. Owner manual testing for Issues #5–#8 (or explicit deferral)
2. Continue offline updater Phase 1 apply-engine work (transactional apply/rollback)
3. Decide treatment of unsigned / Smart App Control install limitation
4. Keep documentation honest and current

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
| 2026-12-24 | Close Issue #4 | CI + owner visual PASS recorded | Active |
| 2026-12-24 | Keep Engine as sole critical path vs ecosystem expansion | Protect Phase 2 delivery discipline | Active |
| 2026-12-24 | SAC/unsigned launch is a known Phase 2 limitation | Installer works; program blocked under SAC | Active |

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


## 2026-12-20 owner direction — main-only development

- Akanni corrected the workflow: do not create or continue feature branches for Veyra work; all further implementation commits are to be made directly on `main`.
- PR #9 (`fix/editor-assets-colors-runtime-sprites`) was closed without merging. Its candidate code and its CI errors are not part of `main`; do not merge or cherry-pick the entire branch.
- The current main-branch source was rechecked. The PR-only `QColor` test-target error and bimg `imageParse` mismatch are not defects in the current main source: main does not yet implement those color and runtime-sprite features.
- The remote feature branch still exists because the connected GitHub actions available to Aether do not expose branch deletion. Do not claim it has been deleted; delete it through GitHub's branch controls.
- Mainline task order remains: #4 viewport resize correctness; #5 compact Inspector and panel controls; #6 Recent Uploads and safe asset deletion; #7 per-object colors; #8 runtime sprite textures as a separately scoped renderer task.
- For each mainline task, document the plan on main before implementation, test the focused behavior, run the relevant Windows workflows, record exact evidence, and commit the result directly to main.


## 2026-12-20 owner test handoff and active development priority

- Issues #4–#8 remain open and are explicitly documented as **WAITING FOR OWNER TESTING**. Automated evidence is recorded with exact commit/workflow identifiers; it is not being used as a substitute for Akanni's visual/manual acceptance.
- Aether does not need to be available for the developer to continue the already-approved Phase 2 engineering work. The owner authorized the assistant to edit production code directly, commit on `main`, run tests and repair defects within the requested scope. This supersedes the historical note above that Akanni alone writes code; Aether remains the manager/test coordinator role.
- The updater Phase 1 apply-engine work remains the next active agenda item. The first implementation checkpoint adds signed-inventory ZIP inspection and non-destructive extraction into a fresh staging folder. The work is not verified until the current Windows Updater Build and new archive safety tests pass.
- Next implementation order: canonical installed-root/layout validation; per-version transaction workspace and durable journal; backup of only application-owned files; controlled apply; installed-inventory validation; rollback/recovery and fault injection. Keep user projects/settings outside the application install root.
- Do not claim updater apply/rollback functionality or Phase 2 completion until the relevant Windows build, tests and owner acceptance gates pass.


## 2026-12-24 — Issue #4 closed with evidence

- Owner visual acceptance: **PASS** (Akanni, 2026-12-24).
- Automated evidence: Windows Editor Build #87 viewport interaction tests + CTest.
- Issue #4 closed as completed.
- SAC note recorded: clean-machine launch under Smart App Control is still not accepted; testing used SAC off.
- Issues #5–#8 remain open, waiting for owner testing.
- Ecosystem blueprint (VEYRA-STRAT-001) reviewed earlier same day: approved for strategy documentation only; Engine remains critical path.
