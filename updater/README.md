# Veyra Updater

**Current status:** Windows x64 signed-manifest verifier and safe ZIP payload-staging prototype (0.1.0 development).

## Current capabilities

- Validates the local release manifest against the strict schema-v2 contract.
- Verifies the detached Ed25519 signature using a trusted public key supplied by a trusted local caller.
- Checks the package byte size and SHA-256 digest.
- Stages a verified raw package with `verify-local`.
- Inspects ZIP payloads using the pinned libarchive reader and no outer compression filters.
- Requires every archive file to match the signed inventory exactly by relative path, size and SHA-256.
- Rejects absolute/traversal/unsafe paths, links, encrypted and non-regular entries, duplicate Windows paths, unlisted files, missing files and excessive expanded size.
- Extracts only into a new release-specific staging folder; it never overwrites an existing staging directory or modifies the active installation.
- Provides read-only `inspect-install` validation for the expected per-user application layout, including canonical paths, reparse-point rejection and user-profile/data-folder protection.

## ZIP payload contract

- Payload roots are restricted to `editor/` and `runtime/`.
- Version-1 bundles use ZIP STORE entries. No archive compression filters, TAR, 7z, RAR, nested archives or archive-provided executable actions are enabled.
- Inventory entries are regular files only. ZIP directory entries are permitted only when they are parents of signed inventory paths.
- The complete archive is inspected before extraction. Extraction is then performed in a second pass into a fresh staging tree, and each resulting file is hashed again.
- A failed extraction removes only the staging tree created by that attempt.

## CLI

The trusted key must be supplied by trusted local configuration. Do not copy a public key from the manifest or update bundle.

```powershell
VeyraUpdater.exe verify-local --manifest manifest.json --package payload.zip --staging-dir .\staging --key-id <trusted-id> --public-key-hex <64-hex>
VeyraUpdater.exe stage-bundle --manifest manifest.json --package payload.zip --staging-dir .\staging --key-id <trusted-id> --public-key-hex <64-hex>
```

`verify-local` verifies and stages the package file. `stage-bundle` additionally validates and extracts the ZIP inventory into a fresh `veyra-engine-<version>.payload` folder. `inspect-install` checks an existing installation layout without changing it.

## Not implemented yet

The updater can now inspect the expected installation layout, but it does not yet authenticate installed file contents or replace files. It does not create transaction backups or journals, apply updates, recover after interruption, perform rollback, coordinate editor/runtime processes, or restart the editor. It does not download remote updates or provide an integrated UI.

**Do not use this prototype to update a real installation.** The active installation is not modified by the current commands.

## Security requirements

- The trusted public key must come from trusted local configuration. Never trust a key supplied by the update bundle or manifest.
- Keep private release signing keys outside this repository and outside CI logs.
- Reject invalid signatures and package digest/size mismatches before staging.
- Preserve the separation between application files and user projects/settings.
- Never execute commands or scripts supplied by an update archive.
- Do not add apply/rollback until installation discovery, transaction journaling, recovery and fault-injection tests are in place.

## Build and test (Windows x64)

```powershell
cmake -S updater -B build/updater -A x64 -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build/updater --config Release --parallel 2
ctest --test-dir build/updater -C Release --output-on-failure --verbose
```

The Windows Updater Build workflow compiles the verifier, ZIP staging code and archive safety tests, then packages the current CLI prototype.
