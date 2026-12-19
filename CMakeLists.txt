cmake_minimum_required(VERSION 3.24)
project(Cortisol LANGUAGES C CXX)

# development diagnostics (platform/Log.hpp)
option(CORTISOL_DEBUG_LOGS "write debug logs to the debugger output and a log file" OFF)

# macOS builds the launcher, which cross-builds the Windows client and injector and runs them under Blockintosh
if(APPLE)
    enable_language(OBJC OBJCXX)
    add_subdirectory(launcher)
    return()
endif()

if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "this CMake build targets windows x64 or the macos launcher")
endif()

include(FetchContent)

set(SAFETYHOOK_FETCH_ZYDIS ON CACHE BOOL "" FORCE)
FetchContent_Declare(
    safetyhook
    GIT_REPOSITORY https://github.com/cursey/safetyhook.git
    GIT_TAG c3f3f306a0f12d1811c0b713ad2ed2a8ddc6cf55
)
FetchContent_MakeAvailable(safetyhook)

set(CORTISOL_TARGET windows-x64 CACHE STRING "folder under targets/ describing the device being built")
include(targets/${CORTISOL_TARGET}/target.cmake)

file(GLOB_RECURSE cortisol_sources CONFIGURE_DEPENDS
    src/*.cpp
    src/modules/hud/replay/*.c
    libraries/imgui/imgui*.cpp
    libraries/imgui/backends/*.cpp
)
list(FILTER cortisol_sources EXCLUDE REGEX "${CORTISOL_TARGET_EXCLUDE}")

add_library(Cortisol SHARED ${cortisol_sources})

target_compile_features(Cortisol PRIVATE cxx_std_23)
target_include_directories(Cortisol PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    src
    libraries/imgui
    libraries/imgui/backends
    libraries/stb
)
target_compile_definitions(Cortisol PRIVATE NOMINMAX UNICODE _UNICODE
    CORTISOL_OFFSETS_HPP="${CORTISOL_TARGET_OFFSETS}/Offsets.hpp"
    CORTISOL_LAYOUT_HPP="${CORTISOL_TARGET_OFFSETS}/Layout.hpp"
    CORTISOL_FINGERPRINTS_HPP="${CORTISOL_TARGET_OFFSETS}/Fingerprints.hpp"
    $<$<BOOL:${CORTISOL_DEBUG_LOGS}>:CORTISOL_DEBUG_LOGS>)
target_link_libraries(Cortisol PRIVATE safetyhook::safetyhook d3d12 dxgi d3dcompiler dwmapi winhttp ws2_32)
include(cmake/replay-jpeg.cmake)

set_target_properties(Cortisol PROPERTIES PREFIX "")
# no RTTI: drops the type-name tables that named every cortisol class in the dll (find<T> uses its own type tags now)
target_compile_options(Cortisol PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:$<IF:$<BOOL:${MSVC}>,/GR-,-fno-rtti>>")
if(MSVC)
    target_compile_options(Cortisol PRIVATE /W4 /permissive- /utf-8)
else()
    target_link_options(Cortisol PRIVATE -static -s)
endif()

add_subdirectory(launcher)

add_executable(CortisolShaderTool EXCLUDE_FROM_ALL tools/chams/ShaderTool.cpp)
target_compile_features(CortisolShaderTool PRIVATE cxx_std_17)
target_link_libraries(CortisolShaderTool PRIVATE d3dcompiler d3d11)
set_target_properties(CortisolShaderTool PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tools")
if(MINGW)
    target_link_options(CortisolShaderTool PRIVATE -static)
endif()
