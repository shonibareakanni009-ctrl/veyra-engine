/**
 * @file sprite_asset.h
 * @brief Bounded, scene-root-confined decoding of static sprite images.
 */
#pragma once

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace Veyra::Runtime
{
struct SpriteImage
{
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::vector<std::uint8_t> rgba;
};

[[nodiscard]] bool decodeSpriteImage(
    std::span<const std::uint8_t> encoded,
    SpriteImage& output,
    std::string* error = nullptr);

[[nodiscard]] bool loadSceneSpriteImage(
    const std::filesystem::path& sceneDirectory,
    const std::string& projectRelativeAssetPath,
    SpriteImage& output,
    std::string* error = nullptr);
} // namespace Veyra::Runtime
