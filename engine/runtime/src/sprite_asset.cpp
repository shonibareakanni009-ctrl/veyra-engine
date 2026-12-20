/**
 * @file sprite_asset.cpp
 * @brief Safe static image loading through the exact pinned bimg decoder.
 */
#include "sprite_asset.h"

#include <bimg/decode.h>
#include <bx/allocator.h>
#include <bx/error.h>

#include <algorithm>
#include <fstream>
#include <iterator>
#include <limits>
#include <utility>
#include <string_view>
#include <system_error>

namespace Veyra::Runtime
{
namespace
{
constexpr std::size_t MaximumEncodedBytes = 64U * 1024U * 1024U;
constexpr std::uint32_t MaximumImageDimension = 8192U;
constexpr std::uint64_t MaximumDecodedPixels = 16U * 1024U * 1024U;
constexpr std::uint64_t BytesPerPixel = 4U;

bool setError(std::string* error, const std::string& message)
{
    if (error != nullptr) *error = message;
    return false;
}

bool pathIsInside(const std::filesystem::path& root,
                  const std::filesystem::path& candidate)
{
    const std::filesystem::path relative = candidate.lexically_relative(root);
    if (relative.empty() || relative.is_absolute()) return false;
    const auto first = relative.begin();
    if (first == relative.end() || *first == "..") return false;
    return true;
}

bool isSafeProjectAssetPath(const std::string& relativePath)
{
    if (relativePath.size() < 8U || relativePath.size() > 4096U ||
        relativePath.find('\\') != std::string::npos ||
        relativePath.find(':') != std::string::npos ||
        relativePath.front() == '/' ||
        relativePath.rfind("Assets/", 0U) != 0U)
        return false;

    const std::filesystem::path relative(relativePath);
    if (relative.is_absolute() || relative.has_root_name() ||
        relative.has_root_directory() || relative.lexically_normal() == ".")
        return false;
    for (const auto& component : relative)
        if (component == "..") return false;
    return true;
}
} // namespace

bool decodeSpriteImage(std::span<const std::uint8_t> encoded,
                       SpriteImage& output, std::string* error)
{
    if (encoded.empty()) return setError(error, "Sprite image file is empty.");
    if (encoded.size() > MaximumEncodedBytes)
        return setError(error, "Sprite image exceeds the 64 MiB encoded-file limit.");

    bx::DefaultAllocator allocator;
    bx::Error decodeError;
    bimg::ImageContainer* image = bimg::imageParse(
        &allocator, encoded.data(), static_cast<std::uint32_t>(encoded.size()),
        bimg::TextureFormat::RGBA8, &decodeError);
    if (image == nullptr)
        return setError(error, "The sprite image format is unsupported or its data is invalid.");

    bool success = false;
    SpriteImage decoded;
    if (image->m_width == 0U || image->m_height == 0U ||
        image->m_width > MaximumImageDimension ||
        image->m_height > MaximumImageDimension ||
        static_cast<std::uint64_t>(image->m_width) * image->m_height > MaximumDecodedPixels)
    {
        bimg::imageFree(image);
        return setError(error, "Sprite image dimensions exceed the runtime safety limits.");
    }

    bimg::ImageMip mip{};
    const bool mipAvailable = bimg::imageGetRawData(
        *image, 0U, 0U, image->m_data, image->m_size, mip);
    const std::uint64_t requiredBytes =
        static_cast<std::uint64_t>(image->m_width) * image->m_height * BytesPerPixel;
    if (mipAvailable && mip.m_format == bimg::TextureFormat::RGBA8 &&
        mip.m_width == image->m_width && mip.m_height == image->m_height &&
        mip.m_size >= requiredBytes && mip.m_data != nullptr &&
        requiredBytes <= static_cast<std::uint64_t>(std::numeric_limits<std::size_t>::max()))
    {
        decoded.width = image->m_width;
        decoded.height = image->m_height;
        decoded.rgba.assign(mip.m_data, mip.m_data + static_cast<std::size_t>(requiredBytes));
        success = true;
    }
    bimg::imageFree(image);

    if (!success)
        return setError(error, "The decoded sprite did not produce a valid RGBA8 image level.");

    output = std::move(decoded);
    if (error != nullptr) error->clear();
    return true;
}

bool loadSceneSpriteImage(const std::filesystem::path& sceneDirectory,
                          const std::string& projectRelativeAssetPath,
                          SpriteImage& output, std::string* error)
{
    if (!isSafeProjectAssetPath(projectRelativeAssetPath))
        return setError(error, "Sprite asset path must be a safe Assets/ project-relative path.");

    std::error_code pathError;
    const std::filesystem::path assetsRoot =
        std::filesystem::canonical(sceneDirectory / "Assets", pathError);
    if (pathError || assetsRoot.empty())
        return setError(error, "The scene Assets directory is missing or inaccessible.");

    const std::filesystem::path candidate =
        std::filesystem::canonical(sceneDirectory / projectRelativeAssetPath, pathError);
    if (pathError || candidate.empty() || !pathIsInside(assetsRoot, candidate))
        return setError(error, "Sprite asset resolves outside the current scene Assets directory.");

    const auto status = std::filesystem::status(candidate, pathError);
    if (pathError || !std::filesystem::is_regular_file(status))
        return setError(error, "Sprite asset is not a regular file.");

    const std::uintmax_t fileSize = std::filesystem::file_size(candidate, pathError);
    if (pathError || fileSize == 0U || fileSize > MaximumEncodedBytes)
        return setError(error, "Sprite asset file is empty or exceeds the 64 MiB limit.");

    std::ifstream file(candidate, std::ios::binary);
    if (!file) return setError(error, "Sprite asset could not be opened.");
    std::vector<std::uint8_t> bytes(
        (std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    if (!file.good() && !file.eof())
        return setError(error, "An error occurred while reading the sprite asset.");
    return decodeSpriteImage(bytes, output, error);
}
} // namespace Veyra::Runtime
