# Veyra Engine — Progress Tracker

**Last updated:** 2026-12-24  
**Updated by:** Aether (manager)

This tracker separates implementation, automated verification, and owner-side manual acceptance. A green build is not treated as a visual or end-to-end GUI test.

## Overall status

| Area | Current state |
|---|---|
| Shared engine layout | **Verified** — editor and runtime are separate subprojects under `engine/` |
| Editor | Qt 6 editor; Windows Editor Build passes; prior manual editor smoke test passed |
| Scene authoring | Rectangle, circle, triangle, and imported sprite authoring verified |
| Direct manipulation | Eight selection handles for move/resize implemented; Issue #4 resize coordinate fix **owner visual PASS 2026-12-24** (CI Build #87 + owner check). SAC/unsigned install limitation remains separate. |
| Scene persistence | Versioned `.vscene` v1 loader/save validation in place |
| Runtime base | Qt-free SDL3 runtime; owner confirmed window open and Escape/window-close exit on 2026-11-09 |
| CPU scene geometry | Rectangle/circle/triangle mesh generation implemented; Windows Runtime Build #20 passed |
| bgfx renderer | Implemented and corrected (2026-11-20); Windows Runtime/Installer builds passed; **owner visual acceptance still pending** |
| Editor Run/Stop | F5 / Shift+F5, QProcess launch, owned-process stop, output dock implemented; Windows Editor Build passed; **owner manual acceptance still pending** |
| Branding | Canonical Veyra icon (SVG → ICO) integrated into editor and installer workflows (2026-11-28) |
| Installer | Inno Setup per-user prototype; silent install/uninstall and external-data preservation CI passed; updater included; owner clean-machine GUI acceptance still pending (SAC blocks unsigned components) |
| Updater | Local manifest verifier/stager and Phase 1 staging foundation on main; **installation apply/transaction journal/rollback not implemented** |
| Release/update service | Not complete — no remote downloader, transactional apply helper, rollback, release endpoint, or production release key |
| Website About section | Implemented; website CI passed; live click-through remains owner-side |

## Phase 2 acceptance still open

| Checkpoint | Remaining evidence |
|---|---|
| Runtime renderer | Owner must run packaged sample and confirm shapes render correctly |
| Editor Run/Stop | Owner must manually save a scene, run it from editor, see runtime window, then stop it |
| Editor direct manipulation | Issue #4 resize owner visual **PASS 2026-12-24**. |
| Installer | Clean-machine GUI install under Smart App Control still fails for program launch (unsigned); SAC off used for testing |
| Updater | ZIP extract/staging advanced; transactional apply and rollback not complete |
| End-to-end | Install → edit/save → Run/Stop → update/rollback → uninstall/reinstall not yet passed |

**Phase 2 is not marked complete yet.**

## GitHub follow-up tasks

- #4 Fix resize-handle coordinate-space mismatch — **CI + owner visual PASS 2026-12-24; closing**
- #5 Improve editor dock layout and View > Panels — open, owner testing required
- #6 Recent Uploads panel and safe sprite asset deletion — open, owner testing required
- #7 Per-object color editing and scene persistence — open, owner testing required
- #8 Native runtime texture rendering for sprites — open, owner testing required after confirmed Runtime CI

## 2026-12-24 — Issue #4 owner visual acceptance (Aether)

- Owner (Akanni) confirmed **PASS** on Issue #4 viewport resize after running the packaged editor.
- Test conditions: Windows 11; Smart App Control temporarily turned off so the installed program could launch. Installer itself succeeded; SAC had blocked part of the app when enabled.
- Visual result: original 100×100 @ (0,0) resize no longer jumps to extreme coordinates or collapses incorrectly; owner reported PASS.
- Prior automated evidence: Windows Editor Build #87 (viewport interaction test + CTest) at tested SHA `5f2036d` / run context recorded previously.
- **Issue #4 acceptance gates met:** plan, implementation, CI, owner visual. Issue closed as completed.
- **Not claimed:** clean-machine install under Smart App Control / unsigned binary trust.
- Issues #5–#8 remain open and still require owner manual testing.
- Next critical path: owner checks for #5–#7 and/or resume updater apply/rollback engineering priority.

## Historical note

Full chronological implementation history through 2026-12-20 remains in git history prior to the temporary PLACEHOLDER incident and is summarized in MANAGER_NOTES and prior commits. This file was restored 2026-12-24 with current honest status after a mistaken placeholder push was corrected.
