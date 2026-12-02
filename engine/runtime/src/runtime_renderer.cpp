/**
 * @file runtime_renderer.cpp
 * @brief SDL3-window-backed bgfx renderer for colored primitives and image sprites.
 */
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>

#include "runtime_renderer.h"

#include <SDL3/SDL.h>
#include <bgfx/bgfx.h>
#include "veyra_embedded_shaders.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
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
constexpr std::uint32_t MaximumImagePixels = 64U * 1024U * 1024U;
constexpr UINT MaximumImageDimension = 16384U;

struct GpuVertex
{
    float x;
    float y;
    float z;
    std::uint32_t color;
    float u;
    float v;
};

struct ComApartment
{
    HRESULT result = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    bool ownsInitialization = SUCCEEDED(result);

    ~ComApartment()
    {
        if (ownsInitialization)
            CoUninitialize();
    }

    bool available() const
    {
        return SUCCEEDED(result) || result == RPC_E_CHANGED_MODE;
    }
};

bgfx::VertexLayout makeVertexLayout()
{
    bgfx::VertexLayout layout;
    layout.begin()
        .add(bgfx::Attrib::Position, 3U, bgfx::AttribType::Float)
        .add(bgfx::Attrib::Color0, 4U, bgfx::AttribType::Uint8, true)
        .add(bgfx::Attrib::TexCoord0, 2U, bgfx::AttribType::Float)
        .end();
    return layout;
}

bool setError(std::string* error, const std::string& value)
{
    if (error != nullptr)
        *error = value;
    return false;
}

void addWarning(std::vector<std::string>* warnings, const std::string& value)
{
    if (warnings != nullptr)
        warnings->push_back(value);
}

bool decodeImage(const std::filesystem::path& imagePath,
                 std::vector<std::uint8_t>& pixels,
                 std::uint16_t& width,
                 std::uint16_t& height,
                 std::string& error)
{
    using Microsoft::WRL::ComPtr;

    ComApartment apartment;
    if (!apartment.available())
    {
        error = "Windows Imaging Component could not initialize COM for image decoding.";
        return false;
    }

    ComPtr<IWICImagingFactory> factory;
    HRESULT result = CoCreateInstance(CLSID_WICImagingFactory, nullptr,
        CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory));
    if (FAILED(result))
    {
        error = "Could not create the Windows Imaging Component factory.";
        return false;
    }

    ComPtr<IWICBitmapDecoder> decoder;
    result = factory->CreateDecoderFromFilename(imagePath.c_str(), nullptr, GENERIC_READ,
        WICDecodeMetadataCacheOnLoad, &decoder);
    if (FAILED(result))
    {
        error = "The sprite image format is not supported or the image cannot be opened: " +
                imagePath.string();
        return false;
    }

    ComPtr<IWICBitmapFrameDecode> frame;
    result = decoder->GetFrame(0U, &frame);
    if (FAILED(result))
    {
        error = "Could not read the first frame of sprite image: " + imagePath.string();
        return false;
    }

    UINT sourceWidth = 0U;
    UINT sourceHeight = 0U;
    result = frame->GetSize(&sourceWidth, &sourceHeight);
    if (FAILED(result) || sourceWidth == 0U || sourceHeight == 0U ||
        sourceWidth > MaximumImageDimension || sourceHeight > MaximumImageDimension ||
        static_cast<std::uint64_t>(sourceWidth) * sourceHeight > MaximumImagePixels)
    {
        error = "Sprite dimensions exceed the runtime safety limits: " + imagePath.string();
        return false;
    }

    ComPtr<IWICFormatConverter> converter;
    result = factory->CreateFormatConverter(&converter);
    if (FAILED(result))
    {
        error = "Could not create a pixel-format converter for sprite: " + imagePath.string();
        return false;
    }

    result = converter->Initialize(frame.Get(), GUID_WICPixelFormat32bppRGBA,
        WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom);
    if (FAILED(result))
    {
        error = "Could not convert sprite to 32-bit RGBA pixels: " + imagePath.string();
        return false;
    }

    const std::uint64_t byteCount =
        static_cast<std::uint64_t>(sourceWidth) * sourceHeight * 4U;
    if (byteCount > std::numeric_limits<UINT>::max())
    {
        error = "Sprite image is too large for the runtime texture upload path.";
        return false;
    }

    pixels.resize(static_cast<std::size_t>(byteCount));
    const UINT stride = sourceWidth * 4U;
    result = converter->CopyPixels(nullptr, stride, static_cast<UINT>(byteCount), pixels.data());
    if (FAILED(result))
    {
        pixels.clear();
        error = "Could not decode sprite pixels: " + imagePath.string();
        return false;
    }

    width = static_cast<std::uint16_t>(sourceWidth);
    height = static_cast<std::uint16_t>(sourceHeight);
    error.clear();
    return true;
}
} // namespace

struct RuntimeRenderer::Impl
{
    struct DrawBatch
    {
        std::uint32_t firstIndex = 0U;
        std::uint32_t indexCount = 0U;
        bgfx::TextureHandle texture = BGFX_INVALID_HANDLE;
    };

    bgfx::ProgramHandle program = BGFX_INVALID_HANDLE;
    bgfx::VertexBufferHandle vertexBuffer = BGFX_INVALID_HANDLE;
    bgfx::IndexBufferHandle indexBuffer = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle sampler = BGFX_INVALID_HANDLE;
    bgfx::TextureHandle whiteTexture = BGFX_INVALID_HANDLE;
    bgfx::VertexLayout vertexLayout;
    std::vector<bgfx::TextureHandle> ownedTextures;
    std::vector<DrawBatch> batches;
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
                                 std::string* error,
                                 std::vector<std::string>* warnings)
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

    const bgfx::Memory* vertexShaderMemory = bgfx::makeRef(
        EmbeddedShaders::VertexShaderDxbc.data(),
        static_cast<std::uint32_t>(EmbeddedShaders::VertexShaderDxbc.size()));
    const bgfx::Memory* fragmentShaderMemory = bgfx::makeRef(
        EmbeddedShaders::FragmentShaderDxbc.data(),
        static_cast<std::uint32_t>(EmbeddedShaders::FragmentShaderDxbc.size()));
    const bgfx::ShaderHandle vertexShader = bgfx::createShader(vertexShaderMemory);
    const bgfx::ShaderHandle fragmentShader = bgfx::createShader(fragmentShaderMemory);
    if (!bgfx::isValid(vertexShader) || !bgfx::isValid(fragmentShader))
    {
        if (bgfx::isValid(vertexShader)) bgfx::destroy(vertexShader);
        if (bgfx::isValid(fragmentShader)) bgfx::destroy(fragmentShader);
        shutdown();
        return setError(error, "bgfx could not create the embedded scene shaders.");
    }

    m_impl->program = bgfx::createProgram(vertexShader, fragmentShader, true);
    if (!bgfx::isValid(m_impl->program))
    {
        shutdown();
        return setError(error, "bgfx could not link the embedded scene shaders.");
    }

    m_impl->sampler = bgfx::createUniform("s_texColor", bgfx::UniformType::Sampler);
    if (!bgfx::isValid(m_impl->sampler))
    {
        shutdown();
        return setError(error, "bgfx could not create the sprite texture sampler.");
    }

    const std::uint8_t whitePixel[4] = {255U, 255U, 255U, 255U};
    m_impl->whiteTexture = bgfx::createTexture2D(
        1U, 1U, false, 1U, bgfx::TextureFormat::RGBA8, BGFX_TEXTURE_NONE,
        bgfx::copy(whitePixel, sizeof(whitePixel)));
    if (!bgfx::isValid(m_impl->whiteTexture))
    {
        shutdown();
        return setError(error, "bgfx could not create the default white texture.");
    }

    if (geometry.vertices.size() > std::numeric_limits<std::uint32_t>::max() / sizeof(GpuVertex) ||
        geometry.indices.size() > std::numeric_limits<std::uint32_t>::max() / sizeof(std::uint32_t) ||
        geometry.indices.size() > std::numeric_limits<std::uint32_t>::max())
    {
        shutdown();
        return setError(error, "Scene geometry is too large for bgfx's buffer-size limits.");
    }

    if (!geometry.vertices.empty() && !geometry.indices.empty())
    {
        std::vector<GpuVertex> vertices;
        vertices.reserve(geometry.vertices.size());
        for (const GeometryVertex& vertex : geometry.vertices)
            vertices.push_back({vertex.x, vertex.y, 0.0F, vertex.rgba, vertex.u, vertex.v});

        const std::uint32_t vertexBytes =
            static_cast<std::uint32_t>(vertices.size() * sizeof(GpuVertex));
        const std::uint32_t indexBytes =
            static_cast<std::uint32_t>(geometry.indices.size() * sizeof(std::uint32_t));
        m_impl->vertexBuffer = bgfx::createVertexBuffer(
            bgfx::copy(vertices.data(), vertexBytes), m_impl->vertexLayout);
        m_impl->indexBuffer = bgfx::createIndexBuffer(
            bgfx::copy(geometry.indices.data(), indexBytes), BGFX_BUFFER_INDEX32);
        if (!bgfx::isValid(m_impl->vertexBuffer) || !bgfx::isValid(m_impl->indexBuffer))
        {
            shutdown();
            return setError(error, "bgfx could not upload the scene geometry buffers.");
        }
    }

    std::unordered_map<std::wstring, bgfx::TextureHandle> textureCache;
    for (const SceneDrawBatch& sourceBatch : geometry.batches)
    {
        if (sourceBatch.indexCount == 0U)
            continue;

        bgfx::TextureHandle texture = m_impl->whiteTexture;
        if (!sourceBatch.texturePath.empty())
        {
            const std::wstring key = sourceBatch.texturePath.native();
            const auto cached = textureCache.find(key);
            if (cached != textureCache.end())
            {
                texture = cached->second;
            }
            else
            {
                std::vector<std::uint8_t> pixels;
                std::uint16_t imageWidth = 0U;
                std::uint16_t imageHeight = 0U;
                std::string imageError;
                if (!decodeImage(sourceBatch.texturePath, pixels,
                                 imageWidth, imageHeight, imageError))
                {
                    addWarning(warnings, imageError);
                    continue;
                }

                const std::uint32_t byteCount = static_cast<std::uint32_t>(pixels.size());
                texture = bgfx::createTexture2D(
                    imageWidth, imageHeight, false, 1U, bgfx::TextureFormat::RGBA8,
                    BGFX_TEXTURE_NONE, bgfx::copy(pixels.data(), byteCount));
                if (!bgfx::isValid(texture))
                {
                    addWarning(warnings, "bgfx could not upload sprite texture: " +
                                          sourceBatch.texturePath.string());
                    continue;
                }
                textureCache.emplace(key, texture);
                m_impl->ownedTextures.push_back(texture);
            }
        }

        m_impl->batches.push_back({sourceBatch.firstIndex, sourceBatch.indexCount, texture});
    }

    bgfx::setViewName(SceneView, "Veyra 2D Scene");
    bgfx::setViewClear(SceneView, BGFX_CLEAR_COLOR, ClearColor, 1.0F, 0U);
    bgfx::setViewRect(SceneView, 0U, 0U,
                      static_cast<std::uint16_t>(std::min(width, 65535)),
                      static_cast<std::uint16_t>(std::min(height, 65535)));
    if (error != nullptr)
        error->clear();
    return true;
}

void RuntimeRenderer::render(int pixelWidth, int pixelHeight)
{
    if (!m_impl->initialized)
        return;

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
        if (!bgfx::isValid(batch.texture) ||
            !bgfx::isValid(m_impl->vertexBuffer) ||
            !bgfx::isValid(m_impl->indexBuffer) ||
            !bgfx::isValid(m_impl->program))
            continue;

        bgfx::setTexture(0U, m_impl->sampler, batch.texture);
        bgfx::setVertexBuffer(0U, m_impl->vertexBuffer);
        bgfx::setIndexBuffer(m_impl->indexBuffer, batch.firstIndex, batch.indexCount);
        bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A |
                       BGFX_STATE_MSAA | BGFX_STATE_BLEND_ALPHA);
        bgfx::submit(SceneView, m_impl->program);
    }

    if (m_impl->batches.empty())
        bgfx::touch(SceneView);
    bgfx::frame();
}

void RuntimeRenderer::shutdown() noexcept
{
    if (!m_impl || !m_impl->initialized)
        return;

    for (const bgfx::TextureHandle texture : m_impl->ownedTextures)
        if (bgfx::isValid(texture)) bgfx::destroy(texture);
    m_impl->ownedTextures.clear();
    if (bgfx::isValid(m_impl->whiteTexture)) bgfx::destroy(m_impl->whiteTexture);
    if (bgfx::isValid(m_impl->sampler)) bgfx::destroy(m_impl->sampler);
    if (bgfx::isValid(m_impl->indexBuffer)) bgfx::destroy(m_impl->indexBuffer);
    if (bgfx::isValid(m_impl->vertexBuffer)) bgfx::destroy(m_impl->vertexBuffer);
    if (bgfx::isValid(m_impl->program)) bgfx::destroy(m_impl->program);

    m_impl->whiteTexture = BGFX_INVALID_HANDLE;
    m_impl->sampler = BGFX_INVALID_HANDLE;
    m_impl->indexBuffer = BGFX_INVALID_HANDLE;
    m_impl->vertexBuffer = BGFX_INVALID_HANDLE;
    m_impl->program = BGFX_INVALID_HANDLE;
    m_impl->batches.clear();
    bgfx::shutdown();
    m_impl->initialized = false;
}
} // namespace Veyra::Runtime
