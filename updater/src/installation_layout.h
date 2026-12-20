/**
 * @file installation_layout.h
 * @brief Fail-closed discovery and validation of an installed Veyra application root.
 */
#pragma once

#include <filesystem>
#include <string>

namespace Veyra::Updater
{
struct InstallationLayout
{
    std::filesystem::path root;
    std::filesystem::path editorDirectory;
    std::filesystem::path runtimeDirectory;
    std::filesystem::path updaterDirectory;
    std::filesystem::path editorExecutable;
    std::filesystem::path runtimeExecutable;
    std::filesystem::path updaterExecutable;
};

/**
 * Validate a complete Veyra installation layout before any future apply step.
 *
 * Rejects filesystem roots, UNC paths, reparse-point path components, missing
 * application-owned directories/executables, and roots located inside the
 * current user's profile unless they are the default per-user install path.
 */
[[nodiscard]] bool inspectInstallationRoot(
    const std::filesystem::path& requestedRoot,
    InstallationLayout& layout,
    std::string* error = nullptr);
} // namespace Veyra::Updater
