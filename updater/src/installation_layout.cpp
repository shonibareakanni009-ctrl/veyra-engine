/**
 * @file installation_layout.cpp
 * @brief Windows-specific validation of the per-user Veyra installation tree.
 */
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "installation_layout.h"

#include <algorithm>
#include <cstdint>
#include <cwctype>
#include <string>
#include <system_error>
#include <utility>

namespace Veyra::Updater
{
namespace
{
bool fail(std::string* error, std::string message)
{
    if (error != nullptr) *error = std::move(message);
    return false;
}

std::filesystem::path environmentPath(const wchar_t* name)
{
    const DWORD required = GetEnvironmentVariableW(name, nullptr, 0U);
    if (required == 0U || required > 32768U) return {};
    std::wstring value(static_cast<std::size_t>(required), L'\0');
    const DWORD written = GetEnvironmentVariableW(name, value.data(), required);
    if (written == 0U || written >= required) return {};
    value.resize(written);
    return std::filesystem::path(value);
}

std::wstring foldedPath(const std::filesystem::path& path)
{
    std::wstring value = path.lexically_normal().wstring();
    std::transform(value.begin(), value.end(), value.begin(),
        [](wchar_t ch) { return static_cast<wchar_t>(std::towlower(ch)); });
    while (value.size() > 3U &&
           (value.back() == L'\\' || value.back() == L'/'))
        value.pop_back();
    return value;
}

bool isSameOrChildPath(const std::filesystem::path& candidate,
                       const std::filesystem::path& parent)
{
    const std::wstring child = foldedPath(candidate);
    std::wstring prefix = foldedPath(parent);
    if (child == prefix) return true;
    if (prefix.empty()) return false;
    if (prefix.back() != L'\\' && prefix.back() != L'/')
        prefix.push_back(L'\\');
    return child.size() > prefix.size() &&
           child.compare(0U, prefix.size(), prefix) == 0;
}

bool pathHasReparseComponent(const std::filesystem::path& absolutePath,
                             std::string* error)
{
    std::filesystem::path current = absolutePath.root_path();
    if (current.empty())
        return fail(error, "Installation root has no filesystem root.");

    for (const auto& component : absolutePath.relative_path())
    {
        current /= component;
        const DWORD attributes = GetFileAttributesW(current.c_str());
        if (attributes == INVALID_FILE_ATTRIBUTES)
            return fail(error, "An installation path component is missing or inaccessible.");
        if ((attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0U)
            return fail(error, "Installation path may not traverse symlinks, junctions, or reparse points.");
    }
    return true;
}

bool requireRealDirectory(const std::filesystem::path& path, std::string* error)
{
    const DWORD attributes = GetFileAttributesW(path.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES ||
        (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0U ||
        (attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0U)
        return fail(error, "A required Veyra application directory is missing or unsafe.");
    return true;
}

bool requireRegularExecutable(const std::filesystem::path& path, std::string* error)
{
    const DWORD attributes = GetFileAttributesW(path.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES ||
        (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0U ||
        (attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0U)
        return fail(error, "A required Veyra executable is missing or unsafe.");
    std::error_code ec;
    const std::uintmax_t size = std::filesystem::file_size(path, ec);
    if (ec || size == 0U)
        return fail(error, "A required Veyra executable is empty or inaccessible.");
    return true;
}
} // namespace

bool inspectInstallationRoot(const std::filesystem::path& requestedRoot,
                             InstallationLayout& layout, std::string* error)
{
    if (requestedRoot.empty())
        return fail(error, "Installation root must not be empty.");

    std::error_code ec;
    const std::filesystem::path absolute =
        std::filesystem::absolute(requestedRoot, ec).lexically_normal();
    if (ec || absolute.empty())
        return fail(error, "Installation root could not be resolved.");

    const std::wstring raw = absolute.wstring();
    if (raw.rfind(L"\\\\", 0U) == 0U)
        return fail(error, "UNC and network installation roots are not supported.");

    if (absolute == absolute.root_path() || absolute.relative_path().empty())
        return fail(error, "A filesystem root cannot be used as the Veyra installation directory.");

    const std::filesystem::path canonical = std::filesystem::canonical(absolute, ec);
    if (ec || canonical.empty())
        return fail(error, "Installation root does not exist or cannot be canonicalized.");

    if (canonical == canonical.root_path())
        return fail(error, "A filesystem root cannot be used as the Veyra installation directory.");

    if (!pathHasReparseComponent(absolute, error))
        return false;

    const std::filesystem::path userProfile = environmentPath(L"USERPROFILE");
    if (userProfile.empty())
        return fail(error, "The current user's profile path is unavailable; refusing to guess whether the target is user data.");

    {
        const std::filesystem::path canonicalProfile =
            std::filesystem::weakly_canonical(userProfile, ec);
        if (ec || canonicalProfile.empty())
            return fail(error, "The current user's profile path could not be resolved.");

        if (isSameOrChildPath(canonical, canonicalProfile))
        {
            const std::filesystem::path localAppData = environmentPath(L"LOCALAPPDATA");
            if (localAppData.empty())
                return fail(error, "The local application-data path is unavailable; refusing a user-profile install root.");

            const std::filesystem::path approvedDefault =
                std::filesystem::weakly_canonical(
                    localAppData / "Programs" / "Veyra Engine", ec);
            if (ec || foldedPath(canonical) != foldedPath(approvedDefault))
                return fail(error, "An installation root inside the user profile is allowed only at LocalAppData/Programs/Veyra Engine. User projects and documents are not valid installation roots.");
        }
    }

    InstallationLayout candidate;
    candidate.root = canonical;
    candidate.editorDirectory = canonical / "editor";
    candidate.runtimeDirectory = canonical / "runtime";
    candidate.updaterDirectory = canonical / "updater";
#ifdef _WIN32
    candidate.editorExecutable = candidate.editorDirectory / "VeyraEditor.exe";
    candidate.runtimeExecutable = candidate.runtimeDirectory / "VeyraRuntime.exe";
    candidate.updaterExecutable = candidate.updaterDirectory / "VeyraUpdater.exe";
#else
    candidate.editorExecutable = candidate.editorDirectory / "VeyraEditor";
    candidate.runtimeExecutable = candidate.runtimeDirectory / "VeyraRuntime";
    candidate.updaterExecutable = candidate.updaterDirectory / "VeyraUpdater";
#endif

    if (!requireRealDirectory(candidate.editorDirectory, error) ||
        !requireRealDirectory(candidate.runtimeDirectory, error) ||
        !requireRealDirectory(candidate.updaterDirectory, error) ||
        !requireRegularExecutable(candidate.editorExecutable, error) ||
        !requireRegularExecutable(candidate.runtimeExecutable, error) ||
        !requireRegularExecutable(candidate.updaterExecutable, error))
        return false;

    layout = std::move(candidate);
    if (error != nullptr) error->clear();
    return true;
}
} // namespace Veyra::Updater
