/**
 * @file sprite_asset_tests.cpp
 * @brief Decode and scene-root path-safety tests for static sprite images.
 */
#include "sprite_asset.h"

#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string_view>
#include <vector>

namespace
{
int failures = 0;

void check(bool condition, std::string_view message)
{
    if (!condition)
    {
        std::cerr << "FAILED: " << message << '\n';
        ++failures;
    }
}

constexpr std::array<std::uint8_t, 69> OnePixelPng = {
    0x89U, 0x50U, 0x4EU, 0x47U, 0x0DU, 0x0AU, 0x1AU, 0x0AU,
    0x00U, 0x00U, 0x00U, 0x0DU, 0x49U, 0x48U, 0x44U, 0x52U,
    0x00U, 0x00U, 0x00U, 0x01U, 0x00U, 0x00U, 0x00U, 0x01U,
    0x08U, 0x02U, 0x00U, 0x00U, 0x00U, 0x90U, 0x77U, 0x53U,
    0xDEU, 0x00U, 0x00U, 0x00U, 0x0CU, 0x49U, 0x44U, 0x41U,
    0x54U, 0x78U, 0x9CU, 0x63U, 0xF8U, 0xCFU, 0xC0U, 0x00U,
    0x00U, 0x03U, 0x01U, 0x01U, 0x00U, 0xC9U, 0xFEU, 0x92U,
    0xEFU, 0x00U, 0x00U, 0x00U, 0x00U, 0x49U, 0x45U, 0x4EU,
    0x44U, 0xAEU, 0x42U, 0x60U, 0x82U
};

void testPngDecode()
{
    Veyra::Runtime::SpriteImage image;
    std::string error;
    check(Veyra::Runtime::decodeSpriteImage(OnePixelPng, image, &error),
          "valid one-pixel PNG decodes");
    check(error.empty(), "successful PNG decode clears error");
    check(image.width == 1U && image.height == 1U, "decoded dimensions are preserved");
    check(image.rgba.size() == 4U, "decoded image contains one RGBA pixel");
    if (image.rgba.size() == 4U)
        check(image.rgba[3] == 255U, "opaque RGB input decodes with opaque alpha");
}

void testInvalidDataIsRejected()
{
    const std::array<std::uint8_t, 4> invalid = {0U, 1U, 2U, 3U};
    Veyra::Runtime::SpriteImage image;
    std::string error;
    check(!Veyra::Runtime::decodeSpriteImage(invalid, image, &error),
          "unrecognized image bytes are rejected");
    check(!error.empty(), "invalid image reports a useful error");
    const std::span<const std::uint8_t> empty;
    check(!Veyra::Runtime::decodeSpriteImage(empty, image, &error),
          "empty image data is rejected");
}

void testSceneAssetsAreConfinedToAssetsDirectory()
{
    const std::filesystem::path root =
        std::filesystem::temp_directory_path() / "veyra-sprite-asset-tests";
    std::error_code ec;
    std::filesystem::remove_all(root, ec);
    std::filesystem::create_directories(root / "Assets", ec);
    check(!ec, "temporary scene Assets directory is created");
    {
        std::ofstream file(root / "Assets" / "pixel.png", std::ios::binary);
        file.write(reinterpret_cast<const char*>(OnePixelPng.data()),
                   static_cast<std::streamsize>(OnePixelPng.size()));
        check(file.good(), "PNG test fixture is written inside Assets");
    }

    Veyra::Runtime::SpriteImage image;
    std::string error;
    check(Veyra::Runtime::loadSceneSpriteImage(root, "Assets/pixel.png", image, &error),
          "scene-relative image inside Assets is accepted");
    check(!Veyra::Runtime::loadSceneSpriteImage(root, "../pixel.png", image, &error),
          "parent traversal path is rejected");
    check(!Veyra::Runtime::loadSceneSpriteImage(root, "Assets/../pixel.png", image, &error),
          "Assets parent traversal is rejected");
    check(!Veyra::Runtime::loadSceneSpriteImage(root, "C:/outside.png", image, &error),
          "drive-qualified path is rejected");
    std::filesystem::remove_all(root, ec);
}
} // namespace

int main()
{
    testPngDecode();
    testInvalidDataIsRejected();
    testSceneAssetsAreConfinedToAssetsDirectory();

    if (failures != 0)
    {
        std::cerr << failures << " sprite asset test(s) failed.\n";
        return 1;
    }
    std::cout << "All sprite asset tests passed.\n";
    return 0;
}
