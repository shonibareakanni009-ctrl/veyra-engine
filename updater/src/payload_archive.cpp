/**
 * @file payload_archive.cpp
 * @brief Two-pass, inventory-bound ZIP inspection and safe payload extraction.
 */
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "payload_archive.h"

#include <archive.h>
#include <archive_entry.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace Veyra::Updater
{
namespace
{
constexpr std::size_t MaximumArchiveEntries = 10000U;
constexpr std::uint64_t MaximumExpandedBytes = 2ULL * 1024ULL * 1024ULL * 1024ULL;
constexpr std::size_t IoBufferBytes = 64U * 1024U;

bool fail(std::string* error, std::string message)
{
    if (error != nullptr) *error = std::move(message);
    return false;
}

std::string asciiFold(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(),
        [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    return value;
}

bool isSafeInventoryPath(std::string_view path)
{
    if (path.empty() || path.size() > 240U || path.front() == '/' ||
        path.find('\\') != std::string_view::npos ||
        path.find(':') != std::string_view::npos)
        return false;
    if (path.rfind("editor/", 0U) != 0U && path.rfind("runtime/", 0U) != 0U)
        return false;

    std::size_t start = 0U;
    while (start < path.size())
    {
        const std::size_t end = path.find('/', start);
        const std::string part(path.substr(start,
            end == std::string_view::npos ? path.size() - start : end - start));
        if (part.empty() || part == "." || part == ".." ||
            part.back() == '.' || part.back() == ' ')
            return false;
        if (!std::all_of(part.begin(), part.end(), [](unsigned char ch)
        {
            return (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') ||
                   (ch >= '0' && ch <= '9') || ch == '.' || ch == '_' || ch == '-';
        }))
            return false;

        std::string stem = part.substr(0U, part.find('.'));
        std::transform(stem.begin(), stem.end(), stem.begin(),
            [](unsigned char ch) { return static_cast<char>(std::toupper(ch)); });
        if (stem == "CON" || stem == "PRN" || stem == "AUX" || stem == "NUL" ||
            (stem.size() == 4U &&
             (stem.rfind("COM", 0U) == 0U || stem.rfind("LPT", 0U) == 0U) &&
             stem[3] >= '1' && stem[3] <= '9'))
            return false;

        if (end == std::string_view::npos) break;
        start = end + 1U;
    }
    return true;
}

bool isAllowedDirectoryPath(const std::string& path,
                            const std::set<std::string>& expectedDirectories)
{
    if (path == "editor" || path == "runtime")
        return true;
    return isSafeInventoryPath(path) &&
           expectedDirectories.contains(asciiFold(path));
}

struct ArchiveReaderDeleter
{
    void operator()(struct archive* value) const noexcept
    {
        if (value != nullptr) archive_read_free(value);
    }
};
using ArchiveReader = std::unique_ptr<struct archive, ArchiveReaderDeleter>;

ArchiveReader openZipReader(const std::filesystem::path& path, std::string* error)
{
    ArchiveReader reader(archive_read_new());
    if (!reader)
    {
        fail(error, "Could not allocate the ZIP archive reader.");
        return {};
    }
    if (archive_read_support_format_zip(reader.get()) != ARCHIVE_OK ||
        archive_read_support_filter_none(reader.get()) != ARCHIVE_OK)
    {
        fail(error, "Could not configure the restricted ZIP reader.");
        return {};
    }
    if (archive_read_open_filename_w(reader.get(), path.c_str(), IoBufferBytes) != ARCHIVE_OK)
    {
        const char* detail = archive_error_string(reader.get());
        fail(error, std::string("Could not open update payload as ZIP: ") +
                    (detail != nullptr ? detail : "unknown archive error"));
        return {};
    }
    return reader;
}

bool checkNoReparseComponents(const std::filesystem::path& path, std::string* error)
{
    std::error_code ec;
    const std::filesystem::path absolute = std::filesystem::absolute(path, ec).lexically_normal();
    if (ec || absolute.empty())
        return fail(error, "Staging path could not be resolved to an absolute path.");

    std::filesystem::path current = absolute.root_path();
    if (current.empty())
        return fail(error, "Staging path has no filesystem root.");

    for (const auto& component : absolute.relative_path())
    {
        current /= component;
        const DWORD attributes = GetFileAttributesW(current.c_str());
        if (attributes == INVALID_FILE_ATTRIBUTES)
            return fail(error, "A staging path component does not exist or cannot be inspected.");
        if ((attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0U)
            return fail(error, "Staging paths may not contain symlinks, junctions, or reparse points.");
        if ((attributes & FILE_ATTRIBUTE_DIRECTORY) == 0U)
            return fail(error, "A staging path component is not a directory.");
    }
    return true;
}

bool ensureDirectory(const std::filesystem::path& directory, std::string* error)
{
    const DWORD existing = GetFileAttributesW(directory.c_str());
    if (existing == INVALID_FILE_ATTRIBUTES)
    {
        if (!CreateDirectoryW(directory.c_str(), nullptr))
        {
            const DWORD code = GetLastError();
            if (code != ERROR_ALREADY_EXISTS)
                return fail(error, "Could not create an extraction directory.");
        }
    }

    const DWORD attributes = GetFileAttributesW(directory.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES ||
        (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0U ||
        (attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0U)
        return fail(error, "Extraction directory is missing, not a directory, or is a reparse point.");
    return true;
}

bool createSafeDirectoryTree(const std::filesystem::path& root,
                             const std::filesystem::path& relativeDirectory,
                             std::string* error)
{
    std::filesystem::path current = root;
    for (const auto& component : relativeDirectory)
    {
        if (component == "." || component == ".." || component.empty())
            return fail(error, "Unsafe directory component reached the extraction stage.");
        current /= component;
        if (!ensureDirectory(current, error))
            return false;
    }
    return true;
}

bool writeExtractedFile(const std::filesystem::path& destination,
                        struct archive* reader,
                        std::uint64_t expectedSize,
                        std::string* error)
{
    HANDLE output = CreateFileW(destination.c_str(), GENERIC_WRITE, 0U, nullptr,
        CREATE_NEW, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (output == INVALID_HANDLE_VALUE)
        return fail(error, "Could not create a new extracted payload file without overwriting.");

    bool success = true;
    std::uint64_t total = 0U;
    std::array<std::uint8_t, IoBufferBytes> buffer{};
    for (;;)
    {
        const la_ssize_t count = archive_read_data(reader, buffer.data(), buffer.size());
        if (count == 0) break;
        if (count < 0)
        {
            success = false;
            fail(error, "ZIP entry data could not be decompressed or read.");
            break;
        }

        const auto bytes = static_cast<std::uint64_t>(count);
        if (bytes > expectedSize || total > expectedSize - bytes)
        {
            success = false;
            fail(error, "ZIP entry expanded beyond its signed inventory size.");
            break;
        }

        std::size_t offset = 0U;
        while (offset < static_cast<std::size_t>(count))
        {
            const DWORD requested = static_cast<DWORD>(std::min<std::size_t>(
                static_cast<std::size_t>(count) - offset,
                static_cast<std::size_t>(std::numeric_limits<DWORD>::max())));
            DWORD written = 0U;
            if (!WriteFile(output, buffer.data() + offset, requested, &written, nullptr) ||
                written == 0U)
            {
                success = false;
                fail(error, "Could not write extracted payload data.");
                break;
            }
            offset += written;
        }
        if (!success) break;
        total += bytes;
    }

    if (success && total != expectedSize)
    {
        success = false;
        fail(error, "Extracted file size does not match the signed inventory.");
    }
    if (success && !FlushFileBuffers(output))
    {
        success = false;
        fail(error, "Could not flush extracted payload file to disk.");
    }
    if (!CloseHandle(output) && success)
    {
        success = false;
        fail(error, "Could not close an extracted payload file.");
    }
    return success;
}

void removeStagingTree(const std::filesystem::path& root) noexcept
{
    std::error_code ignored;
    std::filesystem::remove_all(root, ignored);
}

struct ArchiveItem
{
    std::string path;
    bool directory = false;
    const PayloadFile* expected = nullptr;
};

bool inspectArchive(const std::filesystem::path& packagePath,
                    const ReleaseManifest& manifest,
                    std::vector<ArchiveItem>& items,
                    std::string* error)
{
    if (manifest.files.empty() || manifest.files.size() > MaximumArchiveEntries)
        return fail(error, "Signed payload inventory has an unsupported file count.");

    std::map<std::string, const PayloadFile*> expectedFiles;
    std::set<std::string> expectedDirectories;
    std::uint64_t totalExpectedBytes = 0U;
    for (const PayloadFile& file : manifest.files)
    {
        if (!isSafeInventoryPath(file.path) || file.sizeBytes == 0U ||
            file.sizeBytes > MaximumExpandedBytes ||
            totalExpectedBytes > MaximumExpandedBytes - file.sizeBytes)
            return fail(error, "Signed payload inventory contains an unsafe path or expanded size.");
        totalExpectedBytes += file.sizeBytes;

        const std::string folded = asciiFold(file.path);
        if (!expectedFiles.emplace(folded, &file).second)
            return fail(error, "Signed payload inventory has duplicate Windows paths.");

        std::size_t slash = file.path.find('/');
        while (slash != std::string::npos)
        {
            expectedDirectories.insert(asciiFold(file.path.substr(0U, slash)));
            slash = file.path.find('/', slash + 1U);
        }
    }

    ArchiveReader reader = openZipReader(packagePath, error);
    if (!reader) return false;

    std::set<std::string> seenPaths;
    std::set<std::string> seenFiles;
    std::uint64_t totalArchiveBytes = 0U;
    std::size_t entryCount = 0U;
    struct archive_entry* entry = nullptr;
    for (;;)
    {
        const int status = archive_read_next_header(reader.get(), &entry);
        if (status == ARCHIVE_EOF) break;
        if (status != ARCHIVE_OK)
        {
            const char* detail = archive_error_string(reader.get());
            return fail(error, std::string("ZIP directory or member header is invalid: ") +
                        (detail != nullptr ? detail : "unknown archive error"));
        }
        if (archive_format(reader.get()) != ARCHIVE_FORMAT_ZIP)
            return fail(error, "Update payload must be a plain ZIP archive.");

        if (++entryCount > MaximumArchiveEntries * 2U)
            return fail(error, "ZIP archive has too many entries.");

        const char* rawPath = archive_entry_pathname_utf8(entry);
        if (rawPath == nullptr) rawPath = archive_entry_pathname(entry);
        if (rawPath == nullptr || *rawPath == '\0')
            return fail(error, "ZIP archive contains an empty or non-UTF-8 entry path.");
        std::string path(rawPath);

        if (archive_entry_hardlink_is_set(entry) ||
            archive_entry_symlink(entry) != nullptr ||
            archive_entry_is_encrypted(entry) != 0)
            return fail(error, "ZIP links and encrypted entries are not supported.");

        const mode_t type = archive_entry_filetype(entry);
        if (type == AE_IFDIR)
        {
            if (!path.empty() && path.back() == '/') path.pop_back();
            if (!isAllowedDirectoryPath(path, expectedDirectories))
                return fail(error, "ZIP contains a directory outside the signed application payload roots.");
            const std::string folded = asciiFold(path);
            if (!seenPaths.insert(folded).second)
                return fail(error, "ZIP contains duplicate case-insensitive paths.");
            if (archive_entry_size_is_set(entry) && archive_entry_size(entry) != 0)
                return fail(error, "ZIP directory entries must not contain file data.");
            items.push_back({path, true, nullptr});
            continue;
        }

        if (type != AE_IFREG || !isSafeInventoryPath(path))
            return fail(error, "ZIP contains a non-regular file or unsafe payload path.");
        if (!archive_entry_size_is_set(entry) || archive_entry_size(entry) < 0)
            return fail(error, "ZIP file entry does not declare a valid size.");

        const std::string folded = asciiFold(path);
        const auto expected = expectedFiles.find(folded);
        if (expected == expectedFiles.end())
            return fail(error, "ZIP contains a file that is not present in the signed inventory.");
        if (path != expected->second->path)
            return fail(error, "ZIP file path casing does not exactly match the signed inventory.");
        if (static_cast<std::uint64_t>(archive_entry_size(entry)) != expected->second->sizeBytes)
            return fail(error, "ZIP file size does not match the signed inventory.");
        if (!seenPaths.insert(folded).second || !seenFiles.insert(folded).second)
            return fail(error, "ZIP contains duplicate case-insensitive paths.");

        if (expected->second->sizeBytes > MaximumExpandedBytes ||
            totalArchiveBytes > MaximumExpandedBytes - expected->second->sizeBytes)
            return fail(error, "ZIP expanded content exceeds the 2 GiB safety limit.");
        totalArchiveBytes += expected->second->sizeBytes;
        items.push_back({path, false, expected->second});
        const int skipStatus = archive_read_data_skip(reader.get());
        if (skipStatus != ARCHIVE_OK)
            return fail(error, "ZIP member could not be skipped during the inspection pass.");
    }

    if (seenFiles.size() != expectedFiles.size())
        return fail(error, "ZIP is missing one or more files from the signed payload inventory.");
    for (const auto& pair : expectedFiles)
        if (!seenFiles.contains(pair.first))
            return fail(error, "ZIP is missing a signed payload file.");

    if (archive_read_close(reader.get()) != ARCHIVE_OK)
        return fail(error, "ZIP archive did not close cleanly after inspection.");
    return true;
}

bool extractArchive(const std::filesystem::path& packagePath,
                    const std::filesystem::path& stagingRoot,
                    const std::vector<ArchiveItem>& inspectedItems,
                    std::string* error)
{
    ArchiveReader reader = openZipReader(packagePath, error);
    if (!reader) return false;

    struct archive_entry* entry = nullptr;
    std::size_t index = 0U;
    for (;;)
    {
        const int status = archive_read_next_header(reader.get(), &entry);
        if (status == ARCHIVE_EOF) break;
        if (status != ARCHIVE_OK)
            return fail(error, "ZIP archive changed or became invalid between inspection and extraction.");
        if (index >= inspectedItems.size())
            return fail(error, "ZIP archive gained entries between inspection and extraction.");

        const ArchiveItem& item = inspectedItems[index++];
        const char* rawPath = archive_entry_pathname_utf8(entry);
        if (rawPath == nullptr) rawPath = archive_entry_pathname(entry);
        if (rawPath == nullptr)
            return fail(error, "ZIP entry path disappeared between inspection and extraction.");
        std::string path(rawPath);
        const mode_t type = archive_entry_filetype(entry);
        if (type == AE_IFDIR && !path.empty() && path.back() == '/')
            path.pop_back();
        if (path != item.path || (type == AE_IFDIR) != item.directory)
            return fail(error, "ZIP archive entry order or metadata changed between passes.");

        if (item.directory)
        {
            if (archive_read_data_skip(reader.get()) != ARCHIVE_OK)
                return fail(error, "ZIP directory entry could not be skipped.");
            continue;
        }

        const std::filesystem::path relative(item.path);
        if (!createSafeDirectoryTree(stagingRoot, relative.parent_path(), error))
            return false;
        const std::filesystem::path destination = stagingRoot / relative;
        if (!writeExtractedFile(destination, reader.get(), item.expected->sizeBytes, error))
            return false;

        std::array<std::uint8_t, 32> actualHash{};
        std::uint64_t actualSize = 0U;
        if (!sha256File(destination, actualHash, &actualSize, error))
            return false;
        if (actualSize != item.expected->sizeBytes || actualHash != item.expected->sha256)
            return fail(error, "Extracted payload file does not match its signed size and SHA-256.");
    }

    if (index != inspectedItems.size())
        return fail(error, "ZIP archive lost entries between inspection and extraction.");
    if (archive_read_close(reader.get()) != ARCHIVE_OK)
        return fail(error, "ZIP archive did not close cleanly after extraction.");
    return true;
}
} // namespace

bool extractVerifiedPayloadArchive(const std::filesystem::path& packagePath,
                                   const ReleaseManifest& manifest,
                                   const std::filesystem::path& stagingParent,
                                   std::filesystem::path& extractedDirectory,
                                   std::string* error)
{
    if (!verifyPackage(packagePath, manifest, error))
        return false;

    std::vector<ArchiveItem> inspectedItems;
    if (!inspectArchive(packagePath, manifest, inspectedItems, error))
        return false;

    std::error_code ec;
    std::filesystem::create_directories(stagingParent, ec);
    if (ec)
        return fail(error, "Could not create the updater staging parent.");
    if (!checkNoReparseComponents(stagingParent, error))
        return false;

    const std::filesystem::path stageRoot =
        std::filesystem::absolute(stagingParent).lexically_normal() /
        ("veyra-engine-" + manifest.version + ".payload");
    if (!CreateDirectoryW(stageRoot.c_str(), nullptr))
        return fail(error, "A fresh staging directory for this release version could not be created.");

    if (!checkNoReparseComponents(stageRoot, error))
    {
        removeStagingTree(stageRoot);
        return false;
    }

    if (!extractArchive(packagePath, stageRoot, inspectedItems, error))
    {
        removeStagingTree(stageRoot);
        return false;
    }

    if (!verifyPackage(packagePath, manifest, error))
    {
        removeStagingTree(stageRoot);
        return false;
    }

    extractedDirectory = stageRoot;
    if (error != nullptr) error->clear();
    return true;
}
} // namespace Veyra::Updater
