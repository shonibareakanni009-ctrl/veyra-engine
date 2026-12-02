/**
 * @file scene_geometry.h
 * @brief Renderer-independent indexed geometry and draw batches for 2D scenes.
 */
#pragma once

#include "scene_document.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace Veyra::Runtime
{
struct GeometryVertex
{
    float x = 0.0F;
    float y = 0.0F;
    std::uint32_t rgba = 0xFFFFFFFFU;
    float u = 0.0F;
    float v = 0.0F;
};

struct SceneDrawBatch
{
    std::uint32_t firstIndex = 0;
    std::uint32_t indexCount = 0;
    // Empty for primitive geometry; otherwise an absolute validated image path.
    std::filesystem::path texturePath;
};

struct SceneGeometry
{
    std::vector<GeometryVertex> vertices;
    std::vector<std::uint32_t> indices;
    std::vector<SceneDrawBatch> batches;
    std::vector<std::string> warnings;
};

/**
 * Build meshes in editor world coordinates (origin at scene center, positive
 * X right and positive Y up). Sprite batches reference validated files within
 * the scene's Assets directory. Missing images are skipped with a warning.
 */
[[nodiscard]] SceneGeometry buildSceneGeometry(
    const SceneDocument& scene,
    std::uint32_t circleSegments = 32U,
    const std::filesystem::path& sceneDirectory = {});
} // namespace Veyra::Runtime
