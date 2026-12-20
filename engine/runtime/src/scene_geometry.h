/**
 * @file scene_geometry.h
 * @brief Renderer-independent ordered draw batches for validated 2D scenes.
 */
#pragma once

#include "scene_document.h"

#include <cstdint>
#include <string>
#include <vector>

namespace Veyra::Runtime
{
struct GeometryVertex
{
    float x = 0.0F;
    float y = 0.0F;
    float u = 0.0F;
    float v = 0.0F;
    std::uint32_t rgba = 0xFFFFFFFFU;
};

struct SceneGeometryBatch
{
    std::vector<GeometryVertex> vertices;
    std::vector<std::uint32_t> indices;
    // Empty for a primitive batch; project-relative path for a sprite batch.
    std::string assetPath;
};

struct SceneGeometry
{
    // One batch per visible object, in original scene/document order.
    std::vector<SceneGeometryBatch> batches;
};

/**
 * Build ordered CPU draw batches in editor world coordinates (origin at the
 * scene center, positive X right, positive Y up). Each visible object becomes
 * a separate batch so sprite and primitive ordering is preserved.
 */
[[nodiscard]] SceneGeometry buildSceneGeometry(
    const SceneDocument& scene,
    std::uint32_t circleSegments = 32U);
} // namespace Veyra::Runtime
