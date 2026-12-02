# Veyra Runtime — standalone game execution target.
# Keep runtime dependencies separate from the Qt-based editor.
cmake_minimum_required(VERSION 3.28)

project(VeyraRuntime VERSION 0.2.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)
include(CTest)
find_package(Python3 REQUIRED COMPONENTS Interpreter)

# SDL3 3.4.18 — immutable official release archive, verified by SHA-256.
set(SDL_SHARED OFF CACHE BOOL "Build SDL3 as a shared library" FORCE)
set(SDL_STATIC ON CACHE BOOL "Build SDL3 as a static library" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "Do not build SDL3 test library" FORCE)
set(SDL_TESTS OFF CACHE BOOL "Do not build SDL3 tests" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "Do not build SDL3 examples" FORCE)
set(SDL_INSTALL OFF CACHE BOOL "Do not install SDL3 separately" FORCE)

FetchContent_Declare(
    SDL3
    URL https://github.com/libsdl-org/SDL/releases/download/release-3.4.18/SDL3-3.4.18.tar.gz
    URL_HASH SHA256=9c75cf16330322c217dedd2e0609f1124f1b54b8633e763467b4684d0f4334a3
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)

# nlohmann/json 3.12.0 — header-only parser, pinned and hash-verified.
set(JSON_BuildTests OFF CACHE INTERNAL "")
set(JSON_Install OFF CACHE INTERNAL "")
FetchContent_Declare(
    nlohmann_json
    URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
    URL_HASH SHA256=42f6e95cad6ec532fd372391373363b62a14af6d771056dbfc86160e6dfff7aa
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)

FetchContent_MakeAvailable(SDL3 nlohmann_json)

# bgfx.cmake — pinned to an immutable upstream commit with recursive submodules.
# Compile the checked-in texture-aware shaders with the pinned bgfx shaderc tool.
set(BGFX_BUILD_TOOLS ON CACHE BOOL "Build bgfx shader tools" FORCE)
set(BGFX_BUILD_TOOLS_BIN2C OFF CACHE BOOL "Do not build standalone bin2c" FORCE)
set(BGFX_BUILD_TOOLS_SHADER ON CACHE BOOL "Build bgfx shaderc for Veyra runtime shaders" FORCE)
set(BGFX_BUILD_TOOLS_GEOMETRY OFF CACHE BOOL "Do not build geometry tools" FORCE)
set(BGFX_BUILD_TOOLS_TEXTURE OFF CACHE BOOL "Do not build texture tools" FORCE)
set(BGFX_BUILD_EXAMPLES OFF CACHE BOOL "Do not build bgfx examples" FORCE)
set(BGFX_BUILD_TESTS OFF CACHE BOOL "Do not build bgfx tests" FORCE)
set(BGFX_INSTALL OFF CACHE BOOL "Do not install bgfx separately" FORCE)
set(BGFX_CUSTOM_TARGETS OFF CACHE BOOL "Disable bgfx convenience targets" FORCE)
set(BGFX_LIBRARY_TYPE STATIC CACHE STRING "Link bgfx statically" FORCE)
set(BGFX_CONFIG_VIDEO OFF CACHE BOOL "Disable optional video decoding" FORCE)
set(BIMG_CONFIG_PARSE_BMP ON CACHE BOOL "Enable BMP runtime sprite decoding" FORCE)
set(BIMG_CONFIG_PARSE_GIF ON CACHE BOOL "Enable GIF first-frame runtime sprite decoding" FORCE)
set(BIMG_CONFIG_PARSE_JPEG ON CACHE BOOL "Enable JPEG runtime sprite decoding" FORCE)
set(BIMG_CONFIG_PARSE_PNG ON CACHE BOOL "Enable PNG runtime sprite decoding" FORCE)
set(BIMG_CONFIG_PARSE_WEBP ON CACHE BOOL "Enable WebP runtime sprite decoding" FORCE)

FetchContent_Declare(
    bgfx_cmake
    GIT_REPOSITORY https://github.com/bkaradzic/bgfx.cmake.git
    GIT_TAG eb88f6be55ae223966698c802542c24b0d93fd25
    GIT_SHALLOW FALSE
    GIT_SUBMODULES_RECURSE TRUE
)
FetchContent_MakeAvailable(bgfx_cmake)

# The pinned bimg/dav1d revision uses __has_include_next in its MSVC
# compatibility header without defining the operator for the MSVC preprocessor.
# Newer upstream bimg revisions guard this exact case. Apply that minimal,
# deterministic compatibility fix to the fetched pinned source rather than
# changing compiler flags or disabling AVIF/image decoding.
if(MSVC AND NOT CMAKE_C_COMPILER_ID MATCHES "Clang")
    set(_veyra_dav1d_atomic_header
        "${bgfx_cmake_SOURCE_DIR}/bimg/3rdparty/dav1d/include/compat/msvc/stdatomic.h")
    if(NOT EXISTS "${_veyra_dav1d_atomic_header}")
        message(FATAL_ERROR "Pinned bimg dav1d MSVC compatibility header was not found: ${_veyra_dav1d_atomic_header}")
    endif()

    file(READ "${_veyra_dav1d_atomic_header}" _veyra_dav1d_atomic_contents)
    if(NOT _veyra_dav1d_atomic_contents MATCHES "#ifndef __has_include_next")
        set(_veyra_dav1d_atomic_marker
            "#pragma warning(disable:4067)    /* newline for __has_include_next */")
        string(REPLACE
            "${_veyra_dav1d_atomic_marker}"
            "${_veyra_dav1d_atomic_marker}\n#ifndef __has_include_next\n#define __has_include_next(x) 0\n#endif"
            _veyra_dav1d_atomic_patched
            "${_veyra_dav1d_atomic_contents}")
        if(_veyra_dav1d_atomic_patched STREQUAL _veyra_dav1d_atomic_contents)
            message(FATAL_ERROR "Could not apply the expected dav1d MSVC __has_include_next compatibility guard.")
        endif()
        file(WRITE "${_veyra_dav1d_atomic_header}" "${_veyra_dav1d_atomic_patched}")
    endif()
endif()

add_library(VeyraRuntimeCore
    src/scene_document.cpp
    src/scene_document.h
    src/scene_geometry.cpp
    src/scene_geometry.h
)
target_link_libraries(VeyraRuntimeCore PRIVATE nlohmann_json::nlohmann_json)
target_include_directories(VeyraRuntimeCore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_features(VeyraRuntimeCore PUBLIC cxx_std_20)

set(VEYRA_RUNTIME_GENERATED_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")
set(VEYRA_RUNTIME_SHADER_DIR "${VEYRA_RUNTIME_GENERATED_DIR}/shaders")
set(VEYRA_RUNTIME_SHADER_HEADER "${VEYRA_RUNTIME_GENERATED_DIR}/veyra_embedded_shaders.h")
set(VEYRA_VERTEX_SHADER_BIN "${VEYRA_RUNTIME_SHADER_DIR}/vs_draw.bin")
set(VEYRA_FRAGMENT_SHADER_BIN "${VEYRA_RUNTIME_SHADER_DIR}/fs_draw.bin")

add_custom_command(
    OUTPUT "${VEYRA_VERTEX_SHADER_BIN}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${VEYRA_RUNTIME_SHADER_DIR}"
    COMMAND $<TARGET_FILE:shaderc>
        -f "${CMAKE_CURRENT_SOURCE_DIR}/shaders/vs_draw.sc"
        -o "${VEYRA_VERTEX_SHADER_BIN}"
        --type vertex
        --platform windows
        --profile s_5_0
        --varyingdef "${CMAKE_CURRENT_SOURCE_DIR}/shaders/varying.def.sc"
        -i "${BGFX_DIR}/src"
    DEPENDS shaderc
        "${CMAKE_CURRENT_SOURCE_DIR}/shaders/vs_draw.sc"
        "${CMAKE_CURRENT_SOURCE_DIR}/shaders/varying.def.sc"
    VERBATIM
    COMMENT "Compiling Veyra Direct3D 11 vertex shader"
)

add_custom_command(
    OUTPUT "${VEYRA_FRAGMENT_SHADER_BIN}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${VEYRA_RUNTIME_SHADER_DIR}"
    COMMAND $<TARGET_FILE:shaderc>
        -f "${CMAKE_CURRENT_SOURCE_DIR}/shaders/fs_draw.sc"
        -o "${VEYRA_FRAGMENT_SHADER_BIN}"
        --type fragment
        --platform windows
        --profile s_5_0
        --varyingdef "${CMAKE_CURRENT_SOURCE_DIR}/shaders/varying.def.sc"
        -i "${BGFX_DIR}/src"
    DEPENDS shaderc
        "${CMAKE_CURRENT_SOURCE_DIR}/shaders/fs_draw.sc"
        "${CMAKE_CURRENT_SOURCE_DIR}/shaders/varying.def.sc"
    VERBATIM
    COMMENT "Compiling Veyra Direct3D 11 fragment shader"
)

add_custom_command(
    OUTPUT "${VEYRA_RUNTIME_SHADER_HEADER}"
    COMMAND ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/../../scripts/embed-veyra-shaders.py"
        --output "${VEYRA_RUNTIME_SHADER_HEADER}"
        --vertex "${VEYRA_VERTEX_SHADER_BIN}"
        --fragment "${VEYRA_FRAGMENT_SHADER_BIN}"
    DEPENDS "${VEYRA_VERTEX_SHADER_BIN}"
        "${VEYRA_FRAGMENT_SHADER_BIN}"
        "${CMAKE_CURRENT_SOURCE_DIR}/../../scripts/embed-veyra-shaders.py"
    VERBATIM
    COMMENT "Embedding Veyra runtime shader binaries"
)

add_custom_target(VeyraRuntimeShaders DEPENDS "${VEYRA_RUNTIME_SHADER_HEADER}")

add_executable(VeyraRuntime
    src/main.cpp
    src/runtime_renderer.cpp
    src/runtime_renderer.h
    "${VEYRA_RUNTIME_SHADER_HEADER}"
)
add_dependencies(VeyraRuntime VeyraRuntimeShaders)
target_include_directories(VeyraRuntime PRIVATE "${VEYRA_RUNTIME_GENERATED_DIR}")
target_link_libraries(VeyraRuntime PRIVATE VeyraRuntimeCore SDL3::SDL3-static bgfx bimg_decode windowscodecs ole32)
target_compile_features(VeyraRuntime PRIVATE cxx_std_20)

function(veyra_enable_warnings target_name)
    if(MSVC)
        target_compile_options(${target_name} PRIVATE /W4 /permissive-)
    else()
        target_compile_options(${target_name} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()

veyra_enable_warnings(VeyraRuntimeCore)
veyra_enable_warnings(VeyraRuntime)

if(BUILD_TESTING)
    add_executable(VeyraRuntimeTests
        tests/scene_document_tests.cpp
    )
    target_link_libraries(VeyraRuntimeTests PRIVATE VeyraRuntimeCore)
    target_compile_features(VeyraRuntimeTests PRIVATE cxx_std_20)
    veyra_enable_warnings(VeyraRuntimeTests)
    add_test(NAME VeyraRuntimeSceneTests COMMAND VeyraRuntimeTests)

    add_executable(VeyraRuntimeGeometryTests
        tests/scene_geometry_tests.cpp
    )
    target_link_libraries(VeyraRuntimeGeometryTests PRIVATE VeyraRuntimeCore)
    target_compile_features(VeyraRuntimeGeometryTests PRIVATE cxx_std_20)
    veyra_enable_warnings(VeyraRuntimeGeometryTests)
    add_test(NAME VeyraRuntimeGeometryTests COMMAND VeyraRuntimeGeometryTests)
endif()

install(TARGETS VeyraRuntime RUNTIME DESTINATION .)
install(FILES "${sdl3_SOURCE_DIR}/LICENSE.txt" DESTINATION licenses RENAME SDL3-LICENSE.txt)
install(FILES "${nlohmann_json_SOURCE_DIR}/LICENSE.MIT" DESTINATION licenses RENAME nlohmann-json-LICENSE.MIT)
install(FILES "${bgfx_cmake_SOURCE_DIR}/bgfx/LICENSE" DESTINATION licenses RENAME bgfx-LICENSE)
install(FILES "${bgfx_cmake_SOURCE_DIR}/bx/LICENSE" DESTINATION licenses RENAME bx-LICENSE)
install(FILES "${bgfx_cmake_SOURCE_DIR}/bimg/LICENSE" DESTINATION licenses RENAME bimg-LICENSE)
