/**
 * @file payload_archive_tests.cpp
 * @brief ZIP inventory, path-safety, extraction and hash-verification tests.
 */
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "payload_archive.h"

#include <archive.h>
#include <archive_entry.h>

#include <array>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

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

struct Workspace
{
    std::filesystem::path root;
    Workspace()
    {
        const auto token = std::chrono::steady_clock::now().time_since_epoch().count();
        root = std::filesystem::temp_directory_path() /
            ("veyra-payload-archive-" + std::to_string(token));
        std::filesystem::create_directories(root);
    }
    ~Workspace()
    {
        std::error_code ignored;
        std::filesystem::remove_all(root, ignored);
    }
};

enum class MemberType { File, Directory, Symlink };

struct Member
{
    std::string path;
    std::string contents;
    MemberType type = MemberType::File;
    std::string linkTarget;
};

void createZip(const std::filesystem::path& path, const std::vector<Member>& members)
{
    struct archive* writer = archive_write_new();
    if (writer == nullptr) throw std::runtime_error("archive_write_new failed");
    if (archive_write_set_format_zip(writer) != ARCHIVE_OK)
    {
        archive_write_free(writer);
        throw std::runtime_error("Could not select ZIP format");
    }
    const int optionStatus = archive_write_set_options(writer, "zip:compression=store");
    if (optionStatus != ARCHIVE_OK)
    {
        archive_write_free(writer);
        throw std::runtime_error("Could not select ZIP STORE compression");
    }
    if (archive_write_open_filename_w(writer, path.c_str()) != ARCHIVE_OK)
    {
        const char* detail = archive_error_string(writer);
        archive_write_free(writer);
        throw std::runtime_error(detail != nullptr ? detail : "Could not open test ZIP");
    }

    for (const Member& member : members)
    {
        struct archive_entry* entry = archive_entry_new();
        if (entry == nullptr)
        {
            archive_write_close(writer);
            archive_write_free(writer);
            throw std::runtime_error("archive_entry_new failed");
        }
        archive_entry_set_pathname(entry, member.path.c_str());
        if (member.type == MemberType::Directory)
        {
            archive_entry_set_filetype(entry, AE_IFDIR);
            archive_entry_set_perm(entry, 0755);
            archive_entry_set_size(entry, 0);
        }
        else if (member.type == MemberType::Symlink)
        {
            archive_entry_set_filetype(entry, AE_IFLNK);
            archive_entry_set_perm(entry, 0777);
            archive_entry_set_size(entry, 0);
            archive_entry_set_symlink(entry, member.linkTarget.c_str());
        }
        else
        {
            archive_entry_set_filetype(entry, AE_IFREG);
            archive_entry_set_perm(entry, 0644);
            archive_entry_set_size(entry, static_cast<la_int64_t>(member.contents.size()));
        }

        if (archive_write_header(writer, entry) != ARCHIVE_OK)
        {
            const char* detail = archive_error_string(writer);
            archive_entry_free(entry);
            archive_write_close(writer);
            archive_write_free(writer);
            throw std::runtime_error(detail != nullptr ? detail : "Could not write ZIP header");
        }
        if (member.type == MemberType::File)
        {
            const la_ssize_t written = archive_write_data(
                writer, member.contents.data(), member.contents.size());
            if (written < 0 || static_cast<std::size_t>(written) != member.contents.size())
            {
                archive_entry_free(entry);
                archive_write_close(writer);
                archive_write_free(writer);
                throw std::runtime_error("Could not write ZIP member data");
            }
        }
        archive_entry_free(entry);
    }

    if (archive_write_close(writer) != ARCHIVE_OK)
    {
        const char* detail = archive_error_string(writer);
        archive_write_free(writer);
        throw std::runtime_error(detail != nullptr ? detail : "Could not close test ZIP");
    }
    archive_write_free(writer);
}

Veyra::Updater::PayloadFile makeInventoryFile(
    const std::filesystem::path& root, const std::string& path, const std::string& contents)
{
    const auto fixture = root / "inventory-fixture.tmp";
    {
        std::ofstream file(fixture, std::ios::binary | std::ios::trunc);
        file.write(contents.data(), static_cast<std::streamsize>(contents.size()));
        if (!file) throw std::runtime_error("Could not write inventory fixture");
    }
    Veyra::Updater::PayloadFile result;
    result.path = path;
    if (!Veyra::Updater::sha256File(fixture, result.sha256, &result.sizeBytes))
        throw std::runtime_error("Could not hash inventory fixture");
    std::filesystem::remove(fixture);
    return result;
}

Veyra::Updater::ReleaseManifest makeManifest(
    const std::filesystem::path& root,
    const std::vector<std::pair<std::string, std::string>>& files,
    const std::vector<Member>& archiveMembers,
    std::filesystem::path& packagePath)
{
    Veyra::Updater::ReleaseManifest manifest;
    manifest.version = "0.2.1";
    for (const auto& [path, contents] : files)
        manifest.files.push_back(makeInventoryFile(root, path, contents));

    packagePath = root / "payload.zip";
    createZip(packagePath, archiveMembers);
    if (!Veyra::Updater::sha256File(packagePath, manifest.packageSha256,
                                    &manifest.packageSizeBytes))
        throw std::runtime_error("Could not hash test ZIP");
    return manifest;
}

bool extract(const std::filesystem::path& package,
             const Veyra::Updater::ReleaseManifest& manifest,
             const std::filesystem::path& parent,
             std::filesystem::path& output,
             std::string& error)
{
    return Veyra::Updater::extractVerifiedPayloadArchive(
        package, manifest, parent, output, &error);
}

std::string readText(const std::filesystem::path& path)
{
    std::ifstream file(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
}

void testValidArchiveExtractsOnlySignedFiles()
{
    Workspace workspace;
    const std::vector<std::pair<std::string, std::string>> inventory = {
        {"editor/VeyraEditor.exe", "fake-editor-binary"},
        {"runtime/VeyraRuntime.exe", "fake-runtime-binary"}
    };
    const std::vector<Member> members = {
        {"editor/", {}, MemberType::Directory, {}},
        {"runtime/", {}, MemberType::Directory, {}},
        {"editor/VeyraEditor.exe", "fake-editor-binary"},
        {"runtime/VeyraRuntime.exe", "fake-runtime-binary"}
    };
    std::filesystem::path package;
    auto manifest = makeManifest(workspace.root, inventory, members, package);
    std::filesystem::path extracted;
    std::string error;
    check(extract(package, manifest, workspace.root / "staging", extracted, error),
          "valid signed-inventory ZIP extracts");
    check(std::filesystem::exists(extracted / "editor/VeyraEditor.exe"),
          "editor file is extracted");
    check(std::filesystem::exists(extracted / "runtime/VeyraRuntime.exe"),
          "runtime file is extracted");
    check(readText(extracted / "editor/VeyraEditor.exe") == "fake-editor-binary",
          "editor payload bytes are preserved");
    check(readText(extracted / "runtime/VeyraRuntime.exe") == "fake-runtime-binary",
          "runtime payload bytes are preserved");
    check(std::filesystem::exists(package), "source archive is left untouched");
    check(std::filesystem::exists(extracted), "staging directory is returned to caller");
}

void testRejectsTraversalAndUnlistedFiles()
{
    for (const Member bad : {
        Member{"editor/../outside.txt", "outside"},
        Member{"runtime/extra.dll", "not-in-inventory"}
    })
    {
        Workspace workspace;
        const std::vector<std::pair<std::string, std::string>> inventory = {
            {"editor/VeyraEditor.exe", "editor"}
        };
        std::filesystem::path package;
        auto manifest = makeManifest(workspace.root, inventory,
            {{"editor/VeyraEditor.exe", "editor"}, bad}, package);
        std::filesystem::path extracted;
        std::string error;
        check(!extract(package, manifest, workspace.root / "staging", extracted, error),
              "unsafe or unlisted ZIP file is rejected");
        check(!std::filesystem::exists(workspace.root / "staging" / "veyra-engine-0.2.1.payload"),
              "rejected archive does not leave extracted files");
    }
}

void testRejectsSymlinksAndCaseInsensitiveDuplicates()
{
    {
        Workspace workspace;
        const std::vector<std::pair<std::string, std::string>> inventory = {
            {"editor/VeyraEditor.exe", "editor"}
        };
        std::filesystem::path package;
        auto manifest = makeManifest(workspace.root, inventory,
            {{"editor/VeyraEditor.exe", "editor"},
             {"editor/link.txt", {}, MemberType::Symlink, "..\\outside.txt"}}, package);
        std::filesystem::path extracted;
        std::string error;
        check(!extract(package, manifest, workspace.root / "staging", extracted, error),
              "ZIP symlink entry is rejected");
    }
    {
        Workspace workspace;
        const std::vector<std::pair<std::string, std::string>> inventory = {
            {"editor/VeyraEditor.exe", "editor"}
        };
        std::filesystem::path package;
        auto manifest = makeManifest(workspace.root, inventory,
            {{"editor/VeyraEditor.exe", "editor"},
             {"EDITOR/VeyraEditor.exe", "editor"}}, package);
        std::filesystem::path extracted;
        std::string error;
        check(!extract(package, manifest, workspace.root / "staging", extracted, error),
              "case-insensitive duplicate ZIP paths are rejected");
    }
}

void testRejectsMissingFilesAndHashMismatch()
{
    {
        Workspace workspace;
        const std::vector<std::pair<std::string, std::string>> inventory = {
            {"editor/VeyraEditor.exe", "editor"},
            {"runtime/VeyraRuntime.exe", "runtime"}
        };
        std::filesystem::path package;
        auto manifest = makeManifest(workspace.root, inventory,
            {{"editor/VeyraEditor.exe", "editor"}}, package);
        std::filesystem::path extracted;
        std::string error;
        check(!extract(package, manifest, workspace.root / "staging", extracted, error),
              "missing signed inventory file is rejected before extraction");
    }
    {
        Workspace workspace;
        const std::vector<std::pair<std::string, std::string>> inventory = {
            {"editor/VeyraEditor.exe", "expected-data"}
        };
        std::filesystem::path package;
        auto manifest = makeManifest(workspace.root, inventory,
            {{"editor/VeyraEditor.exe", "tampered-data"}}, package);
        std::filesystem::path extracted;
        std::string error;
        check(!extract(package, manifest, workspace.root / "staging", extracted, error),
              "post-extraction SHA-256 mismatch is rejected");
        check(!std::filesystem::exists(workspace.root / "staging" / "veyra-engine-0.2.1.payload"),
              "hash mismatch removes partial staging tree");
    }
}

void testRejectsNonZipAndExistingStage()
{
    {
        Workspace workspace;
        const auto package = workspace.root / "not-a-zip.bin";
        {
            std::ofstream file(package, std::ios::binary);
            file << "not a zip archive";
        }
        Veyra::Updater::ReleaseManifest manifest;
        manifest.version = "0.2.1";
        manifest.files.push_back(makeInventoryFile(
            workspace.root, "editor/VeyraEditor.exe", "expected-editor-data"));
        if (!Veyra::Updater::sha256File(package, manifest.packageSha256,
                                        &manifest.packageSizeBytes))
            throw std::runtime_error("Could not hash invalid archive fixture");
        std::filesystem::path extracted;
        std::string error;
        check(!extract(package, manifest, workspace.root / "staging", extracted, error),
              "non-ZIP payload is rejected");
    }
    {
        Workspace workspace;
        const std::vector<std::pair<std::string, std::string>> inventory = {
            {"editor/VeyraEditor.exe", "editor"}
        };
        std::filesystem::path package;
        auto manifest = makeManifest(workspace.root, inventory,
            {{"editor/VeyraEditor.exe", "editor"}}, package);
        const auto existing = workspace.root / "staging" / "veyra-engine-0.2.1.payload";
        std::filesystem::create_directories(existing);
        {
            std::ofstream marker(existing / "keep.txt", std::ios::binary);
            marker << "do not overwrite";
        }
        std::filesystem::path extracted;
        std::string error;
        check(!extract(package, manifest, workspace.root / "staging", extracted, error),
              "an existing release staging folder is not overwritten");
        check(readText(existing / "keep.txt") == "do not overwrite",
              "existing staging data remains unchanged");
    }
}
} // namespace

int main()
{
    try
    {
        testValidArchiveExtractsOnlySignedFiles();
        testRejectsTraversalAndUnlistedFiles();
        testRejectsSymlinksAndCaseInsensitiveDuplicates();
        testRejectsMissingFilesAndHashMismatch();
        testRejectsNonZipAndExistingStage();
    }
    catch (const std::exception& exception)
    {
        std::cerr << "UNCAUGHT TEST ERROR: " << exception.what() << '\n';
        return 2;
    }

    if (failures != 0)
    {
        std::cerr << failures << " payload archive test(s) failed.\n";
        return 1;
    }
    std::cout << "All payload archive safety tests passed.\n";
    return 0;
}
