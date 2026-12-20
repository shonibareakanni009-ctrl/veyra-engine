/**
 * @file payload_archive.h
 * @brief Safe extraction of a signed Veyra ZIP payload into a fresh staging folder.
 */
#pragma once

#include "manifest_verifier.h"

#include <filesystem>
#include <string>

namespace Veyra::Updater
{
/**
 * Verify the signed package digest, inspect every ZIP member against the
 * manifest inventory, then extract regular files into a new, non-existing
 * directory below stagingParent. The active installation is never modified.
 *
 * Version-1 bundles support ZIP STORE entries only. The reader enables only
 * the ZIP format and no outer compression filters.
 */
[[nodiscard]] bool extractVerifiedPayloadArchive(
    const std::filesystem::path& packagePath,
    const ReleaseManifest& manifest,
    const std::filesystem::path& stagingParent,
    std::filesystem::path& extractedDirectory,
    std::string* error = nullptr);
} // namespace Veyra::Updater
