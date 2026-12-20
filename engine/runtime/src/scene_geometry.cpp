/**
 * @file scene_geometry.cpp
 * @brief Converts validated 2D scene primitives into transformed CPU triangles.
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
    // bgfx reads the four bytes in memory as R, G, B, A on little-endian hosts.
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

void appendVertex(SceneGeometry& geometry, const SceneObject& object,
                  Point point, std::uint32_t color)
{
    const Point world = transformPoint(object, point);
    geometry.vertices.push_back({
        static_cast<float>(world.x),
        static_cast<float>(world.y),
        color
    });
}

void appendTriangle(SceneGeometry& geometry, std::uint32_t a,
                    std::uint32_t b, std::uint32_t c)
{
    geometry.indices.push_back(a);
    geometry.indices.push_back(b);
    geometry.indices.push_back(c);
}
} // namespace

SceneGeometry buildSceneGeometry(const SceneDocument& scene,
                                 std::uint32_t circleSegments)
{
    SceneGeometry geometry;
    circleSegments = std::clamp(circleSegments, 3U, 4096U);

    for (const SceneObject& object : scene.objects())
    {
        if (!object.visible || object.shape == "sprite")
            continue;

        const std::uint32_t base = static_cast<std::uint32_t>(geometry.vertices.size());
        const double halfWidth = object.width / 2.0;
        const double halfHeight = object.height / 2.0;
        const std::uint32_t objectColor = colorFromHex(object.fillColor);

        if (object.shape == "rectangle")
        {
            appendVertex(geometry, object, {-halfWidth, -halfHeight}, objectColor);
            appendVertex(geometry, object, { halfWidth, -halfHeight}, RectangleColor);
            appendVertex(geometry, object, { halfWidth,  halfHeight}, RectangleColor);
            appendVertex(geometry, object, {-halfWidth,  halfHeight}, RectangleColor);
            appendTriangle(geometry, base, base + 1U, base + 2U);
            appendTriangle(geometry, base, base + 2U, base + 3U);
        }
        else if (object.shape == "circle")
        {
            appendVertex(geometry, object, {0.0, 0.0}, objectColor);
            for (std::uint32_t segment = 0; segment < circleSegments; ++segment)
            {
                const double angle = (2.0 * Pi * static_cast<double>(segment)) /
                                     static_cast<double>(circleSegments);
                appendVertex(geometry, object,
                             {halfWidth * std::cos(angle), halfHeight * std::sin(angle)},
                             CircleColor);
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
            // Same local points as the editor viewport. Reverse the last two
            // indices so the triangle has consistent counter-clockwise winding.
            appendVertex(geometry, object, {0.0, halfHeight}, objectColor);
            appendVertex(geometry, object, {halfWidth, -halfHeight}, TriangleColor);
            appendVertex(geometry, object, {-halfWidth, -halfHeight}, TriangleColor);
            appendTriangle(geometry, base, base + 2U, base + 1U);
        }
    }

    return geometry;
}
} // namespace Veyra::Runtime
