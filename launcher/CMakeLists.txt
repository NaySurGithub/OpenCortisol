file(GLOB launcher_shared_sources CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp
    ${CMAKE_SOURCE_DIR}/src/rendering/ui/*.cpp
    ${CMAKE_SOURCE_DIR}/src/platform/config/File.cpp
    ${CMAKE_SOURCE_DIR}/libraries/imgui/imgui*.cpp
)
list(FILTER launcher_shared_sources EXCLUDE REGEX "/rendering/ui/(ClickGui|Bubble|ArrayList|GameIcons|HotbarEditor|TouchButtons)\\.cpp$")

set(launcher_includes
    ${CMAKE_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/libraries/imgui
    ${CMAKE_SOURCE_DIR}/libraries/imgui/backends
    ${CMAKE_SOURCE_DIR}/libraries/stb
)

if(WIN32)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    set(chams_assets ${CMAKE_CURRENT_BINARY_DIR}/chams/ChamsAssets.hpp)
    add_custom_command(OUTPUT ${chams_assets}
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tools/chams/embed.py
            --tool $<TARGET_FILE:CortisolShaderTool> --output ${chams_assets}
        DEPENDS CortisolShaderTool ${CMAKE_SOURCE_DIR}/tools/chams/embed.py
            ${CMAKE_SOURCE_DIR}/src/modules/visual/chams/shaders/Chams.hlsl
            ${CMAKE_SOURCE_DIR}/src/rendering/entityMask/shaders/Mask.hlsl
            ${CMAKE_SOURCE_DIR}/src/rendering/entityMask/shaders/Overlay.hlsl
            ${CMAKE_SOURCE_DIR}/tools/chams/LICENSE.dxbc
            ${CMAKE_CURRENT_SOURCE_DIR}/chams/LICENSE.json
        VERBATIM)
    add_custom_target(CortisolChamsAssets DEPENDS ${chams_assets})

    # Header-only build dependency; no JSON library is required on the user's machine.
    set(json_header ${CMAKE_CURRENT_BINARY_DIR}/dependencies/nlohmann/json.hpp)
    set(json_hash 9bea4c8066ef4a1c206b2be5a36302f8926f7fdc6087af5d20b417d0cf103ea6)
    if(EXISTS ${json_header})
        file(SHA256 ${json_header} installed_json_hash)
    endif()
    if(NOT installed_json_hash STREQUAL json_hash)
        file(DOWNLOAD https://raw.githubusercontent.com/nlohmann/json/v3.11.3/single_include/nlohmann/json.hpp
            ${json_header} EXPECTED_HASH SHA256=${json_hash} TLS_VERIFY ON)
    endif()
    add_library(CortisolMaterials STATIC
        chams/Dxbc.cpp
        chams/Hash.cpp
        chams/Material.cpp
        chams/windows/Files.cpp
        chams/windows/Hash.cpp
        chams/windows/Installation.cpp
        chams/windows/Patch.cpp
    )
    target_compile_features(CortisolMaterials PUBLIC cxx_std_20)
    target_include_directories(CortisolMaterials PRIVATE ${CMAKE_SOURCE_DIR} ${CMAKE_CURRENT_BINARY_DIR}/chams
        ${CMAKE_CURRENT_BINARY_DIR}/dependencies)
    target_compile_definitions(CortisolMaterials PRIVATE NOMINMAX UNICODE _UNICODE)
    target_compile_options(CortisolMaterials PRIVATE -Wall -Wextra -fno-rtti)
    target_link_libraries(CortisolMaterials PUBLIC bcrypt)
    add_dependencies(CortisolMaterials CortisolChamsAssets)
    file(GLOB launcher_platform_sources CONFIGURE_DEPENDS
        ${CMAKE_CURRENT_SOURCE_DIR}/windows/*.cpp
        ${CMAKE_SOURCE_DIR}/src/platform/windows/config/*.cpp
        ${CMAKE_SOURCE_DIR}/libraries/imgui/backends/imgui_impl_dx12.cpp
        ${CMAKE_SOURCE_DIR}/libraries/imgui/backends/imgui_impl_win32.cpp
    )

    add_executable(CortisolLauncher WIN32 ${launcher_shared_sources} ${launcher_platform_sources})
    # the launcher injects the Cortisol.dll sitting next to it
    add_dependencies(CortisolLauncher Cortisol)
    add_custom_command(TARGET CortisolLauncher POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:Cortisol> $<TARGET_FILE_DIR:CortisolLauncher>/Cortisol.dll)
    target_compile_features(CortisolLauncher PRIVATE cxx_std_20)
    target_include_directories(CortisolLauncher PRIVATE ${launcher_includes} ${CMAKE_CURRENT_BINARY_DIR})
    target_compile_definitions(CortisolLauncher PRIVATE NOMINMAX UNICODE _UNICODE)
    target_link_libraries(CortisolLauncher PRIVATE d3d12 dxgi d3dcompiler dwmapi comdlg32 bcrypt)

    add_executable(CortisolInjector helper/Main.cpp windows/Injector.cpp)
    target_compile_features(CortisolInjector PRIVATE cxx_std_20)
    target_include_directories(CortisolInjector PRIVATE ${launcher_includes} ${CMAKE_CURRENT_BINARY_DIR})
    target_link_libraries(CortisolInjector PRIVATE bcrypt)
    add_dependencies(CortisolInjector Cortisol)
    target_compile_definitions(CortisolInjector PRIVATE NOMINMAX UNICODE _UNICODE)

    foreach(target CortisolLauncher CortisolInjector)
        target_link_libraries(${target} PRIVATE CortisolMaterials)
        if(MSVC)
            target_compile_options(${target} PRIVATE /W4 /permissive- /utf-8)
        else()
            target_link_options(${target} PRIVATE -static -municode)
        endif()
    endforeach()
elseif(APPLE)
    file(GLOB launcher_platform_sources CONFIGURE_DEPENDS
        ${CMAKE_CURRENT_SOURCE_DIR}/macos/*.mm
        ${CMAKE_SOURCE_DIR}/src/platform/macos/config/*.cpp
        ${CMAKE_SOURCE_DIR}/libraries/imgui/backends/imgui_impl_metal.mm
    )

    include(ExternalProject)
    find_program(MINGW_CXX x86_64-w64-mingw32-g++ REQUIRED)
    set(windows_dir ${CMAKE_CURRENT_BINARY_DIR}/windows)
    set(injector_exe ${windows_dir}/launcher/CortisolInjector.exe)
    set(windows_targets --target Cortisol CortisolInjector)
    set(windows_outputs ${injector_exe} ${windows_dir}/Cortisol.dll)
    ExternalProject_Add(cortisol_windows
        SOURCE_DIR ${CMAKE_SOURCE_DIR}
        BINARY_DIR ${windows_dir}
        CMAKE_ARGS
            -DCMAKE_TOOLCHAIN_FILE=${CMAKE_SOURCE_DIR}/cmake/mingw-x64.cmake
            -DCMAKE_BUILD_TYPE=Release
        BUILD_COMMAND ${CMAKE_COMMAND} --build ${windows_dir} ${windows_targets}
        BUILD_BYPRODUCTS ${windows_outputs}
        INSTALL_COMMAND ""
        BUILD_ALWAYS ON
    )

    set(launcher_resources ${windows_outputs} ${CMAKE_CURRENT_SOURCE_DIR}/macos/icon.png)
    set_source_files_properties(${windows_outputs} PROPERTIES GENERATED ON)
    set_source_files_properties(${launcher_resources} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)

    add_executable(CortisolLauncher MACOSX_BUNDLE ${launcher_shared_sources} ${launcher_platform_sources} ${launcher_resources})
    set_target_properties(CortisolLauncher PROPERTIES
        OUTPUT_NAME Cortisol
        MACOSX_BUNDLE_BUNDLE_NAME Cortisol
        MACOSX_BUNDLE_GUI_IDENTIFIER dev.cortisol.launcher
        MACOSX_BUNDLE_SHORT_VERSION_STRING 1.0
    )
    add_dependencies(CortisolLauncher cortisol_windows)
    # A changed helper/dll must relink the app so POST_BUILD seals its new resources too.
    set_property(TARGET CortisolLauncher APPEND PROPERTY LINK_DEPENDS ${windows_outputs})
    add_custom_command(TARGET CortisolLauncher POST_BUILD
        COMMAND /usr/bin/codesign --force --sign - "$<TARGET_BUNDLE_DIR:CortisolLauncher>"
        COMMAND /usr/bin/codesign --verify --deep --strict "$<TARGET_BUNDLE_DIR:CortisolLauncher>"
        VERBATIM)
    target_compile_features(CortisolLauncher PRIVATE cxx_std_20)
    target_include_directories(CortisolLauncher PRIVATE ${launcher_includes})
    target_compile_options(CortisolLauncher PRIVATE $<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>)
    target_link_libraries(CortisolLauncher PRIVATE
        "-framework Cocoa" "-framework Metal" "-framework MetalKit" "-framework QuartzCore" )
endif()
