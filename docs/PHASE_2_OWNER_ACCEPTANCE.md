# Phase 2 — Owner Acceptance Checklist

This document separates checks that can run in GitHub Actions from checks that require a Windows desktop or a live browser. Do not mark an item complete based on compilation alone.

## 1. Runtime visual acceptance

**Prerequisite:** use the newest `veyra-runtime-windows-x64` artifact from a successful Windows Runtime Build for the current main commit. Do not use an artifact produced before the bgfx target/CMake fixes.

1. Extract the runtime package to a clean folder.
2. Open PowerShell in that folder.
3. Run:
   ```powershell
   .\VeyraRuntime.exe .\first-scene.vscene
   ```
4. Confirm the 1280×720 runtime opens and visibly draws the sample rectangle, circle, and triangle.
5. Confirm the triangle's rotation and all three object positions/dimensions look consistent with the editor scene.
6. Resize the window several times and confirm rendering follows the new client size.
7. Test at least one imported PNG, JPEG, BMP, GIF, and WebP sprite from the scene's `Assets/` folder. Static rendering is expected; animated GIF playback is not part of this change.
8. Change the fill color of a rectangle, circle, and triangle in the editor, save the scene, and confirm the runtime displays the same colors.
9. Resize the window several times and confirm rendering follows the new client size.
10. Press Escape and repeat by closing the window's close button; both must exit cleanly.
11. If the app fails, copy the console output and the exact artifact/run URL into the result below.

| Result | Record |
|---|---|
| Runtime artifact / workflow run | |
| Rectangle visible | ☐ Pass / ☐ Fail |
| Circle visible | ☐ Pass / ☐ Fail |
| Triangle visible with expected rotation | ☐ Pass / ☐ Fail |
| Imported PNG / JPEG / BMP / GIF / WebP sprites visible | ☐ Pass / ☐ Fail |
| Custom object colors match the editor | ☐ Pass / ☐ Fail |
| Resize remains correct | ☐ Pass / ☐ Fail |
| Escape exits cleanly | ☐ Pass / ☐ Fail |
| Window close exits cleanly | ☐ Pass / ☐ Fail |
| Notes / error output | |

Sprite texture rendering and custom primitive colors are implemented on the current feature branch; record the visual result above only after testing the matching successful build artifact.

## 2. Editor usability, color, and asset acceptance

Use the newest successful Windows Editor Build or combined Installer Build from the feature branch.

1. Select a primitive and drag each of the eight resize handles in both directions. Confirm the object stays anchored at the opposite edge and does not jump across the scene.
2. Repeat with a rotated object and an object with non-uniform scale. Confirm width/height and position update correctly in the Inspector.
3. Dock Inspector on the right, left, and top. Confirm its layout reflows and does not leave a tall strip of empty fields.
4. Hide and restore Scene Hierarchy, Inspector, Asset Browser, Recent Uploads, and Output independently through View → Panels.
5. Restart the editor and confirm the last dock arrangement and visibility are restored; use View → Reset Layout to restore defaults.
6. Import PNG, JPEG, BMP, GIF, and WebP images. Confirm Recent Uploads shows previews and image details, then close and reopen the scene and confirm the list is rebuilt.
7. Change colors on multiple primitive objects, save, reopen, and verify each color remains.
8. Delete an unused sprite and choose to remove its copied file; verify the file disappears from the scene Assets folder. Delete one of two sprites sharing an image and verify the shared file is retained.
9. Use the Recent Uploads context menu to remove an unused asset; verify a referenced asset cannot be removed until its scene references are deleted.

| Result | Record |
|---|---|
| Eight resize handles and opposite-edge anchoring | ☐ Pass / ☐ Fail |
| Rotated / non-uniform resize | ☐ Pass / ☐ Fail |
| Inspector dock reflow | ☐ Pass / ☐ Fail |
| Every panel independently toggleable | ☐ Pass / ☐ Fail |
| Dock layout restored after restart | ☐ Pass / ☐ Fail |
| Recent Uploads preview and reopen refresh | ☐ Pass / ☐ Fail |
| Colors persist across save/reopen | ☐ Pass / ☐ Fail |
| Safe sprite file cleanup / shared reference protection | ☐ Pass / ☐ Fail |
| Notes / screenshots | |

## 3. Editor Run/Stop acceptance

**Prerequisite:** use the newest combined installer artifact from a successful Windows Installer Build for the current main commit.

1. Install Veyra Engine in a clean Windows user account or test VM.
2. Open Veyra Editor.
3. Create a scene containing a rectangle, circle, and triangle; save it as a `.vscene` file.
4. Change one object and press F5. Confirm the editor saves the scene and launches the runtime.
5. Confirm the runtime shows the saved scene, not an older copy.
6. Return to the editor and press Shift+F5. Confirm only the runtime process started by this editor closes.
7. Confirm runtime output and exit status appear in the Output dock.
8. Try Run with a missing runtime executable (for example, temporarily point `VEYRA_RUNTIME_PATH` to a missing file) and confirm a clear error is shown.
9. Close the editor while runtime is running; confirm the editor closes its child runtime process.

| Result | Record |
|---|---|
| Installer artifact / workflow run | |
| Save → F5 opens correct scene | ☐ Pass / ☐ Fail |
| Shift+F5 stops owned runtime | ☐ Pass / ☐ Fail |
| Output dock captures logs and exit | ☐ Pass / ☐ Fail |
| Missing-runtime message is clear | ☐ Pass / ☐ Fail |
| Editor close stops owned runtime | ☐ Pass / ☐ Fail |
| Notes / error output | |

## 4. Installer acceptance

Automated workflow already exercises silent install, required application files/CLI help, silent uninstall, and preservation of a project marker outside the application folder. Additional owner checks:

1. Install on a clean Windows x64 VM/user account.
2. Launch the editor and launch the included runtime sample.
3. Install the same version again or run Repair (if exposed by Inno Setup) and confirm the install remains healthy.
4. Test an upgrade from the previous available Veyra version if that version is still available.
5. Confirm projects/assets outside the application folder remain untouched.
6. Uninstall and confirm the external projects remain.

| Result | Record |
|---|---|
| Clean install and editor launch | ☐ Pass / ☐ Fail |
| Runtime sample launch | ☐ Pass / ☐ Fail |
| Repair/reinstall | ☐ Pass / ☐ Fail |
| Upgrade | ☐ Pass / ☐ Fail / ☐ Not available |
| User project preservation | ☐ Pass / ☐ Fail |
| Uninstall | ☐ Pass / ☐ Fail |
| Notes / Windows version | |

## 5. Website acceptance

Open the production Veyra website, click **About Veyra**, and confirm it scrolls to the actual About section at `#about` on desktop and mobile-sized layouts.

| Result | Record |
|---|---|
| Production URL / deployment | |
| About navigation works | ☐ Pass / ☐ Fail |
| Mobile layout works | ☐ Pass / ☐ Fail |

## 6. Updater scope and production gate

The current Windows updater executable is a **local verification/staging prototype**. Its Windows CI passes the test signature, package size/SHA-256, tampering rejection and safe local staging tests. It does not perform remote download, archive extraction, installation replacement, rollback or production release discovery.

A production update service still needs a release endpoint, a fully conformant RFC 8785/JCS signed-payload implementation and tests, approved trusted-public-key provisioning, a separate apply helper, and transactional backup/rollback. Release signing has deliberately not been configured because it was deferred by the project owner. Do not point this prototype at real users as an auto-updater.

## Phase 2 completion decision

Phase 2 may be called complete only after:
- The renderer Windows build and its automated tests pass for the latest main commit.
- Sections 1–5 above have recorded passing owner results.
- The updater production gate is either implemented and verified or explicitly removed from Phase 2 scope by a documented project decision.

A blank runtime window, successful compile, or installer CLI smoke test does not satisfy visual or end-to-end acceptance.
