/**
 * @file installation_layout_tests.cpp
 * @brief Installation-root safety tests for the Windows offline updater.
 */
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "installation_layout.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace
{
int failures = 0;

void check(bool condition, std::string_view description)
{
    if (!condition)
    {
        std::cerr << "FAILED: " << description << '\n';
        ++failures;
    }
}

std::wstring getEnvironment(const wchar_t* name)
{
    const DWORD required = GetEnvironmentVariableW(name, nullptr, 0U);
    if (required == 0U || required > 32768U) return {};
    std::wstring value(static_cast<std::size_t>(required), L'\0');
    const DWORD written = GetEnvironmentVariableW(name, value.data(), required);
    if (written == 0U || written >= required) return {};
    value.resize(written);
    return value;
}

struct Workspace
{
    std::filesystem::path root;
    std::filesystem::path profile;
    std::filesystem::path localAppData;
    std::wstring oldProfile;
    std::wstring oldLocalAppData;
    bool hadProfile = false;
    bool hadLocalAppData = false;

    Workspace()
    {
        oldProfile = getEnvironment(L"USERPROFILE");
        oldLocalAppData = getEnvironment(L"LOCALAPPDATA");
        hadProfile = !oldProfile.empty();
        hadLocalAppData = !oldLocalAppData.empty();
        const auto token = std::chrono::steady_clock::now().time_since_epoch().count();
        root = std::filesystem::temp_directory_path() /
            ("veyra-install-layout-" + std::to_string(token));
        profile = root / "profile";
        localAppData = profile / "AppData" / "Local";
        std::filesystem::create_directories(localAppData);
    }
    ~Workspace()
    {
        SetEnvironmentVariableW(L"USERPROFILE", hadProfile ? oldProfile.c_str() : nullptr);
        SetEnvironmentVariableW(L"LOCALAPPDATA",
            hadLocalAppData ? oldLocalAppData.c_str() : nullptr);
        std::error_code ignored;
        std::filesystem::remove_all(root, ignored);
    }
    void setProfileEnvironment()
    {
        if (!SetEnvironmentVariableW(L"USERPROFILE", profile.c_str()) ||
            !SetEnvironmentVariableW(L"LOCALAPPDATA", localAppData.c_str()))
            throw std::runtime_error("Could not configure fake profile environment.");
    }
};

void createFakeInstallation(const std::filesystem::path& root)
{
    std::filesystem::create_directories(root / "editor");
    std::filesystem::create_directories(root / "runtime");
    std::filesystem::create_directories(root / "updater");
    for (const auto& executable : {
        root / "editor" / "VeyraEditor.exe",
        root / "runtime" / "VeyraRuntime.exe",
        root / "updater" / "VeyraUpdater.exe"
    })
    {
        std::ofstream file(executable, std::ios::binary);
        file << "test executable marker";
        if (!file) throw std::runtime_error("Could not create fake executable.");
    }
}

void testAcceptsCompleteInstallationOutsideProfile()
{
    Workspace workspace;
    workspace.setProfileEnvironment();
    const auto root = workspace.root / "Installed Veyra";
    createFakeInstallation(root);

    Veyra::Updater::InstallationLayout layout;
    std::string error;
    check(Veyra::Updater::inspectInstallationRoot(root, layout, &error),
          "complete installation outside the profile is accepted");
    check(layout.root == std::filesystem::canonical(root),
          "validated root is canonical");
    check(layout.editorExecutable == layout.root / "editor" / "VeyraEditor.exe",
          "editor executable path is returned");
    check(layout.runtimeExecutable == layout.root / "runtime" / "VeyraRuntime.exe",
          "runtime executable path is returned");
    check(layout.updaterExecutable == layout.root / "updater" / "VeyraUpdater.exe",
          "updater executable path is returned");
}

void testAcceptsOnlyDefaultPerUserInstallUnderProfile()
{
    Workspace workspace;
    workspace.setProfileEnvironment();
    const auto root = workspace.localAppData / "Programs" / "Veyra Engine";
    createFakeInstallation(root);

    Veyra::Updater::InstallationLayout layout;
    std::string error;
    check(Veyra::Updater::inspectInstallationRoot(root, layout, &error),
          "documented LocalAppData per-user install root is accepted");
}

void testRejectsProfileDocumentsAndArbitrarySubdirectories()
{
    Workspace workspace;
    workspace.setProfileEnvironment();
    const auto documents = workspace.profile / "Documents" / "Game Project";
    createFakeInstallation(documents);

    Veyra::Updater::InstallationLayout layout;
    std::string error;
    check(!Veyra::Updater::inspectInstallationRoot(documents, layout, &error),
          "user Documents/project directory is rejected as an installation root");
    check(!error.empty(), "profile user-data rejection explains why");
}

void testRejectsIncompleteOrRootInstall()
{
    Workspace workspace;
    workspace.setProfileEnvironment();
    const auto incomplete = workspace.root / "Incomplete";
    std::filesystem::create_directories(incomplete / "editor");
    std::filesystem::create_directories(incomplete / "runtime");
    std::filesystem::create_directories(incomplete / "updater");
    {
        std::ofstream file(incomplete / "editor" / "VeyraEditor.exe", std::ios::binary);
        file << "editor";
    }

    Veyra::Updater::InstallationLayout layout;
    std::string error;
    check(!Veyra::Updater::inspectInstallationRoot(incomplete, layout, &error),
          "layout missing required executables is rejected");
    check(!error.empty(), "incomplete install reports an actionable error");

    const std::filesystem::path driveRoot = std::filesystem::current_path().root_path();
    error.clear();
    check(!Veyra::Updater::inspectInstallationRoot(driveRoot, layout, &error),
          "filesystem root is rejected");
}

void testRejectsReparsePointInstallComponentWhenAvailable()
{
    Workspace workspace;
    workspace.setProfileEnvironment();
    const auto realRoot = workspace.root / "Real Install";
    const auto linkRoot = workspace.root / "Linked Install";
    createFakeInstallation(realRoot);

    const DWORD flags = SYMBOLIC_LINK_FLAG_DIRECTORY | 0x2U; // ALLOW_UNPRIVILEGED_CREATE
    if (!CreateSymbolicLinkW(linkRoot.c_str(), realRoot.c_str(), flags))
    {
        std::cout << "SKIPPED: symbolic-link privilege is unavailable on this runner.\n";
        return;
    }

    Veyra::Updater::InstallationLayout layout;
    std::string error;
    check(!Veyra::Updater::inspectInstallationRoot(linkRoot, layout, &error),
          "installation reached through a directory symlink is rejected");
}
} // namespace

int main()
{
    try
    {
        testAcceptsCompleteInstallationOutsideProfile();
        testAcceptsOnlyDefaultPerUserInstallUnderProfile();
        testRejectsProfileDocumentsAndArbitrarySubdirectories();
        testRejectsIncompleteOrRootInstall();
        testRejectsReparsePointInstallComponentWhenAvailable();
    }
    catch (const std::exception& exception)
    {
        std::cerr << "UNCAUGHT TEST ERROR: " << exception.what() << '\n';
        return 2;
    }

    if (failures != 0)
    {
        std::cerr << failures << " installation-layout test(s) failed.\n";
        return 1;
    }
    std::cout << "All installation-layout tests passed.\n";
    return 0;
}
