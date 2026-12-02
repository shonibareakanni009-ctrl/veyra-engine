/**
 * @file scene_geometry.cpp
 * @brief Converts validated 2D scene objects into transformed indexed meshes.
 */
#include "scene_geometry.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <system_error>

namespace Veyra::Runtime
{
namespace
{
constexpr double Pi = 3.14159265358979323846;
constexpr std::uint32_t RectangleColor = 0xFF8A9BB5U;
constexpr std::uint32_t CircleColor = 0xFF73A6D8U;
constexpr std::uint32_t TriangleColor = 0xFF91B58AU;

struct Point { double x; double y; };

Point transformPoint(const SceneObject& object, Point point)
{
    const double scaledX = point.x * object.scaleX;
    const double scaledY = point.y * object.scaleY;
    const double radians = object.rotation * Pi / 180.0;
    const double cosine = std::cos(radians);
    const double sine = std::sin(radians);
    return {object.x + scaledX * cosine - scaledY * sine,
            object.y + scaledX * sine + scaledY * cosine};
}

std::uint32_t colorFromHex(const std::string& value, std::uint32_t fallback)
{
    if (value.empty() || value.size() != 7U || value.front() != '#')
        return fallback;
    const auto component = [&value](std::size_t offset)
    {
        return static_cast<std::uint32_t>(std::stoul(value.substr(offset, 2U), nullptr, 16));
    };
    const std::uint32_t red = component(1U);
    const std::uint32_t green = component(3U);
    const std::uint32_t blue = component(5U);
    // bgfx's packed vertex color is RGBA bytes in little-endian memory.
    return 0xFF000000U | (blue << 16U) | (green << 8U) | red;
}

void appendVertex(SceneGeometry& geometry, const SceneObject& object,
                  Point point, std::uint32_t color,
                  float u = 0.0F, float v = 0.0F)
{
    const Point world = transformPoint(object, point);
    geometry.vertices.push_back({static_cast<float>(world.x),
                                 static_cast<float>(world.y), color, u, v});
}

void appendTriangle(SceneGeometry& geometry, std::uint32_t a,
                    std::uint32_t b, std::uint32_t c)
{
    geometry.indices.push_back(a);
    geometry.indices.push_back(b);
    geometry.indices.push_back(c);
}

bool resolveSpritePath(const std::filesystem::path& sceneDirectory,
                       const std::string& assetPath,
                       std::filesystem::path& output)
{
    if (sceneDirectory.empty() || assetPath.rfind("Assets/", 0U) != 0U)
        return false;

    const std::filesystem::path relative = std::filesystem::u8path(assetPath);
    if (relative.is_absolute() || relative.has_root_name() || relative.has_root_directory())
        return false;
    for (const auto& component : relative)
        if (component == "..") return false;

    std::error_code error;
    const auto root = std::filesystem::weakly_canonical(sceneDirectory, error);
    if (error || root.empty()) return false;
    const auto candidate = std::filesystem::weakly_canonical(root / relative, error);
    if (error || candidate.empty() ||
        !std::filesystem::is_regular_file(candidate, error) || error)
        return false;

    const auto within = candidate.lexically_relative(root);
    if (within.empty() || within.is_absolute() || *within.begin() == "..")
        return false;

    output = candidate;
    return true;
}
} // namespace

SceneGeometry buildSceneGeometry(const SceneDocument& scene,
                                 std::uint32_t circleSegments,
                                 const std::filesystem::path& sceneDirectory)
{
    SceneGeometry geometry;
    circleSegments = std::clamp(circleSegments, 3U, 4096U);

    for (const SceneObject& object : scene.objects())
    {
        if (!object.visible)
            continue;

        const std::uint32_t firstIndex = static_cast<std::uint32_t>(geometry.indices.size());
        const std::uint32_t base = static_cast<std::uint32_t>(geometry.vertices.size());
        const double halfWidth = object.width / 2.0;
        const double halfHeight = object.height / 2.0;

        if (object.shape == "sprite")
        {
            std::filesystem::path imagePath;
            if (!resolveSpritePath(sceneDirectory, object.assetPath, imagePath))
            {
                geometry.warnings.push_back("Sprite '" + object.name +
                    "' was skipped because its image is missing or outside the scene Assets folder: " +
                    object.assetPath);
                continue;
            }

            // Image UV origin is top-left; scene world Y points upward.
            appendVertex(geometry, object, {-halfWidth,  halfHeight}, 0xFFFFFFFFU, 0.0F, 0.0F);
            appendVertex(geometry, object, { halfWidth,  halfHeight}, 0xFFFFFFFFU, 1.0F, 0.0F);
            appendVertex(geometry, object, { halfWidth, -halfHeight}, 0xFFFFFFFFU, 1.0F, 1.0F);
            appendVertex(geometry, object, {-halfWidth, -halfHeight}, 0xFFFFFFFFU, 0.0F, 1.0F);
            appendTriangle(geometry, base, base + 1U, base + 2U);
            appendTriangle(geometry, base, base + 2U, base + 3U);
            geometry.batches.push_back({firstIndex,
                static_cast<std::uint32_t>(geometry.indices.size()) - firstIndex,
                imagePath.string()});
            continue;
        }

        if (object.shape == "rectangle")
        {
            const auto color = colorFromHex(object.fillColor, RectangleColor);
            appendVertex(geometry, object, {-halfWidth, -halfHeight}, color);
            appendVertex(geometry, object, { halfWidth, -halfHeight}, color);
            appendVertex(geometry, object, { halfWidth,  halfHeight}, color);
            appendVertex(geometry, object, {-halfWidth,  halfHeight}, color);
            appendTriangle(geometry, base, base + 1U, base + 2U);
            appendTriangle(geometry, base, base + 2U, base + 3U);
        }
        else if (object.shape == "circle")
        {
            const auto color = colorFromHex(object.fillColor, CircleColor);
            appendVertex(geometry, object, {0.0, 0.0}, color);
            for (std::uint32_t segment = 0; segment < circleSegments; ++segment)
            {
                const double angle = (2.0 * Pi * static_cast<double>(segment)) /
                                     static_cast<double>(circleSegments);
                appendVertex(geometry, object,
                    {halfWidth * std::cos(angle), halfHeight * std::sin(angle)}, color);
            }
            for (std::uint32_t segment = 0; segment < circleSegments; ++segment)
            {
                const std::uint32_t current = base + 1U + segment;
                const std::uint32_t next = base + 1U + ((segment + 1U) % circleSegments);
                appendTriangle(geometry, base, current, next);
            }
        }
        else if (object.shape == "triangle")
        {
            const auto color = colorFromHex(object.fillColor, TriangleColor);
            appendVertex(geometry, object, {0.0, halfHeight}, color);
            appendVertex(geometry, object, {halfWidth, -halfHeight}, color);
            appendVertex(geometry, object, {-halfWidth, -halfHeight}, color);
            appendTriangle(geometry, base, base + 2U, base + 1U);
        }

        const std::uint32_t indexCount =
            static_cast<std::uint32_t>(geometry.indices.size()) - firstIndex;
        if (indexCount > 0U)
            geometry.batches.push_back({firstIndex, indexCount, {}});
    }

    return geometry;
}
} // namespace Veyra::Runtime
