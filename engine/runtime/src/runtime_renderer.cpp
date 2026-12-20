/**
 * @file runtime_renderer.cpp
 * @brief SDL3-window-backed bgfx renderer for ordered primitives and sprite textures.
 */
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "runtime_renderer.h"
#include "sprite_asset.h"

#include <SDL3/SDL.h>
#include <bgfx/bgfx.h>
#include "embedded_shaders.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <limits>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace Veyra::Runtime
{
namespace
{
constexpr bgfx::ViewId SceneView = 0;
constexpr std::uint32_t ClearColor = 0x20222AFFU;

struct GpuVertex
{
    float x;
    float y;
    float z;
    float u;
    float v;
    std::uint32_t color;
};

struct GpuDrawBatch
{
    bgfx::VertexBufferHandle vertexBuffer = BGFX_INVALID_HANDLE;
    bgfx::IndexBufferHandle indexBuffer = BGFX_INVALID_HANDLE;
    bgfx::TextureHandle texture = BGFX_INVALID_HANDLE;
    bool textured = false;
    std::uint32_t indexCount = 0U;
};

bgfx::VertexLayout makeVertexLayout()
{
    bgfx::VertexLayout layout;
    layout.begin()
        .add(bgfx::Attrib::Position, 3U, bgfx::AttribType::Float)
        .add(bgfx::Attrib::TexCoord0, 2U, bgfx::AttribType::Float)
        .add(bgfx::Attrib::Color0, 4U, bgfx::AttribType::Uint8, true)
        .end();
    return layout;
}

bool setError(std::string* error, const std::string& value)
{
    if (error != nullptr) *error = value;
    return false;
}

bool readShaderFile(const std::filesystem::path& path,
                    std::vector<std::uint8_t>& output,
                    std::string* error)
{
    std::ifstream file(path, std::ios::binary);
    if (!file) return setError(error, "Could not open runtime sprite shader: " + path.string());

    output.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    if (!file.good() && !file.eof())
        return setError(error, "Could not read runtime sprite shader: " + path.string());
    if (output.empty() || output.size() > std::numeric_limits<std::uint32_t>::max())
        return setError(error, "Runtime sprite shader is empty or too large: " + path.string());
    return true;
}
} // namespace

struct RuntimeRenderer::Impl
{
    struct DrawBatch
    {
        bgfx::VertexBufferHandle vertexBuffer = BGFX_INVALID_HANDLE;
        bgfx::IndexBufferHandle indexBuffer = BGFX_INVALID_HANDLE;
        bgfx::TextureHandle texture = BGFX_INVALID_HANDLE;
        bool textured = false;
        std::uint32_t indexCount = 0U;
    };

    bgfx::ProgramHandle colorProgram = BGFX_INVALID_HANDLE;
    bgfx::ProgramHandle spriteProgram = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle spriteSampler = BGFX_INVALID_HANDLE;
    bgfx::VertexLayout vertexLayout;
    std::vector<DrawBatch> batches;
    std::vector<bgfx::TextureHandle> textures;
    std::unordered_map<std::string, bgfx::TextureHandle> texturesByAssetPath;
    bool initialized = false;
    int lastWidth = 0;
    int lastHeight = 0;
    bgfx::SwapChain swapChain;
};

RuntimeRenderer::RuntimeRenderer() : m_impl(std::make_unique<Impl>())
{
}

RuntimeRenderer::~RuntimeRenderer()
{
    shutdown();
}

bool RuntimeRenderer::initialize(SDL_Window* window, const SceneGeometry& geometry,
                                 const std::filesystem::path& sceneDirectory,
                                 const std::filesystem::path& shaderDirectory,
                                 std::string* error)
{
    if (m_impl->initialized)
        return setError(error, "The runtime renderer has already been initialized.");
    if (window == nullptr)
        return setError(error, "Cannot initialize the renderer without an SDL window.");

    const SDL_PropertiesID properties = SDL_GetWindowProperties(window);
    if (properties == 0)
        return setError(error, std::string("Could not read SDL window properties: ") + SDL_GetError());

    HWND nativeWindow = static_cast<HWND>(
        SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));
    if (nativeWindow == nullptr)
        return setError(error, "SDL did not expose a Win32 HWND for the runtime window.");

    int width = 0;
    int height = 0;
    if (!SDL_GetWindowSizeInPixels(window, &width, &height) || width <= 0 || height <= 0)
        return setError(error, std::string("Could not read runtime window pixel size: ") + SDL_GetError());

    bgfx::Init init;
    init.type = bgfx::RendererType::Direct3D11;
    init.swapChain.nwh = static_cast<void*>(nativeWindow);
    init.swapChain.width = static_cast<std::uint32_t>(width);
    init.swapChain.height = static_cast<std::uint32_t>(height);
    init.reset = BGFX_RESET_VSYNC;
    if (!bgfx::init(init))
        return setError(error, "bgfx could not initialize the Direct3D 11 renderer.");

    m_impl->initialized = true;
    m_impl->swapChain = init.swapChain;
    m_impl->lastWidth = width;
    m_impl->lastHeight = height;
    m_impl->vertexLayout = makeVertexLayout();

    const bgfx::Memory* colorVertexMemory = bgfx::makeRef(
        EmbeddedShaders::VertexShaderDxbc.data(),
        static_cast<std::uint32_t>(EmbeddedShaders::VertexShaderDxbc.size()));
    const bgfx::Memory* colorFragmentMemory = bgfx::makeRef(
        EmbeddedShaders::FragmentShaderDxbc.data(),
        static_cast<std::uint32_t>(EmbeddedShaders::FragmentShaderDxbc.size()));
    const bgfx::ShaderHandle colorVertex = bgfx::createShader(colorVertexMemory);
    const bgfx::ShaderHandle colorFragment = bgfx::createShader(colorFragmentMemory);
    if (!bgfx::isValid(colorVertex) || !bgfx::isValid(colorFragment))
    {
        if (bgfx::isValid(colorVertex)) bgfx::destroy(colorVertex);
        if (bgfx::isValid(colorFragment)) bgfx::destroy(colorFragment);
        shutdown();
        return setError(error, "bgfx could not create the embedded primitive shaders.");
    }

    m_impl->colorProgram = bgfx::createProgram(colorVertex, colorFragment, true);
    if (!bgfx::isValid(m_impl->colorProgram))
    {
        shutdown();
        return setError(error, "bgfx could not link the embedded primitive shaders.");
    }

    std::vector<std::uint8_t> spriteVertexBytes;
    std::vector<std::uint8_t> spriteFragmentBytes;
    if (!readShaderFile(shaderDirectory / "vs_sprite.bin", spriteVertexBytes, error) ||
        !readShaderFile(shaderDirectory / "fs_sprite.bin", spriteFragmentBytes, error))
    {
        shutdown();
        return false;
    }

    const bgfx::ShaderHandle spriteVertex = bgfx::createShader(
        bgfx::copy(spriteVertexBytes.data(), static_cast<std::uint32_t>(spriteVertexBytes.size())));
    const bgfx::ShaderHandle spriteFragment = bgfx::createShader(
        bgfx::copy(spriteFragmentBytes.data(), static_cast<std::uint32_t>(spriteFragmentBytes.size())));
    if (!bgfx::isValid(spriteVertex) || !bgfx::isValid(spriteFragment))
    {
        if (bgfx::isValid(spriteVertex)) bgfx::destroy(spriteVertex);
        if (bgfx::isValid(spriteFragment)) bgfx::destroy(spriteFragment);
        shutdown();
        return setError(error, "bgfx could not create the sprite texture shaders.");
    }

    m_impl->spriteProgram = bgfx::createProgram(spriteVertex, spriteFragment, true);
    if (!bgfx::isValid(m_impl->spriteProgram))
    {
        shutdown();
        return setError(error, "bgfx could not link the sprite texture shaders.");
    }

    m_impl->spriteSampler = bgfx::createUniform("s_texColor", bgfx::UniformType::Sampler);
    if (!bgfx::isValid(m_impl->spriteSampler))
    {
        shutdown();
        return setError(error, "bgfx could not create the sprite texture sampler.");
    }

    m_impl->batches.reserve(geometry.batches.size());
    for (const SceneGeometryBatch& sourceBatch : geometry.batches)
    {
        if (sourceBatch.vertices.empty() || sourceBatch.indices.empty())
            continue;
        if (sourceBatch.vertices.size() >
                std::numeric_limits<std::uint32_t>::max() / sizeof(GpuVertex) ||
            sourceBatch.indices.size() >
                std::numeric_limits<std::uint32_t>::max() / sizeof(std::uint32_t))
        {
            shutdown();
            return setError(error, "An object draw batch is too large for bgfx's buffer-size limits.");
        }

        bgfx::TextureHandle texture = BGFX_INVALID_HANDLE;
        const bool textured = !sourceBatch.assetPath.empty();
        if (textured)
        {
            const auto cached = m_impl->texturesByAssetPath.find(sourceBatch.assetPath);
            if (cached != m_impl->texturesByAssetPath.end())
            {
                texture = cached->second;
            }
            else
            {
                SpriteImage image;
                std::string imageError;
                if (!loadSceneSpriteImage(sceneDirectory, sourceBatch.assetPath, image, &imageError))
                {
                    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,
                        "Skipping sprite '%s': %s",
                        sourceBatch.assetPath.c_str(), imageError.c_str());
                    continue;
                }

                if (image.width > std::numeric_limits<std::uint16_t>::max() ||
                    image.height > std::numeric_limits<std::uint16_t>::max() ||
                    image.rgba.size() > std::numeric_limits<std::uint32_t>::max())
                {
                    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,
                        "Skipping sprite '%s': decoded dimensions exceed bgfx limits.",
                        sourceBatch.assetPath.c_str());
                    continue;
                }

                texture = bgfx::createTexture2D(
                    static_cast<std::uint16_t>(image.width),
                    static_cast<std::uint16_t>(image.height),
                    false, 1U, bgfx::TextureFormat::RGBA8, BGFX_TEXTURE_NONE,
                    bgfx::copy(image.rgba.data(), static_cast<std::uint32_t>(image.rgba.size())));
                if (!bgfx::isValid(texture))
                {
                    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,
                        "Skipping sprite '%s': bgfx could not allocate its texture.",
                        sourceBatch.assetPath.c_str());
                    continue;
                }
                m_impl->texturesByAssetPath.emplace(sourceBatch.assetPath, texture);
                m_impl->textures.push_back(texture);
            }
        }

        std::vector<GpuVertex> vertices;
        vertices.reserve(sourceBatch.vertices.size());
        for (const GeometryVertex& vertex : sourceBatch.vertices)
            vertices.push_back({vertex.x, vertex.y, 0.0F, vertex.u, vertex.v, vertex.rgba});

        const std::uint32_t vertexBytes =
            static_cast<std::uint32_t>(vertices.size() * sizeof(GpuVertex));
        const std::uint32_t indexBytes =
            static_cast<std::uint32_t>(sourceBatch.indices.size() * sizeof(std::uint32_t));
        const bgfx::Memory* vertexMemory = bgfx::copy(vertices.data(), vertexBytes);
        const bgfx::Memory* indexMemory =
            bgfx::copy(sourceBatch.indices.data(), indexBytes);

        Impl::DrawBatch batch;
        batch.vertexBuffer = bgfx::createVertexBuffer(vertexMemory, m_impl->vertexLayout);
        batch.indexBuffer = bgfx::createIndexBuffer(indexMemory, BGFX_BUFFER_INDEX32);
        batch.texture = texture;
        batch.textured = textured;
        batch.indexCount = static_cast<std::uint32_t>(sourceBatch.indices.size());
        if (!bgfx::isValid(batch.vertexBuffer) || !bgfx::isValid(batch.indexBuffer))
        {
            if (bgfx::isValid(batch.vertexBuffer)) bgfx::destroy(batch.vertexBuffer);
            if (bgfx::isValid(batch.indexBuffer)) bgfx::destroy(batch.indexBuffer);
            shutdown();
            return setError(error, "bgfx could not upload an object draw batch.");
        }
        m_impl->batches.push_back(batch);
    }

    bgfx::setViewName(SceneView, "Veyra 2D Scene");
    bgfx::setViewMode(SceneView, bgfx::ViewMode::Sequential);
    bgfx::setViewClear(SceneView, BGFX_CLEAR_COLOR, ClearColor, 1.0F, 0U);
    bgfx::setViewRect(SceneView, 0U, 0U,
                      static_cast<std::uint16_t>(std::min(width, 65535)),
                      static_cast<std::uint16_t>(std::min(height, 65535)));
    if (error != nullptr) error->clear();
    return true;
}

void RuntimeRenderer::render(int pixelWidth, int pixelHeight)
{
    if (!m_impl->initialized) return;
    if (pixelWidth <= 0 || pixelHeight <= 0)
    {
        bgfx::frame();
        return;
    }

    if (pixelWidth != m_impl->lastWidth || pixelHeight != m_impl->lastHeight)
    {
        m_impl->lastWidth = pixelWidth;
        m_impl->lastHeight = pixelHeight;
        m_impl->swapChain.width = static_cast<std::uint32_t>(pixelWidth);
        m_impl->swapChain.height = static_cast<std::uint32_t>(pixelHeight);
        bgfx::reset(BGFX_RESET_VSYNC, &m_impl->swapChain);
    }

    const std::uint16_t viewWidth =
        static_cast<std::uint16_t>(std::min(pixelWidth, 65535));
    const std::uint16_t viewHeight =
        static_cast<std::uint16_t>(std::min(pixelHeight, 65535));
    bgfx::setViewRect(SceneView, 0U, 0U, viewWidth, viewHeight);
    bgfx::setViewClear(SceneView, BGFX_CLEAR_COLOR, ClearColor, 1.0F, 0U);

    const float view[16] = {
        1.0F, 0.0F, 0.0F, 0.0F,
        0.0F, 1.0F, 0.0F, 0.0F,
        0.0F, 0.0F, 1.0F, 0.0F,
        0.0F, 0.0F, 0.0F, 1.0F
    };
    const float projection[16] = {
        2.0F / static_cast<float>(pixelWidth), 0.0F, 0.0F, 0.0F,
        0.0F, 2.0F / static_cast<float>(pixelHeight), 0.0F, 0.0F,
        0.0F, 0.0F, 1.0F, 0.0F,
        0.0F, 0.0F, 0.0F, 1.0F
    };
    bgfx::setViewTransform(SceneView, view, projection);

    for (const Impl::DrawBatch& batch : m_impl->batches)
    {
        if (batch.indexCount == 0U ||
            !bgfx::isValid(batch.vertexBuffer) ||
            !bgfx::isValid(batch.indexBuffer))
            continue;

        bgfx::setVertexBuffer(0U, batch.vertexBuffer);
        bgfx::setIndexBuffer(batch.indexBuffer, 0U, batch.indexCount);
        std::uint64_t state = BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | BGFX_STATE_MSAA;
        if (batch.textured)
        {
            if (!bgfx::isValid(batch.texture) || !bgfx::isValid(m_impl->spriteSampler))
                continue;
            bgfx::setTexture(0U, m_impl->spriteSampler, batch.texture);
            state |= BGFX_STATE_BLEND_ALPHA;
            bgfx::setState(state);
            bgfx::submit(SceneView, m_impl->spriteProgram);
        }
        else
        {
            bgfx::setState(state);
            bgfx::submit(SceneView, m_impl->colorProgram);
        }
    }

    if (m_impl->batches.empty()) bgfx::touch(SceneView);
    bgfx::frame();
}

void RuntimeRenderer::shutdown() noexcept
{
    if (!m_impl || !m_impl->initialized) return;

    for (const Impl::DrawBatch& batch : m_impl->batches)
    {
        if (bgfx::isValid(batch.indexBuffer)) bgfx::destroy(batch.indexBuffer);
        if (bgfx::isValid(batch.vertexBuffer)) bgfx::destroy(batch.vertexBuffer);
    }
    m_impl->batches.clear();

    for (const bgfx::TextureHandle texture : m_impl->textures)
        if (bgfx::isValid(texture)) bgfx::destroy(texture);
    m_impl->textures.clear();
    m_impl->texturesByAssetPath.clear();

    if (bgfx::isValid(m_impl->spriteSampler)) bgfx::destroy(m_impl->spriteSampler);
    if (bgfx::isValid(m_impl->spriteProgram)) bgfx::destroy(m_impl->spriteProgram);
    if (bgfx::isValid(m_impl->colorProgram)) bgfx::destroy(m_impl->colorProgram);
    m_impl->spriteSampler = BGFX_INVALID_HANDLE;
    m_impl->spriteProgram = BGFX_INVALID_HANDLE;
    m_impl->colorProgram = BGFX_INVALID_HANDLE;

    bgfx::shutdown();
    m_impl->initialized = false;
}
} // namespace Veyra::Runtime
