/**
 * @file scene_geometry.cpp
 * @brief Converts validated scene objects into ordered, transformed CPU triangles.
 */
#include "scene_geometry.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace Veyra::Runtime
{
namespace
{
constexpr double Pi = 3.14159265358979323846;

std::uint32_t colorFromHex(const std::string& value)
{
    const auto digit = [](char c) -> std::uint32_t
    {
        if (c >= '0' && c <= '9') return static_cast<std::uint32_t>(c - '0');
        if (c >= 'a' && c <= 'f') return static_cast<std::uint32_t>(c - 'a' + 10);
        return static_cast<std::uint32_t>(c - 'A' + 10);
    };
    const auto byte = [&value, &digit](std::size_t offset)
    {
        return (digit(value[offset]) << 4U) | digit(value[offset + 1U]);
    };
    const std::uint32_t r = byte(1U);
    const std::uint32_t g = byte(3U);
    const std::uint32_t b = byte(5U);
    return 0xFF000000U | (b << 16U) | (g << 8U) | r;
}

struct Point
{
    double x;
    double y;
};

Point transformPoint(const SceneObject& object, Point point)
{
    const double scaledX = point.x * object.scaleX;
    const double scaledY = point.y * object.scaleY;
    const double radians = object.rotation * Pi / 180.0;
    const double cosine = std::cos(radians);
    const double sine = std::sin(radians);
    return {
        object.x + scaledX * cosine - scaledY * sine,
        object.y + scaledX * sine + scaledY * cosine
    };
}

void appendVertex(SceneGeometryBatch& batch, const SceneObject& object,
                  Point point, std::uint32_t color, float u = 0.0F, float v = 0.0F)
{
    const Point world = transformPoint(object, point);
    batch.vertices.push_back({
        static_cast<float>(world.x), static_cast<float>(world.y), u, v, color
    });
}

void appendTriangle(SceneGeometryBatch& batch, std::uint32_t a,
                    std::uint32_t b, std::uint32_t c)
{
    batch.indices.push_back(a);
    batch.indices.push_back(b);
    batch.indices.push_back(c);
}
} // namespace

SceneGeometry buildSceneGeometry(const SceneDocument& scene,
                                 std::uint32_t circleSegments)
{
    SceneGeometry geometry;
    circleSegments = std::clamp(circleSegments, 3U, 4096U);

    for (const SceneObject& object : scene.objects())
    {
        if (!object.visible) continue;

        SceneGeometryBatch batch;
        if (object.shape == "sprite")
        {
            batch.assetPath = object.assetPath;
            const double halfWidth = object.width / 2.0;
            const double halfHeight = object.height / 2.0;
            constexpr std::uint32_t White = 0xFFFFFFFFU;
            appendVertex(batch, object, {-halfWidth, -halfHeight}, White, 0.0F, 1.0F);
            appendVertex(batch, object, { halfWidth, -halfHeight}, White, 1.0F, 1.0F);
            appendVertex(batch, object, { halfWidth,  halfHeight}, White, 1.0F, 0.0F);
            appendVertex(batch, object, {-halfWidth,  halfHeight}, White, 0.0F, 0.0F);
            appendTriangle(batch, 0U, 1U, 2U);
            appendTriangle(batch, 0U, 2U, 3U);
            geometry.batches.push_back(std::move(batch));
            continue;
        }

        const std::uint32_t objectColor = colorFromHex(object.fillColor);
        const double halfWidth = object.width / 2.0;
        const double halfHeight = object.height / 2.0;

        if (object.shape == "rectangle")
        {
            appendVertex(batch, object, {-halfWidth, -halfHeight}, objectColor);
            appendVertex(batch, object, { halfWidth, -halfHeight}, objectColor);
            appendVertex(batch, object, { halfWidth,  halfHeight}, objectColor);
            appendVertex(batch, object, {-halfWidth,  halfHeight}, objectColor);
            appendTriangle(batch, 0U, 1U, 2U);
            appendTriangle(batch, 0U, 2U, 3U);
        }
        else if (object.shape == "circle")
        {
            appendVertex(batch, object, {0.0, 0.0}, objectColor);
            for (std::uint32_t segment = 0; segment < circleSegments; ++segment)
            {
                const double angle = (2.0 * Pi * static_cast<double>(segment)) /
                                     static_cast<double>(circleSegments);
                appendVertex(batch, object,
                             {halfWidth * std::cos(angle), halfHeight * std::sin(angle)},
                             objectColor);
            }
            for (std::uint32_t segment = 0; segment < circleSegments; ++segment)
            {
                const std::uint32_t current = 1U + segment;
                const std::uint32_t next = 1U + ((segment + 1U) % circleSegments);
                appendTriangle(batch, 0U, current, next);
            }
        }
        else if (object.shape == "triangle")
        {
            appendVertex(batch, object, {0.0, halfHeight}, objectColor);
            appendVertex(batch, object, {halfWidth, -halfHeight}, objectColor);
            appendVertex(batch, object, {-halfWidth, -halfHeight}, objectColor);
            appendTriangle(batch, 0U, 2U, 1U);
        }

        if (!batch.vertices.empty() && !batch.indices.empty())
            geometry.batches.push_back(std::move(batch));
    }

    return geometry;
}
} // namespace Veyra::Runtime
