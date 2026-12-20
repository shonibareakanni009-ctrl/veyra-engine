# Veyra Offline Updater — Apply Engine Implementation Plan

**Status:** Phase 1 implementation in progress — signed ZIP inspection and safe payload staging are implemented on main; installation transaction/apply/rollback are not implemented.
**Target:** Windows x64, per-user Veyra installation, offline update bundles.
**Baseline:** VeyraUpdater.exe currently validates a local signed manifest, verifies the Ed25519 signature and package SHA-256/size, then copies the package into a staging directory. It does not extract or apply it.

## Phase map

| Phase | Scope | Exit condition |
|---|---|---|
| 0 — Verification foundation | Existing strict manifest, Ed25519, SHA-256, bounded hashing and staging | Existing security tests pass |
| 1 — Apply engine | Bundle inspection, safe payload staging, installation layout checks, backup, apply, validation and rollback | Automated tests prove successful update and rollback without touching user data |
| 2 — Updater experience | Standalone UI/CLI flow, progress and actionable errors, close/relaunch editor | User can select a local bundle and complete an update |
| 3 — Product integration | Installer packaging, Start Menu shortcut, editor Help menu launch, update history/version display | Installed product exposes the updater end-to-end |
| 4 — Release readiness | Windows CI transaction tests, clean-install/update/rollback smoke test, operator documentation | All acceptance criteria below pass |

Phase 0 is substantially implemented. Phase 1 is now active. The first implementation checkpoint is committed:
- Two-pass ZIP inspection and extraction against the signed per-file inventory.
- ZIP-only reader with no outer filter support; version-1 payloads are ZIP STORE entries.
- Rejection of unsafe paths, links, encrypted/non-regular entries, duplicate Windows paths, unlisted/missing files and expanded-size violations.
- Per-file size and SHA-256 re-verification after extraction into a fresh version-specific staging directory.
- No-overwrite behavior and cleanup of partial staging output on failure.

The current CLI exposes `stage-bundle`. It does not modify the active installation. Runtime CI evidence for the new archive tests is still pending; do not mark this checkpoint verified until Windows Updater Build and tests pass. The installation-root validation gate is now implemented as a read-only API and `inspect-install` CLI command, with tests for the documented per-user path, profile data, missing executables, filesystem roots and reparse points. Its Windows build/test result is pending. The remaining Phase 1 work is transaction journal/backup, apply, post-apply validation, crash recovery and rollback. Do not describe the updater as complete until Phases 1–4 pass.

## 1. Installed application layout

The current installer uses an application-owned directory with separate subdirectories:

- editor/ — Qt editor, including VeyraEditor.exe and its deployed Qt/runtime dependencies.
- runtime/ — VeyraRuntime.exe, renderer/runtime dependencies and sample scene.
- updater/ — standalone VeyraUpdater.exe, manifest schema and notices.
- User projects and settings are outside the application install directory and are not update payload destinations.

The updater must discover or receive the actual install root; it must not assume the current working directory. The initial implementation targets the existing per-user Inno Setup layout. It must reject an ambiguous or unsafe install root rather than guessing.

## 2. Offline bundle and payload contract

Keep the signed manifest as the trust authority. Evolve its schema deliberately and version it when adding required fields. A bundle must identify:

- Product: veyra-engine.
- Target version and release channel.
- Windows x64 platform/architecture.
- Minimum updater version.
- Package byte size and SHA-256 digest.
- Signed payload file inventory: normalized relative path, byte size and SHA-256 for every installed file.
- A stable release/key identifier; the trusted public key is provisioned with the installed updater, never accepted from the bundle.

The bundle uses a ZIP payload archive, with the signed manifest stored alongside it. The reader will use libarchive 3.8.11, pinned to upstream commit 03036ffa409a2aa1c5bbad35be2202641a040fda (the upstream v3.8.11 tag has a verified maintainer signature). The updater will explicitly enable only ZIP format and the unfiltered archive stream; it will not auto-detect or accept tar, 7z, RAR, or nested archive formats. Extraction is streaming, and every entry is inspected and checked against the signed file inventory before it is written. Windows support and the current stable release are documented by the upstream project: https://www.libarchive.org/ and https://github.com/libarchive/libarchive/releases/tag/v3.8.11.

### Archive rejection rules

Reject before modifying the active installation if any entry has:

- An absolute path, drive prefix, UNC path, parent traversal, alternate-stream syntax, or an empty/ambiguous normalized path.
- A symlink, hard link, reparse-point-like entry, device, FIFO, or other non-regular file type.
- A duplicate path after Windows case-insensitive normalization.
- A path outside the explicit application-owned roots (editor/, runtime/, and permitted updater-owned files).
- A file count, individual size, total expanded size, or compression ratio beyond documented limits.
- A size/hash mismatch against the signed inventory.

Do not support arbitrary scripts, commands, DLL registration hooks, or manifest-provided executable actions. The initial update payload must be data files and application binaries only.

## 3. Phase 1 — Transactional apply engine

Implement a testable core library separate from UI and process-launch code.

1. **Inspect installation:** canonicalize the install root, reject reparse-point/symlink traversal, verify expected Veyra layout and version metadata, and ensure the destination is not a filesystem root or user-data directory.
2. **Verify release:** validate strict manifest schema, trusted key ID, Ed25519 signature, package digest/size, product/platform/channel and version compatibility.
3. **Inspect archive:** enumerate and validate all entries before extraction; enforce resource limits and signed per-file inventory.
4. **Stage:** extract only validated regular files into a fresh staging directory on the same volume as the installation. Re-hash staged files. Never write directly into the active installation during verification.
5. **Prepare transaction:** create a unique backup directory for the application-owned files that will be replaced. Record a transaction journal with old/new versions, paths, hashes and current step. Flush/close journal writes before destructive operations.
6. **Apply:** use a controlled, deterministic replacement sequence. Preserve unrelated files and all external user data. Keep the updater executable outside the files it replaces in the first iteration, so the running updater never has to overwrite itself.
7. **Validate:** verify every installed file against the signed inventory; run a bounded, non-interactive version/health check for the editor and runtime where practical.
8. **Commit:** mark the transaction committed only after all checks pass. Retain a clearly bounded previous-version backup until the next successful launch or an explicit cleanup policy.
9. **Rollback:** on any failure, restore the prior application-owned files from backup, verify restored hashes, record the failure and return a non-zero exit code. If rollback itself fails, preserve the backup and journal and show the exact recovery location.

The transaction must be idempotent and recoverable after process termination or power loss. On next updater launch, detect an incomplete journal and offer/perform deterministic recovery before accepting another update.

## 4. Process coordination and restart

- The updater must run as a separate process from the editor.
- Ask the user to save work and close the editor/runtime; do not silently terminate active work.
- Detect remaining Veyra processes and wait with a bounded timeout. If still running, stop and explain which process must be closed.
- Do not replace a running executable.
- After successful apply and validation, launch editor/VeyraEditor.exe with a safe working directory.
- Do not auto-launch the editor after a failed update or failed rollback.
- First implementation keeps updater/VeyraUpdater.exe stable and outside the update payload. Updating the updater itself is a later, separately designed bootstrapper task.

## 5. Phase 2 — User experience

Provide a standalone Windows updater experience with:

- Select Offline Update Bundle.
- Installed version and target version/channel/release notes.
- Verify and Install actions with explicit confirmation.
- Progress/status for verification, staging, backup, apply, validation and restart.
- Clear failure details and recovery/rollback status.
- A command-line mode for CI and diagnostics; no secrets or private keys in command arguments or logs.

## 6. Phase 3 — Product integration

- Package the updater and its trusted public-key configuration with the installer.
- Add a Start Menu shortcut named Veyra Updater.
- Add an editor Help-menu action to launch the standalone updater and pass only the validated install root.
- Keep the editor's existing user data outside the application install directory.
- Add version/update history only after the transaction journal and installed version source are stable.
- Update installer README and user documentation to explain offline bundle use and recovery.

## 7. Release-key and signing boundary

- Ed25519 manifest signing is mandatory for update authenticity.
- The private release key is generated and retained by the release owner outside the repository and CI; never commit it or print it in logs.
- Only the public key and key ID are installed as trust configuration.
- Add a local release-bundle signing tool only after the manifest and payload format are finalized.
- Windows Authenticode signing of EXE/installer files remains deferred, as requested. It is separate from Ed25519 update-manifest signing.

## 8. Test strategy

Automated tests must cover:

- Valid signed bundle updates a temporary fake Veyra installation.
- Invalid signature, wrong key ID, wrong product/platform/channel and incompatible version are rejected.
- Package tampering and per-file hash/size mismatch are rejected.
- Traversal, absolute paths, drive/UNC paths, alternate streams, duplicate case-insensitive names, symlinks and non-regular entries are rejected.
- Archive bombs/resource-limit violations are rejected.
- Existing app files are backed up and replaced on success.
- A simulated failure at every destructive transaction step triggers rollback.
- A crash/incomplete journal is recovered safely.
- User projects/settings outside the install root remain unchanged.
- A running editor/runtime blocks apply without force-killing user work.
- Successful apply restarts the editor; failed apply does not.

CI must build with MSVC x64 and run the full test suite. Installer smoke tests must install a clean copy, apply a locally generated test update, verify the new version and preserved user data, then exercise rollback. CI test signing keys must be ephemeral test-only keys and must never be treated as production trust roots.

## 9. Definition of done

The updater is only called functional when a real Windows test installation can apply a valid offline bundle, replace the editor/runtime files, preserve user data, restart successfully, reject tampered bundles without changing the installation, and restore the previous working version after a deliberately induced failure.

A successful compile, CLI help check, or manifest-verification test alone does not satisfy this definition.


## Phase 1 implementation checkpoint — signed ZIP extraction (2026-12-20)

**Code scope committed to `main`:** `payload_archive.h/.cpp`, `payload_archive_tests.cpp`, CLI `stage-bundle`, and updater CMake wiring.

**Safety design:**
- Verify the complete archive's declared size and SHA-256 before opening it.
- First pass enumerates every ZIP entry and checks the whole inventory before creating any extraction directory.
- Only ZIP format is enabled; no auto-detected TAR/7z/RAR or outer filters are accepted.
- File entries must be regular files. Hardlinks, symlinks and encrypted entries are rejected.
- Every file path must be an allowed `editor/` or `runtime/` relative path, exactly match inventory casing and be unique under Windows case-insensitive comparison.
- Directory entries are allowed only for implied inventory parent folders.
- Archive entry count and total expanded bytes are bounded; each file's declared and written size must match inventory.
- Second pass writes into a newly created version-specific directory with no reparse-point components and CREATE_NEW file semantics. Existing stage directories/files are never overwritten.
- Each extracted file is hashed again. The source archive digest is rechecked after extraction.
- Any failure removes the new staging tree only; no live installation paths are opened for writing.

**Automated test coverage added:** valid editor/runtime payload, traversal, unlisted entry, symlink, case-insensitive duplicate, missing inventory file, post-extraction hash mismatch, non-ZIP input, and existing-stage overwrite refusal.

**Current gate:** Windows Updater Build and archive test results must pass at the recorded commit before this checkpoint is called verified. This checkpoint does not implement installation discovery, backup, apply, journaling, rollback, recovery, process coordination or restart.
